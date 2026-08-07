#include "analyze.h"

std::shared_ptr<Query> Analyze::do_analyze(std::shared_ptr<ast::TreeNode> parse) {
    std::shared_ptr<Query> query = std::make_shared<Query>();
    current_query_ = query;
    auto explain = std::dynamic_pointer_cast<ast::ExplainAnalyze>(parse);
    std::shared_ptr<ast::TreeNode> analyzed_parse = explain ? std::static_pointer_cast<ast::TreeNode>(explain->select) : parse;
    if (auto x = std::dynamic_pointer_cast<ast::SelectStmt>(analyzed_parse)) {
        query->explain_analyze = explain != nullptr;
        if (x->tabs.size() == 1 && x->tabs[0].is_derived()) {
            analyze_union_select(x, query.get());
            query->parse = explain ? std::static_pointer_cast<ast::TreeNode>(explain) : std::move(parse);
            current_query_.reset();
            return query;
        }
        for (auto &tab_ref : x->tabs) {
            if (!sm_manager_->db_.is_table(tab_ref.tab_name)) {
                throw TableNotFoundError(tab_ref.tab_name);
            }
            std::string display = tab_ref.display_name();
            query->tables.push_back(display);
            query->alias_to_table[display] = tab_ref.tab_name;
            query->table_to_alias[tab_ref.tab_name] = display;
        }

        std::vector<ColMeta> all_cols;
        get_all_cols(query->tables, all_cols);

        bool select_star = x->select_items.size() == 1 && x->select_items[0]->expr == nullptr;
        query->has_group_by = !x->group_by_cols.empty();
        query->has_limit = x->has_limit;
        query->limit = x->limit;

        if (select_star) {
            for (auto &col : all_cols) {
                TabCol tab_col{.tab_name = col.tab_name, .col_name = col.name};
                query->cols.push_back(tab_col);
                SelectExprInfo item;
                item.col = tab_col;
                item.output_name = col.name;
                query->select_exprs.push_back(item);
                query->output_names.push_back(item.output_name);
            }
        } else {
            for (auto &item : x->select_items) {
                auto expr_info = convert_select_item(item, all_cols);
                query->has_aggregation = query->has_aggregation || expr_info.is_agg;
                query->select_exprs.push_back(expr_info);
                query->cols.push_back(expr_info.is_agg ? TabCol{.tab_name = "", .col_name = expr_info.output_name}
                                                       : expr_info.col);
                query->output_names.push_back(expr_info.output_name);
            }
        }

        for (auto &group_col : x->group_by_cols) {
            query->group_cols.push_back(check_column(all_cols, {.tab_name = group_col->tab_name,
                                                                .col_name = group_col->col_name}));
        }

        for (auto &order : x->orders) {
            OrderByInfo order_info;
            order_info.col = {.tab_name = order->col->tab_name, .col_name = order->col->col_name};
            if (!query->has_aggregation && !query->has_group_by) {
                order_info.col = check_column(all_cols, order_info.col);
            }
            order_info.is_desc = order->orderby_dir == ast::OrderBy_DESC;
            query->order_by.push_back(order_info);
        }

        for (auto &having_cond : x->having_conds) {
            query->having_conds.push_back(convert_agg_condition(having_cond, all_cols));
        }
        if (!query->having_conds.empty()) {
            query->has_aggregation = true;
        }

        if (query->has_group_by || query->has_aggregation) {
            for (auto &expr_info : query->select_exprs) {
                if (!expr_info.is_agg) {
                    bool found = false;
                    for (auto &group_col : query->group_cols) {
                        if (group_col.tab_name == expr_info.col.tab_name && group_col.col_name == expr_info.col.col_name) {
                            found = true;
                            break;
                        }
                    }
                    if (!found) {
                        throw RMDBError("Non-aggregate column is not in GROUP BY");
                    }
                }
            }
        }

        check_no_aggregate(x->conds);
        get_clause(x->conds, query->conds);
        check_clause(query->tables, query->conds);
    } else if (auto x = std::dynamic_pointer_cast<ast::UpdateStmt>(parse)) {
        if (!sm_manager_->db_.is_table(x->tab_name)) {
            throw TableNotFoundError(x->tab_name);
        }
        TabMeta &tab = sm_manager_->db_.get_table(x->tab_name);
        for (auto &sv_set_clause : x->set_clauses) {
            SetClause set_clause;
            set_clause.lhs = {.tab_name = x->tab_name, .col_name = sv_set_clause->col_name};
            auto col = tab.get_col(set_clause.lhs.col_name);
            if (sv_set_clause->rhs_col != nullptr) {
                set_clause.is_rhs_col = true;
                set_clause.rhs_col = {.tab_name = sv_set_clause->rhs_col->tab_name,
                                      .col_name = sv_set_clause->rhs_col->col_name};
                std::vector<ColMeta> all_cols;
                get_all_cols({x->tab_name}, all_cols);
                set_clause.rhs_col = check_column(all_cols, set_clause.rhs_col);
                auto rhs_col = tab.get_col(set_clause.rhs_col.col_name);
                if (rhs_col->type != col->type) {
                    throw IncompatibleTypeError(coltype2str(col->type), coltype2str(rhs_col->type));
                }
                set_clause.op = sv_set_clause->op;
                for (auto &sv_term : sv_set_clause->rhs_terms) {
                    Value term = convert_sv_value(sv_term.val);
                    if (col->type == TYPE_FLOAT && term.type == TYPE_INT) {
                        term.set_float(static_cast<float>(term.int_val));
                    }
                    if (term.type != col->type) {
                        throw IncompatibleTypeError(coltype2str(col->type), coltype2str(term.type));
                    }
                    set_clause.rhs_terms.push_back({sv_term.op, term});
                }
            }
            if (sv_set_clause->val != nullptr) {
                set_clause.rhs = convert_sv_value(sv_set_clause->val);
                if (col->type == TYPE_FLOAT && set_clause.rhs.type == TYPE_INT) {
                    set_clause.rhs.set_float(static_cast<float>(set_clause.rhs.int_val));
                }
                if (set_clause.rhs.type != col->type) {
                    throw IncompatibleTypeError(coltype2str(col->type), coltype2str(set_clause.rhs.type));
                }
                set_clause.rhs.init_raw(col->len);
            } else if (!set_clause.is_rhs_col) {
                throw RMDBError("UPDATE assignment requires value or column");
            }
            query->set_clauses.push_back(set_clause);
        }
        get_clause(x->conds, query->conds);
        check_clause({x->tab_name}, query->conds);
    } else if (auto x = std::dynamic_pointer_cast<ast::DeleteStmt>(parse)) {
        if (!sm_manager_->db_.is_table(x->tab_name)) {
            throw TableNotFoundError(x->tab_name);
        }
        get_clause(x->conds, query->conds);
        check_clause({x->tab_name}, query->conds);
    } else if (auto x = std::dynamic_pointer_cast<ast::InsertStmt>(parse)) {
        if (!sm_manager_->db_.is_table(x->tab_name)) {
            throw TableNotFoundError(x->tab_name);
        }
        for (auto &sv_val : x->vals) {
            query->values.push_back(convert_sv_value(sv_val));
        }
    } else if (auto x = std::dynamic_pointer_cast<ast::LoadStmt>(parse)) {
        if (!sm_manager_->db_.is_table(x->tab_name)) {
            throw TableNotFoundError(x->tab_name);
        }
    }
    query->parse = explain ? std::static_pointer_cast<ast::TreeNode>(explain) : std::move(parse);
    current_query_.reset();
    return query;
}

