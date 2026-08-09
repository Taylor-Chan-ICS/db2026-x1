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

#include <vector>
#include <string>
#include <memory>

enum JoinType {
    INNER_JOIN, LEFT_JOIN, RIGHT_JOIN, FULL_JOIN
};
namespace ast {

struct BinaryExpr;
struct SelectStmt;
struct UnionStmt;

enum SvType {
    SV_TYPE_INT, SV_TYPE_FLOAT, SV_TYPE_STRING, SV_TYPE_BOOL
};

enum SvCompOp {
    SV_OP_EQ, SV_OP_NE, SV_OP_LT, SV_OP_GT, SV_OP_LE, SV_OP_GE
};

enum OrderByDir {
    OrderBy_DEFAULT,
    OrderBy_ASC,
    OrderBy_DESC
};

enum AggType {
    AGG_COUNT,
    AGG_MAX,
    AGG_MIN,
    AGG_SUM,
    AGG_AVG
};

enum SetKnobType {
    EnableNestLoop, EnableSortMerge, OutputFile
};

// Base class for tree nodes
struct TreeNode {
    virtual ~TreeNode() = default;  // enable polymorphism
};

struct Help : public TreeNode {
};

struct ShowTables : public TreeNode {
};

struct ShowIndex : public TreeNode {
    std::string tab_name;

    ShowIndex(std::string tab_name_) : tab_name(std::move(tab_name_)) {}
};

struct TxnBegin : public TreeNode {
};

struct TxnCommit : public TreeNode {
};

struct TxnAbort : public TreeNode {
};

struct TxnRollback : public TreeNode {
};

struct StaticCheckpoint : public TreeNode {
};

struct TypeLen : public TreeNode {
    SvType type;
    int len;

    TypeLen(SvType type_, int len_) : type(type_), len(len_) {}
};

struct Field : public TreeNode {
};

struct ColDef : public Field {
    std::string col_name;
    std::shared_ptr<TypeLen> type_len;

    ColDef(std::string col_name_, std::shared_ptr<TypeLen> type_len_) :
            col_name(std::move(col_name_)), type_len(std::move(type_len_)) {}
};

struct CreateTable : public TreeNode {
    std::string tab_name;
    std::vector<std::shared_ptr<Field>> fields;

    CreateTable(std::string tab_name_, std::vector<std::shared_ptr<Field>> fields_) :
            tab_name(std::move(tab_name_)), fields(std::move(fields_)) {}
};

struct DropTable : public TreeNode {
    std::string tab_name;

    DropTable(std::string tab_name_) : tab_name(std::move(tab_name_)) {}
};

struct DescTable : public TreeNode {
    std::string tab_name;

    DescTable(std::string tab_name_) : tab_name(std::move(tab_name_)) {}
};

struct CreateIndex : public TreeNode {
    std::string tab_name;
    std::vector<std::string> col_names;

    CreateIndex(std::string tab_name_, std::vector<std::string> col_names_) :
            tab_name(std::move(tab_name_)), col_names(std::move(col_names_)) {}
};

struct DropIndex : public TreeNode {
    std::string tab_name;
    std::vector<std::string> col_names;

    DropIndex(std::string tab_name_, std::vector<std::string> col_names_) :
            tab_name(std::move(tab_name_)), col_names(std::move(col_names_)) {}
};

struct UnionStmt : public TreeNode {
    std::vector<std::shared_ptr<SelectStmt>> branches;

    UnionStmt(std::vector<std::shared_ptr<SelectStmt>> branches_) :
            branches(std::move(branches_)) {}
};

struct TableRef {
    std::string tab_name;
    std::string alias;
    std::shared_ptr<UnionStmt> derived_union;

    std::string display_name() const { return alias.empty() ? tab_name : alias; }
    bool is_derived() const { return derived_union != nullptr; }
};

struct TableList {
    std::vector<TableRef> tabs;
    std::vector<std::shared_ptr<BinaryExpr>> join_conds;
};

struct Expr : public TreeNode {
};

struct Value : public Expr {
};

struct IntLit : public Value {
    int val;

    IntLit(int val_) : val(val_) {}
};

struct FloatLit : public Value {
    float val;
    std::string raw;

    FloatLit(float val_, std::string raw_ = "") : val(val_), raw(std::move(raw_)) {}
};

struct StringLit : public Value {
    std::string val;

    StringLit(std::string val_) : val(std::move(val_)) {}
};

struct BoolLit : public Value {
    bool val;

