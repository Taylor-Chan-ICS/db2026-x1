#pragma once

#include <cstring>

#include "common/common.h"
#include "record/rm_defs.h"
#include "system/sm_meta.h"

inline int compare_record_values(ColType type, const char *lhs, const char *rhs, int len) {
    if (type == TYPE_INT) {
        int lhs_val = *reinterpret_cast<const int *>(lhs);
        int rhs_val = *reinterpret_cast<const int *>(rhs);
        return (lhs_val > rhs_val) - (lhs_val < rhs_val);
    }
    if (type == TYPE_FLOAT) {
        float lhs_val = *reinterpret_cast<const float *>(lhs);
        float rhs_val = *reinterpret_cast<const float *>(rhs);
        return (lhs_val > rhs_val) - (lhs_val < rhs_val);
    }
    return std::strncmp(lhs, rhs, len);
}

inline bool compare_result(int cmp, CompOp op) {
    switch (op) {
        case OP_EQ:
            return cmp == 0;
        case OP_NE:
            return cmp != 0;
        case OP_LT:
            return cmp < 0;
        case OP_GT:
            return cmp > 0;
        case OP_LE:
            return cmp <= 0;
        case OP_GE:
            return cmp >= 0;
    }
    return false;
}

inline bool record_satisfies_conds(const RmRecord *rec, const std::vector<ColMeta> &cols,
                                   const std::vector<Condition> &conds) {
    for (const auto &cond : conds) {
        auto lhs = std::find_if(cols.begin(), cols.end(), [&](const ColMeta &col) {
            return col.tab_name == cond.lhs_col.tab_name && col.name == cond.lhs_col.col_name;
        });
        if (lhs == cols.end()) {
            throw ColumnNotFoundError(cond.lhs_col.tab_name + "." + cond.lhs_col.col_name);
        }

        const char *lhs_data = rec->data + lhs->offset;
        const char *rhs_data = nullptr;
        if (cond.is_rhs_val) {
            rhs_data = cond.rhs_val.raw->data;
        } else {
            auto rhs = std::find_if(cols.begin(), cols.end(), [&](const ColMeta &col) {
                return col.tab_name == cond.rhs_col.tab_name && col.name == cond.rhs_col.col_name;
            });
            if (rhs == cols.end()) {
                throw ColumnNotFoundError(cond.rhs_col.tab_name + "." + cond.rhs_col.col_name);
            }
            rhs_data = rec->data + rhs->offset;
        }

        if (!compare_result(compare_record_values(lhs->type, lhs_data, rhs_data, lhs->len), cond.op)) {
            return false;
        }
    }
    return true;
}