TabCol Analyze::check_column(const std::vector<ColMeta> &all_cols, TabCol target) {
    if (target.tab_name.empty()) {
        std::string tab_name;
        for (auto &col : all_cols) {
            if (col.name == target.col_name) {
                if (!tab_name.empty()) {
                    throw AmbiguousColumnError(target.col_name);
                }
                tab_name = col.tab_name;
            }
        }
        if (tab_name.empty()) {
            throw ColumnNotFoundError(target.col_name);
        }
        target.tab_name = tab_name;
    } else {
        auto pos = std::find_if(all_cols.begin(), all_cols.end(), [&](const ColMeta &col) {
            return col.tab_name == target.tab_name && col.name == target.col_name;
        });
        if (pos == all_cols.end()) {
            throw ColumnNotFoundError(target.tab_name + "." + target.col_name);
        }
    }
    return target;
}

void Analyze::get_all_cols(const std::vector<std::string> &tab_names, std::vector<ColMeta> &all_cols) {
    for (auto &sel_tab_name : tab_names) {
        std::string real_name = sel_tab_name;
        if (current_query_ != nullptr && current_query_->alias_to_table.count(sel_tab_name) > 0) {
            real_name = current_query_->alias_to_table.at(sel_tab_name);
        }
        const auto &sel_tab_cols = sm_manager_->db_.get_table(real_name).cols;
        for (auto col : sel_tab_cols) {
            col.tab_name = sel_tab_name;
            all_cols.push_back(col);
        }
    }
}