    BoolLit(bool val_) : val(val_) {}
};

struct Col : public Expr {
    std::string tab_name;
    std::string col_name;

    Col(std::string tab_name_, std::string col_name_) :
            tab_name(std::move(tab_name_)), col_name(std::move(col_name_)) {}
};

struct AggExpr : public Expr {
    AggType type;
    std::shared_ptr<Col> col;
    bool is_star;
    bool is_distinct;

    AggExpr(AggType type_, std::shared_ptr<Col> col_, bool is_star_, bool is_distinct_ = false) :
            type(type_), col(std::move(col_)), is_star(is_star_), is_distinct(is_distinct_) {}
};

struct SelectItem : public TreeNode {
    std::shared_ptr<Expr> expr;
    std::string alias;

    SelectItem(std::shared_ptr<Expr> expr_, std::string alias_) :
            expr(std::move(expr_)), alias(std::move(alias_)) {}
};

struct SetRhsTerm {
    char op;
    std::shared_ptr<Value> val;
};

struct SetClause : public TreeNode {
    std::string col_name;
    std::shared_ptr<Value> val;
    std::shared_ptr<Col> rhs_col;
    char op;
    std::vector<SetRhsTerm> rhs_terms;

    SetClause(std::string col_name_, std::shared_ptr<Value> val_) :
            col_name(std::move(col_name_)), val(std::move(val_)), op(0) {}

    SetClause(std::string col_name_, std::shared_ptr<Col> rhs_col_) :
            col_name(std::move(col_name_)), rhs_col(std::move(rhs_col_)), op(0) {}

    SetClause(std::string col_name_, std::shared_ptr<Col> rhs_col_, char op_, std::shared_ptr<Value> val_) :
            col_name(std::move(col_name_)), val(std::move(val_)), rhs_col(std::move(rhs_col_)), op(op_) {
        if (op_ != 0 && val != nullptr) {
            rhs_terms.push_back({op_, val});
        }
    }

    SetClause(std::string col_name_, std::shared_ptr<Col> rhs_col_, std::vector<SetRhsTerm> rhs_terms_) :
            col_name(std::move(col_name_)),
            val(rhs_terms_.empty() ? nullptr : rhs_terms_.front().val),
            rhs_col(std::move(rhs_col_)),
            op(rhs_terms_.empty() ? 0 : rhs_terms_.front().op),
            rhs_terms(std::move(rhs_terms_)) {}
};

struct BinaryExpr : public TreeNode {
    std::shared_ptr<Expr> lhs;
    SvCompOp op;
    std::shared_ptr<Expr> rhs;

    BinaryExpr(std::shared_ptr<Expr> lhs_, SvCompOp op_, std::shared_ptr<Expr> rhs_) :
            lhs(std::move(lhs_)), op(op_), rhs(std::move(rhs_)) {}
};

struct OrderBy : public TreeNode
{
    std::shared_ptr<Col> col;
    OrderByDir orderby_dir;
    OrderBy(std::shared_ptr<Col> col_, OrderByDir orderby_dir_) :
       col(std::move(col_)), orderby_dir(std::move(orderby_dir_)) {}
};

struct InsertStmt : public TreeNode {
    std::string tab_name;
    std::vector<std::shared_ptr<Value>> vals;

    InsertStmt(std::string tab_name_, std::vector<std::shared_ptr<Value>> vals_) :
            tab_name(std::move(tab_name_)), vals(std::move(vals_)) {}
};

struct DeleteStmt : public TreeNode {
    std::string tab_name;
    std::vector<std::shared_ptr<BinaryExpr>> conds;

    DeleteStmt(std::string tab_name_, std::vector<std::shared_ptr<BinaryExpr>> conds_) :
            tab_name(std::move(tab_name_)), conds(std::move(conds_)) {}
};

struct UpdateStmt : public TreeNode {
    std::string tab_name;
    std::vector<std::shared_ptr<SetClause>> set_clauses;
    std::vector<std::shared_ptr<BinaryExpr>> conds;

    UpdateStmt(std::string tab_name_,
               std::vector<std::shared_ptr<SetClause>> set_clauses_,
               std::vector<std::shared_ptr<BinaryExpr>> conds_) :
            tab_name(std::move(tab_name_)), set_clauses(std::move(set_clauses_)), conds(std::move(conds_)) {}
};

struct JoinExpr : public TreeNode {
    std::string left;
    std::string right;
    std::vector<std::shared_ptr<BinaryExpr>> conds;
    JoinType type;

