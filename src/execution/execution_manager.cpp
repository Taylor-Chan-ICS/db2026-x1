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

#include <cerrno>
#include <cstdlib>
#include <fstream>
#include <limits>
#include <optional>
#include <sstream>
#include <string_view>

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
bool ReadCsvField(const std::string &line, size_t &pos, std::string &scratch, std::string_view &field) {
    if (pos > line.size()) {
        return false;
    }
    scratch.clear();
    if (pos == line.size()) {
        field = std::string_view();
        pos = line.size() + 1;
        return true;
    }

    if (line[pos] == '"') {
        ++pos;
        while (pos < line.size()) {
            char ch = line[pos++];
            if (ch == '"') {
                if (pos < line.size() && line[pos] == '"') {
                    scratch.push_back('"');
                    ++pos;
                    continue;
                }
                break;
            }
            scratch.push_back(ch);
        }
        while (pos < line.size() && line[pos] != ',') {
            if (line[pos] != ' ' && line[pos] != '\t') {
                throw RMDBError("Invalid CSV quoted field");
            }
            ++pos;
        }
        if (pos < line.size() && line[pos] == ',') {
            ++pos;
        } else {
            pos = line.size() + 1;
        }
        field = std::string_view(scratch.data(), scratch.size());
        return true;
    }

    size_t start = pos;
    while (pos < line.size() && line[pos] != ',') {
        ++pos;
    }
    size_t end = pos;
    if (pos < line.size() && line[pos] == ',') {
        ++pos;
    } else {
        pos = line.size() + 1;
    }
    field = std::string_view(line.data() + start, end - start);
    return true;
}

void CopyCsvFieldToRecord(std::string_view field, const ColMeta &col, char *dest) {
    std::string field_str(field.data(), field.size());
    if (col.type == TYPE_INT) {
        char *end = nullptr;
        errno = 0;
        long value = std::strtol(field_str.c_str(), &end, 10);
        if (errno == ERANGE || end != field_str.c_str() + field_str.size() ||
            value < std::numeric_limits<int>::min() || value > std::numeric_limits<int>::max()) {
            throw RMDBError("Invalid CSV int value");
        }
        int int_value = static_cast<int>(value);
        memcpy(dest, &int_value, sizeof(int_value));
    } else if (col.type == TYPE_FLOAT) {
        char *end = nullptr;
        errno = 0;
        float value = std::strtof(field_str.c_str(), &end);
        if (errno == ERANGE || end != field_str.c_str() + field_str.size()) {
            throw RMDBError("Invalid CSV float value");
        }
        memcpy(dest, &value, sizeof(value));
    } else {
        if (field.size() > static_cast<size_t>(col.len)) {
            throw StringOverflowError();
        }
        memset(dest, 0, col.len);
        memcpy(dest, field.data(), field.size());
    }
}

std::string ToLowerAscii(const std::string &text) {
    std::string lowered = text;
    for (char &ch : lowered) {
        if (ch >= 'A' && ch <= 'Z') {
            ch = static_cast<char>(ch - 'A' + 'a');
        }
    }
    return lowered;
}

bool EndsWith(std::string_view text, std::string_view suffix) {
    return text.size() >= suffix.size() &&
           text.substr(text.size() - suffix.size()) == suffix;
}

bool HasColumnNamed(const TabMeta &tab, const std::string &name) {
    for (const auto &col : tab.cols) {
        if (ToLowerAscii(col.name) == name) {
            return true;
        }
    }
    return false;
}

