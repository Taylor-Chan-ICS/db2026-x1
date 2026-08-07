/* Copyright (c) 2023 Renmin University of China
RMDB is licensed under Mulan PSL v2.
You can use this software according to the terms and conditions of the Mulan PSL v2.
You may obtain a copy of Mulan PSL v2 at:
        http://license.coscl.org.cn/MulanPSL2
THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT,
MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
See the Mulan PSL v2 for more details. */

#pragma once
#include "execution_defs.h"
#include "execution_manager.h"
#include "executor_abstract.h"
#include "index/ix.h"
#include "recovery/log_manager.h"
#include "system/sm.h"
#include "transaction/transaction_manager.h"

class UpdateExecutor : public AbstractExecutor {
   private:
    TabMeta tab_;
    std::vector<Condition> conds_;
    RmFileHandle *fh_;
    std::vector<Rid> rids_;
    std::string tab_name_;
    std::vector<SetClause> set_clauses_;
    SmManager *sm_manager_;
    TransactionManager *txn_manager_;

   public:
    UpdateExecutor(SmManager *sm_manager, TransactionManager *txn_manager, const std::string &tab_name, std::vector<SetClause> set_clauses,
                   std::vector<Condition> conds, std::vector<Rid> rids, Context *context) {
        sm_manager_ = sm_manager;
        txn_manager_ = txn_manager;
        tab_name_ = tab_name;
        set_clauses_ = set_clauses;
        tab_ = sm_manager_->db_.get_table(tab_name);
        fh_ = sm_manager_->fhs_.at(tab_name).get();
        conds_ = conds;
        rids_ = rids;
        context_ = context;
    }
    std::unique_ptr<RmRecord> Next() override {
        for (auto &rid : rids_) {
            auto rec = txn_manager_->get_visible_record(tab_name_, rid, context_);
            if (rec == nullptr) {
                continue;
            }
            auto new_rec = std::make_unique<RmRecord>(rec->size);
            memcpy(new_rec->data, rec->data, rec->size);
            for (auto &set_clause : set_clauses_) {
                auto col = tab_.get_col(set_clause.lhs.col_name);
                if (!set_clause.is_rhs_col) {
                    memcpy(new_rec->data + col->offset, set_clause.rhs.raw->data, col->len);
                    continue;
                }
                auto rhs_col = tab_.get_col(set_clause.rhs_col.col_name);
                char *dst = new_rec->data + col->offset;
                char *src = rec->data + rhs_col->offset;
                if (set_clause.rhs_terms.empty()) {
                    memcpy(dst, src, col->len);
                    continue;
                }
                if (col->type == TYPE_INT) {
                    int result = *reinterpret_cast<int *>(src);
                    for (const auto &term : set_clause.rhs_terms) {
                        int rhs = term.rhs.type == TYPE_INT ? term.rhs.int_val
                                                            : static_cast<int>(term.rhs.float_val);
                        result = term.op == '-' ? result - rhs : result + rhs;
                    }
                    memcpy(dst, &result, sizeof(int));
                } else if (col->type == TYPE_FLOAT) {
                    float result = *reinterpret_cast<float *>(src);
                    for (const auto &term : set_clause.rhs_terms) {
                        float rhs = term.rhs.type == TYPE_INT ? static_cast<float>(term.rhs.int_val)
                                                              : term.rhs.float_val;
                        result = term.op == '-' ? result - rhs : result + rhs;
                    }
                    memcpy(dst, &result, sizeof(float));
                } else {
                    throw IncompatibleTypeError(coltype2str(col->type), coltype2str(col->type));
                }
            }
            txn_manager_->before_write(tab_name_, rid, rec.get(), new_rec.get(), false, context_);

            // 预先计算新旧索引键，仅当索引键发生变化时才需要维护索引
            size_t index_num = tab_.indexes.size();
            std::vector<IxIndexHandle *> index_handles(index_num);
            std::vector<std::vector<char>> old_keys(index_num);
            std::vector<std::vector<char>> new_keys(index_num);
            std::vector<bool> key_changed(index_num, false);
            for (size_t i = 0; i < index_num; ++i) {
                auto &index = tab_.indexes[i];
                index_handles[i] = sm_manager_->ihs_.at(sm_manager_->get_ix_manager()->get_index_name(tab_name_, index.cols)).get();
                old_keys[i] = SmManager::make_index_key(index, rec->data);
                new_keys[i] = SmManager::make_index_key(index, new_rec->data);
                key_changed[i] = memcmp(old_keys[i].data(), new_keys[i].data(), index.col_tot_len) != 0;
                if (key_changed[i]) {
                    std::vector<Rid> existing;
                    if (index_handles[i]->get_value(new_keys[i].data(), &existing, context_->txn_)) {
                        throw RMDBError("Duplicate key violates unique index");
                    }
                }
            }

            for (size_t i = 0; i < index_num; ++i) {
                if (key_changed[i]) {
                    index_handles[i]->delete_entry(old_keys[i].data(), context_->txn_);
                }
            }

            if (context_->txn_ != nullptr) {
                context_->txn_->append_write_record(new WriteRecord(WType::UPDATE_TUPLE, tab_name_, rid, *rec));
                UpdateLogRecord log_record(context_->txn_->get_transaction_id(), *rec, *new_rec, rid, tab_name_);
                log_record.prev_lsn_ = context_->txn_->get_prev_lsn();
                lsn_t lsn = context_->log_mgr_->add_log_to_buffer(&log_record);
                context_->txn_->set_prev_lsn(lsn);
                if (!context_->skip_wal_flush_) {
                    context_->log_mgr_->flush_log_to_disk();
                }
            }
            fh_->update_record(rid, new_rec->data, context_);

            for (size_t i = 0; i < index_num; ++i) {
                if (key_changed[i]) {
                    index_handles[i]->insert_entry(new_keys[i].data(), rid, context_->txn_);
                }
            }
            txn_manager_->record_write(tab_name_, rid, new_rec.get(), false, context_);
        }
        return nullptr;
    }

    Rid &rid() override { return _abstract_rid; }
};
