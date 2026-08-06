%{
#include "ast.h"
#include "yacc.tab.h"
#include <iostream>
#include <memory>

int yylex(YYSTYPE *yylval, YYLTYPE *yylloc);

void yyerror(YYLTYPE *locp, const char* s) {
    std::cerr << "Parser Error at line " << locp->first_line << " column " << locp->first_column << ": " << s << std::endl;
}

using namespace ast;
%}

// request a pure (reentrant) parser
%define api.pure full
// enable location in error handler
%locations
// enable verbose syntax error message
%define parse.error verbose

// keywords
%token SHOW TABLES CREATE TABLE DROP DESC INSERT INTO VALUES DELETE FROM AS COUNT DISTINCT MAX MIN SUM AVG GROUP HAVING LIMIT UNION ASC ORDER BY STATIC_CHECKPOINT LOAD OUTPUT_FILE
WHERE UPDATE SET SELECT INT CHAR FLOAT INDEX AND JOIN ON EXPLAIN ANALYZE EXIT HELP TXN_BEGIN TXN_COMMIT TXN_ABORT TXN_ROLLBACK ORDER_BY ENABLE_NESTLOOP ENABLE_SORTMERGE
TRANSACTION ISOLATION LEVEL SNAPSHOT SERIALIZABLE
// non-keywords
%token LEQ NEQ GEQ T_EOF

// type-specific tokens
%token <sv_str> IDENTIFIER VALUE_STRING PATH
%token <sv_int> VALUE_INT
%token <sv_float> VALUE_FLOAT
%token <sv_bool> VALUE_BOOL

// specify types for non-terminal symbol
%type <sv_node> stmt dbStmt ddl dml txnStmt setStmt selectStmt simpleSelectStmt
%type <sv_field> field
%type <sv_fields> fieldList
%type <sv_type_len> type
%type <sv_comp_op> op
%type <sv_expr> expr aggExpr select_expr
%type <sv_int> opt_limit_clause
%type <sv_val> value
%type <sv_vals> valueList
%type <sv_str> tbName colName
%type <sv_strs> colNameList
%type <sv_table_ref> tableRef
%type <sv_table_list> tableList
%type <sv_col> col
%type <sv_cols> opt_group_clause group_clause
%type <sv_select_item> select_item
%type <sv_select_items> select_list
%type <sv_set_clause> setClause
%type <sv_set_clauses> setClauses
%type <sv_cond> condition
%type <sv_conds> whereClause optWhereClause opt_having_clause having_clause
%type <sv_orderby>  order_clause
%type <sv_orderbys> order_clauses opt_order_clause
%type <sv_orderby_dir> opt_asc_desc
%type <sv_setKnobType> set_knob_type
%type <sv_union> union_stmt
%type <sv_select_stmts> union_branches

%%
start:
        stmt ';'
    {
        parse_tree = $1;
        YYACCEPT;
    }
    |   SET OUTPUT_FILE VALUE_BOOL
    {
        ast::SetKnobType type = ast::SetKnobType::OutputFile;
        parse_tree = std::make_shared<SetStmt>(type, $3);
        YYACCEPT;
    }
    |   HELP
    {
        parse_tree = std::make_shared<Help>();
        YYACCEPT;
    }
    |   EXIT
    {
        parse_tree = nullptr;
        YYACCEPT;
    }
    |   T_EOF
    {
        parse_tree = nullptr;
        YYACCEPT;
    }
    ;

stmt:
        dbStmt
    |   ddl
    |   dml
    |   txnStmt
    |   setStmt
    ;

txnStmt:
        TXN_BEGIN
    {
        $$ = std::make_shared<TxnBegin>();
    }
    |   TXN_COMMIT
    {
        $$ = std::make_shared<TxnCommit>();
    }
    |   TXN_ABORT
    {
        $$ = std::make_shared<TxnAbort>();
    }
    | TXN_ROLLBACK
    {
        $$ = std::make_shared<TxnRollback>();
    }
    ;

dbStmt:
        SHOW TABLES
    {
        $$ = std::make_shared<ShowTables>();
    }
    |   SHOW INDEX FROM tbName
    {
        $$ = std::make_shared<ShowIndex>($4);
    }
    ;

