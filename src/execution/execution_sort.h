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
#include <cstring>
#include <memory>
#include <vector>

#include "execution_defs.h"
#include "execution_manager.h"
#include "executor_abstract.h"
#include "executor_common.h"
#include "index/ix.h"
#include "system/sm.h"

class SortExecutor : public AbstractExecutor {
   private:
    std::unique_ptr<AbstractExecutor> prev_;
    std::vector<ColMeta> sort_cols_;
    std::vector<ColMeta> cols_;
    size_t len_;
    std::vector<bool> is_desc_;
    int limit_;
    std::vector<std::unique_ptr<RmRecord>> tuples_;
    size_t cursor_;

   public:
    SortExecutor(std::unique_ptr<AbstractExecutor> prev, std::vector<OrderByInfo> order_by, int limit) {
        prev_ = std::move(prev);
        for (auto &order : order_by) {
            TabCol sort_col = order.col;
            if (sort_col.tab_name.empty()) {
                std::string matched_tab;
                for (auto &col : prev_->cols()) {
                    if (col.name == sort_col.col_name) {
                        if (!matched_tab.empty()) {
                            throw AmbiguousColumnError(sort_col.col_name);
                        }
                        matched_tab = col.tab_name;
                    }
                }
                sort_col.tab_name = matched_tab;
            }
            sort_cols_.push_back(prev_->get_col_offset(sort_col));
            is_desc_.push_back(order.is_desc);
        }
        cols_ = prev_->cols();
        len_ = prev_->tupleLen();
        limit_ = limit;
        cursor_ = 0;
    }

    void beginTuple() override {
        tuples_.clear();
        for (prev_->beginTuple(); !prev_->is_end(); prev_->nextTuple()) {
            tuples_.push_back(prev_->Next());
        }
        if (!sort_cols_.empty()) {
            std::stable_sort(tuples_.begin(), tuples_.end(), [&](const auto &lhs, const auto &rhs) {
                for (size_t i = 0; i < sort_cols_.size(); ++i) {
                    const auto &sort_col = sort_cols_[i];
                    int cmp = compare_record_values(sort_col.type, lhs->data + sort_col.offset,
                                                    rhs->data + sort_col.offset, sort_col.len);
                    if (cmp != 0) {
                        return is_desc_[i] ? cmp > 0 : cmp < 0;
                    }
                }
                return false;
            });
        }
        if (limit_ >= 0 && static_cast<size_t>(limit_) < tuples_.size()) {
            tuples_.resize(limit_);
        }
        cursor_ = 0;
    }

    void nextTuple() override {
        if (cursor_ < tuples_.size()) {
            cursor_++;
        }
    }

    std::unique_ptr<RmRecord> Next() override {
        if (is_end()) {
            return nullptr;
        }
        return std::make_unique<RmRecord>(*tuples_[cursor_]);
    }

    Rid &rid() override { return _abstract_rid; }

    bool is_end() const override { return cursor_ >= tuples_.size(); }

    size_t tupleLen() const override { return len_; }

    const std::vector<ColMeta> &cols() const override { return cols_; }

    ColMeta get_col_offset(const TabCol &target) override { return *get_col(cols_, target); }
};
