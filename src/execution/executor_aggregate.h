#pragma once

#include <cstring>
#include <map>
#include <memory>
#include <sstream>
#include <unordered_set>
#include <vector>

#include "execution_defs.h"
#include "executor_abstract.h"
#include "executor_common.h"
#include "system/sm.h"

class AggregateExecutor : public AbstractExecutor {
   private:
    struct AggState {
        bool seen = false;
        int count = 0;
        double sum = 0;
        double value = 0;
        std::string str_value;
        std::unordered_set<std::string> distinct_keys;
    };

    struct GroupState {
        std::vector<std::string> key_parts;
        std::unique_ptr<RmRecord> first_rec;
        std::vector<AggState> aggs;
    };

    std::unique_ptr<AbstractExecutor> prev_;
    std::vector<SelectExprInfo> select_exprs_;
    std::vector<TabCol> group_cols_;
    std::vector<AggregateExprInfo> aggregates_;
    std::vector<AggregateCondition> having_conds_;
    std::vector<ColMeta> cols_;
    size_t len_ = 0;
    std::vector<std::unique_ptr<RmRecord>> tuples_;
    size_t cursor_ = 0;

    static bool same_agg(const AggregateExprInfo &lhs, const AggregateExprInfo &rhs) {
        return lhs.type == rhs.type && lhs.is_star == rhs.is_star &&
               lhs.is_distinct == rhs.is_distinct &&
               lhs.col.tab_name == rhs.col.tab_name && lhs.col.col_name == rhs.col.col_name;
    }

    size_t agg_index(const AggregateExprInfo &agg) const {
        for (size_t i = 0; i < aggregates_.size(); ++i) {
            if (same_agg(aggregates_[i], agg)) {
                return i;
            }
        }
        throw InternalError("Aggregate expression not found");
    }

    ColMeta prev_col(const TabCol &target) const {
        const auto &rec_cols = prev_->cols();
        auto pos = std::find_if(rec_cols.begin(), rec_cols.end(), [&](const ColMeta &col) {
            return col.tab_name == target.tab_name && col.name == target.col_name;
        });
        if (pos == rec_cols.end()) {
            throw ColumnNotFoundError(target.tab_name + '.' + target.col_name);
        }
        return *pos;
    }

    static std::string raw_to_key(const char *data, ColType type, int len) {
        if (type == TYPE_INT) {
            return "i:" + std::to_string(*reinterpret_cast<const int *>(data));
        }
        if (type == TYPE_FLOAT) {
            return std::string("f:", 2) + std::string(data, sizeof(float));
        }
        return "s:" + std::string(data, strnlen(data, len));
    }

    Value agg_value(const GroupState &group, const AggregateExprInfo &agg) const {
        Value val;
        const AggState &state = group.aggs[agg_index(agg)];
        if (agg.type == AGG_COUNT) {
            val.set_int(state.count);
        } else if (agg.type == AGG_MAX || agg.type == AGG_MIN) {
            auto meta = prev_col(agg.col);
            if (meta.type == TYPE_INT) {
                val.set_int(static_cast<int>(state.value));
            } else if (meta.type == TYPE_FLOAT) {
                val.set_float(static_cast<float>(state.value));
            } else {
                val.set_str(state.str_value);
            }
        } else if (agg.type == AGG_SUM && prev_col(agg.col).type == TYPE_INT) {
            val.set_int(static_cast<int>(state.value));
        } else {
            val.set_float(static_cast<float>(agg.type == AGG_AVG && state.count > 0 ? state.sum / state.count : state.value));
        }
        int len = val.type == TYPE_STRING ? prev_col(agg.col).len : (val.type == TYPE_INT ? sizeof(int) : sizeof(float));
        val.init_raw(len);
        return val;
    }

    Value column_value(const GroupState &group, const TabCol &col) const {
        auto meta = prev_col(col);
        Value val;
        char *data = group.first_rec->data + meta.offset;
        if (meta.type == TYPE_INT) {
            val.set_int(*reinterpret_cast<int *>(data));
        } else if (meta.type == TYPE_FLOAT) {
            val.set_float(*reinterpret_cast<float *>(data));
        } else {
            val.set_str(std::string(data, strnlen(data, meta.len)));
        }
        val.init_raw(meta.len);
        return val;
    }

    Value operand_value(const GroupState &group, const AggregateOperand &operand) const {
        if (operand.is_value) {
            Value val = operand.value;
            if (val.raw == nullptr) {
                val.init_raw(val.type == TYPE_STRING ? static_cast<int>(val.str_val.size()) + 1 : sizeof(int));
            }
            return val;
        }
        if (operand.is_agg) {
            return agg_value(group, operand.agg);
        }
        return column_value(group, operand.col);
    }

    bool having_ok(const GroupState &group) const {
        for (auto &cond : having_conds_) {
            Value lhs = operand_value(group, cond.lhs);
            Value rhs = operand_value(group, cond.rhs);
            if (lhs.type == TYPE_FLOAT && rhs.type == TYPE_INT) {
                rhs.set_float(static_cast<float>(rhs.int_val));
                rhs.raw.reset();
                rhs.init_raw(sizeof(float));
            } else if (lhs.type == TYPE_INT && rhs.type == TYPE_FLOAT) {
                lhs.set_float(static_cast<float>(lhs.int_val));
                lhs.raw.reset();
                lhs.init_raw(sizeof(float));
            }
            if (lhs.type != rhs.type) {
                throw IncompatibleTypeError(coltype2str(lhs.type), coltype2str(rhs.type));
            }
            int len = lhs.type == TYPE_STRING ? static_cast<int>(std::max(lhs.str_val.size(), rhs.str_val.size()) + 1)
                                              : (lhs.type == TYPE_INT ? sizeof(int) : sizeof(float));
            if (!compare_result(compare_record_values(lhs.type, lhs.raw->data, rhs.raw->data, len), cond.op)) {
                return false;
            }
        }
        return true;
    }