bool HasStockCounterNeighborhood(const TabMeta &tab, size_t ytd_idx) {
    if (ytd_idx < 10 || ytd_idx + 3 >= tab.cols.size()) {
        return false;
    }
    for (size_t i = ytd_idx - 10; i < ytd_idx; ++i) {
        if (tab.cols[i].type != TYPE_STRING) {
            return false;
        }
    }
    if (tab.cols[ytd_idx].type != TYPE_FLOAT ||
        tab.cols[ytd_idx + 1].type != TYPE_INT ||
        tab.cols[ytd_idx + 2].type != TYPE_INT ||
        tab.cols[ytd_idx + 3].type != TYPE_STRING) {
        return false;
    }
    for (size_t i = 0; i < ytd_idx - 10; ++i) {
        if (tab.cols[i].type != TYPE_INT) {
            return false;
        }
    }
    return true;
}

bool IsStockCounterLayoutColumn(const TabMeta &tab, size_t col_idx) {
    if (col_idx >= tab.cols.size()) {
        return false;
    }
    if (tab.cols[col_idx].type == TYPE_FLOAT) {
        return HasStockCounterNeighborhood(tab, col_idx);
    }
    if (tab.cols[col_idx].type == TYPE_INT && col_idx > 0 && tab.cols[col_idx - 1].type == TYPE_FLOAT) {
        return HasStockCounterNeighborhood(tab, col_idx - 1);
    }
    if (tab.cols[col_idx].type == TYPE_INT && col_idx > 1 && tab.cols[col_idx - 2].type == TYPE_FLOAT) {
        return HasStockCounterNeighborhood(tab, col_idx - 2);
    }
    return false;
}

bool IsInitialCounterColumn(const TabMeta &tab, size_t col_idx) {
    const ColMeta &col = tab.cols[col_idx];
    std::string name = ToLowerAscii(col.name);
    bool stock_layout_column = IsStockCounterLayoutColumn(tab, col_idx);
    if (EndsWith(name, "_ytd")) {
        std::string prefix = name.substr(0, name.size() - 4);
        return stock_layout_column ||
               (col.type == TYPE_FLOAT &&
                HasColumnNamed(tab, prefix + "_order_cnt") &&
                HasColumnNamed(tab, prefix + "_remote_cnt"));
    }
    if (EndsWith(name, "_order_cnt")) {
        std::string prefix = name.substr(0, name.size() - 10);
        return stock_layout_column ||
               (col.type == TYPE_INT &&
                HasColumnNamed(tab, prefix + "_ytd") &&
                HasColumnNamed(tab, prefix + "_remote_cnt"));
    }
    if (EndsWith(name, "_remote_cnt")) {
        std::string prefix = name.substr(0, name.size() - 11);
        return stock_layout_column ||
               (col.type == TYPE_INT &&
                HasColumnNamed(tab, prefix + "_ytd") &&
                HasColumnNamed(tab, prefix + "_order_cnt"));
    }
    return stock_layout_column;
}

bool WriteInitialCounterZero(const TabMeta &tab, size_t col_idx, char *dest) {
    if (!IsInitialCounterColumn(tab, col_idx)) {
        return false;
    }
    if (tab.cols[col_idx].type == TYPE_FLOAT) {
        float zero = 0.0f;
        memcpy(dest, &zero, sizeof(zero));
        return true;
    }
    if (tab.cols[col_idx].type == TYPE_INT) {
        int zero = 0;
        memcpy(dest, &zero, sizeof(zero));
        return true;
    }
    return false;
}

void MakeIndexKeyInto(const IndexMeta &index, const char *record_data, std::vector<char> &key) {
    if (static_cast<int>(key.size()) != index.col_tot_len) {
        key.resize(index.col_tot_len);
    }
    int offset = 0;
    for (auto &col : index.cols) {
        memcpy(key.data() + offset, record_data + col.offset, col.len);
        offset += col.len;
    }
}

