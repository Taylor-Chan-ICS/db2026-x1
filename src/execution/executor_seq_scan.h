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
#include "executor_common.h"
#include "index/ix.h"
#include "record/rm_scan.h"
#include "system/sm.h"
#include "transaction/transaction_manager.h"

class SeqScanExecutor : public AbstractExecutor {
   private:
    std::string tab_name_;              // 表的名称
    std::string real_tab_name_;
    std::vector<Condition> conds_;      // scan的条件
    RmFileHandle *fh_;                  // 表的数据文件句柄
    std::vector<ColMeta> cols_;         // scan后生成的记录的字段
    size_t len_;                        // scan后生成的每条记录的长度
    std::vector<Condition> fed_conds_;  // 同conds_，两个字段相同

    Rid rid_;
    std::vector<Rid> matched_rids_;
    size_t cursor_ = 0;
    std::unique_ptr<RmRecord> current_rec_;
    bool isend_ = true;

    SmManager *sm_manager_;
    TransactionManager *txn_manager_;

    bool should_record_read() const {
        return context_ != nullptr && context_->txn_ != nullptr &&
               context_->txn_->is_serializable() &&
               context_->txn_->get_state() != TransactionState::ABORTED;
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

   public:
    SeqScanExecutor(SmManager *sm_manager, TransactionManager *txn_manager, std::string tab_name, std::vector<Condition> conds, Context *context,
                    std::string real_tab_name = "") {
        sm_manager_ = sm_manager;
        txn_manager_ = txn_manager;
        tab_name_ = std::move(tab_name);
        std::string real_name = real_tab_name.empty() ? tab_name_ : std::move(real_tab_name);
        real_tab_name_ = real_name;
        conds_ = std::move(conds);
        TabMeta &tab = sm_manager_->db_.get_table(real_name);
        fh_ = sm_manager_->fhs_.at(real_name).get();
        cols_ = tab.cols;
        for (auto &col : cols_) {
            col.tab_name = tab_name_;
        }
        len_ = cols_.back().offset + cols_.back().len;

        context_ = context;

        fed_conds_ = conds_;
    }

    void beginTuple() override {
        matched_rids_.clear();
        cursor_ = 0;
        current_rec_.reset();
        isend_ = true;
        matched_rids_ = txn_manager_->get_all_rids(real_tab_name_, context_);
        if (should_record_read()) {
            std::vector<Rid> filtered;
            filtered.reserve(matched_rids_.size());
            for (auto &rid : matched_rids_) {
                auto rec = txn_manager_->get_visible_record(real_tab_name_, rid, context_);
                if (rec != nullptr && record_satisfies_conds(rec.get(), cols_, fed_conds_)) {
                    filtered.push_back(rid);
                }
            }
            matched_rids_ = std::move(filtered);
            txn_manager_->record_select_read(real_tab_name_, fed_conds_, cols_, matched_rids_, context_);
        }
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