    JoinExpr(std::string left_, std::string right_,
               std::vector<std::shared_ptr<BinaryExpr>> conds_, JoinType type_) :
            left(std::move(left_)), right(std::move(right_)), conds(std::move(conds_)), type(type_) {}
};

struct SelectStmt : public TreeNode {
    std::vector<std::shared_ptr<SelectItem>> select_items;
    std::vector<TableRef> tabs;
    std::vector<std::shared_ptr<BinaryExpr>> conds;
    std::vector<std::shared_ptr<Col>> group_by_cols;
    std::vector<std::shared_ptr<BinaryExpr>> having_conds;
    std::vector<std::shared_ptr<JoinExpr>> jointree;


    bool has_sort;
    std::vector<std::shared_ptr<OrderBy>> orders;
    int limit;
    bool has_limit;


    SelectStmt(std::vector<std::shared_ptr<SelectItem>> select_items_,
               std::vector<TableRef> tabs_,
               std::vector<std::shared_ptr<BinaryExpr>> conds_,
               std::vector<std::shared_ptr<Col>> group_by_cols_,
               std::vector<std::shared_ptr<BinaryExpr>> having_conds_,
               std::vector<std::shared_ptr<OrderBy>> orders_,
               int limit_,
               bool has_limit_) :
            select_items(std::move(select_items_)), tabs(std::move(tabs_)), conds(std::move(conds_)),
            group_by_cols(std::move(group_by_cols_)), having_conds(std::move(having_conds_)),
            orders(std::move(orders_)), limit(limit_), has_limit(has_limit_) {
                has_sort = !orders.empty();
            }
};

struct LoadStmt : public TreeNode {
    std::string file_name;
    std::string tab_name;

    LoadStmt(std::string file_name_, std::string tab_name_) :
            file_name(std::move(file_name_)), tab_name(std::move(tab_name_)) {}
};

struct ExplainAnalyze : public TreeNode {
    std::shared_ptr<SelectStmt> select;

    ExplainAnalyze(std::shared_ptr<SelectStmt> select_) : select(std::move(select_)) {}
};

// set enable_nestloop
struct SetStmt : public TreeNode {
    SetKnobType set_knob_type_;
    bool bool_val_;

    SetStmt(SetKnobType &type, bool bool_value) : 
        set_knob_type_(type), bool_val_(bool_value) { }
};

// Semantic value
struct SemValue {
    int sv_int;
    float sv_float;
    std::string sv_str;
    bool sv_bool;
    OrderByDir sv_orderby_dir;
    AggType sv_agg_type;
    std::vector<std::string> sv_strs;
    TableRef sv_table_ref;
    TableList sv_table_list;

    std::shared_ptr<TreeNode> sv_node;

    SvCompOp sv_comp_op;

    std::shared_ptr<TypeLen> sv_type_len;

    std::shared_ptr<Field> sv_field;
    std::vector<std::shared_ptr<Field>> sv_fields;

    std::shared_ptr<Expr> sv_expr;
    std::vector<std::shared_ptr<Expr>> sv_exprs;

    std::shared_ptr<Value> sv_val;
    std::vector<std::shared_ptr<Value>> sv_vals;

    std::shared_ptr<Col> sv_col;
    std::vector<std::shared_ptr<Col>> sv_cols;
    std::shared_ptr<SelectItem> sv_select_item;
    std::vector<std::shared_ptr<SelectItem>> sv_select_items;

    std::shared_ptr<SetClause> sv_set_clause;
    std::vector<std::shared_ptr<SetClause>> sv_set_clauses;
    std::vector<SetRhsTerm> sv_set_terms;

    std::shared_ptr<BinaryExpr> sv_cond;
    std::vector<std::shared_ptr<BinaryExpr>> sv_conds;

    std::shared_ptr<OrderBy> sv_orderby;
    std::vector<std::shared_ptr<OrderBy>> sv_orderbys;
    std::shared_ptr<UnionStmt> sv_union;
    std::vector<std::shared_ptr<SelectStmt>> sv_select_stmts;

    SetKnobType sv_setKnobType;
};

struct SetTransactionIsolation : public TreeNode {
    bool serializable;

    SetTransactionIsolation(bool serializable_) : serializable(serializable_) {}
};

extern std::shared_ptr<ast::TreeNode> parse_tree;

}

#define YYSTYPE ast::SemValue
