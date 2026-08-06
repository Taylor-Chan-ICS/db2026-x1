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

#include <cerrno>
#include <cstring>
#include <string>
#include "optimizer/plan.h"
#include "execution/executor_abstract.h"
#include "execution/executor_nestedloop_join.h"
#include "execution/executor_index_nestedloop_join.h"
#include "execution/executor_projection.h"
#include "execution/executor_seq_scan.h"
#include "execution/executor_index_scan.h"
#include "execution/executor_update.h"
#include "execution/executor_insert.h"
#include "execution/executor_delete.h"
#include "execution/executor_aggregate.h"
#include "execution/executor_union.h"
#include "execution/execution_sort.h"
#include "transaction/transaction_manager.h"
#include "common/common.h"

typedef enum portalTag{
    PORTAL_Invalid_Query = 0,
    PORTAL_ONE_SELECT,
    PORTAL_DML_WITHOUT_SELECT,
    PORTAL_MULTI_QUERY,
    PORTAL_CMD_UTILITY,
    PORTAL_EXPLAIN_ANALYZE
} portalTag;


struct PortalStmt {
    portalTag tag;
    
    std::vector<TabCol> sel_cols;
    std::unique_ptr<AbstractExecutor> root;
    std::shared_ptr<Plan> plan;
    
    PortalStmt(portalTag tag_, std::vector<TabCol> sel_cols_, std::unique_ptr<AbstractExecutor> root_, std::shared_ptr<Plan> plan_) :
            tag(tag_), sel_cols(std::move(sel_cols_)), root(std::move(root_)), plan(std::move(plan_)) {}
};

class Portal
{
   private:
    SmManager *sm_manager_;
    TransactionManager *txn_manager_ = nullptr;
    

   public:
    Portal(SmManager *sm_manager) : sm_manager_(sm_manager){}
    void set_txn_manager(TransactionManager *txn_manager) { txn_manager_ = txn_manager; }
    ~Portal(){}

    // 将查询执行计划转换成对应的算子树
    std::shared_ptr<PortalStmt> start(std::shared_ptr<Plan> plan, Context *context)
    {
        // 这里可以将select进行拆分，例如：一个select，带有return的select等
        if (auto x = std::dynamic_pointer_cast<OtherPlan>(plan)) {
            return std::make_shared<PortalStmt>(PORTAL_CMD_UTILITY, std::vector<TabCol>(), std::unique_ptr<AbstractExecutor>(),plan);
        } else if(auto x = std::dynamic_pointer_cast<SetKnobPlan>(plan)) {
            return std::make_shared<PortalStmt>(PORTAL_CMD_UTILITY, std::vector<TabCol>(), std::unique_ptr<AbstractExecutor>(), plan);
        } else if(auto x = std::dynamic_pointer_cast<SetIsolationPlan>(plan)) {
            return std::make_shared<PortalStmt>(PORTAL_CMD_UTILITY, std::vector<TabCol>(), std::unique_ptr<AbstractExecutor>(), plan);
        } else if (auto x = std::dynamic_pointer_cast<LoadPlan>(plan)) {
            return std::make_shared<PortalStmt>(PORTAL_CMD_UTILITY, std::vector<TabCol>(), std::unique_ptr<AbstractExecutor>(), plan);
        } else if (auto x = std::dynamic_pointer_cast<ExplainAnalyzePlan>(plan)) {
            return std::make_shared<PortalStmt>(PORTAL_EXPLAIN_ANALYZE, std::vector<TabCol>(), std::unique_ptr<AbstractExecutor>(), plan);
        } else if (auto x = std::dynamic_pointer_cast<DDLPlan>(plan)) {
            return std::make_shared<PortalStmt>(PORTAL_MULTI_QUERY, std::vector<TabCol>(), std::unique_ptr<AbstractExecutor>(),plan);
        } else if (auto x = std::dynamic_pointer_cast<DMLPlan>(plan)) {
            switch(x->tag) {
                case T_select:
                {
                    std::unique_ptr<AbstractExecutor> root= convert_plan_executor(x->subplan_, context);
                    return std::make_shared<PortalStmt>(PORTAL_ONE_SELECT, output_cols_from_plan(x->subplan_),
                                                        std::move(root), plan);
                }
                    
                case T_Update:
                {
                    std::unique_ptr<AbstractExecutor> scan= convert_plan_executor(x->subplan_, context);
                    std::vector<Rid> rids;
                    for (scan->beginTuple(); !scan->is_end(); scan->nextTuple()) {
                        rids.push_back(scan->rid());
                    }
                    std::unique_ptr<AbstractExecutor> root =std::make_unique<UpdateExecutor>(sm_manager_, txn_manager_,
                                                            x->tab_name_, x->set_clauses_, x->conds_, rids, context);
                    return std::make_shared<PortalStmt>(PORTAL_DML_WITHOUT_SELECT, std::vector<TabCol>(), std::move(root), plan);
                }
                case T_Delete:
                {
                    std::unique_ptr<AbstractExecutor> scan= convert_plan_executor(x->subplan_, context);
                    std::vector<Rid> rids;
                    for (scan->beginTuple(); !scan->is_end(); scan->nextTuple()) {
                        rids.push_back(scan->rid());
                    }

                    std::unique_ptr<AbstractExecutor> root =
                        std::make_unique<DeleteExecutor>(sm_manager_, txn_manager_, x->tab_name_, x->conds_, rids, context);

                    return std::make_shared<PortalStmt>(PORTAL_DML_WITHOUT_SELECT, std::vector<TabCol>(), std::move(root), plan);
                }

                case T_Insert:
                {
                    std::unique_ptr<AbstractExecutor> root =
                            std::make_unique<InsertExecutor>(sm_manager_, txn_manager_, x->tab_name_, x->values_, context);
            
                    return std::make_shared<PortalStmt>(PORTAL_DML_WITHOUT_SELECT, std::vector<TabCol>(), std::move(root), plan);
                }


                default:
                    throw InternalError("Unexpected field type");
                    break;
            }
        } else {
            throw InternalError("Unexpected field type");
        }
        return nullptr;
    }

