#pragma once

#include "execution_defs.h"
#include "execution_manager.h"
#include "executor_abstract.h"
#include "executor_common.h"
#include "index/ix.h"
#include "system/sm.h"

class NestedLoopJoinExecutor : public AbstractExecutor {
   private:
    std::unique_ptr<AbstractExecutor> left_;
    std::unique_ptr<AbstractExecutor> right_;
    size_t len_;
    std::vector<ColMeta> cols_;
    std::vector<Condition> fed_conds_;
    bool isend;
    std::unique_ptr<RmRecord> left_rec_;
    std::unique_ptr<RmRecord> right_rec_;

    std::unique_ptr<RmRecord> make_join_record() {
        auto rec = std::make_unique<RmRecord>(len_);
        memcpy(rec->data, left_rec_->data, left_->tupleLen());
        memcpy(rec->data + left_->tupleLen(), right_rec_->data, right_->tupleLen());
        return rec;
    }

    void advance_to_valid() {
        while (!left_->is_end()) {
            if (left_rec_ == nullptr) {
                left_rec_ = left_->Next();
                right_->beginTuple();
            }
            while (!right_->is_end()) {
                right_rec_ = right_->Next();
                auto joined = make_join_record();
                if (record_satisfies_conds(joined.get(), cols_, fed_conds_)) {
                    isend = false;
                    return;
                }
                right_->nextTuple();
            }
            left_->nextTuple();
            left_rec_.reset();
        }
        isend = true;
    }

   public:
    NestedLoopJoinExecutor(std::unique_ptr<AbstractExecutor> left, std::unique_ptr<AbstractExecutor> right,
                           std::vector<Condition> conds) {
        left_ = std::move(left);
        right_ = std::move(right);
        len_ = left_->tupleLen() + right_->tupleLen();
        cols_ = left_->cols();
        auto right_cols = right_->cols();
        for (auto &col : right_cols) {
            col.offset += left_->tupleLen();
        }
        cols_.insert(cols_.end(), right_cols.begin(), right_cols.end());
        fed_conds_ = std::move(conds);
        isend = false;
    }

    void beginTuple() override {
        left_->beginTuple();
        left_rec_.reset();
        right_rec_.reset();
        isend = false;
        advance_to_valid();
    }

    void nextTuple() override {
        if (isend) {
            return;
        }
        right_->nextTuple();
        advance_to_valid();
    }

    bool is_end() const override { return isend; }

    std::unique_ptr<RmRecord> Next() override { return make_join_record(); }

    Rid &rid() override { return _abstract_rid; }

    size_t tupleLen() const override { return len_; }

    const std::vector<ColMeta> &cols() const override { return cols_; }

    ColMeta get_col_offset(const TabCol &target) override { return *get_col(cols_, target); }
};
