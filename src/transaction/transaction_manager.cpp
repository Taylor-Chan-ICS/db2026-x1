#include "transaction_manager.h"

#include <algorithm>
#include <cstdint>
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
    txn->set_serializable(default_serializable_);
    if (log_manager != nullptr) {
        BeginLogRecord log_record(txn->get_transaction_id());
        lsn_t lsn = log_manager->add_log_to_buffer(&log_record);
        txn->set_prev_lsn(lsn);
    }

    {
        // Register the transaction while the snapshot timestamp is protected,
        // so version pruning cannot miss a transaction that has already taken
        // an older snapshot.
        std::shared_lock<std::shared_mutex> mvcc_lock(mvcc_latch_);
        txn->set_start_ts(last_commit_ts_.load());
        std::unique_lock<std::mutex> txn_lock(latch_);
        txn_map[txn->get_transaction_id()] = txn;
    }
    return txn;
}

Transaction *TransactionManager::detach_transaction(txn_id_t txn_id) {
    std::unique_lock<std::mutex> lock(latch_);
    auto it = txn_map.find(txn_id);
    if (it == txn_map.end()) {
        return nullptr;
    }
    Transaction *txn = it->second;
    txn_map.erase(it);
    return txn;
}

void TransactionManager::commit(Transaction *txn, LogManager *log_manager) {
    if (txn == nullptr) {
        return;
    }
    if (log_manager != nullptr) {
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
            }

            timestamp_t oldest_active_ts = commit_ts;
            {
                std::unique_lock<std::mutex> txn_lock(latch_);
                for (auto &[id, active_txn] : txn_map) {
                    if (id == txn->get_transaction_id() || active_txn == nullptr ||
                        active_txn->get_state() == TransactionState::COMMITTED ||
                        active_txn->get_state() == TransactionState::ABORTED) {
                        continue;
                    }
                    oldest_active_ts = std::min(oldest_active_ts, active_txn->get_start_ts());
                }
            }

            auto touched_keys = keys_it->second;
            std::sort(touched_keys.begin(), touched_keys.end());
            touched_keys.erase(std::unique(touched_keys.begin(), touched_keys.end(),
                                           [](const VersionKey &lhs, const VersionKey &rhs) {
                                               return !(lhs < rhs) && !(rhs < lhs);
                                           }),
                               touched_keys.end());
            for (auto &key : touched_keys) {
                auto version_it = versions_.find(key);
                if (version_it == versions_.end()) {
                    continue;
                }
                auto &versions = version_it->second;
                size_t anchor_index = versions.size();
                for (size_t i = 0; i < versions.size(); ++i) {
                    if (versions[i].commit_ts != INVALID_TS && versions[i].commit_ts <= oldest_active_ts &&
                        (anchor_index == versions.size() ||
                         versions[i].commit_ts >= versions[anchor_index].commit_ts)) {
                        anchor_index = i;
                    }
                }
                std::vector<VersionRecord> retained;
                retained.reserve(versions.size());
                for (size_t i = 0; i < versions.size(); ++i) {
                    if (i == anchor_index || versions[i].commit_ts == INVALID_TS ||
                        versions[i].commit_ts > oldest_active_ts) {
                        retained.push_back(std::move(versions[i]));
                    }
                }
                versions = std::move(retained);
            }
        } else {
            for (auto &[key, versions] : versions_) {
                (void)key;
                for (auto &version : versions) {
                    if (version.txn_id == txn->get_transaction_id() && version.commit_ts == INVALID_TS) {
                        version.commit_ts = commit_ts;
                    }
                }
            }
        }
    }
    ClearWriteSet(txn);
    remove_txn_metadata(txn->get_transaction_id());
    txn->set_state(TransactionState::COMMITTED);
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
                        ih->delete_entry_if_matches(cur_key.data(), rid, txn);
                    }
                    fh->update_record(rid, old_rec.data, nullptr);
                    for (auto &index : tab.indexes) {
                        auto ih = sm_manager_->ihs_.at(sm_manager_->get_ix_manager()->get_index_name(tab_name, index.cols)).get();
                        auto old_key = SmManager::make_index_key(index, old_rec.data);
                        ih->insert_entry(old_key.data(), rid, txn);
                    }
                }
                break;
            }
        }
    }
    ClearWriteSet(txn);
    remove_txn_metadata(txn->get_transaction_id());
    if (log_manager != nullptr) {
        AbortLogRecord log_record(txn->get_transaction_id());
        log_record.prev_lsn_ = txn->get_prev_lsn();
        lsn_t lsn = log_manager->add_log_to_buffer(&log_record);
        txn->set_prev_lsn(lsn);
        log_manager->flush_log_to_disk();
    }
    txn->set_state(TransactionState::ABORTED);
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
    for (auto &[key, versions] : versions_) {
        if (key.tab_name != tab_name || seen.count(rid_key(key.rid)) > 0) {
            continue;
        }
        seen.insert(rid_key(key.rid));
        result.push_back(key.rid);
    }
    return result;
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
            if (!invisible || version.deleted) {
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
    if (is_insert && it != versions_.end()) {
        for (auto vit = it->second.rbegin(); vit != it->second.rend(); ++vit) {
            if (vit->txn_id == txn->get_transaction_id()) {
                break;
            }
            if (vit->commit_ts == INVALID_TS || vit->commit_ts > txn->get_start_ts()) {
                throw TransactionAbortException(txn->get_transaction_id(), AbortReason::WRITE_CONFLICT);
            }
            break;
        }
    }
    if (!is_insert && it != versions_.end()) {
        for (auto vit = it->second.rbegin(); vit != it->second.rend(); ++vit) {
            if (vit->txn_id == txn->get_transaction_id()) {
                break;
            }
            if (vit->commit_ts == INVALID_TS || vit->commit_ts > txn->get_start_ts()) {
                throw TransactionAbortException(txn->get_transaction_id(), AbortReason::WRITE_CONFLICT);
            }
            break;
        }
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
    std::shared_lock<std::shared_mutex> lock(mvcc_latch_);
    for (auto &[key, versions] : versions_) {
        if (key.tab_name != tab_name) {
            continue;
        }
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
                for (auto &index : tab.indexes) {
                    auto lhs_key = SmManager::make_index_key(index, rec->data);
                    auto rhs_key = SmManager::make_index_key(index, vit->record->data);
                    if (memcmp(lhs_key.data(), rhs_key.data(), index.col_tot_len) == 0) {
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
    std::unique_lock<std::mutex> txn_lock(latch_);
    auto reader_it = txn_map.find(reader);
    auto writer_it = txn_map.find(writer);
    if (reader_it == txn_map.end() || writer_it == txn_map.end()) {
        return false;
    }
    Transaction *reader_txn = reader_it->second;
    Transaction *writer_txn = writer_it->second;
    if (reader_txn->get_state() == TransactionState::ABORTED ||
        writer_txn->get_state() == TransactionState::ABORTED) {
        return false;
    }
    writer_txn->rw_in().insert(reader);
    reader_txn->rw_out().insert(writer);
    return writer_txn->rw_out().count(reader) > 0 || reader_txn->rw_in().count(writer) > 0;
}

void TransactionManager::remove_txn_metadata(txn_id_t txn_id) {
    bool serializable = false;
    {
        std::unique_lock<std::mutex> txn_lock(latch_);
        auto txn_it = txn_map.find(txn_id);
        serializable = txn_it != txn_map.end() && txn_it->second != nullptr && txn_it->second->is_serializable();
    }
    {
        std::unique_lock<std::shared_mutex> lock(mvcc_latch_);
        if (serializable) {
            predicate_reads_.erase(
                std::remove_if(predicate_reads_.begin(), predicate_reads_.end(),
                               [&](const PredicateRead &read) { return read.txn_id == txn_id; }),
                predicate_reads_.end());
        }

        auto keys_it = txn_version_keys_.find(txn_id);
        if (keys_it != txn_version_keys_.end()) {
            auto touched_keys = keys_it->second;
            std::sort(touched_keys.begin(), touched_keys.end());
            touched_keys.erase(std::unique(touched_keys.begin(), touched_keys.end(),
                                           [](const VersionKey &lhs, const VersionKey &rhs) {
                                               return !(lhs < rhs) && !(rhs < lhs);
                                           }),
                               touched_keys.end());
            for (auto &key : touched_keys) {
                auto version_it = versions_.find(key);
                if (version_it == versions_.end()) {
                    continue;
                }
                auto &versions = version_it->second;
                versions.erase(std::remove_if(versions.begin(), versions.end(), [&](const VersionRecord &version) {
                    return version.txn_id == txn_id && version.commit_ts == INVALID_TS;
                }), versions.end());
                if (versions.empty()) {
                    versions_.erase(version_it);
                }
            }
            txn_version_keys_.erase(keys_it);
        }
    }
    if (serializable) {
        std::unique_lock<std::mutex> txn_lock(latch_);
        for (auto &[id, txn] : txn_map) {
            txn->rw_in().erase(txn_id);
            txn->rw_out().erase(txn_id);
        }
    }
}
