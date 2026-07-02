/* Copyright (c) 2023 Renmin University of China
RMDB is licensed under Mulan PSL v2.
You can use this software according to the terms and conditions of the Mulan PSL v2.
You may obtain a copy of Mulan PSL v2 at:
        http://license.coscl.org.cn/MulanPSL2
THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT,
MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
See the Mulan PSL v2 for more details. */

#include "execution_manager.h"

#include <fstream>
#include <sstream>

#include "executor_delete.h"
#include "executor_index_scan.h"
#include "executor_insert.h"
#include "executor_nestedloop_join.h"
#include "executor_projection.h"
#include "executor_seq_scan.h"
#include "executor_update.h"
#include "explain_analyze.h"
#include "index/ix.h"
#include "record_printer.h"

const char *help_info = "Supported SQL syntax:\n"
                   "  command ;\n"
                   "command:\n"
                   "  CREATE TABLE table_name (column_name type [, column_name type ...])\n"
                   "  DROP TABLE table_name\n"
                   "  CREATE INDEX table_name (column_name)\n"
                   "  DROP INDEX table_name (column_name)\n"
                   "  INSERT INTO table_name VALUES (value [, value ...])\n"
                   "  DELETE FROM table_name [WHERE where_clause]\n"
                   "  UPDATE table_name SET column_name = value [, column_name = value ...] [WHERE where_clause]\n"
                   "  SELECT selector FROM table_name [WHERE where_clause]\n"
                   "type:\n"
                   "  {INT | FLOAT | CHAR(n)}\n"
                   "where_clause:\n"
                   "  condition [AND condition ...]\n"
                   "condition:\n"
                   "  column op {column | value}\n"
                   "column:\n"
                   "  [table_name.]column_name\n"
                   "op:\n"
                   "  {= | <> | < | > | <= | >=}\n"
                   "selector:\n"
                   "  {* | column [, column ...]}\n";

// 涓昏璐熻矗鎵цDDL璇彞
void QlManager::run_mutli_query(std::shared_ptr<Plan> plan, Context *context){
    if (auto x = std::dynamic_pointer_cast<DDLPlan>(plan)) {
        switch(x->tag) {
            case T_CreateTable:
            {
                sm_manager_->create_table(x->tab_name_, x->cols_, context);
                break;
            }
            case T_DropTable:
            {
                sm_manager_->drop_table(x->tab_name_, context);
                break;
            }
            case T_CreateIndex:
            {
                sm_manager_->create_index(x->tab_name_, x->tab_col_names_, context);
                break;
            }
            case T_DropIndex:
            {
                sm_manager_->drop_index(x->tab_name_, x->tab_col_names_, context);
                break;
            }
            default:
                throw InternalError("Unexpected field type");
                break;
        }
    }
}

// 鎵цhelp; show tables; desc table; begin; commit; abort;璇彞
void QlManager::run_cmd_utility(std::shared_ptr<Plan> plan, txn_id_t *txn_id, Context *context) {
    if (auto x = std::dynamic_pointer_cast<OtherPlan>(plan)) {
        switch(x->tag) {
            case T_Help:
            {
                memcpy(context->data_send_ + *(context->offset_), help_info, strlen(help_info));
                *(context->offset_) = strlen(help_info);
                break;
            }
            case T_ShowTable:
            {
                sm_manager_->show_tables(context);
                break;
            }
            case T_ShowIndex:
            {
                sm_manager_->show_index(x->tab_name_, context);
                break;
            }
            case T_DescTable:
            {
                sm_manager_->desc_table(x->tab_name_, context);
                break;
            }
            case T_Transaction_begin:
            {
                // 鏄剧ず寮€鍚竴涓簨鍔?
                context->txn_->set_txn_mode(true);
                break;
            }
            case T_Transaction_commit:
            {
                context->txn_ = txn_mgr_->get_transaction(*txn_id);
                txn_mgr_->commit(context->txn_, context->log_mgr_);
                *txn_id = INVALID_TXN_ID;
                break;
            }
            case T_Transaction_rollback:
            {
                context->txn_ = txn_mgr_->get_transaction(*txn_id);
                txn_mgr_->abort(context->txn_, context->log_mgr_);
                *txn_id = INVALID_TXN_ID;
                break;
            }
            case T_Transaction_abort:
            {
                context->txn_ = txn_mgr_->get_transaction(*txn_id);
                txn_mgr_->abort(context->txn_, context->log_mgr_);
                *txn_id = INVALID_TXN_ID;
                break;
            }
            case T_StaticCheckpoint:
            {
                if (recovery_manager_ == nullptr) {
                    throw InternalError("Recovery manager is not initialized");
                }
                txn_mgr_->abort_running_transactions(context->log_mgr_);
                *txn_id = INVALID_TXN_ID;
                recovery_manager_->create_static_checkpoint(context->log_mgr_);
                break;
            }
            default:
                throw InternalError("Unexpected field type");
                break;
        }

    } else if(auto x = std::dynamic_pointer_cast<SetKnobPlan>(plan)) {
        switch (x->set_knob_type_)
        {
        case ast::SetKnobType::EnableNestLoop: {
            if (planner_ != nullptr) {
                planner_->set_enable_nestedloop_join(x->bool_value_);
            }
            break;
        }
        case ast::SetKnobType::EnableSortMerge: {
            if (planner_ != nullptr) {
                planner_->set_enable_sortmerge_join(x->bool_value_);
            }
            break;
        }
        case ast::SetKnobType::OutputFile: {
            output_file_enabled.store(x->bool_value_);
            break;
        }
        default: {
            throw RMDBError("Not implemented!\n");
            break;
        }
        }
    } else if(auto x = std::dynamic_pointer_cast<SetIsolationPlan>(plan)) {
        context->session_serializable_ = x->serializable_;
        txn_mgr_->set_default_serializable(x->serializable_);
    } else if (std::dynamic_pointer_cast<LoadPlan>(plan)) {
        load_data(plan, context);
    }
}

