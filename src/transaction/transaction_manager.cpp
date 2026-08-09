#include "transaction_manager.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <limits>
#include <thread>
#include <unordered_set>

#include "execution/executor_common.h"
#include "record/rm_file_handle.h"
#include "record/rm_scan.h"
#include "system/sm_manager.h"

std::unordered_map<txn_id_t, Transaction *> TransactionManager::txn_map = {};

namespace {
void ClearWriteSet(Transaction *txn) {
    auto write_set = txn->get_write_set();
    for (auto *write_record : *write_set) {
        delete write_record;
    }
    write_set->clear();
}
}  // namespace

Transaction *TransactionManager::begin(Transaction *txn, LogManager *log_manager) {
    if (txn == nullptr) {
        txn = new Transaction(next_txn_id_++);
    }
    txn->set_state(TransactionState::GROWING);
    {
        std::unique_lock<std::shared_mutex> lock(mvcc_latch_);
        txn->set_start_ts(last_commit_ts_.load());
        active_start_ts_.insert(txn->get_start_ts());
        txn_id_t txn_id = txn->get_transaction_id();
        ssi_start_ts_[txn_id] = txn->get_start_ts();
        ssi_finish_ts_.erase(txn_id);
        ssi_aborted_.erase(txn_id);
        ssi_rw_in_[txn_id];
        ssi_rw_out_[txn_id];
    }
    txn->set_serializable(default_serializable_);
    // BEGIN 日志延迟到第一条 DML 写日志前再补写（见各 DML 执行器），
    // 只读事务因此完全不产生日志

    std::unique_lock<std::mutex> lock(latch_);
    txn_map[txn->get_transaction_id()] = txn;
    return txn;
}

void TransactionManager::commit(Transaction *txn, LogManager *log_manager) {
    if (txn == nullptr) {
        return;
    }
    // 只读事务没有写过任何日志（prev_lsn 无效），无需写 COMMIT 记录和刷盘
    if (log_manager != nullptr && txn->get_prev_lsn() != INVALID_LSN) {
        CommitLogRecord log_record(txn->get_transaction_id());
        log_record.prev_lsn_ = txn->get_prev_lsn();
        lsn_t lsn = log_manager->add_log_to_buffer(&log_record);
        txn->set_prev_lsn(lsn);
        log_manager->flush_log_to_disk();
    }
    {
        std::unique_lock<std::shared_mutex> lock(mvcc_latch_);
        timestamp_t commit_ts = last_commit_ts_.load() + 1;
        last_commit_ts_.store(commit_ts);
        txn->set_commit_ts(commit_ts);
        ssi_finish_ts_[txn->get_transaction_id()] = commit_ts;
        auto keys_it = txn_version_keys_.find(txn->get_transaction_id());
        if (keys_it != txn_version_keys_.end()) {
            for (auto &key : keys_it->second) {
                auto version_it = versions_.find(key);
                if (version_it == versions_.end()) {
                    continue;
                }
                auto &versions = version_it->second;
                for (auto &version : versions) {
                    if (version.txn_id == txn->get_transaction_id() && version.commit_ts == INVALID_TS) {
                        version.commit_ts = commit_ts;
                    }
                }
                gc_queue_.emplace_back(commit_ts, key);
            }
        }
    }
    txn->set_state(TransactionState::COMMITTED);
    ClearWriteSet(txn);
    remove_txn_metadata(txn);
}

