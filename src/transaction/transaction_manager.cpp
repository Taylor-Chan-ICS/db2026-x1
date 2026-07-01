#include "transaction_manager.h"

#include "record/rm_file_handle.h"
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
    (void)log_manager;
    if (txn == nullptr) {
        txn = new Transaction(next_txn_id_++);
    }
    txn->set_state(TransactionState::GROWING);
    txn->set_start_ts(next_timestamp_++);

    std::unique_lock<std::mutex> lock(latch_);
    txn_map[txn->get_transaction_id()] = txn;
    return txn;
}

void TransactionManager::commit(Transaction *txn, LogManager *log_manager) {
    (void)log_manager;
    if (txn == nullptr) {
        return;
    }
    ClearWriteSet(txn);
    txn->set_state(TransactionState::COMMITTED);
}

void TransactionManager::abort(Transaction *txn, LogManager *log_manager) {
    (void)log_manager;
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
                        ih->delete_entry(key.data(), txn);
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
                        ih->delete_entry(cur_key.data(), txn);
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
    txn->set_state(TransactionState::ABORTED);
}