void Analyze::get_clause(const std::vector<std::shared_ptr<ast::BinaryExpr>> &sv_conds,
                         std::vector<Condition> &conds) {
    conds.clear();
    for (auto &expr : sv_conds) {
        Condition cond;
        auto lhs_col = std::dynamic_pointer_cast<ast::Col>(expr->lhs);
        cond.op = convert_sv_comp_op(expr->op);
        auto rhs_val = std::dynamic_pointer_cast<ast::Value>(expr->rhs);
        auto rhs_col = std::dynamic_pointer_cast<ast::Col>(expr->rhs);
        if (lhs_col != nullptr) {
            cond.lhs_col = {.tab_name = lhs_col->tab_name, .col_name = lhs_col->col_name};
            if (rhs_val != nullptr) {
                cond.is_rhs_val = true;
                cond.rhs_val = convert_sv_value(rhs_val);
            } else if (rhs_col != nullptr) {
                cond.is_rhs_val = false;
                cond.rhs_col = {.tab_name = rhs_col->tab_name, .col_name = rhs_col->col_name};
            } else {
                throw RMDBError("Condition must compare a column with a column or value");
            }
        } else if (auto lhs_val = std::dynamic_pointer_cast<ast::Value>(expr->lhs); lhs_val != nullptr && rhs_col != nullptr) {
            static const std::map<CompOp, CompOp> swap_op = {
                {OP_EQ, OP_EQ}, {OP_NE, OP_NE}, {OP_LT, OP_GT}, {OP_GT, OP_LT}, {OP_LE, OP_GE}, {OP_GE, OP_LE},
            };
            cond.lhs_col = {.tab_name = rhs_col->tab_name, .col_name = rhs_col->col_name};
            cond.op = swap_op.at(cond.op);
            cond.is_rhs_val = true;
            cond.rhs_val = convert_sv_value(lhs_val);
        } else {
            throw RMDBError("Condition must compare a column with a column or value");
        }
        conds.push_back(cond);
    }
}