void TransactionManager::abort(Transaction *txn, LogManager *log_manager) {
    if (txn == nullptr) {
        return;
    }
    auto write_set = txn->get_write_set();
    for (auto it = write_set->rbegin(); it != write_set->rend(); ++it) {
        WriteRecord *write_record = *it;
        const std::string &tab_name = write_record->GetTableName();
        RmFileHandle *fh = sm_manager_->fhs_.at(tab_name).get();
        TabMeta &tab = sm_manager_->db_.get_table(tab_name);
        Rid rid = write_record->GetRid();

        switch (write_record->GetWriteType()) {
            case WType::INSERT_TUPLE: {
                if (fh->is_record(rid)) {
                    auto rec = fh->get_record(rid, nullptr);
                    for (auto &index : tab.indexes) {
                        auto ih = sm_manager_->ihs_.at(sm_manager_->get_ix_manager()->get_index_name(tab_name, index.cols)).get();
                        auto key = SmManager::make_index_key(index, rec->data);
                        ih->delete_entry_if_matches(key.data(), rid, txn);
                    }
                    fh->delete_record(rid, nullptr);
                }
                break;
            }
            case WType::DELETE_TUPLE: {
                RmRecord &old_rec = write_record->GetRecord();
                if (!fh->is_record(rid)) {
                    fh->insert_record(rid, old_rec.data);
                } else {
                    fh->update_record(rid, old_rec.data, nullptr);
                }
                for (auto &index : tab.indexes) {
                    auto ih = sm_manager_->ihs_.at(sm_manager_->get_ix_manager()->get_index_name(tab_name, index.cols)).get();
                    auto key = SmManager::make_index_key(index, old_rec.data);
                    ih->insert_entry(key.data(), rid, txn);
                }
                break;
            }
            case WType::UPDATE_TUPLE: {
                RmRecord &old_rec = write_record->GetRecord();
                if (fh->is_record(rid)) {
                    auto cur_rec = fh->get_record(rid, nullptr);
                    for (auto &index : tab.indexes) {
                        auto ih = sm_manager_->ihs_.at(sm_manager_->get_ix_manager()->get_index_name(tab_name, index.cols)).get();
                        auto cur_key = SmManager::make_index_key(index, cur_rec->data);
                        auto old_key = SmManager::make_index_key(index, old_rec.data);
                        if (memcmp(cur_key.data(), old_key.data(), index.col_tot_len) == 0) {
                            continue;
                        }
                        ih->delete_entry_if_matches(cur_key.data(), rid, txn);
                        ih->insert_entry(old_key.data(), rid, txn);
                    }
                    fh->update_record(rid, old_rec.data, nullptr);
                }
                break;
            }
        }
    }
    ClearWriteSet(txn);
    txn->set_state(TransactionState::ABORTED);
    {
        std::unique_lock<std::shared_mutex> lock(mvcc_latch_);
        ssi_aborted_.insert(txn->get_transaction_id());
    }
    remove_txn_metadata(txn);
    if (log_manager != nullptr && txn->get_prev_lsn() != INVALID_LSN) {
        AbortLogRecord log_record(txn->get_transaction_id());
        log_record.prev_lsn_ = txn->get_prev_lsn();
        lsn_t lsn = log_manager->add_log_to_buffer(&log_record);
        txn->set_prev_lsn(lsn);
        log_manager->flush_log_to_disk();
    }
}

void TransactionManager::abort_running_transactions(LogManager *log_manager) {
    std::vector<Transaction *> txns;
    {
        std::unique_lock<std::mutex> lock(latch_);
        for (auto &[id, txn] : txn_map) {
            if (txn != nullptr && txn->get_state() != TransactionState::COMMITTED &&
                txn->get_state() != TransactionState::ABORTED) {
                txns.push_back(txn);
            }
        }
    }
    for (auto *txn : txns) {
        abort(txn, log_manager);
    }
}