setStmt:
        SET set_knob_type '=' VALUE_BOOL
    {
        $$ = std::make_shared<SetStmt>($2, $4);
    }
    |   SET OUTPUT_FILE VALUE_BOOL
    {
        ast::SetKnobType type = ast::SetKnobType::OutputFile;
        $$ = std::make_shared<SetStmt>(type, $3);
    }
    |   SET TRANSACTION ISOLATION LEVEL SNAPSHOT ISOLATION
    {
        $$ = std::make_shared<SetTransactionIsolation>(false);
    }
    |   SET TRANSACTION ISOLATION LEVEL SERIALIZABLE
    {
        $$ = std::make_shared<SetTransactionIsolation>(true);
    }
    ;

ddl:
        CREATE TABLE tbName '(' fieldList ')'
    {
        $$ = std::make_shared<CreateTable>($3, $5);
    }
    |   DROP TABLE tbName
    {
        $$ = std::make_shared<DropTable>($3);
    }
    |   DESC tbName
    {
        $$ = std::make_shared<DescTable>($2);
    }
    |   CREATE INDEX tbName '(' colNameList ')'
    {
        $$ = std::make_shared<CreateIndex>($3, $5);
    }
    |   CREATE STATIC_CHECKPOINT
    {
        $$ = std::make_shared<StaticCheckpoint>();
    }
    |   DROP INDEX tbName '(' colNameList ')'
    {
        $$ = std::make_shared<DropIndex>($3, $5);
    }
    ;

dml:
        INSERT INTO tbName VALUES '(' valueList ')'
    {
        $$ = std::make_shared<InsertStmt>($3, $6);
    }
    |   LOAD PATH INTO tbName
    {
        $$ = std::make_shared<LoadStmt>($2, $4);
    }
    |   DELETE FROM tbName optWhereClause
    {
        $$ = std::make_shared<DeleteStmt>($3, $4);
    }
    |   UPDATE tbName SET setClauses optWhereClause
    {
        $$ = std::make_shared<UpdateStmt>($2, $4, $5);
    }
    |   selectStmt
    ;

selectStmt:
        simpleSelectStmt
    |   SELECT select_list FROM '(' union_stmt ')' AS tbName optWhereClause opt_group_clause opt_having_clause opt_order_clause opt_limit_clause
    {
        TableRef ref{.tab_name = "", .alias = $8, .derived_union = $5};
        $$ = std::make_shared<SelectStmt>($2, std::vector<TableRef>{ref}, $9, $10, $11, $12, $13, $13 >= 0);
    }
    |   SELECT select_list FROM '(' union_stmt ')' tbName optWhereClause opt_group_clause opt_having_clause opt_order_clause opt_limit_clause
    {
        TableRef ref{.tab_name = "", .alias = $7, .derived_union = $5};
        $$ = std::make_shared<SelectStmt>($2, std::vector<TableRef>{ref}, $8, $9, $10, $11, $12, $12 >= 0);
    }
    |   EXPLAIN ANALYZE simpleSelectStmt
    {
        $$ = std::make_shared<ExplainAnalyze>(std::dynamic_pointer_cast<SelectStmt>($3));
    }
    ;

simpleSelectStmt:
        SELECT select_list FROM tableList optWhereClause opt_group_clause opt_having_clause opt_order_clause opt_limit_clause
    {
        auto conds = $4.join_conds;
        conds.insert(conds.end(), $5.begin(), $5.end());
        $$ = std::make_shared<SelectStmt>($2, $4.tabs, conds, $6, $7, $8, $9, $9 >= 0);
    }
    ;

union_stmt:
        union_branches
    {
        $$ = std::make_shared<UnionStmt>($1);
    }
    ;

union_branches:
        simpleSelectStmt UNION simpleSelectStmt
    {
        $$ = std::vector<std::shared_ptr<SelectStmt>>{
            std::dynamic_pointer_cast<SelectStmt>($1),
            std::dynamic_pointer_cast<SelectStmt>($3)
        };
    }
    |   union_branches UNION simpleSelectStmt
    {
        $$ = $1;
        $$.push_back(std::dynamic_pointer_cast<SelectStmt>($3));
    }
    ;

fieldList:
        field
    {
        $$ = std::vector<std::shared_ptr<Field>>{$1};
    }
    |   fieldList ',' field
    {
        $$ = $1;
        $$.push_back($3);
    }
    ;

colNameList:
        colName
    {
        $$ = std::vector<std::string>{$1};
    }
    | colNameList ',' colName
    {
        $$ = $1;
        $$.push_back($3);
    }
    ;