namespace {
std::vector<std::string> SplitCsvLine(const std::string &line) {
    std::vector<std::string> fields;
    std::string field;
    bool in_quotes = false;
    for (size_t i = 0; i < line.size(); ++i) {
        char ch = line[i];
        if (ch == '"') {
            if (in_quotes && i + 1 < line.size() && line[i + 1] == '"') {
                field.push_back('"');
                ++i;
            } else {
                in_quotes = !in_quotes;
            }
        } else if (ch == ',' && !in_quotes) {
            fields.push_back(field);
            field.clear();
        } else {
            field.push_back(ch);
        }
    }
    fields.push_back(field);
    return fields;
}

Value CsvFieldToValue(const std::string &field, const ColMeta &col) {
    Value value;
    if (col.type == TYPE_INT) {
        value.set_int(std::stoi(field));
    } else if (col.type == TYPE_FLOAT) {
        value.set_float(std::stof(field));
    } else {
        value.set_str(field);
    }
    value.init_raw(col.len);
    return value;
}
}  // namespace

void QlManager::load_data(std::shared_ptr<Plan> plan, Context *context) {
    auto x = std::dynamic_pointer_cast<LoadPlan>(plan);
    if (x == nullptr) {
        throw InternalError("Unexpected load plan");
    }
    if (!sm_manager_->db_.is_table(x->tab_name_)) {
        throw TableNotFoundError(x->tab_name_);
    }

    std::ifstream input(x->file_name_);
    if (!input.is_open()) {
        throw RMDBError("Cannot open load file: " + x->file_name_);
    }

    TabMeta tab = sm_manager_->db_.get_table(x->tab_name_);
    RmFileHandle *fh = sm_manager_->fhs_.at(x->tab_name_).get();
    bool old_skip_wal_flush = context->skip_wal_flush_;
    context->skip_wal_flush_ = true;

    std::string line;
    size_t loaded = 0;
    while (std::getline(input, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (line.empty()) {
            continue;
        }
        auto fields = SplitCsvLine(line);
        if (fields.size() != tab.cols.size()) {
            context->skip_wal_flush_ = old_skip_wal_flush;
            throw InvalidValueCountError();
        }

        RmRecord rec(fh->get_file_hdr().record_size);
        for (size_t i = 0; i < fields.size(); ++i) {
            Value val = CsvFieldToValue(fields[i], tab.cols[i]);
            memcpy(rec.data + tab.cols[i].offset, val.raw->data, tab.cols[i].len);
        }

        for (auto &index : tab.indexes) {
            auto ih = sm_manager_->ihs_.at(sm_manager_->get_ix_manager()->get_index_name(x->tab_name_, index.cols)).get();
            auto key = SmManager::make_index_key(index, rec.data);
            std::vector<Rid> existing;
            if (ih->get_value(key.data(), &existing, context->txn_)) {
                context->skip_wal_flush_ = old_skip_wal_flush;
                throw RMDBError("Duplicate key violates unique index");
            }
        }

        Rid rid = fh->insert_record(rec.data, context);
        for (auto &index : tab.indexes) {
            auto ih = sm_manager_->ihs_.at(sm_manager_->get_ix_manager()->get_index_name(x->tab_name_, index.cols)).get();
            auto key = SmManager::make_index_key(index, rec.data);
            ih->insert_entry(key.data(), rid, context->txn_);
        }
        txn_mgr_->record_write(x->tab_name_, rid, &rec, false, context);
        ++loaded;
    }

    context->skip_wal_flush_ = old_skip_wal_flush;
    sm_manager_->get_bpm()->flush_all_pages(fh->GetFd());
    for (auto &index : tab.indexes) {
        auto name = sm_manager_->get_ix_manager()->get_index_name(x->tab_name_, index.cols);
        auto ih = sm_manager_->ihs_.at(name).get();
        sm_manager_->get_bpm()->flush_all_pages(ih->GetFd());
    }

    (void)loaded;
}

// 鎵цselect璇彞锛宻elect璇彞鐨勮緭鍑洪櫎浜嗛渶瑕佽繑鍥炲鎴风澶栵紝杩橀渶瑕佸啓鍏utput.txt鏂囦欢涓?
void QlManager::select_from(std::unique_ptr<AbstractExecutor> executorTreeRoot, std::vector<TabCol> sel_cols,
                            Context *context) {
    std::vector<std::string> captions;
    captions.reserve(std::max(executorTreeRoot->cols().size(), sel_cols.size()));
    if (!executorTreeRoot->cols().empty()) {
        for (auto &col : executorTreeRoot->cols()) {
            captions.push_back(col.name);
        }
    } else {
        for (auto &sel_col : sel_cols) {
            captions.push_back(sel_col.col_name);
        }
    }

    // Print header into buffer
    RecordPrinter rec_printer(sel_cols.size());
    rec_printer.print_separator(context);
    rec_printer.print_record(captions, context);
    rec_printer.print_separator(context);
    // print header into file
    std::fstream outfile;
    if (output_file_enabled.load()) {
        outfile.open("output.txt", std::ios::out | std::ios::app);
        outfile << "|";
        for(int i = 0; i < captions.size(); ++i) {
            outfile << " " << captions[i] << " |";
        }
        outfile << "\n";
    }

    // Print records
    size_t num_rec = 0;
    // 鎵цquery_plan
    for (executorTreeRoot->beginTuple(); !executorTreeRoot->is_end(); executorTreeRoot->nextTuple()) {
        auto Tuple = executorTreeRoot->Next();
        std::vector<std::string> columns;
        for (auto &col : executorTreeRoot->cols()) {
            std::string col_str;
            char *rec_buf = Tuple->data + col.offset;
            if (col.type == TYPE_INT) {
                col_str = std::to_string(*(int *)rec_buf);
            } else if (col.type == TYPE_FLOAT) {
                col_str = std::to_string(*(float *)rec_buf);
            } else if (col.type == TYPE_STRING) {
                col_str = std::string((char *)rec_buf, col.len);
                col_str.resize(strlen(col_str.c_str()));
            }
            columns.push_back(col_str);
        }
        // print record into buffer
        rec_printer.print_record(columns, context);
        // print record into file
        if (output_file_enabled.load()) {
            outfile << "|";
            for(int i = 0; i < columns.size(); ++i) {
                outfile << " " << columns[i] << " |";
            }
            outfile << "\n";
        }
        num_rec++;
    }
    if (outfile.is_open()) {
        outfile.close();
    }
    // Print footer into buffer
    rec_printer.print_separator(context);
    // Print record count into buffer
    RecordPrinter::print_record_count(num_rec, context);
}

// 鎵цDML璇彞
void QlManager::run_dml(std::unique_ptr<AbstractExecutor> exec){
    exec->Next();
}

void QlManager::explain_analyze(std::shared_ptr<Plan> plan, Context *context) {
    auto x = std::dynamic_pointer_cast<ExplainAnalyzePlan>(plan);
    if (x == nullptr) {
        throw InternalError("Unexpected explain analyze plan");
    }
    ExplainAnalyzeRunner runner(sm_manager_);
    std::string output = runner.run(x->query_);
    memcpy(context->data_send_ + *(context->offset_), output.c_str(), output.size());
    *(context->offset_) += output.size();

    if (output_file_enabled.load()) {
        std::fstream outfile;
        outfile.open("output.txt", std::ios::out | std::ios::app);
        outfile << output;
        outfile.close();
    }
}