std::unique_ptr<RmRecord> TransactionManager::get_visible_record(const std::string &tab_name, const Rid &rid,
                                                                 Context *context, bool *deleted) {
    if (deleted != nullptr) {
        *deleted = false;
    }
    Transaction *txn = context == nullptr ? nullptr : context->txn_;
    auto read_version = [&](bool *found_version) -> std::unique_ptr<RmRecord> {
        *found_version = false;
        auto it = versions_.find(VersionKey{tab_name, rid});
        if (it == versions_.end()) {
            return nullptr;
        }
        *found_version = true;
        for (auto vit = it->second.rbegin(); vit != it->second.rend(); ++vit) {
            bool visible = false;
            if (txn == nullptr) {
                visible = vit->commit_ts != INVALID_TS;
            } else if (vit->txn_id == txn->get_transaction_id()) {
                visible = true;
            } else {
                visible = vit->commit_ts != INVALID_TS && vit->commit_ts <= txn->get_start_ts();
            }
            if (!visible) {
                continue;
            }
            if (deleted != nullptr) {
                *deleted = vit->deleted;
            }
            if (vit->deleted) {
                return nullptr;
            }
            return std::make_unique<RmRecord>(*vit->record);
        }
        if (deleted != nullptr) {
            *deleted = true;
        }
        return nullptr;
    };

    {
        std::shared_lock<std::shared_mutex> lock(mvcc_latch_);
        bool found_version = false;
        auto rec = read_version(&found_version);
        if (found_version) {
            return rec;
        }
    }

    RmFileHandle *fh = sm_manager_->fhs_.at(tab_name).get();
    auto heap_rec = fh->get_record_if_exists(rid, context);

    {
        std::shared_lock<std::shared_mutex> lock(mvcc_latch_);
        bool found_version = false;
        auto rec = read_version(&found_version);
        if (found_version) {
            return rec;
        }
    }

    if (heap_rec == nullptr) {
        if (deleted != nullptr) {
            *deleted = true;
        }
        return nullptr;
    }
    return heap_rec;
}

bool TransactionManager::is_visible_record(const std::string &tab_name, const Rid &rid, Context *context) {
    bool deleted = false;
    auto rec = get_visible_record(tab_name, rid, context, &deleted);
    return rec != nullptr && !deleted;
}

std::vector<Rid> TransactionManager::get_all_rids(const std::string &tab_name, Context *context) {
    (void)context;
    auto rid_key = [](const Rid &rid) {
        return (static_cast<uint64_t>(static_cast<uint32_t>(rid.page_no)) << 32) |
               static_cast<uint32_t>(rid.slot_no);
    };
    std::unordered_set<uint64_t> seen;
    std::vector<Rid> result;
    RmFileHandle *fh = sm_manager_->fhs_.at(tab_name).get();
    auto hdr = fh->get_file_hdr();
    size_t approx_records = static_cast<size_t>(
        std::max(0, hdr.num_pages - RM_FIRST_RECORD_PAGE) * hdr.num_records_per_page);
    seen.reserve(approx_records);
    result.reserve(approx_records);
    for (RmScan scan(fh); !scan.is_end(); scan.next()) {
        Rid rid = scan.rid();
        seen.insert(rid_key(rid));
        result.push_back(rid);
    }
    std::shared_lock<std::shared_mutex> lock(mvcc_latch_);
    auto range_it = versions_.lower_bound(
        VersionKey{tab_name, Rid{std::numeric_limits<int>::min(), std::numeric_limits<int>::min()}});
    for (; range_it != versions_.end() && range_it->first.tab_name == tab_name; ++range_it) {
        const Rid &rid = range_it->first.rid;
        if (seen.count(rid_key(rid)) > 0) {
            continue;
        }
        seen.insert(rid_key(rid));
        result.push_back(rid);
    }
    return result;
}

