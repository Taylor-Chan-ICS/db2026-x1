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

#include <algorithm>
#include <limits>
#include <set>

#include "execution_defs.h"
#include "execution_manager.h"
#include "executor_abstract.h"
#include "executor_common.h"
#include "index/ix.h"
#include "system/sm.h"
#include "transaction/transaction_manager.h"

class IndexScanExecutor : public AbstractExecutor {
   private:
    std::string tab_name_;                      // 表名称
    std::string real_tab_name_;
    TabMeta tab_;                               // 表的元数据
    std::vector<Condition> conds_;              // 扫描条件
    RmFileHandle *fh_;                          // 表的数据文件句柄
    std::vector<ColMeta> cols_;                 // 需要读取的字段
    size_t len_;                                // 选取出来的一条记录的长度
    std::vector<Condition> fed_conds_;          // 扫描条件，和conds_字段相同

    std::vector<std::string> index_col_names_;  // index scan涉及到的索引包含的字段
    IndexMeta index_meta_;                      // index scan涉及到的索引元数据

    Rid rid_;
    std::vector<Rid> matched_rids_;
    size_t cursor_;
    std::unique_ptr<RmRecord> current_rec_;
    bool isend_ = true;

    SmManager *sm_manager_;
    TransactionManager *txn_manager_;

    bool should_record_read() const {
        return context_ != nullptr && context_->txn_ != nullptr &&
               context_->txn_->is_serializable() &&
               context_->txn_->get_state() != TransactionState::ABORTED;
    }

    void record_matched_read_if_needed() {
        if (!should_record_read()) {
            return;
        }
        std::vector<Rid> filtered;
        filtered.reserve(matched_rids_.size());
        for (auto &candidate : matched_rids_) {
            auto rec = txn_manager_->get_visible_record(real_tab_name_, candidate, context_);
            if (rec != nullptr && record_satisfies_conds(rec.get(), cols_, fed_conds_)) {
                filtered.push_back(candidate);
            }
        }
        matched_rids_ = std::move(filtered);
        txn_manager_->record_select_read(real_tab_name_, fed_conds_, cols_, matched_rids_, context_);
    }

    void advance_to_next_match() {
        current_rec_.reset();
        isend_ = true;
        while (cursor_ < matched_rids_.size()) {
            Rid candidate = matched_rids_[cursor_];
            auto rec = txn_manager_->get_visible_record(real_tab_name_, candidate, context_);
            if (rec != nullptr && record_satisfies_conds(rec.get(), cols_, fed_conds_)) {
                rid_ = candidate;
                current_rec_ = std::move(rec);
                isend_ = false;
                return;
            }
            cursor_++;
        }
    }

    void fill_min(char *dest, const ColMeta &col) {
        if (col.type == TYPE_INT) {
            int v = std::numeric_limits<int>::min();
            memcpy(dest, &v, sizeof(int));
        } else if (col.type == TYPE_FLOAT) {
            float v = -std::numeric_limits<float>::max();
            memcpy(dest, &v, sizeof(float));
        } else {
            memset(dest, 0, col.len);
        }
    }

    void fill_max(char *dest, const ColMeta &col) {
        if (col.type == TYPE_INT) {
            int v = std::numeric_limits<int>::max();
            memcpy(dest, &v, sizeof(int));
        } else if (col.type == TYPE_FLOAT) {
            float v = std::numeric_limits<float>::max();
            memcpy(dest, &v, sizeof(float));
        } else {
            memset(dest, 0x7f, col.len);
        }
    }

    bool condition_on_col(const Condition &cond, const std::string &col_name) const {
        return cond.is_rhs_val && cond.lhs_col.tab_name == tab_name_ && cond.lhs_col.col_name == col_name;
    }

   public:
    IndexScanExecutor(SmManager *sm_manager, TransactionManager *txn_manager, std::string tab_name, std::vector<Condition> conds, std::vector<std::string> index_col_names,
                    Context *context, std::string real_tab_name = "") {
        sm_manager_ = sm_manager;
        txn_manager_ = txn_manager;
        context_ = context;
        tab_name_ = std::move(tab_name);
        real_tab_name_ = real_tab_name.empty() ? tab_name_ : std::move(real_tab_name);
        tab_ = sm_manager_->db_.get_table(real_tab_name_);
        conds_ = std::move(conds);
        // index_no_ = index_no;
        index_col_names_ = index_col_names; 
        index_meta_ = *(tab_.get_index_meta(index_col_names_));
        fh_ = sm_manager_->fhs_.at(real_tab_name_).get();
        cols_ = tab_.cols;
        for (auto &col : cols_) {
            col.tab_name = tab_name_;
        }
        len_ = cols_.back().offset + cols_.back().len;
        std::map<CompOp, CompOp> swap_op = {
            {OP_EQ, OP_EQ}, {OP_NE, OP_NE}, {OP_LT, OP_GT}, {OP_GT, OP_LT}, {OP_LE, OP_GE}, {OP_GE, OP_LE},
        };

        for (auto &cond : conds_) {
            if (cond.lhs_col.tab_name != tab_name_) {
                // lhs is on other table, now rhs must be on this table
                assert(!cond.is_rhs_val && cond.rhs_col.tab_name == tab_name_);
                // swap lhs and rhs
                std::swap(cond.lhs_col, cond.rhs_col);
                cond.op = swap_op.at(cond.op);
            }
        }
        fed_conds_ = conds_;
        cursor_ = 0;
    }