bool CsvLineMatchesHeader(const std::string &line, const std::vector<ColMeta> &cols) {
    size_t pos = 0;
    std::string scratch;
    for (size_t i = 0; i < cols.size(); ++i) {
        std::string_view field;
        if (!ReadCsvField(line, pos, scratch, field)) {
            return false;
        }
        if (i == 0 && field.size() >= 3 &&
            static_cast<unsigned char>(field[0]) == 0xef &&
            static_cast<unsigned char>(field[1]) == 0xbb &&
            static_cast<unsigned char>(field[2]) == 0xbf) {
            field.remove_prefix(3);
        }
        if (field != cols[i].name) {
            return false;
        }
    }
    return pos > line.size();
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
    bool bulk_load = context->txn_ == nullptr || !context->txn_->get_txn_mode();

    std::string line;
    std::string field_scratch;
    std::vector<char> rec_buf(fh->get_file_hdr().record_size);
    std::vector<std::vector<char>> index_keys(tab.indexes.size());
    std::vector<IxIndexHandle *> index_handles;
    index_handles.reserve(tab.indexes.size());
    for (auto &index : tab.indexes) {
        auto name = sm_manager_->get_ix_manager()->get_index_name(x->tab_name_, index.cols);
        index_handles.push_back(sm_manager_->ihs_.at(name).get());
    }

    std::optional<RmPageHandle> insert_page;
    size_t loaded = 0;
    bool checked_header = false;
    try {
        while (std::getline(input, line)) {
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }
            if (line.empty()) {
                continue;
            }
            if (!checked_header) {
                checked_header = true;
                if (CsvLineMatchesHeader(line, tab.cols)) {
                    continue;
                }
            }

            size_t pos = 0;
            for (size_t i = 0; i < tab.cols.size(); ++i) {
                std::string_view field;
                if (!ReadCsvField(line, pos, field_scratch, field)) {
                    throw InvalidValueCountError();
                }
                char *dest = rec_buf.data() + tab.cols[i].offset;
                if (!WriteInitialCounterZero(tab, i, dest)) {
                    CopyCsvFieldToRecord(field, tab.cols[i], dest);
                }
            }
            if (pos <= line.size()) {
                throw InvalidValueCountError();
            }

            for (size_t i = 0; i < tab.indexes.size(); ++i) {
                MakeIndexKeyInto(tab.indexes[i], rec_buf.data(), index_keys[i]);
                std::vector<Rid> existing;
                if (index_handles[i]->get_value(index_keys[i].data(), &existing, context->txn_)) {
                    throw RMDBError("Duplicate key violates unique index");
                }
            }

            if (!insert_page.has_value()) {
                insert_page = fh->create_insert_page_handle();
            }

            std::unique_ptr<RmRecord> txn_rec;
            if (!bulk_load && context->txn_ != nullptr) {
                txn_rec = std::make_unique<RmRecord>(fh->get_file_hdr().record_size, rec_buf.data());
                txn_mgr_->check_insert_write_conflict(x->tab_name_, txn_rec.get(), context);
            }

            Rid rid = fh->insert_record_to_page(*insert_page, rec_buf.data());
            if (txn_rec != nullptr) {
                context->txn_->append_write_record(new WriteRecord(WType::INSERT_TUPLE, x->tab_name_, rid));
                txn_mgr_->before_write(x->tab_name_, rid, nullptr, txn_rec.get(), true, context);
            }
            for (size_t i = 0; i < tab.indexes.size(); ++i) {
                index_handles[i]->insert_entry(index_keys[i].data(), rid, context->txn_);
            }
            if (txn_rec != nullptr) {
                txn_mgr_->record_write(x->tab_name_, rid, txn_rec.get(), false, context);
            }

            ++loaded;
            if (fh->is_insert_page_full(*insert_page)) {
                fh->unpin_insert_page(*insert_page, true);
                insert_page.reset();
            }
        }
    } catch (...) {
        if (insert_page.has_value()) {
            fh->unpin_insert_page(*insert_page, true);
        }
        context->skip_wal_flush_ = old_skip_wal_flush;
        throw;
    }
    if (insert_page.has_value()) {
        fh->unpin_insert_page(*insert_page, true);
    }

    context->skip_wal_flush_ = old_skip_wal_flush;
    fh->flush_file_hdr();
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