void TransactionManager::append_visible_version_rids(const std::string &tab_name,
                                                     const std::vector<Condition> &conds,
                                                     const std::vector<ColMeta> &cols,
                                                     std::vector<Rid> *rids, Context *context) {
    Transaction *txn = context == nullptr ? nullptr : context->txn_;
    if (txn == nullptr || rids == nullptr) {
        return;
    }
    auto rid_key = [](const Rid &rid) {
        return (static_cast<uint64_t>(static_cast<uint32_t>(rid.page_no)) << 32) |
               static_cast<uint32_t>(rid.slot_no);
    };
    std::unordered_set<uint64_t> seen;
    seen.reserve(rids->size());
    for (const auto &rid : *rids) {
        seen.insert(rid_key(rid));
    }

    std::shared_lock<std::shared_mutex> lock(mvcc_latch_);
    auto range_it = versions_.lower_bound(
        VersionKey{tab_name, Rid{std::numeric_limits<int>::min(), std::numeric_limits<int>::min()}});
    for (; range_it != versions_.end() && range_it->first.tab_name == tab_name; ++range_it) {
        const Rid &rid = range_it->first.rid;
        if (seen.count(rid_key(rid)) > 0) {
            continue;
        }
        const VersionRecord *visible = nullptr;
        for (auto vit = range_it->second.rbegin(); vit != range_it->second.rend(); ++vit) {
            bool is_visible = false;
            if (vit->txn_id == txn->get_transaction_id()) {
                is_visible = true;
            } else {
                is_visible = vit->commit_ts != INVALID_TS && vit->commit_ts <= txn->get_start_ts();
            }
            if (is_visible) {
                visible = &(*vit);
                break;
            }
        }
        if (visible == nullptr || visible->deleted || visible->record == nullptr) {
            continue;
        }
        if (record_satisfies_conds(visible->record.get(), cols, conds)) {
            rids->push_back(rid);
            seen.insert(rid_key(rid));
        }
    }
}

void TransactionManager::record_select_read(const std::string &tab_name, const std::vector<Condition> &conds,
                                            const std::vector<ColMeta> &cols, const std::vector<Rid> &rids,
                                            Context *context) {
    Transaction *txn = context == nullptr ? nullptr : context->txn_;
    if (txn == nullptr || !txn->is_serializable() || txn->get_state() == TransactionState::ABORTED) {
        return;
    }
    std::unique_lock<std::shared_mutex> lock(mvcc_latch_);
    PredicateRead read;
    read.txn_id = txn->get_transaction_id();
    read.tab_name = tab_name;
    read.conds = conds;
    read.cols = cols;
    for (auto &rid : rids) {
        read.rids.insert({rid.page_no, rid.slot_no});
    }
    predicate_reads_.push_back(read);

    for (auto &[key, versions] : versions_) {
        if (key.tab_name != tab_name) {
            continue;
        }
        for (auto &version : versions) {
            if (version.txn_id == txn->get_transaction_id()) {
                continue;
            }
            bool invisible = version.commit_ts == INVALID_TS || version.commit_ts > txn->get_start_ts();
            if (!invisible || version.record == nullptr) {
                continue;
            }
            if (record_satisfies_conds(version.record.get(), cols, conds)) {
                if (add_rw_dependency(txn->get_transaction_id(), version.txn_id)) {
                    throw TransactionAbortException(txn->get_transaction_id(), AbortReason::SSI_CONFLICT);
                }
            }
        }
    }
}