    // 遍历算子树并执行算子生成执行结果
    void run(std::shared_ptr<PortalStmt> portal, QlManager* ql, txn_id_t *txn_id, Context *context){
        switch(portal->tag) {
            case PORTAL_ONE_SELECT:
            {
                ql->select_from(std::move(portal->root), std::move(portal->sel_cols), context);
                break;
            }

            case PORTAL_DML_WITHOUT_SELECT:
            {
                ql->run_dml(std::move(portal->root));
                break;
            }
            case PORTAL_MULTI_QUERY:
            {
                ql->run_mutli_query(portal->plan, context);
                break;
            }
            case PORTAL_CMD_UTILITY:
            {
                ql->run_cmd_utility(portal->plan, txn_id, context);
                break;
            }
            case PORTAL_EXPLAIN_ANALYZE:
            {
                ql->explain_analyze(portal->plan, context);
                break;
            }
            default:
            {
                throw InternalError("Unexpected field type");
            }
        }
    }

    // 清空资源
    void drop(){}


    std::unique_ptr<AbstractExecutor> convert_plan_executor(std::shared_ptr<Plan> plan, Context *context)
    {
        if(auto x = std::dynamic_pointer_cast<ProjectionPlan>(plan)){
            return std::make_unique<ProjectionExecutor>(convert_plan_executor(x->subplan_, context),
                                                        x->sel_cols_, x->output_names_);
        } else if(auto x = std::dynamic_pointer_cast<ScanPlan>(plan)) {
            if(x->tag == T_SeqScan) {
                return std::make_unique<SeqScanExecutor>(sm_manager_, txn_manager_, x->tab_name_, x->conds_, context, x->real_tab_name_);
            }
            else {
                return std::make_unique<IndexScanExecutor>(sm_manager_, txn_manager_, x->tab_name_, x->conds_, x->index_col_names_, context, x->real_tab_name_);
            }
        } else if(auto x = std::dynamic_pointer_cast<JoinPlan>(plan)) {
            std::unique_ptr<AbstractExecutor> left = convert_plan_executor(x->left_, context);
            std::unique_ptr<AbstractExecutor> right = convert_plan_executor(x->right_, context);
            TabCol left_key;
            ColMeta right_key;
            std::string right_real_table;
            std::vector<std::string> right_index_cols;
            std::vector<Condition> right_scan_conds;
            if (choose_index_join(x, left->cols(), right->cols(), left_key, right_key, right_real_table,
                                  right_index_cols, right_scan_conds)) {
                auto join_conds = x->conds_;
                join_conds.insert(join_conds.end(), right_scan_conds.begin(), right_scan_conds.end());
                return std::make_unique<IndexNestedLoopJoinExecutor>(sm_manager_, txn_manager_,
                                                                     std::move(left), std::move(right),
                                                                     std::move(join_conds), left_key, right_key,
                                                                     right_real_table, right_index_cols, context);
            }
            std::unique_ptr<AbstractExecutor> join = std::make_unique<NestedLoopJoinExecutor>(
                                std::move(left),
                                std::move(right), std::move(x->conds_));
            return join;
        } else if(auto x = std::dynamic_pointer_cast<SortPlan>(plan)) {
            return std::make_unique<SortExecutor>(convert_plan_executor(x->subplan_, context),
                                            x->order_by_, x->limit_);
        } else if(auto x = std::dynamic_pointer_cast<AggregatePlan>(plan)) {
            return std::make_unique<AggregateExecutor>(convert_plan_executor(x->subplan_, context),
                                                       x->select_exprs_, x->group_cols_,
                                                       x->aggregates_, x->having_conds_);
        } else if(auto x = std::dynamic_pointer_cast<UnionPlan>(plan)) {
            std::vector<std::unique_ptr<AbstractExecutor>> children;
            for (auto &subplan : x->subplans_) {
                children.push_back(convert_plan_executor(subplan, context));
            }
            return std::make_unique<UnionExecutor>(std::move(children), x->output_cols_, x->alias_);
        }
        return nullptr;
    }

