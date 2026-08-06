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

#include <cassert>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "parser/parser.h"
#include "system/sm.h"
#include "common/common.h"

class Query{
    public:
    std::shared_ptr<ast::TreeNode> parse;
    // TODO jointree
    // where条件
    std::vector<Condition> conds;
    // 投影列
    std::vector<TabCol> cols;
    std::vector<SelectExprInfo> select_exprs;
    std::vector<std::string> output_names;
    std::vector<TabCol> group_cols;
    std::vector<AggregateExprInfo> aggregates;
    std::vector<AggregateCondition> having_conds;
    std::vector<OrderByInfo> order_by;
    bool has_aggregation = false;
    bool has_group_by = false;
    bool has_limit = false;
    int limit = -1;
    bool has_union = false;
    std::string union_alias;
    std::vector<std::shared_ptr<Query>> union_branches;
    std::vector<UnionOutputCol> union_output_cols;
    // 表名
    std::vector<std::string> tables;
    std::map<std::string, std::string> alias_to_table;
    std::map<std::string, std::string> table_to_alias;
    bool explain_analyze = false;
    // update 的set 值
    std::vector<SetClause> set_clauses;
    //insert 的values值
    std::vector<Value> values;

    Query(){}

};

class Analyze
{
private:
    SmManager *sm_manager_;
    std::shared_ptr<Query> current_query_;
public:
    Analyze(SmManager *sm_manager) : sm_manager_(sm_manager){}
    ~Analyze(){}

    std::shared_ptr<Query> do_analyze(std::shared_ptr<ast::TreeNode> root);

private:
    TabCol check_column(const std::vector<ColMeta> &all_cols, TabCol target);
    void get_all_cols(const std::vector<std::string> &tab_names, std::vector<ColMeta> &all_cols);
    void get_clause(const std::vector<std::shared_ptr<ast::BinaryExpr>> &sv_conds, std::vector<Condition> &conds);
    void check_clause(const std::vector<std::string> &tab_names, std::vector<Condition> &conds);
    SelectExprInfo convert_select_item(const std::shared_ptr<ast::SelectItem> &item,
                                       const std::vector<ColMeta> &all_cols);
    AggregateExprInfo convert_agg_expr(const std::shared_ptr<ast::AggExpr> &agg,
                                       const std::vector<ColMeta> &all_cols,
                                       const std::string &alias);
    AggregateCondition convert_agg_condition(const std::shared_ptr<ast::BinaryExpr> &expr,
                                             const std::vector<ColMeta> &all_cols);
    AggregateOperand convert_agg_operand(const std::shared_ptr<ast::Expr> &expr,
                                         const std::vector<ColMeta> &all_cols);
    void check_no_aggregate(const std::vector<std::shared_ptr<ast::BinaryExpr>> &conds);
    void analyze_union_select(const std::shared_ptr<ast::SelectStmt> &select, Query *query);
    std::vector<UnionOutputCol> derive_union_schema(const std::vector<std::shared_ptr<Query>> &branches);
    Value convert_sv_value(const std::shared_ptr<ast::Value> &sv_val);
    CompOp convert_sv_comp_op(ast::SvCompOp op);
};

