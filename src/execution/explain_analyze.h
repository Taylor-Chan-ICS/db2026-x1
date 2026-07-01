#pragma once

#include <algorithm>
#include <map>
#include <set>
#include <sstream>

#include "executor_common.h"
#include "optimizer/plan.h"
#include "record/rm_scan.h"
#include "system/sm.h"

struct ExplainNode {
    enum class Kind { Scan, Filter, Project, Join };
    Kind kind;
    std::string table;
    std::string real_table;
    std::vector<Condition> conditions;
    std::vector<TabCol> columns;
    std::vector<std::shared_ptr<ExplainNode>> children;
    std::vector<ColMeta> output_cols;
    size_t tuple_len = 0;
    size_t rows = 0;
    bool project_all = false;
};

class ExplainAnalyzeRunner {
   public:
    explicit ExplainAnalyzeRunner(SmManager *sm_manager) : sm_manager_(sm_manager) {}

    std::string run(const std::shared_ptr<Query> &query) {
        auto root = build_tree(query);
        execute(root);
        std::ostringstream os;
        format(root, 0, os);
        return os.str();
    }

   private:
    SmManager *sm_manager_;

    static std::string op_to_string(CompOp op) {
        switch (op) {
            case OP_EQ: return "=";
            case OP_NE: return "<>";
            case OP_LT: return "<";
            case OP_GT: return ">";
            case OP_LE: return "<=";
            case OP_GE: return ">=";
        }
        return "";
    }

    static std::string value_to_string(const Value &value) {
        if (value.type == TYPE_INT) {
            return std::to_string(value.int_val);
        }
        if (value.type == TYPE_FLOAT) {
            std::ostringstream os;
            os << value.float_val;
            return os.str();
        }
        return value.str_val;
    }

    static std::string col_to_string(const TabCol &col) {
        return col.tab_name + "." + col.col_name;
    }

    static std::string cond_to_string(Condition cond) {
        if (!cond.is_rhs_val && col_to_string(cond.rhs_col) < col_to_string(cond.lhs_col)) {
            static std::map<CompOp, CompOp> swap_op = {
                {OP_EQ, OP_EQ}, {OP_NE, OP_NE}, {OP_LT, OP_GT},
                {OP_GT, OP_LT}, {OP_LE, OP_GE}, {OP_GE, OP_LE},
            };
            std::swap(cond.lhs_col, cond.rhs_col);
            cond.op = swap_op.at(cond.op);
        }
        std::string rhs = cond.is_rhs_val ? value_to_string(cond.rhs_val) : col_to_string(cond.rhs_col);
        return col_to_string(cond.lhs_col) + op_to_string(cond.op) + rhs;
    }

    static std::vector<std::string> sorted_condition_strings(const std::vector<Condition> &conds) {
        std::vector<std::string> items;
        for (auto cond : conds) {
            items.push_back(cond_to_string(cond));
        }
        std::sort(items.begin(), items.end());
        return items;
    }

    static std::string join_list(const std::vector<std::string> &items) {
        std::string out;
        for (size_t i = 0; i < items.size(); ++i) {
            if (i > 0) {
                out += ", ";
            }
            out += items[i];
        }
        return out;
    }

    static bool condition_tables(const Condition &cond, std::set<std::string> &tables) {
        tables.insert(cond.lhs_col.tab_name);
        if (!cond.is_rhs_val) {
            tables.insert(cond.rhs_col.tab_name);
        }
        return true;
    }

    static bool condition_uses_table(const Condition &cond, const std::string &table) {
        return cond.lhs_col.tab_name == table || (!cond.is_rhs_val && cond.rhs_col.tab_name == table);
    }

    std::shared_ptr<ExplainNode> make_scan(const std::shared_ptr<Query> &query, const std::string &table) {
        auto node = std::make_shared<ExplainNode>();
        node->kind = ExplainNode::Kind::Scan;
        node->table = table;
        node->real_table = query->alias_to_table.count(table) ? query->alias_to_table.at(table) : table;
        auto tab = sm_manager_->db_.get_table(node->real_table);
        node->output_cols = tab.cols;
        for (auto &col : node->output_cols) {
            col.tab_name = table;
        }
        node->tuple_len = node->output_cols.empty() ? 0 : node->output_cols.back().offset + node->output_cols.back().len;
        return node;
    }

    std::shared_ptr<ExplainNode> make_filter(std::shared_ptr<ExplainNode> child, std::vector<Condition> conds) {
        auto node = std::make_shared<ExplainNode>();
        node->kind = ExplainNode::Kind::Filter;
        node->conditions = std::move(conds);
        node->children.push_back(std::move(child));
        node->output_cols = node->children[0]->output_cols;
        node->tuple_len = node->children[0]->tuple_len;
        return node;
    }