bool TransactionManager::before_write(const std::string &tab_name, const Rid &rid, const RmRecord *old_rec,
                                      const RmRecord *new_rec, bool is_insert, Context *context) {
    Transaction *txn = context == nullptr ? nullptr : context->txn_;
    if (txn == nullptr) {
        return true;
    }
    // 遇到其他事务尚未提交的版本时，先做有界等待：若对方回滚则本事务可以继续，
    // 只有对方最终提交（快照隔离的先提交者获胜）或等待超时才 abort
    static constexpr int kWaitStepUs = 100;
    static constexpr int kMaxWaitUs = 20000;
    int waited_us = 0;

    std::unique_lock<std::shared_mutex> lock(mvcc_latch_);
    VersionKey key{tab_name, rid};
    auto it = versions_.find(key);
    if (!is_insert && old_rec != nullptr && it == versions_.end()) {
        VersionRecord base_version;
        base_version.txn_id = INVALID_TXN_ID;
        base_version.commit_ts = 0;
        base_version.deleted = false;
        base_version.record = std::make_shared<RmRecord>(*old_rec);
        versions_[key].push_back(std::move(base_version));
        it = versions_.find(key);
    }
    while (it != versions_.end()) {
        bool in_flight_conflict = false;
        for (auto vit = it->second.rbegin(); vit != it->second.rend(); ++vit) {
            if (vit->txn_id == txn->get_transaction_id()) {
                break;
            }
            if (vit->commit_ts == INVALID_TS) {
                in_flight_conflict = true;
                break;
            }
            if (vit->commit_ts > txn->get_start_ts()) {
                throw TransactionAbortException(txn->get_transaction_id(), AbortReason::WRITE_CONFLICT);
            }
            break;
        }
        if (!in_flight_conflict) {
            break;
        }
        if (waited_us >= kMaxWaitUs) {
            throw TransactionAbortException(txn->get_transaction_id(), AbortReason::WRITE_CONFLICT);
        }
        lock.unlock();
        std::this_thread::sleep_for(std::chrono::microseconds(kWaitStepUs));
        waited_us += kWaitStepUs;
        lock.lock();
        it = versions_.find(key);
    }
    VersionRecord version;
    version.txn_id = txn->get_transaction_id();
    version.commit_ts = INVALID_TS;
    version.deleted = !is_insert && new_rec == nullptr;
    const RmRecord *version_rec = version.deleted ? old_rec : new_rec;
    version.record = version_rec == nullptr ? nullptr : std::make_shared<RmRecord>(*version_rec);
    versions_[key].push_back(std::move(version));
    txn_version_keys_[txn->get_transaction_id()].push_back(key);

    if (!txn->is_serializable()) {
        return true;
    }
    auto check_rec = [&](const RmRecord *rec) {
        if (rec == nullptr) {
            return;
        }
        for (auto &read : predicate_reads_) {
            if (read.txn_id == txn->get_transaction_id() || read.tab_name != tab_name) {
                continue;
            }
            bool same_rid = read.rids.count({rid.page_no, rid.slot_no}) > 0;
            bool match_predicate = record_satisfies_conds(rec, read.cols, read.conds);
            if ((same_rid || match_predicate) && add_rw_dependency(read.txn_id, txn->get_transaction_id())) {
                throw TransactionAbortException(txn->get_transaction_id(), AbortReason::SSI_CONFLICT);
            }
        }
    };
    check_rec(old_rec);
    check_rec(new_rec);
    return true;
}

void TransactionManager::check_insert_write_conflict(const std::string &tab_name, const RmRecord *rec,
                                                     Context *context) {
    Transaction *txn = context == nullptr ? nullptr : context->txn_;
    if (txn == nullptr || rec == nullptr) {
        return;
    }
    TabMeta &tab = sm_manager_->db_.get_table(tab_name);
    // 预先计算待插入记录在每个索引上的键，避免在版本链循环中重复计算
    std::vector<std::vector<char>> lhs_keys;
    lhs_keys.reserve(tab.indexes.size());
    for (auto &index : tab.indexes) {
        lhs_keys.push_back(SmManager::make_index_key(index, rec->data));
    }
    std::shared_lock<std::shared_mutex> lock(mvcc_latch_);
    // versions_ 按 (表名, rid) 有序，直接定位到本表的区间
    auto range_it = versions_.lower_bound(
        VersionKey{tab_name, Rid{std::numeric_limits<int>::min(), std::numeric_limits<int>::min()}});
    for (; range_it != versions_.end() && range_it->first.tab_name == tab_name; ++range_it) {
        auto &versions = range_it->second;
        for (auto vit = versions.rbegin(); vit != versions.rend(); ++vit) {
            if (vit->txn_id == txn->get_transaction_id() || vit->record == nullptr) {
                continue;
            }
            bool concurrent_or_newer = vit->commit_ts == INVALID_TS || vit->commit_ts > txn->get_start_ts();
            if (!concurrent_or_newer) {
                break;
            }
            if (tab.indexes.empty()) {
                if (vit->deleted && rec->size == vit->record->size &&
                    memcmp(rec->data, vit->record->data, rec->size) == 0) {
                    throw TransactionAbortException(txn->get_transaction_id(), AbortReason::WRITE_CONFLICT);
                }
            } else {
                for (size_t i = 0; i < tab.indexes.size(); ++i) {
                    auto &index = tab.indexes[i];
                    auto rhs_key = SmManager::make_index_key(index, vit->record->data);
                    if (memcmp(lhs_keys[i].data(), rhs_key.data(), index.col_tot_len) == 0) {
                        throw TransactionAbortException(txn->get_transaction_id(), AbortReason::WRITE_CONFLICT);
                    }
                }
            }
            break;
        }
    }
}