void Analyze::check_clause(const std::vector<std::string> &tab_names, std::vector<Condition> &conds) {
    std::vector<ColMeta> all_cols;
    get_all_cols(tab_names, all_cols);
    for (auto &cond : conds) {
        cond.lhs_col = check_column(all_cols, cond.lhs_col);
        if (!cond.is_rhs_val) {
            cond.rhs_col = check_column(all_cols, cond.rhs_col);
        }

        std::string lhs_table = cond.lhs_col.tab_name;
        if (current_query_ != nullptr && current_query_->alias_to_table.count(lhs_table) > 0) {
            lhs_table = current_query_->alias_to_table.at(lhs_table);
        }
        TabMeta &lhs_tab = sm_manager_->db_.get_table(lhs_table);
        auto lhs_col = lhs_tab.get_col(cond.lhs_col.col_name);
        ColType lhs_type = lhs_col->type;
        ColType rhs_type;
        if (cond.is_rhs_val) {
            if (lhs_type == TYPE_FLOAT && cond.rhs_val.type == TYPE_INT) {
                int int_val = cond.rhs_val.int_val;
                cond.rhs_val.type = TYPE_FLOAT;
                cond.rhs_val.float_val = static_cast<float>(int_val);
            }
            cond.rhs_val.init_raw(lhs_col->len);
            rhs_type = cond.rhs_val.type;
        } else {
            std::string rhs_table = cond.rhs_col.tab_name;
            if (current_query_ != nullptr && current_query_->alias_to_table.count(rhs_table) > 0) {
                rhs_table = current_query_->alias_to_table.at(rhs_table);
            }
            TabMeta &rhs_tab = sm_manager_->db_.get_table(rhs_table);
            auto rhs_col = rhs_tab.get_col(cond.rhs_col.col_name);
            rhs_type = rhs_col->type;
        }
        if (lhs_type != rhs_type) {
            throw IncompatibleTypeError(coltype2str(lhs_type), coltype2str(rhs_type));
        }
    }
}

static AggregateType convert_agg_type(ast::AggType type) {
    switch (type) {
        case ast::AGG_COUNT:
            return AGG_COUNT;
        case ast::AGG_MAX:
            return AGG_MAX;
        case ast::AGG_MIN:
            return AGG_MIN;
        case ast::AGG_SUM:
            return AGG_SUM;
        case ast::AGG_AVG:
            return AGG_AVG;
    }
    throw InternalError("Unexpected aggregate type");
}

static std::string agg_default_name(AggregateType type, const TabCol &col, bool is_star, bool is_distinct) {
    switch (type) {
        case AGG_COUNT:
            if (is_star) {
                return "COUNT(*)";
            }
            return is_distinct ? "COUNT(DISTINCT " + col.col_name + ")" : "COUNT(" + col.col_name + ")";
        case AGG_MAX:
            return "MAX(" + col.col_name + ")";
        case AGG_MIN:
            return "MIN(" + col.col_name + ")";
        case AGG_SUM:
            return "SUM(" + col.col_name + ")";
        case AGG_AVG:
            return "AVG(" + col.col_name + ")";
    }
    return "";
}

SelectExprInfo Analyze::convert_select_item(const std::shared_ptr<ast::SelectItem> &item,
                                            const std::vector<ColMeta> &all_cols) {
    SelectExprInfo result;
    if (auto col = std::dynamic_pointer_cast<ast::Col>(item->expr)) {
        result.is_agg = false;
        result.col = check_column(all_cols, {.tab_name = col->tab_name, .col_name = col->col_name});
        result.output_name = item->alias.empty() ? result.col.col_name : item->alias;
        return result;
    }
    if (auto agg = std::dynamic_pointer_cast<ast::AggExpr>(item->expr)) {
        result.is_agg = true;
        result.agg = convert_agg_expr(agg, all_cols, item->alias);
        result.output_name = result.agg.alias;
        current_query_->aggregates.push_back(result.agg);
        return result;
    }
    throw InternalError("Unexpected select expression");
}

AggregateExprInfo Analyze::convert_agg_expr(const std::shared_ptr<ast::AggExpr> &agg,
                                            const std::vector<ColMeta> &all_cols,
                                            const std::string &alias) {
    AggregateExprInfo result;
    result.type = convert_agg_type(agg->type);
    result.is_star = agg->is_star;
    result.is_distinct = agg->is_distinct;
    if (result.is_star) {
        if (result.type != AGG_COUNT) {
            throw RMDBError("Only COUNT supports *");
        }
        if (result.is_distinct) {
            throw RMDBError("COUNT(DISTINCT *) is not supported");
        }
    } else {
        result.col = check_column(all_cols, {.tab_name = agg->col->tab_name, .col_name = agg->col->col_name});
        auto col = std::find_if(all_cols.begin(), all_cols.end(), [&](const ColMeta &meta) {
            return meta.tab_name == result.col.tab_name && meta.name == result.col.col_name;
        });
        if (col == all_cols.end()) {
            throw ColumnNotFoundError(result.col.col_name);
        }
        if ((result.type == AGG_SUM || result.type == AGG_AVG) && col->type == TYPE_STRING) {
            throw RMDBError("Aggregate function requires numeric column");
        }
    }
    result.alias = alias.empty() ? agg_default_name(result.type, result.col, result.is_star, result.is_distinct) : alias;
    return result;
}

