#pragma once

#include <cstring>
#include <memory>
#include <set>
#include <sstream>
#include <vector>

#include "execution_defs.h"
#include "executor_abstract.h"
#include "system/sm.h"

class UnionExecutor : public AbstractExecutor {
   private:
    std::vector<std::unique_ptr<AbstractExecutor>> children_;
    std::vector<UnionOutputCol> output_cols_info_;
    std::vector<ColMeta> cols_;
    size_t len_ = 0;
    std::vector<std::unique_ptr<RmRecord>> tuples_;
    size_t cursor_ = 0;

    static std::string value_key(ColType type, const char *data, int len) {
        if (type == TYPE_INT) {
            return "i:" + std::to_string(*reinterpret_cast<const int *>(data));
        }
        if (type == TYPE_FLOAT) {
            std::ostringstream os;
            os << "f:" << *reinterpret_cast<const float *>(data);
            return os.str();
        }
        return "s:" + std::string(data, strnlen(data, len));
    }

    void copy_cast_value(char *dst, const char *src, const ColMeta &src_col, const UnionOutputCol &dst_col) {
        if (dst_col.type == TYPE_FLOAT && src_col.type == TYPE_INT) {
            float val = static_cast<float>(*reinterpret_cast<const int *>(src));
            memcpy(dst, &val, sizeof(float));
        } else if (dst_col.type == TYPE_FLOAT && src_col.type == TYPE_FLOAT) {
            memcpy(dst, src, sizeof(float));
        } else if (dst_col.type == TYPE_INT && src_col.type == TYPE_INT) {
            memcpy(dst, src, sizeof(int));
        } else if (dst_col.type == TYPE_STRING && src_col.type == TYPE_STRING) {
            memset(dst, 0, dst_col.len);
            memcpy(dst, src, std::min(src_col.len, dst_col.len));
        } else {
            throw IncompatibleTypeError(coltype2str(dst_col.type), coltype2str(src_col.type));
        }
    }

   public:
    UnionExecutor(std::vector<std::unique_ptr<AbstractExecutor>> children,
                  std::vector<UnionOutputCol> output_cols,
                  std::string alias) {
        children_ = std::move(children);
        output_cols_info_ = std::move(output_cols);

        size_t offset = 0;
        for (auto &out_col : output_cols_info_) {
            ColMeta meta;
            meta.tab_name = alias;
            meta.name = out_col.name;
            meta.type = out_col.type;
            meta.len = out_col.len;
            meta.offset = offset;
            offset += meta.len;
            cols_.push_back(meta);
        }
        len_ = offset;
    }

    void beginTuple() override {
        tuples_.clear();
        std::set<std::string> seen;
        for (auto &child : children_) {
            if (child->cols().size() != output_cols_info_.size()) {
                throw RMDBError("UNION branch column count mismatch");
            }
            for (child->beginTuple(); !child->is_end(); child->nextTuple()) {
                auto in = child->Next();
                auto out = std::make_unique<RmRecord>(len_);
                for (size_t i = 0; i < output_cols_info_.size(); ++i) {
                    const auto &src_col = child->cols()[i];
                    copy_cast_value(out->data + cols_[i].offset, in->data + src_col.offset, src_col, output_cols_info_[i]);
                }
                std::string key;
                for (auto &col : cols_) {
                    key += value_key(col.type, out->data + col.offset, col.len);
                    key.push_back('\x1f');
                }
                if (seen.insert(key).second) {
                    tuples_.push_back(std::move(out));
                }
            }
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