void TransactionManager::record_write(const std::string &tab_name, const Rid &rid, const RmRecord *rec, bool deleted,
                                      Context *context) {
    Transaction *txn = context == nullptr ? nullptr : context->txn_;
    if (txn == nullptr) {
        return;
    }
    std::unique_lock<std::shared_mutex> lock(mvcc_latch_);
    VersionKey key{tab_name, rid};
    auto it = versions_.find(key);
    if (it != versions_.end()) {
        for (auto vit = it->second.rbegin(); vit != it->second.rend(); ++vit) {
            if (vit->txn_id == txn->get_transaction_id() && vit->commit_ts == INVALID_TS) {
                vit->deleted = deleted;
                vit->record = rec == nullptr ? nullptr : std::make_shared<RmRecord>(*rec);
                return;
            }
        }
    }
    VersionRecord version;
    version.txn_id = txn->get_transaction_id();
    version.commit_ts = INVALID_TS;
    version.deleted = deleted;
    version.record = rec == nullptr ? nullptr : std::make_shared<RmRecord>(*rec);
    versions_[key].push_back(std::move(version));
    txn_version_keys_[txn->get_transaction_id()].push_back(key);
}

bool TransactionManager::add_rw_dependency(txn_id_t reader, txn_id_t writer) {
    if (reader == writer || reader == INVALID_TXN_ID || writer == INVALID_TXN_ID) {
        return false;
    }
    if (ssi_start_ts_.count(reader) == 0 || ssi_start_ts_.count(writer) == 0 ||
        ssi_aborted_.count(reader) > 0 || ssi_aborted_.count(writer) > 0) {
        return false;
    }

    auto &reader_out = ssi_rw_out_[reader];
    auto &writer_in = ssi_rw_in_[writer];
    if (reader_out.count(writer) > 0) {
        return false;
    }

    auto finish_ts = [&](txn_id_t txn_id) {
        auto it = ssi_finish_ts_.find(txn_id);
        return it == ssi_finish_ts_.end() ? std::numeric_limits<timestamp_t>::max() : it->second;
    };
    auto overlaps = [&](txn_id_t lhs, txn_id_t rhs) {
        auto lhs_start = ssi_start_ts_.find(lhs);
        auto rhs_start = ssi_start_ts_.find(rhs);
        if (lhs_start == ssi_start_ts_.end() || rhs_start == ssi_start_ts_.end() ||
            ssi_aborted_.count(lhs) > 0 || ssi_aborted_.count(rhs) > 0) {
            return false;
        }
        return lhs_start->second < finish_ts(rhs) && rhs_start->second < finish_ts(lhs);
    };
    auto existing_edge_relevant = [&](txn_id_t from, txn_id_t to) {
        auto from_it = ssi_rw_out_.find(from);
        if (from_it == ssi_rw_out_.end() || from_it->second.count(to) == 0) {
            return false;
        }
        return overlaps(from, to);
    };
    // For three-transaction SSI chains, Tout must be the first committed txn.
    auto committed_before = [&](txn_id_t earlier, txn_id_t later) {
        timestamp_t earlier_finish = finish_ts(earlier);
        return earlier_finish != std::numeric_limits<timestamp_t>::max() && earlier_finish < finish_ts(later);
    };
    auto txns_distinct = [](txn_id_t first, txn_id_t second, txn_id_t third) {
        return first != second && second != third && first != third;
    };
    auto dangerous_new_incoming = [&](txn_id_t incoming, txn_id_t pivot, txn_id_t outgoing) {
        if (!txns_distinct(incoming, pivot, outgoing)) {
            return false;
        }
        return existing_edge_relevant(pivot, outgoing) &&
               overlaps(incoming, outgoing) &&
               committed_before(outgoing, incoming) &&
               committed_before(outgoing, pivot);
    };
    auto dangerous_new_outgoing = [&](txn_id_t incoming, txn_id_t pivot, txn_id_t outgoing) {
        if (!txns_distinct(incoming, pivot, outgoing)) {
            return false;
        }
        return existing_edge_relevant(incoming, pivot) &&
               overlaps(incoming, outgoing) &&
               committed_before(outgoing, incoming) &&
               committed_before(outgoing, pivot);
    };
    auto has_relevant_out = [&](txn_id_t pivot, txn_id_t incoming) {
        auto out_it = ssi_rw_out_.find(pivot);
        if (out_it == ssi_rw_out_.end()) {
            return false;
        }
        for (txn_id_t out : out_it->second) {
            if (dangerous_new_incoming(incoming, pivot, out)) {
                return true;
            }
        }
        return false;
    };
    auto has_relevant_in = [&](txn_id_t pivot, txn_id_t outgoing) {
        auto in_it = ssi_rw_in_.find(pivot);
        if (in_it == ssi_rw_in_.end()) {
            return false;
        }
        for (txn_id_t in : in_it->second) {
            if (dangerous_new_outgoing(in, pivot, outgoing)) {
                return true;
            }
        }
        return false;
    };

    bool closes_dangerous_structure = overlaps(reader, writer) &&
                                      (existing_edge_relevant(writer, reader) ||
                                       has_relevant_out(writer, reader) ||
                                       has_relevant_in(reader, writer));
    writer_in.insert(reader);
    reader_out.insert(writer);

    auto reader_it = txn_map.find(reader);
    if (reader_it != txn_map.end() && reader_it->second != nullptr) {
        reader_it->second->rw_out().insert(writer);
    }
    auto writer_it = txn_map.find(writer);
    if (writer_it != txn_map.end() && writer_it->second != nullptr) {
        writer_it->second->rw_in().insert(reader);
    }
    return closes_dangerous_structure;
}

