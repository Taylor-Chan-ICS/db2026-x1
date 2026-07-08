#pragma once

#include "execution_defs.h"
#include "execution_manager.h"
#include "executor_abstract.h"
#include "executor_common.h"
#include "index/ix.h"
#include "system/sm.h"
#include "transaction/transaction_manager.h"

class IndexNestedLoopJoinExecutor : public AbstractExecutor {
   private:
    SmManager *sm_manager_;
    TransactionManager *txn_manager_;
    std::unique_ptr<AbstractExecutor> left_;
    std::unique_ptr<AbstractExecutor> right_;
    std::vector<Condition> conds_;
    TabCol left_key_;
    ColMeta right_key_;
    std::string right_real_table_;
    std::vector<std::string> right_index_cols_;
    IxIndexHandle *ih_;
    RmFileHandle *right_fh_;

    size_t len_;
    std::vector<ColMeta> cols_;
    bool isend_ = true;
    std::unique_ptr<RmRecord> left_rec_;
    std::vector<Rid> right_rids_;
    size_t right_cursor_ = 0;
    std::unique_ptr<RmRecord> right_rec_;

    ColMeta find_col(const std::vector<ColMeta> &cols, const TabCol &target) const {
        auto it = std::find_if(cols.begin(), cols.end(), [&](const ColMeta &col) {
            return col.tab_name == target.tab_name && col.name == target.col_name;
        });
        if (it == cols.end()) {
            throw ColumnNotFoundError(target.tab_name + "." + target.col_name);
        }
        return *it;
    }

    std::unique_ptr<RmRecord> make_join_record() {
        auto rec = std::make_unique<RmRecord>(len_);
        memcpy(rec->data, left_rec_->data, left_->tupleLen());
        memcpy(rec->data + left_->tupleLen(), right_rec_->data, right_->tupleLen());
        return rec;
    }

    void load_right_matches() {
        right_rids_.clear();
        right_cursor_ = 0;
        right_rec_.reset();
        auto left_col = find_col(left_->cols(), left_key_);
        ih_->get_value(left_rec_->data + left_col.offset, &right_rids_, context_->txn_);
    }

    void advance_to_valid() {
        while (!left_->is_end()) {
            if (left_rec_ == nullptr) {
                left_rec_ = left_->Next();
                load_right_matches();
            }
            while (right_cursor_ < right_rids_.size()) {
                right_rec_ = txn_manager_->get_visible_record(right_real_table_, right_rids_[right_cursor_], context_);
                right_cursor_++;
                if (right_rec_ == nullptr) {
                    continue;
                }
                auto joined = make_join_record();
                if (record_satisfies_conds(joined.get(), cols_, conds_)) {
                    isend_ = false;
                    return;
                }
            }
            left_->nextTuple();
            left_rec_.reset();
        }
        isend_ = true;
    }

   public:
    IndexNestedLoopJoinExecutor(SmManager *sm_manager, TransactionManager *txn_manager,
                                std::unique_ptr<AbstractExecutor> left,
                                std::unique_ptr<AbstractExecutor> right, std::vector<Condition> conds,
                                TabCol left_key, ColMeta right_key,
                                std::string right_real_table, std::vector<std::string> right_index_cols,
                                Context *context) {
        sm_manager_ = sm_manager;
        txn_manager_ = txn_manager;
        left_ = std::move(left);
        right_ = std::move(right);
        conds_ = std::move(conds);
        left_key_ = std::move(left_key);
        right_key_ = std::move(right_key);
        right_real_table_ = std::move(right_real_table);
        right_index_cols_ = std::move(right_index_cols);
        context_ = context;

        len_ = left_->tupleLen() + right_->tupleLen();
        cols_ = left_->cols();
        auto right_cols = right_->cols();
        for (auto &col : right_cols) {
            col.offset += left_->tupleLen();
        }
        cols_.insert(cols_.end(), right_cols.begin(), right_cols.end());

        auto ix_name = sm_manager_->get_ix_manager()->get_index_name(right_real_table_, right_index_cols_);
        ih_ = sm_manager_->ihs_.at(ix_name).get();
        right_fh_ = sm_manager_->fhs_.at(right_real_table_).get();
    }

    void beginTuple() override {
        left_->beginTuple();
        left_rec_.reset();
        right_rec_.reset();
        right_rids_.clear();
        right_cursor_ = 0;
        isend_ = false;
        advance_to_valid();
    }

    void nextTuple() override {
        if (isend_) {
            return;
        }
        advance_to_valid();
    }

    bool is_end() const override { return isend_; }

    std::unique_ptr<RmRecord> Next() override { return make_join_record(); }

    Rid &rid() override { return _abstract_rid; }

    size_t tupleLen() const override { return len_; }

    const std::vector<ColMeta> &cols() const override { return cols_; }

    ColMeta get_col_offset(const TabCol &target) override { return *get_col(cols_, target); }
};
