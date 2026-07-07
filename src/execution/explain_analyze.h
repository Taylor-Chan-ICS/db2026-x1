#pragma once

#include <algorithm>
#include <cstring>
#include <limits>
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
    bool has_filter_index = false;
    std::vector<std::string> filter_index_col_names;
    std::vector<Condition> index_conditions;
    bool use_lookup_index = false;
    std::vector<std::string> lookup_index_col_names;
};

class ExplainAnalyzeRunner {
   public:
    explicit ExplainAnalyzeRunner(SmManager *sm_manager) : sm_manager_(sm_manager) {}

    std::string run(const std::shared_ptr<Query> &query) {
        auto root = build_tree(query);
        clear_lookup_access(root);
        execute(root);
        std::ostringstream os;
        format(root, 0, os);
        return os.str();
    }

   private:
    SmManager *sm_manager_;

    struct IndexJoinProbe {
        bool enabled = false;
        std::shared_ptr<ExplainNode> scan;
        TabCol left_col;
        std::string right_col_name;
        std::vector<std::string> index_col_names;
    };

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
        return "'" + value.str_val + "'";
    }

    static std::string col_to_string(const TabCol &col) {
        return col.tab_name + "." + col.col_name;
    }

    static std::string cond_to_string(Condition cond) {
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

    static bool has_col(const std::vector<ColMeta> &cols, const TabCol &target) {
        return std::any_of(cols.begin(), cols.end(), [&](const ColMeta &col) {
            return col.tab_name == target.tab_name && col.name == target.col_name;
        });
    }

    static ColMeta find_col_meta(const std::vector<ColMeta> &cols, const TabCol &target) {
        auto it = std::find_if(cols.begin(), cols.end(), [&](const ColMeta &col) {
            return col.tab_name == target.tab_name && col.name == target.col_name;
        });
        if (it == cols.end()) {
            throw ColumnNotFoundError(target.tab_name + "." + target.col_name);
        }
        return *it;
    }

    bool condition_on_index_col(const Condition &cond, const std::string &table, const std::string &col_name) const {
        return cond.is_rhs_val && cond.lhs_col.tab_name == table && cond.lhs_col.col_name == col_name;
    }

    std::vector<std::string> choose_filter_index_cols(const std::string &real_table, const std::string &display_table,
                                                      const std::vector<Condition> &conds) {
        auto &tab = sm_manager_->db_.get_table(real_table);
        size_t best_prefix = 0;
        std::vector<std::string> best_cols;

        for (auto &index : tab.indexes) {
            size_t prefix = 0;
            bool stopped = false;
            for (auto &col : index.cols) {
                bool has_eq = false;
                bool has_range = false;
                for (auto &cond : conds) {
                    if (!condition_on_index_col(cond, display_table, col.name)) {
                        continue;
                    }
                    if (cond.op == OP_EQ) {
                        has_eq = true;
                    } else if (cond.op == OP_LT || cond.op == OP_LE || cond.op == OP_GT || cond.op == OP_GE) {
                        has_range = true;
                    }
                }
                if (has_eq) {
                    prefix++;
                } else if (has_range) {
                    prefix++;
                    stopped = true;
                } else {
                    stopped = true;
                }
                if (stopped) {
                    break;
                }
            }
            if (prefix > best_prefix) {
                best_prefix = prefix;
                best_cols.clear();
                for (auto &col : index.cols) {
                    best_cols.push_back(col.name);
                }
            }
        }
        return best_prefix == 0 ? std::vector<std::string>() : best_cols;
    }

    std::shared_ptr<ExplainNode> find_single_scan_node(const std::shared_ptr<ExplainNode> &node) {
        if (node->kind == ExplainNode::Kind::Scan) {
            return node;
        }
        if (node->children.size() == 1) {
            return find_single_scan_node(node->children[0]);
        }
        return nullptr;
    }

    IndexJoinProbe choose_index_probe(const std::shared_ptr<ExplainNode> &left,
                                      const std::shared_ptr<ExplainNode> &right,
                                      const std::vector<Condition> &conds) {
        IndexJoinProbe probe;
        auto right_scan = find_single_scan_node(right);
        if (right_scan == nullptr) {
            return probe;
        }

        for (auto &cond : conds) {
            if (cond.op != OP_EQ || cond.is_rhs_val) {
                continue;
            }
            bool lhs_right = has_col(right->output_cols, cond.lhs_col);
            bool rhs_right = has_col(right->output_cols, cond.rhs_col);
            if (lhs_right == rhs_right) {
                continue;
            }

            TabCol right_col = lhs_right ? cond.lhs_col : cond.rhs_col;
            TabCol left_col = lhs_right ? cond.rhs_col : cond.lhs_col;
            if (!has_col(left->output_cols, left_col)) {
                continue;
            }

            std::vector<std::string> index_cols{right_col.col_name};
            auto &tab = sm_manager_->db_.get_table(right_scan->real_table);
            if (!tab.is_index(index_cols)) {
                continue;
            }

            probe.enabled = true;
            probe.scan = right_scan;
            probe.left_col = left_col;
            probe.right_col_name = right_col.col_name;
            probe.index_col_names = std::move(index_cols);
            return probe;
        }
        return probe;
    }

    std::vector<std::string> node_real_tables(const std::shared_ptr<ExplainNode> &node) {
        if (node->kind == ExplainNode::Kind::Scan) {
            return {node->real_table};
        }
        std::vector<std::string> tables;
        for (auto &child : node->children) {
            auto child_tables = node_real_tables(child);
            tables.insert(tables.end(), child_tables.begin(), child_tables.end());
        }
        return tables;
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

    static bool condition_connects_sets(const Condition &cond, const std::set<std::string> &left,
                                        const std::set<std::string> &right) {
        std::set<std::string> tables;
        condition_tables(cond, tables);
        bool left_hit = false;
        bool right_hit = false;
        for (auto &table : tables) {
            left_hit = left_hit || left.count(table) > 0;
            right_hit = right_hit || right.count(table) > 0;
        }
        return left_hit && right_hit;
    }

    static bool condition_within_set(const Condition &cond, const std::set<std::string> &tables) {
        std::set<std::string> cond_tables;
        condition_tables(cond, cond_tables);
        for (auto &table : cond_tables) {
            if (tables.count(table) == 0) {
                return false;
            }
        }
        return true;
    }

    void reset_rows(const std::shared_ptr<ExplainNode> &node) {
        node->rows = 0;
        for (auto &child : node->children) {
            reset_rows(child);
        }
    }

    void clear_lookup_access(const std::shared_ptr<ExplainNode> &node) {
        node->use_lookup_index = false;
        node->lookup_index_col_names.clear();
        for (auto &child : node->children) {
            clear_lookup_access(child);
        }
    }

    size_t estimate_node_rows(const std::shared_ptr<ExplainNode> &node) {
        auto rows = execute(node);
        auto count = rows.size();
        reset_rows(node);
        clear_lookup_access(node);
        return count;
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
            std::set<std::string> tables;
            condition_tables(cond, tables);
            if (tables.size() <= 1) {
                continue;
            }
            if (cond.lhs_col.tab_name == table) {
                cols.insert(cond.lhs_col.col_name);
            }
            if (!cond.is_rhs_val && cond.rhs_col.tab_name == table) {
                cols.insert(cond.rhs_col.col_name);
            }
        }
        return cols;
    }

    std::vector<Condition> pop_join_conditions(std::vector<Condition> &join_conds, const std::set<std::string> &left_tables,
                                               const std::set<std::string> &right_tables) {
        std::vector<Condition> result;
        auto cond_it = join_conds.begin();
        while (cond_it != join_conds.end()) {
            if (condition_connects_sets(*cond_it, left_tables, right_tables)) {
                result.push_back(*cond_it);
                cond_it = join_conds.erase(cond_it);
            } else {
                ++cond_it;
            }
        }
        return result;
    }

    void append_residual_join_conditions(const std::shared_ptr<ExplainNode> &root, std::vector<Condition> &join_conds) {
        auto joined = node_tables(root);
        auto residual_it = join_conds.begin();
        while (residual_it != join_conds.end()) {
            if (condition_within_set(*residual_it, joined)) {
                root->conditions.push_back(*residual_it);
                residual_it = join_conds.erase(residual_it);
            } else {
                ++residual_it;
            }
        }
    }

    void remove_conditions(std::vector<Condition> &conds, const std::vector<Condition> &used_conds) {
        for (auto &used : used_conds) {
            auto it = std::find_if(conds.begin(), conds.end(), [&](const Condition &cond) {
                return cond_to_string(cond) == cond_to_string(used);
            });
            if (it != conds.end()) {
                conds.erase(it);
            }
        }
    }

    void remove_consumed_join_conditions(const std::shared_ptr<ExplainNode> &node, std::vector<Condition> &join_conds) {
        if (node->kind == ExplainNode::Kind::Join) {
            remove_conditions(join_conds, node->conditions);
        }
        for (auto &child : node->children) {
            remove_consumed_join_conditions(child, join_conds);
        }
    }

    size_t estimate_join_rows(const std::shared_ptr<ExplainNode> &left, const std::shared_ptr<ExplainNode> &right,
                              const std::vector<Condition> &conds) {
        auto candidate = make_join(left, right, conds);
        auto rows = estimate_node_rows(candidate);
        reset_rows(left);
        reset_rows(right);
        return rows;
    }

    std::shared_ptr<ExplainNode> build_optimized_join_tree(std::vector<std::shared_ptr<ExplainNode>> leaves,
                                                           std::vector<Condition> &join_conds) {
        struct PlanCandidate {
            std::shared_ptr<ExplainNode> node;
            size_t rows = std::numeric_limits<size_t>::max();
            size_t connected_joins = 0;
            std::string signature;
        };

        auto table_signature = [&](const std::shared_ptr<ExplainNode> &node) {
            auto tables = node_tables(node);
            return join_list(std::vector<std::string>(tables.begin(), tables.end()));
        };
        auto conds_between = [&](const std::set<std::string> &left, const std::set<std::string> &right) {
            std::vector<Condition> conds;
            for (auto &cond : join_conds) {
                if (condition_connects_sets(cond, left, right)) {
                    conds.push_back(cond);
                }
            }
            return conds;
        };
        auto make_candidate = [&](const std::shared_ptr<ExplainNode> &node, size_t connected_joins) {
            PlanCandidate candidate;
            candidate.node = node;
            candidate.rows = estimate_node_rows(node);
            candidate.connected_joins = connected_joins;
            candidate.signature = table_signature(node);
            return candidate;
        };
        auto better_candidate = [](const PlanCandidate &candidate, const PlanCandidate &current) {
            if (current.node == nullptr) {
                return true;
            }
            bool candidate_connected = candidate.connected_joins > 0;
            bool current_connected = current.connected_joins > 0;
            if (candidate_connected != current_connected) {
                return candidate_connected;
            }
            if (candidate.rows != current.rows) {
                return candidate.rows < current.rows;
            }
            if (candidate.connected_joins != current.connected_joins) {
                return candidate.connected_joins > current.connected_joins;
            }
            return candidate.signature < current.signature;
        };

        const size_t n = leaves.size();
        const size_t full_mask = (static_cast<size_t>(1) << n) - 1;
        std::vector<PlanCandidate> best(full_mask + 1);
        for (size_t i = 0; i < n; ++i) {
            best[static_cast<size_t>(1) << i] = make_candidate(leaves[i], 0);
        }

        for (size_t mask = 1; mask <= full_mask; ++mask) {
            if (best[mask].node == nullptr) {
                continue;
            }
            for (size_t i = 0; i < n; ++i) {
                size_t bit = static_cast<size_t>(1) << i;
                if ((mask & bit) != 0) {
                    continue;
                }
                auto left_tables = node_tables(best[mask].node);
                auto right_tables = node_tables(leaves[i]);
                auto conds = conds_between(left_tables, right_tables);
                size_t new_mask = mask | bit;
                auto joined = make_join(best[mask].node, leaves[i], conds);
                PlanCandidate candidate = make_candidate(joined, best[mask].connected_joins + conds.size());
                if (better_candidate(candidate, best[new_mask])) {
                    best[new_mask] = std::move(candidate);
                }
            }
        }

        auto root = best[full_mask].node;
        std::vector<Condition> remaining = join_conds;
        remove_consumed_join_conditions(root, remaining);
        append_residual_join_conditions(root, remaining);
        join_conds = std::move(remaining);
        return root;
    }

    std::shared_ptr<ExplainNode> build_greedy_join_tree(std::vector<std::shared_ptr<ExplainNode>> leaves,
                                                        std::vector<Condition> &join_conds) {
        auto table_signature = [&](const std::shared_ptr<ExplainNode> &node) {
            auto tables = node_tables(node);
            return join_list(std::vector<std::string>(tables.begin(), tables.end()));
        };
        auto conds_between = [&](const std::set<std::string> &left, const std::set<std::string> &right,
                                 const std::vector<Condition> &conds_src) {
            std::vector<Condition> conds;
            for (auto &cond : conds_src) {
                if (condition_connects_sets(cond, left, right)) {
                    conds.push_back(cond);
                }
            }
            return conds;
        };

        const size_t n = leaves.size();
        std::vector<size_t> leaf_rows(n, 0);
        for (size_t i = 0; i < n; ++i) {
            leaf_rows[i] = estimate_node_rows(leaves[i]);
        }

        size_t start = 0;
        for (size_t i = 1; i < n; ++i) {
            if (leaf_rows[i] < leaf_rows[start] ||
                (leaf_rows[i] == leaf_rows[start] && table_signature(leaves[i]) < table_signature(leaves[start]))) {
                start = i;
            }
        }

        std::vector<bool> used(n, false);
        used[start] = true;
        size_t used_count = 1;
        auto root = leaves[start];
        std::vector<Condition> remaining = join_conds;

        while (used_count < n) {
            auto joined_tables = node_tables(root);
            size_t best = n;
            std::vector<Condition> best_conds;
            size_t best_leaf_rows = std::numeric_limits<size_t>::max();
            bool best_connected = false;
            std::string best_sig;

            for (size_t i = 0; i < n; ++i) {
                if (used[i]) {
                    continue;
                }
                auto right_tables = node_tables(leaves[i]);
                auto conds = conds_between(joined_tables, right_tables, remaining);
                bool connected = !conds.empty();
                auto sig = table_signature(leaves[i]);

                bool choose = false;
                if (best == n) {
                    choose = true;
                } else if (connected != best_connected) {
                    choose = connected;
                } else if (conds.size() != best_conds.size()) {
                    choose = conds.size() > best_conds.size();
                } else if (leaf_rows[i] != best_leaf_rows) {
                    choose = leaf_rows[i] < best_leaf_rows;
                } else {
                    choose = sig < best_sig;
                }

                if (choose) {
                    best = i;
                    best_conds = std::move(conds);
                    best_leaf_rows = leaf_rows[i];
                    best_connected = connected;
                    best_sig = std::move(sig);
                }
            }

            if (best == n) {
                throw InternalError("Cannot build explain analyze join tree");
            }

            auto right_tables = node_tables(leaves[best]);
            auto conds_for_join = pop_join_conditions(remaining, joined_tables, right_tables);
            root = make_join(root, leaves[best], conds_for_join);
            append_residual_join_conditions(root, remaining);
            used[best] = true;
            ++used_count;
        }

        join_conds = std::move(remaining);
        return root;
    }

    std::shared_ptr<ExplainNode> build_tree(const std::shared_ptr<Query> &query) {
        std::vector<Condition> single_conds;
        std::vector<Condition> join_conds;
        for (auto cond : query->conds) {
            std::set<std::string> tables;
            condition_tables(cond, tables);
            if (tables.size() <= 1) {
                single_conds.push_back(cond);
            } else {
                join_conds.push_back(cond);
            }
        }

        std::vector<std::shared_ptr<ExplainNode>> leaves;
        bool root_all = false;
        auto select = std::dynamic_pointer_cast<ast::SelectStmt>(
            std::dynamic_pointer_cast<ast::ExplainAnalyze>(query->parse)->select);
        root_all = select != nullptr && select->select_items.size() == 1 && select->select_items[0]->expr == nullptr;

        for (auto &table : query->tables) {
            auto node = make_scan(query, table);
            auto scan_node = node;
            std::vector<Condition> filters;
            for (auto &cond : single_conds) {
                if (condition_uses_table(cond, table)) {
                    filters.push_back(cond);
                }
            }
            auto index_cols = choose_filter_index_cols(scan_node->real_table, table, filters);
            if (!index_cols.empty()) {
                scan_node->has_filter_index = true;
                scan_node->filter_index_col_names = std::move(index_cols);
                scan_node->index_conditions = filters;
            }
            if (!filters.empty()) {
                node = make_filter(node, filters);
            }
            if (!root_all && query->tables.size() > 1) {
                std::vector<TabCol> proj_cols;
                for (auto &col_name : needed_cols_for_table(query, table)) {
                    proj_cols.push_back({table, col_name});
                }
                std::sort(proj_cols.begin(), proj_cols.end());
                if (!proj_cols.empty()) {
                    node = make_project(node, proj_cols, false);
                }
            }
            leaves.push_back(node);
        }

        std::shared_ptr<ExplainNode> root;
        if (leaves.empty()) {
            throw InternalError("Explain analyze requires at least one table");
        }
        if (leaves.size() <= 2) {
            root = leaves[0];
            std::set<std::string> joined = node_tables(root);
            for (size_t i = 1; i < leaves.size(); ++i) {
                auto right_tables = node_tables(leaves[i]);
                auto conds_for_join = pop_join_conditions(join_conds, joined, right_tables);
                root = make_join(root, leaves[i], conds_for_join);
                joined = node_tables(root);
                append_residual_join_conditions(root, join_conds);
            }
        } else {
            root = build_optimized_join_tree(leaves, join_conds);
        }

        std::vector<TabCol> root_cols = query->cols;
        std::sort(root_cols.begin(), root_cols.end());
        root = make_project(root, root_cols, root_all);
        return root;
    }

    std::vector<Rid> collect_filter_index_rids(const std::shared_ptr<ExplainNode> &node) {
        auto &tab = sm_manager_->db_.get_table(node->real_table);
        auto index_meta = *(tab.get_index_meta(node->filter_index_col_names));
        auto ih = sm_manager_->ihs_.at(sm_manager_->get_ix_manager()->get_index_name(node->real_table,
                                                                                      index_meta.cols)).get();

        std::vector<char> lower(index_meta.col_tot_len);
        std::vector<char> upper(index_meta.col_tot_len);
        int offset = 0;
        bool has_lower = false;
        bool has_upper = false;
        bool lower_inclusive = true;
        bool upper_inclusive = true;
        bool usable_prefix = true;
        bool fill_lower_tail_max = false;
        bool fill_upper_tail_min = false;

        for (auto &col : index_meta.cols) {
            const Condition *eq = nullptr;
            const Condition *gt = nullptr;
            const Condition *ge = nullptr;
            const Condition *lt = nullptr;
            const Condition *le = nullptr;
            for (auto &cond : node->index_conditions) {
                if (!condition_on_index_col(cond, node->table, col.name)) {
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

        auto rids = ih->collect_rids(lower.data(), has_lower, lower_inclusive,
                                     upper.data(), has_upper, upper_inclusive);
        std::sort(rids.begin(), rids.end(), [](const Rid &lhs, const Rid &rhs) {
            if (lhs.page_no != rhs.page_no) {
                return lhs.page_no < rhs.page_no;
            }
            return lhs.slot_no < rhs.slot_no;
        });
        return rids;
    }

    std::vector<std::unique_ptr<RmRecord>> materialize_scan_rids(const std::shared_ptr<ExplainNode> &node,
                                                                 const std::vector<Rid> &rids) {
        std::vector<std::unique_ptr<RmRecord>> result;
        auto fh = sm_manager_->fhs_.at(node->real_table).get();
        for (auto &rid : rids) {
            node->rows++;
            result.push_back(fh->get_record(rid, nullptr));
        }
        return result;
    }

    std::vector<std::unique_ptr<RmRecord>> execute_index_probe(const std::shared_ptr<ExplainNode> &node,
                                                               const std::shared_ptr<ExplainNode> &scan_node,
                                                               const std::vector<Rid> &rids) {
        if (node == scan_node) {
            return materialize_scan_rids(node, rids);
        }
        if (node->kind == ExplainNode::Kind::Filter) {
            auto input = execute_index_probe(node->children[0], scan_node, rids);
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
            auto input = execute_index_probe(node->children[0], scan_node, rids);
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
        throw InternalError("Index probe requires a single scan path");
    }

    std::vector<std::unique_ptr<RmRecord>> execute(const std::shared_ptr<ExplainNode> &node) {
        if (node->kind == ExplainNode::Kind::Scan) {
            if (node->has_filter_index) {
                return materialize_scan_rids(node, collect_filter_index_rids(node));
            }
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
        auto probe = choose_index_probe(node->children[0], node->children[1], node->conditions);
        IxIndexHandle *lookup_index = nullptr;
        ColMeta left_key;
        if (probe.enabled) {
            probe.scan->use_lookup_index = true;
            probe.scan->lookup_index_col_names = probe.index_col_names;
            left_key = find_col_meta(node->children[0]->output_cols, probe.left_col);
            auto ix_name = sm_manager_->get_ix_manager()->get_index_name(probe.scan->real_table,
                                                                          probe.index_col_names);
            lookup_index = sm_manager_->ihs_.at(ix_name).get();
        }
        for (auto &left : left_rows) {
            std::vector<std::unique_ptr<RmRecord>> right_rows;
            if (probe.enabled) {
                std::vector<Rid> rids;
                lookup_index->get_value(left->data + left_key.offset, &rids, nullptr);
                right_rows = execute_index_probe(node->children[1], probe.scan, rids);
            } else {
                right_rows = execute(node->children[1]);
            }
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
            const auto &index_cols = node->use_lookup_index ? node->lookup_index_col_names
                                                            : node->filter_index_col_names;
            if (!index_cols.empty()) {
                os << "Scan(table=" << node->real_table << ", type=IndexScan, using_index=("
                   << join_list(index_cols) << "), rows=" << node->rows << ")\n";
            } else {
                os << "Scan(table=" << node->real_table << ", type=SeqScan, rows=" << node->rows << ")\n";
            }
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
            auto table_list = node_real_tables(node);
            std::sort(table_list.begin(), table_list.end());
            table_list.erase(std::unique(table_list.begin(), table_list.end()), table_list.end());
            os << "Join(tables=[" << join_list(table_list) << "], condition=["
               << join_list(sorted_condition_strings(node->conditions)) << "], rows=" << node->rows << ")\n";
        }
        for (auto &child : node->children) {
            format(child, depth + 1, os);
        }
    }
};