void TransactionManager::remove_txn_metadata(Transaction *txn) {
    txn_id_t txn_id = txn->get_transaction_id();
    std::unique_lock<std::shared_mutex> lock(mvcc_latch_);
    bool remove_predicate_reads = txn->get_state() == TransactionState::ABORTED;
    if (remove_predicate_reads && !predicate_reads_.empty()) {
        for (auto it = predicate_reads_.begin(); it != predicate_reads_.end();) {
            if (it->txn_id == txn_id) {
                it = predicate_reads_.erase(it);
            } else {
                ++it;
            }
        }
    }
    // 只处理本事务写过的键，移除本事务未提交的版本（abort 路径），已提交版本交由 GC 回收
    auto keys_it = txn_version_keys_.find(txn_id);
    if (keys_it != txn_version_keys_.end()) {
        timestamp_t now_ts = last_commit_ts_.load();
        for (auto &key : keys_it->second) {
            auto it = versions_.find(key);
            if (it == versions_.end()) {
                continue;
            }
            auto &versions = it->second;
            bool had_uncommitted = false;
            versions.erase(std::remove_if(versions.begin(), versions.end(), [&](const VersionRecord &version) {
                bool remove = version.txn_id == txn_id && version.commit_ts == INVALID_TS;
                had_uncommitted |= remove;
                return remove;
            }), versions.end());
            if (versions.empty()) {
                versions_.erase(it);
            } else if (had_uncommitted) {
                // abort 后残留的已提交版本也需要一次 GC 机会
                gc_queue_.emplace_back(now_ts, key);
            }
        }
        txn_version_keys_.erase(keys_it);
    }
    // 清理串行化模式下的读写依赖：只访问与本事务相关的事务
    if (!txn->rw_in().empty() || !txn->rw_out().empty()) {
        std::unique_lock<std::mutex> map_lock(latch_);
        auto erase_back_refs = [&](std::set<txn_id_t> &peers, bool erase_out) {
            for (txn_id_t peer_id : peers) {
                auto peer_it = txn_map.find(peer_id);
                if (peer_it == txn_map.end() || peer_it->second == nullptr) {
                    continue;
                }
                if (erase_out) {
                    peer_it->second->rw_out().erase(txn_id);
                } else {
                    peer_it->second->rw_in().erase(txn_id);
                }
            }
        };
        erase_back_refs(txn->rw_in(), true);
        erase_back_refs(txn->rw_out(), false);
        txn->rw_in().clear();
        txn->rw_out().clear();
    }
    // 事务结束，从活跃集合中移除其 start_ts 并推进版本回收
    if (txn->get_state() == TransactionState::ABORTED) {
        ssi_start_ts_.erase(txn_id);
        ssi_finish_ts_.erase(txn_id);
        ssi_aborted_.erase(txn_id);
        ssi_rw_in_.erase(txn_id);
        ssi_rw_out_.erase(txn_id);
        for (auto &[_, peers] : ssi_rw_in_) {
            peers.erase(txn_id);
        }
        for (auto &[_, peers] : ssi_rw_out_) {
            peers.erase(txn_id);
        }
    }
    auto ts_it = active_start_ts_.find(txn->get_start_ts());
    if (ts_it != active_start_ts_.end()) {
        active_start_ts_.erase(ts_it);
    }
    gc_versions_unlocked();
    gc_ssi_history_unlocked();
}