    std::shared_ptr<ExplainNode> make_project(std::shared_ptr<ExplainNode> child, std::vector<TabCol> cols, bool all) {
        auto node = std::make_shared<ExplainNode>();
        node->kind = ExplainNode::Kind::Project;
        node->columns = std::move(cols);
        node->project_all = all;
        node->children.push_back(std::move(child));
        if (all) {
            node->output_cols = node->children[0]->output_cols;
        } else {
            int offset = 0;
            for (auto col_ref : node->columns) {
                auto it = std::find_if(node->children[0]->output_cols.begin(), node->children[0]->output_cols.end(),
                                       [&](const ColMeta &col) {
                                           return col.tab_name == col_ref.tab_name && col.name == col_ref.col_name;
                                       });
                if (it == node->children[0]->output_cols.end()) {
                    throw ColumnNotFoundError(col_ref.tab_name + "." + col_ref.col_name);
                }
                auto col = *it;
                col.offset = offset;
                offset += col.len;
                node->output_cols.push_back(col);
            }
        }
        node->tuple_len = node->output_cols.empty() ? 0 : node->output_cols.back().offset + node->output_cols.back().len;
        return node;
    }

    std::shared_ptr<ExplainNode> make_join(std::shared_ptr<ExplainNode> left, std::shared_ptr<ExplainNode> right,
                                           std::vector<Condition> conds) {
        auto node = std::make_shared<ExplainNode>();
        node->kind = ExplainNode::Kind::Join;
        node->conditions = std::move(conds);
        node->children.push_back(std::move(left));
        node->children.push_back(std::move(right));
        node->output_cols = node->children[0]->output_cols;
        int left_len = static_cast<int>(node->children[0]->tuple_len);
        auto right_cols = node->children[1]->output_cols;
        for (auto &col : right_cols) {
            col.offset += left_len;
        }
        node->output_cols.insert(node->output_cols.end(), right_cols.begin(), right_cols.end());
        node->tuple_len = node->children[0]->tuple_len + node->children[1]->tuple_len;
        return node;
    }

    std::set<std::string> node_tables(const std::shared_ptr<ExplainNode> &node) {
        if (node->kind == ExplainNode::Kind::Scan) {
            return {node->table};
        }
        std::set<std::string> result;
        for (auto &child : node->children) {
            auto child_tables = node_tables(child);
            result.insert(child_tables.begin(), child_tables.end());
        }
        return result;
    }

    std::set<std::string> needed_cols_for_table(const std::shared_ptr<Query> &query, const std::string &table) {
        std::set<std::string> cols;
        for (auto &col : query->cols) {
            if (col.tab_name == table) {
                cols.insert(col.col_name);
            }
        }
        for (auto &cond : query->conds) {
            if (cond.lhs_col.tab_name == table) {
                cols.insert(cond.lhs_col.col_name);
            }
            if (!cond.is_rhs_val && cond.rhs_col.tab_name == table) {
                cols.insert(cond.rhs_col.col_name);
            }
        }
        return cols;
    }

    std::shared_ptr<ExplainNode> build_tree(const std::shared_ptr<Query> &query) {
        std::vector<Condition> single_conds;
        std::vector<Condition> join_conds;
        for (auto cond : query->conds) {
            std::set<std::string> tables;
            condition_tables(cond, tables);
            if (tables.size() <= 1 && cond.is_rhs_val) {
                single_conds.push_back(cond);
            } else {
                join_conds.push_back(cond);
            }
        }

        std::vector<std::shared_ptr<ExplainNode>> leaves;
        bool root_all = false;
        auto select = std::dynamic_pointer_cast<ast::SelectStmt>(
            std::dynamic_pointer_cast<ast::ExplainAnalyze>(query->parse)->select);
        root_all = select != nullptr && select->cols.empty();

        for (auto &table : query->tables) {
            auto node = make_scan(query, table);
            std::vector<Condition> filters;
            for (auto &cond : single_conds) {
                if (condition_uses_table(cond, table)) {
                    filters.push_back(cond);
                }
            }
            if (!filters.empty()) {
                node = make_filter(node, filters);
            }
            if (!root_all) {
                std::vector<TabCol> proj_cols;
                for (auto &col_name : needed_cols_for_table(query, table)) {
                    proj_cols.push_back({table, col_name});
                }
                std::sort(proj_cols.begin(), proj_cols.end());
                if (!proj_cols.empty() && proj_cols.size() < node->output_cols.size()) {
                    node = make_project(node, proj_cols, false);
                }
            }
            leaves.push_back(node);
        }

        std::shared_ptr<ExplainNode> root = leaves[0];
        std::set<std::string> joined = node_tables(root);
        for (size_t i = 1; i < leaves.size(); ++i) {
            auto right = leaves[i];
            auto right_tables = node_tables(right);
            std::vector<Condition> conds_for_join;
            for (auto &cond : join_conds) {
                std::set<std::string> ct;
                condition_tables(cond, ct);
                bool left_hit = false;
                bool right_hit = false;
                for (auto &t : ct) {
                    left_hit = left_hit || joined.count(t) > 0;
                    right_hit = right_hit || right_tables.count(t) > 0;
                }
                if (left_hit && right_hit) {
                    conds_for_join.push_back(cond);
                }
            }
            root = make_join(root, right, conds_for_join);
            joined = node_tables(root);
        }

        std::vector<TabCol> root_cols = query->cols;
        std::sort(root_cols.begin(), root_cols.end());
        root = make_project(root, root_cols, root_all);
        return root;
    }