field:
        colName type
    {
        $$ = std::make_shared<ColDef>($1, $2);
    }
    ;

type:
        INT
    {
        $$ = std::make_shared<TypeLen>(SV_TYPE_INT, sizeof(int));
    }
    |   CHAR '(' VALUE_INT ')'
    {
        $$ = std::make_shared<TypeLen>(SV_TYPE_STRING, $3);
    }
    |   FLOAT
    {
        $$ = std::make_shared<TypeLen>(SV_TYPE_FLOAT, sizeof(float));
    }
    ;

valueList:
        value
    {
        $$ = std::vector<std::shared_ptr<Value>>{$1};
    }
    |   valueList ',' value
    {
        $$ = $1;
        $$.push_back($3);
    }
    ;

value:
        VALUE_INT
    {
        $$ = std::make_shared<IntLit>($1);
    }
    |   VALUE_FLOAT
    {
        $$ = std::make_shared<FloatLit>($1, $<sv_str>1);
    }
    |   VALUE_STRING
    {
        $$ = std::make_shared<StringLit>($1);
    }
    |   VALUE_BOOL
    {
        $$ = std::make_shared<BoolLit>($1);
    }
    ;

condition:
        expr op expr
    {
        $$ = std::make_shared<BinaryExpr>($1, $2, $3);
    }
    ;

optWhereClause:
        /* epsilon */ { $$ = {}; }
    |   WHERE whereClause
    {
        $$ = $2;
    }
    ;

whereClause:
        condition 
    {
        $$ = std::vector<std::shared_ptr<BinaryExpr>>{$1};
    }
    |   whereClause AND condition
    {
        $$ = $1;
        $$.push_back($3);
    }
    ;

col:
        tbName '.' colName
    {
        $$ = std::make_shared<Col>($1, $3);
    }
    |   colName
    {
        $$ = std::make_shared<Col>("", $1);
    }
    ;

op:
        '='
    {
        $$ = SV_OP_EQ;
    }
    |   '<'
    {
        $$ = SV_OP_LT;
    }
    |   '>'
    {
        $$ = SV_OP_GT;
    }
    |   NEQ
    {
        $$ = SV_OP_NE;
    }
    |   LEQ
    {
        $$ = SV_OP_LE;
    }
    |   GEQ
    {
        $$ = SV_OP_GE;
    }
    ;

expr:
        value
    {
        $$ = std::static_pointer_cast<Expr>($1);
    }
    |   col
    {
        $$ = std::static_pointer_cast<Expr>($1);
    }
    |   aggExpr
    ;

aggExpr:
        COUNT '(' col ')'
    {
        $$ = std::make_shared<AggExpr>(AGG_COUNT, $3, false);
    }
    |   COUNT '(' DISTINCT col ')'
    {
        $$ = std::make_shared<AggExpr>(AGG_COUNT, $4, false, true);
    }
    |   COUNT '(' DISTINCT '(' col ')' ')'
    {
        $$ = std::make_shared<AggExpr>(AGG_COUNT, $5, false, true);
    }
    |   MAX '(' col ')'
    {
        $$ = std::make_shared<AggExpr>(AGG_MAX, $3, false);
    }
    |   MIN '(' col ')'
    {
        $$ = std::make_shared<AggExpr>(AGG_MIN, $3, false);
    }
    |   SUM '(' col ')'
    {
        $$ = std::make_shared<AggExpr>(AGG_SUM, $3, false);
    }
    |   AVG '(' col ')'
    {
        $$ = std::make_shared<AggExpr>(AGG_AVG, $3, false);
    }
    |   COUNT '(' '*' ')'
    {
        $$ = std::make_shared<AggExpr>(AGG_COUNT, nullptr, true);
    }
    ;

setClauses:
        setClause
    {
        $$ = std::vector<std::shared_ptr<SetClause>>{$1};
    }
    |   setClauses ',' setClause
    {
        $$ = $1;
        $$.push_back($3);
    }
    ;