void TransactionManager::gc_versions_unlocked() {
    timestamp_t watermark = watermark_unlocked();
    while (!gc_queue_.empty() && gc_queue_.front().first <= watermark) {
        VersionKey key = std::move(gc_queue_.front().second);
        gc_queue_.pop_front();
        auto it = versions_.find(key);
        if (it == versions_.end()) {
            continue;
        }
        auto &versions = it->second;
        // 找到最新的、所有活跃事务都能看到的已提交版本
        int keep_from = -1;
        for (int i = static_cast<int>(versions.size()) - 1; i >= 0; --i) {
            if (versions[i].commit_ts != INVALID_TS && versions[i].commit_ts <= watermark) {
                keep_from = i;
                break;
            }
        }
        if (keep_from < 0) {
            continue;
        }
        if (keep_from == static_cast<int>(versions.size()) - 1) {
            // 没有更新的版本，堆中数据即最新已提交数据，可整体删除版本链
            versions_.erase(it);
        } else if (keep_from > 0) {
            versions.erase(versions.begin(), versions.begin() + keep_from);
        }
    }
}

void TransactionManager::gc_ssi_history_unlocked() {
    timestamp_t watermark = watermark_unlocked();
    std::vector<txn_id_t> expired;
    for (auto &[txn_id, finish_ts] : ssi_finish_ts_) {
        if (finish_ts <= watermark) {
            expired.push_back(txn_id);
        }
    }
    for (txn_id_t txn_id : expired) {
        ssi_finish_ts_.erase(txn_id);
        ssi_start_ts_.erase(txn_id);
        ssi_aborted_.erase(txn_id);
        ssi_rw_in_.erase(txn_id);
        ssi_rw_out_.erase(txn_id);
        for (auto &[_, peers] : ssi_rw_in_) {
            peers.erase(txn_id);
        }
        for (auto &[_, peers] : ssi_rw_out_) {
            peers.erase(txn_id);
        }
        predicate_reads_.erase(std::remove_if(predicate_reads_.begin(), predicate_reads_.end(),
                                              [&](const PredicateRead &read) {
                                                  return read.txn_id == txn_id;
                                              }),
                               predicate_reads_.end());
    }
}

void TransactionManager::release_transaction(txn_id_t txn_id) {
    if (txn_id == INVALID_TXN_ID) {
        return;
    }
    Transaction *txn = nullptr;
    {
        std::unique_lock<std::mutex> lock(latch_);
        auto it = txn_map.find(txn_id);
        if (it == txn_map.end()) {
            return;
        }
        txn = it->second;
        if (txn != nullptr && txn->get_state() != TransactionState::COMMITTED &&
            txn->get_state() != TransactionState::ABORTED) {
            // 仍在运行的事务不能释放
            return;
        }
        txn_map.erase(it);
    }
    delete txn;
}