    std::vector<std::unique_ptr<RmRecord>> execute(const std::shared_ptr<ExplainNode> &node) {
        if (node->kind == ExplainNode::Kind::Scan) {
            std::vector<std::unique_ptr<RmRecord>> result;
            auto fh = sm_manager_->fhs_.at(node->real_table).get();
            for (RmScan scan(fh); !scan.is_end(); scan.next()) {
                node->rows++;
                auto rid = scan.rid();
                result.push_back(fh->get_record(rid, nullptr));
            }
            return result;
        }
        if (node->kind == ExplainNode::Kind::Filter) {
            auto input = execute(node->children[0]);
            std::vector<std::unique_ptr<RmRecord>> result;
            for (auto &rec : input) {
                if (record_satisfies_conds(rec.get(), node->children[0]->output_cols, node->conditions)) {
                    node->rows++;
                    result.push_back(std::move(rec));
                }
            }
            return result;
        }
        if (node->kind == ExplainNode::Kind::Project) {
            auto input = execute(node->children[0]);
            node->rows += input.size();
            if (node->project_all) {
                return input;
            }
            std::vector<std::unique_ptr<RmRecord>> result;
            for (auto &rec : input) {
                auto projected = std::make_unique<RmRecord>(node->tuple_len);
                for (auto &col : node->output_cols) {
                    auto it = std::find_if(node->children[0]->output_cols.begin(), node->children[0]->output_cols.end(),
                                           [&](const ColMeta &src) {
                                               return src.tab_name == col.tab_name && src.name == col.name;
                                           });
                    memcpy(projected->data + col.offset, rec->data + it->offset, col.len);
                }
                result.push_back(std::move(projected));
            }
            return result;
        }
        auto left_rows = execute(node->children[0]);
        std::vector<std::unique_ptr<RmRecord>> result;
        for (auto &left : left_rows) {
            auto right_rows = execute(node->children[1]);
            for (auto &right : right_rows) {
                auto joined = std::make_unique<RmRecord>(node->tuple_len);
                memcpy(joined->data, left->data, node->children[0]->tuple_len);
                memcpy(joined->data + node->children[0]->tuple_len, right->data, node->children[1]->tuple_len);
                if (record_satisfies_conds(joined.get(), node->output_cols, node->conditions)) {
                    node->rows++;
                    result.push_back(std::move(joined));
                }
            }
        }
        return result;
    }

    void format(const std::shared_ptr<ExplainNode> &node, int depth, std::ostringstream &os) {
        os << std::string(depth, '\t');
        if (node->kind == ExplainNode::Kind::Scan) {
            os << "Scan(table=" << node->real_table << ", type=SeqScan, rows=" << node->rows << ")\n";
        } else if (node->kind == ExplainNode::Kind::Filter) {
            os << "Filter(condition=[" << join_list(sorted_condition_strings(node->conditions)) << "], rows="
               << node->rows << ")\n";
        } else if (node->kind == ExplainNode::Kind::Project) {
            if (node->project_all) {
                os << "Project(columns=[*], rows=" << node->rows << ")\n";
            } else {
                std::vector<std::string> cols;
                for (auto col : node->columns) {
                    cols.push_back(col_to_string(col));
                }
                std::sort(cols.begin(), cols.end());
                os << "Project(columns=[" << join_list(cols) << "], rows=" << node->rows << ")\n";
            }
        } else {
            auto tables = node_tables(node);
            std::vector<std::string> table_list(tables.begin(), tables.end());
            std::sort(table_list.begin(), table_list.end(), [&](const std::string &a, const std::string &b) {
                auto ra = node_table_real_name(a);
                auto rb = node_table_real_name(b);
                return ra == rb ? a < b : ra < rb;
            });
            for (auto &table : table_list) {
                table = node_table_real_name(table);
            }
            table_list.erase(std::unique(table_list.begin(), table_list.end()), table_list.end());
            os << "Join(tables=[" << join_list(table_list) << "], condition=["
               << join_list(sorted_condition_strings(node->conditions)) << "], rows=" << node->rows << ")\n";
        }
        for (auto &child : node->children) {
            format(child, depth + 1, os);
        }
    }

    std::string node_table_real_name(const std::string &display) {
        return display;
    }
};