    void beginTuple() override {
        matched_rids_.clear();
        cursor_ = 0;
        current_rec_.reset();
        isend_ = true;

        auto ih = sm_manager_->ihs_.at(sm_manager_->get_ix_manager()->get_index_name(real_tab_name_, index_meta_.cols)).get();
        std::vector<char> point_key(index_meta_.col_tot_len);
        int point_offset = 0;
        bool full_equality = true;
        for (auto &col : index_meta_.cols) {
            const Condition *eq = nullptr;
            for (auto &cond : fed_conds_) {
                if (condition_on_col(cond, col.name) && cond.op == OP_EQ) {
                    eq = &cond;
                    break;
                }
            }
            if (eq == nullptr) {
                full_equality = false;
                break;
            }
            memcpy(point_key.data() + point_offset, eq->rhs_val.raw->data, col.len);
            point_offset += col.len;
        }
        if (full_equality) {
            ih->get_value(point_key.data(), &matched_rids_, context_ == nullptr ? nullptr : context_->txn_);
            record_matched_read_if_needed();
            advance_to_next_match();
            return;
        }

        std::vector<char> lower(index_meta_.col_tot_len);
        std::vector<char> upper(index_meta_.col_tot_len);
        int offset = 0;
        bool has_lower = false;
        bool has_upper = false;
        bool lower_inclusive = true;
        bool upper_inclusive = true;
        bool usable_prefix = true;
        bool fill_lower_tail_max = false;
        bool fill_upper_tail_min = false;

        for (auto &col : index_meta_.cols) {
            const Condition *eq = nullptr;
            const Condition *gt = nullptr;
            const Condition *ge = nullptr;
            const Condition *lt = nullptr;
            const Condition *le = nullptr;
            for (auto &cond : fed_conds_) {
                if (!condition_on_col(cond, col.name)) {
                    continue;
                }
                if (cond.op == OP_EQ) {
                    eq = &cond;
                } else if (cond.op == OP_GT) {
                    gt = &cond;
                } else if (cond.op == OP_GE) {
                    ge = &cond;
                } else if (cond.op == OP_LT) {
                    lt = &cond;
                } else if (cond.op == OP_LE) {
                    le = &cond;
                }
            }

            if (usable_prefix && eq != nullptr) {
                memcpy(lower.data() + offset, eq->rhs_val.raw->data, col.len);
                memcpy(upper.data() + offset, eq->rhs_val.raw->data, col.len);
                has_lower = true;
                has_upper = true;
            } else if (usable_prefix && (gt != nullptr || ge != nullptr || lt != nullptr || le != nullptr)) {
                auto lower_cond = ge != nullptr ? ge : gt;
                auto upper_cond = le != nullptr ? le : lt;
                if (lower_cond != nullptr) {
                    memcpy(lower.data() + offset, lower_cond->rhs_val.raw->data, col.len);
                    has_lower = true;
                    lower_inclusive = lower_cond->op == OP_GE;
                    fill_lower_tail_max = lower_cond->op == OP_GT;
                } else {
                    fill_min(lower.data() + offset, col);
                }
                if (upper_cond != nullptr) {
                    memcpy(upper.data() + offset, upper_cond->rhs_val.raw->data, col.len);
                    has_upper = true;
                    upper_inclusive = upper_cond->op == OP_LE;
                    fill_upper_tail_min = upper_cond->op == OP_LT;
                } else {
                    fill_max(upper.data() + offset, col);
                }
                usable_prefix = false;
            } else {
                if (fill_lower_tail_max) {
                    fill_max(lower.data() + offset, col);
                } else {
                    fill_min(lower.data() + offset, col);
                }
                if (fill_upper_tail_min) {
                    fill_min(upper.data() + offset, col);
                } else {
                    fill_max(upper.data() + offset, col);
                }
                usable_prefix = false;
            }
            offset += col.len;
        }

        matched_rids_ = ih->collect_rids(lower.data(), has_lower, lower_inclusive,
                                         upper.data(), has_upper, upper_inclusive);
        record_matched_read_if_needed();
        advance_to_next_match();
    }

    void nextTuple() override {
        if (!isend_) {
            cursor_++;
        }
        advance_to_next_match();
    }

    std::unique_ptr<RmRecord> Next() override {
        if (isend_ || current_rec_ == nullptr) {
            return nullptr;
        }
        return std::make_unique<RmRecord>(*current_rec_);
    }

    Rid &rid() override { return rid_; }

    bool is_end() const override { return isend_; }

    size_t tupleLen() const override { return len_; }

    const std::vector<ColMeta> &cols() const override { return cols_; }

    ColMeta get_col_offset(const TabCol &target) override { return *get_col(cols_, target); }
};