setClause:
        colName '=' value
    {
        $$ = std::make_shared<SetClause>($1, $3);
    }
    |   colName '=' col
    {
        $$ = std::make_shared<SetClause>($1, $3);
    }
    |   colName '=' col '+' value
    {
        $$ = std::make_shared<SetClause>($1, $3, '+', $5);
    }
    |   colName '=' col VALUE_INT
    {
        auto delta = std::make_shared<IntLit>($4);
        char op = delta->val < 0 ? '-' : '+';
        if (delta->val < 0) {
            delta->val = -delta->val;
        }
        $$ = std::make_shared<SetClause>($1, $3, op, delta);
    }
    |   colName '=' col VALUE_FLOAT
    {
        auto delta = std::make_shared<FloatLit>($4, $<sv_str>4);
        char op = delta->val < 0 ? '-' : '+';
        if (delta->val < 0) {
            delta->val = -delta->val;
        }
        $$ = std::make_shared<SetClause>($1, $3, op, delta);
    }
    |   colName '=' col '-' value
    {
        $$ = std::make_shared<SetClause>($1, $3, '-', $5);
    }
    ;

select_list:
        select_item
    {
        $$ = std::vector<std::shared_ptr<SelectItem>>{$1};
    }
    |   select_list ',' select_item
    {
        $$ = $1;
        $$.push_back($3);
    }
    ;

select_item:
        select_expr
    {
        $$ = std::make_shared<SelectItem>($1, "");
    }
    |   select_expr AS colName
    {
        $$ = std::make_shared<SelectItem>($1, $3);
    }
    |   select_expr colName
    {
        $$ = std::make_shared<SelectItem>($1, $2);
    }
    ;

select_expr:
        '*'
    {
        $$ = nullptr;
    }
    |   col
    {
        $$ = std::static_pointer_cast<Expr>($1);
    }
    |   aggExpr
    ;

tableList:
        tableRef
    {
        $$.tabs = std::vector<TableRef>{$1};
    }
    |   tableList ',' tableRef
    {
        $$ = $1;
        $$.tabs.push_back($3);
    }
    |   tableList JOIN tableRef ON whereClause
    {
        $$ = $1;
        $$.tabs.push_back($3);
        $$.join_conds.insert($$.join_conds.end(), $5.begin(), $5.end());
    }
    |   tableList JOIN tableRef
    {
        $$ = $1;
        $$.tabs.push_back($3);
    }
    ;

tableRef:
        tbName
    {
        $$ = {.tab_name = $1, .alias = ""};
    }
    |   tbName IDENTIFIER
    {
        $$ = {.tab_name = $1, .alias = $2};
    }
    |   tbName AS IDENTIFIER
    {
        $$ = {.tab_name = $1, .alias = $3};
    }
    ;

opt_order_clause:
    ORDER BY order_clauses
    {
        $$ = $3;
    }
    |   /* epsilon */ { $$ = {}; }
    ;

order_clauses:
      order_clause
    {
        $$ = std::vector<std::shared_ptr<OrderBy>>{$1};
    }
    | order_clauses ',' order_clause
    {
        $$ = $1;
        $$.push_back($3);
    }
    ;

order_clause:
      col  opt_asc_desc 
    { 
        $$ = std::make_shared<OrderBy>($1, $2);
    }
    ;   

opt_asc_desc:
    ASC          { $$ = OrderBy_ASC;     }
    |  DESC      { $$ = OrderBy_DESC;    }
    |       { $$ = OrderBy_DEFAULT; }
    ;

opt_group_clause:
    GROUP BY group_clause
    {
        $$ = $3;
    }
    |   /* epsilon */ { $$ = {}; }
    ;

group_clause:
      col
    {
        $$ = std::vector<std::shared_ptr<Col>>{$1};
    }
    | group_clause ',' col
    {
        $$ = $1;
        $$.push_back($3);
    }
    ;

opt_having_clause:
    HAVING having_clause
    {
        $$ = $2;
    }
    |   /* epsilon */ { $$ = {}; }
    ;

having_clause:
      condition
    {
        $$ = std::vector<std::shared_ptr<BinaryExpr>>{$1};
    }
    | having_clause AND condition
    {
        $$ = $1;
        $$.push_back($3);
    }
    ;

opt_limit_clause:
    LIMIT VALUE_INT
    {
        $$ = $2;
    }
    |   /* epsilon */ { $$ = -1; }
    ;

set_knob_type:
    ENABLE_NESTLOOP { $$ = EnableNestLoop; }
    |   ENABLE_SORTMERGE { $$ = EnableSortMerge; }
    ;

tbName: IDENTIFIER;

colName: IDENTIFIER;
%%