AggregateOperand Analyze::convert_agg_operand(const std::shared_ptr<ast::Expr> &expr,
                                              const std::vector<ColMeta> &all_cols) {
    AggregateOperand result;
    if (auto val = std::dynamic_pointer_cast<ast::Value>(expr)) {
        result.is_value = true;
        result.value = convert_sv_value(val);
        return result;
    }
    if (auto col = std::dynamic_pointer_cast<ast::Col>(expr)) {
        result.col = check_column(all_cols, {.tab_name = col->tab_name, .col_name = col->col_name});
        return result;
    }
    if (auto agg = std::dynamic_pointer_cast<ast::AggExpr>(expr)) {
        result.is_agg = true;
        result.agg = convert_agg_expr(agg, all_cols, "");
        current_query_->aggregates.push_back(result.agg);
        return result;
    }
    throw InternalError("Unexpected condition expression");
}

AggregateCondition Analyze::convert_agg_condition(const std::shared_ptr<ast::BinaryExpr> &expr,
                                                  const std::vector<ColMeta> &all_cols) {
    AggregateCondition cond;
    cond.lhs = convert_agg_operand(expr->lhs, all_cols);
    cond.op = convert_sv_comp_op(expr->op);
    cond.rhs = convert_agg_operand(expr->rhs, all_cols);
    if (!cond.lhs.is_value && !cond.lhs.is_agg && !current_query_->has_group_by) {
        throw RMDBError("HAVING column must be grouped");
    }
    if (!cond.rhs.is_value && !cond.rhs.is_agg && !current_query_->has_group_by) {
        throw RMDBError("HAVING column must be grouped");
    }
    return cond;
}

void Analyze::check_no_aggregate(const std::vector<std::shared_ptr<ast::BinaryExpr>> &conds) {
    for (auto &cond : conds) {
        if (std::dynamic_pointer_cast<ast::AggExpr>(cond->lhs) ||
            std::dynamic_pointer_cast<ast::AggExpr>(cond->rhs)) {
            throw RMDBError("Aggregate function is not allowed in WHERE");
        }
    }
}

Value Analyze::convert_sv_value(const std::shared_ptr<ast::Value> &sv_val) {
    Value val;
    if (auto int_lit = std::dynamic_pointer_cast<ast::IntLit>(sv_val)) {
        val.set_int(int_lit->val);
    } else if (auto float_lit = std::dynamic_pointer_cast<ast::FloatLit>(sv_val)) {
        val.set_float(float_lit->val, float_lit->raw);
    } else if (auto str_lit = std::dynamic_pointer_cast<ast::StringLit>(sv_val)) {
        val.set_str(str_lit->val);
    } else {
        throw InternalError("Unexpected sv value type");
    }
    return val;
}

CompOp Analyze::convert_sv_comp_op(ast::SvCompOp op) {
    std::map<ast::SvCompOp, CompOp> m = {
        {ast::SV_OP_EQ, OP_EQ}, {ast::SV_OP_NE, OP_NE}, {ast::SV_OP_LT, OP_LT},
        {ast::SV_OP_GT, OP_GT}, {ast::SV_OP_LE, OP_LE}, {ast::SV_OP_GE, OP_GE},
    };
    return m.at(op);
}

static bool union_type_compatible(ColType lhs, ColType rhs) {
    if (lhs == rhs) {
        return true;
    }
    return (lhs == TYPE_INT && rhs == TYPE_FLOAT) || (lhs == TYPE_FLOAT && rhs == TYPE_INT);
}