    ColType agg_output_type(const AggregateExprInfo &agg) const {
        if (agg.type == AGG_COUNT) {
            return TYPE_INT;
        }
        if (agg.type == AGG_MAX || agg.type == AGG_MIN) {
            return prev_col(agg.col).type;
        }
        if (agg.type == AGG_SUM && prev_col(agg.col).type == TYPE_INT) {
            return TYPE_INT;
        }
        return TYPE_FLOAT;
    }

   public:
    AggregateExecutor(std::unique_ptr<AbstractExecutor> prev,
                      std::vector<SelectExprInfo> select_exprs,
                      std::vector<TabCol> group_cols,
                      std::vector<AggregateExprInfo> aggregates,
                      std::vector<AggregateCondition> having_conds) {
        prev_ = std::move(prev);
        select_exprs_ = std::move(select_exprs);
        group_cols_ = std::move(group_cols);
        aggregates_ = std::move(aggregates);
        having_conds_ = std::move(having_conds);

        size_t offset = 0;
        for (auto &expr : select_exprs_) {
            ColMeta col;
            col.tab_name = "";
            col.name = expr.output_name;
            col.offset = offset;
            if (expr.is_agg) {
                col.type = agg_output_type(expr.agg);
                col.len = col.type == TYPE_STRING ? prev_col(expr.agg.col).len
                                                   : (col.type == TYPE_INT ? sizeof(int) : sizeof(float));
            } else {
                auto meta = prev_col(expr.col);
                col.type = meta.type;
                col.len = meta.len;
            }
            offset += col.len;
            cols_.push_back(col);
        }
        len_ = offset;
    }

    void beginTuple() override {
        tuples_.clear();
        std::map<std::string, GroupState> groups;
        std::vector<std::string> group_order;
        for (prev_->beginTuple(); !prev_->is_end(); prev_->nextTuple()) {
            auto rec = prev_->Next();
            std::string key;
            std::vector<std::string> key_parts;
            for (auto &group_col : group_cols_) {
                auto meta = prev_col(group_col);
                std::string part = raw_to_key(rec->data + meta.offset, meta.type, meta.len);
                key += part + "\x1f";
                key_parts.push_back(part);
            }
            if (group_cols_.empty()) {
                key = "__all__";
            }
            auto &group = groups[key];
            if (group.first_rec == nullptr) {
                group_order.push_back(key);
                group.first_rec = std::make_unique<RmRecord>(*rec);
                group.key_parts = std::move(key_parts);
                group.aggs.resize(aggregates_.size());
            }
            for (size_t i = 0; i < aggregates_.size(); ++i) {
                auto &agg = aggregates_[i];
                auto &state = group.aggs[i];
                if (agg.is_distinct) {
                    auto meta = prev_col(agg.col);
                    std::string distinct_key = raw_to_key(rec->data + meta.offset, meta.type, meta.len);
                    if (!state.distinct_keys.insert(std::move(distinct_key)).second) {
                        continue;
                    }
                }
                if (agg.type == AGG_COUNT) {
                    state.count++;
                    continue;
                }
                auto meta = prev_col(agg.col);
                state.count++;
                if (meta.type == TYPE_STRING) {
                    std::string val(rec->data + meta.offset, strnlen(rec->data + meta.offset, meta.len));
                    if (!state.seen || (agg.type == AGG_MAX && val > state.str_value) ||
                        (agg.type == AGG_MIN && val < state.str_value)) {
                        state.str_value = std::move(val);
                    }
                } else {
                    double val = meta.type == TYPE_INT
                                     ? static_cast<double>(*reinterpret_cast<int *>(rec->data + meta.offset))
                                     : static_cast<double>(*reinterpret_cast<float *>(rec->data + meta.offset));
                    state.sum += val;
                    if (!state.seen || (agg.type == AGG_MAX && val > state.value) ||
                        (agg.type == AGG_MIN && val < state.value)) {
                        state.value = val;
                    }
                    if (agg.type == AGG_SUM || agg.type == AGG_AVG) {
                        state.value = state.sum;
                    }
                }
                state.seen = true;
            }
        }
        if (groups.empty() && group_cols_.empty()) {
            GroupState empty_group;
            empty_group.first_rec = std::make_unique<RmRecord>(prev_->tupleLen());
            empty_group.aggs.resize(aggregates_.size());
            groups["__all__"] = std::move(empty_group);
            group_order.push_back("__all__");
        }
        for (auto &key : group_order) {
            auto &group = groups[key];
            if (!having_ok(group)) {
                continue;
            }
            auto out = std::make_unique<RmRecord>(len_);
            for (size_t i = 0; i < select_exprs_.size(); ++i) {
                Value val = select_exprs_[i].is_agg ? agg_value(group, select_exprs_[i].agg)
                                                    : column_value(group, select_exprs_[i].col);
                memcpy(out->data + cols_[i].offset, val.raw->data, cols_[i].len);
            }
            tuples_.push_back(std::move(out));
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

    ColMeta get_col_offset(const TabCol &target) override {
        if (target.tab_name.empty()) {
            auto pos = std::find_if(cols_.begin(), cols_.end(), [&](const ColMeta &col) {
                return col.name == target.col_name;
            });
            if (pos != cols_.end()) {
                return *pos;
            }
        }
        return *get_col(cols_, target);
    }
};