    std::vector<TabCol> output_cols_from_plan(const std::shared_ptr<Plan> &plan) {
        if (auto p = std::dynamic_pointer_cast<ProjectionPlan>(plan)) {
            return p->sel_cols_;
        }
        if (auto a = std::dynamic_pointer_cast<AggregatePlan>(plan)) {
            std::vector<TabCol> cols;
            for (auto &expr : a->select_exprs_) {
                cols.push_back({.tab_name = "", .col_name = expr.output_name});
            }
            return cols;
        }
        if (auto s = std::dynamic_pointer_cast<SortPlan>(plan)) {
            return output_cols_from_plan(s->subplan_);
        }
        if (auto u = std::dynamic_pointer_cast<UnionPlan>(plan)) {
            std::vector<TabCol> cols;
            for (auto &col : u->output_cols_) {
                cols.push_back({.tab_name = u->alias_, .col_name = col.name});
            }
            return cols;
        }
        return {};
    }

    std::shared_ptr<ScanPlan> find_single_scan(const std::shared_ptr<Plan> &plan) {
        if (auto scan = std::dynamic_pointer_cast<ScanPlan>(plan)) {
            return scan;
        }
        if (auto project = std::dynamic_pointer_cast<ProjectionPlan>(plan)) {
            return find_single_scan(project->subplan_);
        }
        if (auto sort = std::dynamic_pointer_cast<SortPlan>(plan)) {
            return find_single_scan(sort->subplan_);
        }
        return nullptr;
    }

    bool choose_index_join(const std::shared_ptr<JoinPlan> &join, const std::vector<ColMeta> &left_cols,
                           const std::vector<ColMeta> &right_cols, TabCol &left_key, ColMeta &right_key,
                           std::string &right_real_table, std::vector<std::string> &right_index_cols,
                           std::vector<Condition> &right_scan_conds) {
        auto right_scan = find_single_scan(join->right_);
        if (right_scan == nullptr) {
            return false;
        }
        for (auto &cond : join->conds_) {
            if (cond.op != OP_EQ || cond.is_rhs_val) {
                continue;
            }
            bool lhs_right = std::any_of(right_cols.begin(), right_cols.end(), [&](const ColMeta &col) {
                return col.tab_name == cond.lhs_col.tab_name && col.name == cond.lhs_col.col_name;
            });
            bool rhs_right = std::any_of(right_cols.begin(), right_cols.end(), [&](const ColMeta &col) {
                return col.tab_name == cond.rhs_col.tab_name && col.name == cond.rhs_col.col_name;
            });
            if (lhs_right == rhs_right) {
                continue;
            }
            TabCol candidate_right = lhs_right ? cond.lhs_col : cond.rhs_col;
            TabCol candidate_left = lhs_right ? cond.rhs_col : cond.lhs_col;
            bool left_has_key = std::any_of(left_cols.begin(), left_cols.end(), [&](const ColMeta &col) {
                return col.tab_name == candidate_left.tab_name && col.name == candidate_left.col_name;
            });
            if (!left_has_key) {
                continue;
            }
            std::vector<std::string> index_cols{candidate_right.col_name};
            auto &tab = sm_manager_->db_.get_table(right_scan->real_tab_name_);
            if (!tab.is_index(index_cols)) {
                continue;
            }
            auto it = std::find_if(right_cols.begin(), right_cols.end(), [&](const ColMeta &col) {
                return col.tab_name == candidate_right.tab_name && col.name == candidate_right.col_name;
            });
            if (it == right_cols.end()) {
                continue;
            }
            left_key = candidate_left;
            right_key = *it;
            right_real_table = right_scan->real_tab_name_;
            right_index_cols = index_cols;
            right_scan_conds = right_scan->conds_;
            return true;
        }
        return false;
    }

};