std::vector<UnionOutputCol> Analyze::derive_union_schema(const std::vector<std::shared_ptr<Query>> &branches) {
    if (branches.size() < 2) {
        throw RMDBError("UNION requires at least two branches");
    }
    std::vector<std::vector<ColMeta>> branch_cols;
    branch_cols.reserve(branches.size());
    for (auto &branch : branches) {
        std::vector<ColMeta> all_cols;
        get_all_cols(branch->tables, all_cols);
        std::vector<ColMeta> cols;
        for (auto &sel_col : branch->cols) {
            auto pos = std::find_if(all_cols.begin(), all_cols.end(), [&](const ColMeta &col) {
                return col.tab_name == sel_col.tab_name && col.name == sel_col.col_name;
            });
            if (pos == all_cols.end()) {
                throw ColumnNotFoundError(sel_col.tab_name + "." + sel_col.col_name);
            }
            cols.push_back(*pos);
        }
        branch_cols.push_back(std::move(cols));
    }

    size_t col_count = branch_cols[0].size();
    for (auto &cols : branch_cols) {
        if (cols.size() != col_count) {
            throw RMDBError("UNION branch column count mismatch");
        }
    }

    std::vector<UnionOutputCol> schema;
    for (size_t i = 0; i < col_count; ++i) {
        UnionOutputCol out{.name = branch_cols[0][i].name,
                           .type = branch_cols[0][i].type,
                           .len = branch_cols[0][i].len};
        for (size_t b = 1; b < branch_cols.size(); ++b) {
            ColType rhs = branch_cols[b][i].type;
            if (!union_type_compatible(out.type, rhs)) {
                throw RMDBError("UNION branch column type mismatch");
            }
            if ((out.type == TYPE_INT && rhs == TYPE_FLOAT) || (out.type == TYPE_FLOAT && rhs == TYPE_INT)) {
                out.type = TYPE_FLOAT;
                out.len = sizeof(float);
            } else if (out.type == TYPE_STRING && rhs == TYPE_STRING) {
                out.len = std::max(out.len, branch_cols[b][i].len);
            }
        }
        schema.push_back(out);
    }
    return schema;
}

void Analyze::analyze_union_select(const std::shared_ptr<ast::SelectStmt> &select, Query *query) {
    if (select->tabs.size() != 1 || !select->tabs[0].is_derived()) {
        throw InternalError("Unexpected union select");
    }
    auto &ref = select->tabs[0];
    query->has_union = true;
    query->union_alias = ref.display_name();
    if (query->union_alias.empty()) {
        throw RMDBError("UNION derived table requires alias");
    }

    for (auto &branch_select : ref.derived_union->branches) {
        current_query_.reset();
        auto branch_query = do_analyze(std::static_pointer_cast<ast::TreeNode>(branch_select));
        query->union_branches.push_back(branch_query);
    }
    current_query_.reset();
    current_query_ = std::shared_ptr<Query>(query, [](Query *) {});
    query->union_output_cols = derive_union_schema(query->union_branches);

    bool select_star = select->select_items.size() == 1 && select->select_items[0]->expr == nullptr;
    if (!select_star) {
        throw RMDBError("Only SELECT * is supported over UNION derived table");
    }
    for (auto &out_col : query->union_output_cols) {
        query->cols.push_back({.tab_name = query->union_alias, .col_name = out_col.name});
        query->output_names.push_back(out_col.name);
    }

    if (!select->conds.empty() || !select->group_by_cols.empty() || !select->having_conds.empty()) {
        throw RMDBError("Unsupported clause over UNION derived table");
    }
    query->has_limit = select->has_limit;
    query->limit = select->limit;
    for (auto &order : select->orders) {
        OrderByInfo order_info;
        order_info.col = {.tab_name = query->union_alias, .col_name = order->col->col_name};
        bool found = false;
        for (auto &out_col : query->union_output_cols) {
            if (out_col.name == order_info.col.col_name) {
                found = true;
                break;
            }
        }
        if (!found) {
            throw ColumnNotFoundError(order_info.col.col_name);
        }
        order_info.is_desc = order->orderby_dir == ast::OrderBy_DESC;
        query->order_by.push_back(order_info);
    }
}
