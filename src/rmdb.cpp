/* Copyright (c) 2023 Renmin University of China
RMDB is licensed under Mulan PSL v2.
You can use this software according to the terms and conditions of the Mulan PSL v2.
You may obtain a copy of Mulan PSL v2 at:
        http://license.coscl.org.cn/MulanPSL2
THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT,
MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
See the Mulan PSL v2 for more details. */

#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <readline/history.h>
#include <readline/readline.h>
#include <setjmp.h>
#include <signal.h>
#include <unistd.h>
#include <atomic>
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <map>
#include <mutex>
#include <shared_mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "errors.h"
#include "optimizer/optimizer.h"
#include "recovery/log_recovery.h"
#include "optimizer/plan.h"
#include "optimizer/planner.h"
#include "portal.h"
#include "analyze/analyze.h"

#define SOCK_PORT 8765
#define MAX_CONN_LIMIT 64

static bool should_exit = false;
std::atomic<bool> output_file_enabled{true};

// 构建全局所需的管理器对象
auto disk_manager = std::make_unique<DiskManager>();
auto buffer_pool_manager = std::make_unique<BufferPoolManager>(BUFFER_POOL_SIZE, disk_manager.get());
auto rm_manager = std::make_unique<RmManager>(disk_manager.get(), buffer_pool_manager.get());
auto ix_manager = std::make_unique<IxManager>(disk_manager.get(), buffer_pool_manager.get());
auto sm_manager = std::make_unique<SmManager>(disk_manager.get(), buffer_pool_manager.get(), rm_manager.get(), ix_manager.get());
auto lock_manager = std::make_unique<LockManager>();
auto txn_manager = std::make_unique<TransactionManager>(lock_manager.get(), sm_manager.get());
auto planner = std::make_unique<Planner>(sm_manager.get());
auto optimizer = std::make_unique<Optimizer>(sm_manager.get(), planner.get());
auto ql_manager = std::make_unique<QlManager>(sm_manager.get(), txn_manager.get(), nullptr);
auto log_manager = std::make_unique<LogManager>(disk_manager.get());
auto recovery = std::make_unique<RecoveryManager>(disk_manager.get(), buffer_pool_manager.get(), sm_manager.get());
auto portal = std::make_unique<Portal>(sm_manager.get());
auto analyze = std::make_unique<Analyze>(sm_manager.get());
std::shared_mutex checkpoint_mutex;
pthread_mutex_t *buffer_mutex;
pthread_mutex_t *sockfd_mutex;

struct InitPortalTxnManager {
    InitPortalTxnManager() { portal->set_txn_manager(txn_manager.get()); }
} init_portal_txn_manager;

static jmp_buf jmpbuf;
bool IsStaticCheckpointSql(const char *sql) {
    std::string s(sql);
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return std::tolower(c); });
    s.erase(std::remove_if(s.begin(), s.end(), [](unsigned char c) { return std::isspace(c); }), s.end());
    return s == "createstatic_checkpoint;" || s == "createstatic_checkpoint";
}

void sigint_handler(int signo) {
    should_exit = true;
    log_manager->flush_log_to_disk();
    std::cout << "The Server receive Crtl+C, will been closed\n";
    longjmp(jmpbuf, 1);
}

// 判断当前正在执行的是显式事务还是单条SQL语句的事务，并更新事务ID
void SetTransaction(txn_id_t *txn_id, Context *context) {
    context->txn_ = (*txn_id == INVALID_TXN_ID) ? nullptr : txn_manager->get_transaction(*txn_id);
    if(context->txn_ == nullptr || context->txn_->get_state() == TransactionState::COMMITTED ||
        context->txn_->get_state() == TransactionState::ABORTED) {
        context->txn_ = txn_manager->begin(nullptr, context->log_mgr_);
        *txn_id = context->txn_->get_transaction_id();
        context->txn_->set_txn_mode(false);
        context->txn_->set_serializable(context->session_serializable_);
    }
}

namespace wire {
constexpr uint8_t TAG_META = 0x01;
constexpr uint8_t TAG_ROW = 0x02;
constexpr uint8_t TAG_COMMAND_OK = 0x10;
constexpr uint8_t TAG_RESULT_END = 0x11;
constexpr uint8_t TAG_TRANSACTION_ABORT = 0x12;
constexpr uint8_t TAG_ERROR = 0x13;
constexpr uint8_t TAG_PREPARE_OK = 0x14;
constexpr uint8_t TAG_BATCH_RESULT = 0x15;
constexpr uint8_t TAG_EXEC_STREAM = 0x20;
constexpr uint8_t TAG_PREPARE_SET = 0x21;
constexpr uint8_t TAG_EXEC_BATCH = 0x22;
constexpr uint8_t FLAG_AUTO_ABORT = 0x01;
constexpr uint32_t MAX_PAYLOAD = 1024 * 1024;

struct Frame {
    uint8_t tag = 0;
    uint8_t flags = 0;
    std::vector<uint8_t> payload;
};

struct ExecResult {
    bool is_query = false;
    std::vector<ColMeta> cols;
    std::vector<std::vector<std::vector<uint8_t>>> rows;
};

struct PreparedStmt {
    uint16_t id = 0;
    uint8_t result_kind = 0;
    std::vector<uint8_t> param_types;
    std::string sql;
    std::vector<ColMeta> cols;
};

static bool read_exact(int fd, void *buf, size_t len) {
    char *p = static_cast<char *>(buf);
    while (len > 0) {
        ssize_t n = read(fd, p, len);
        if (n <= 0) {
            return false;
        }
        p += n;
        len -= static_cast<size_t>(n);
    }
    return true;
}

static bool write_all(int fd, const void *buf, size_t len) {
    const char *p = static_cast<const char *>(buf);
    while (len > 0) {
        ssize_t n = write(fd, p, len);
        if (n <= 0) {
            return false;
        }
        p += n;
        len -= static_cast<size_t>(n);
    }
    return true;
}

static uint16_t get_u16(const std::vector<uint8_t> &p, size_t &off) {
    if (off + 2 > p.size()) throw RMDBError("truncated u16");
    uint16_t v = (static_cast<uint16_t>(p[off]) << 8) | p[off + 1];
    off += 2;
    return v;
}

static uint8_t get_u8(const std::vector<uint8_t> &p, size_t &off) {
    if (off >= p.size()) throw RMDBError("truncated u8");
    return p[off++];
}

static uint32_t get_u32(const std::vector<uint8_t> &p, size_t &off) {
    if (off + 4 > p.size()) throw RMDBError("truncated u32");
    uint32_t v = (static_cast<uint32_t>(p[off]) << 24) | (static_cast<uint32_t>(p[off + 1]) << 16) |
                 (static_cast<uint32_t>(p[off + 2]) << 8) | p[off + 3];
    off += 4;
    return v;
}

static void put_u16(std::vector<uint8_t> &out, uint16_t v) {
    out.push_back(static_cast<uint8_t>(v >> 8));
    out.push_back(static_cast<uint8_t>(v));
}

static void put_u32(std::vector<uint8_t> &out, uint32_t v) {
    out.push_back(static_cast<uint8_t>(v >> 24));
    out.push_back(static_cast<uint8_t>(v >> 16));
    out.push_back(static_cast<uint8_t>(v >> 8));
    out.push_back(static_cast<uint8_t>(v));
}

static void put_u64(std::vector<uint8_t> &out, uint64_t v) {
    for (int i = 7; i >= 0; --i) {
        out.push_back(static_cast<uint8_t>(v >> (i * 8)));
    }
}

static bool read_frame(int fd, Frame &frame) {
    uint8_t header[8];
    if (!read_exact(fd, header, sizeof(header))) {
        return false;
    }
    uint32_t len = (static_cast<uint32_t>(header[0]) << 24) | (static_cast<uint32_t>(header[1]) << 16) |
                   (static_cast<uint32_t>(header[2]) << 8) | header[3];
    if (len > MAX_PAYLOAD) {
        throw RMDBError("wire payload too large");
    }
    frame.tag = header[4];
    frame.flags = header[5];
    uint16_t reserved = (static_cast<uint16_t>(header[6]) << 8) | header[7];
    if (reserved != 0) {
        throw RMDBError("non-zero reserved");
    }
    frame.payload.assign(len, 0);
    return len == 0 || read_exact(fd, frame.payload.data(), len);
}

static bool write_frame(int fd, uint8_t tag, const std::vector<uint8_t> &payload) {
    if (payload.size() > MAX_PAYLOAD) {
        return false;
    }
    uint8_t header[8];
    uint32_t len = static_cast<uint32_t>(payload.size());
    header[0] = static_cast<uint8_t>(len >> 24);
    header[1] = static_cast<uint8_t>(len >> 16);
    header[2] = static_cast<uint8_t>(len >> 8);
    header[3] = static_cast<uint8_t>(len);
    header[4] = tag;
    header[5] = 0;
    header[6] = 0;
    header[7] = 0;
    return write_all(fd, header, sizeof(header)) &&
           (payload.empty() || write_all(fd, payload.data(), payload.size()));
}

static uint8_t col_type_to_wire(ColType type) {
    if (type == TYPE_INT) return 0x01;
    if (type == TYPE_FLOAT) return 0x02;
    if (type == TYPE_STRING) return 0x03;
    throw RMDBError("unsupported column type");
}

static ColType wire_type_to_col(uint8_t type) {
    if (type == 0x01) return TYPE_INT;
    if (type == 0x02) return TYPE_FLOAT;
    if (type == 0x03) return TYPE_STRING;
    throw RMDBError("unknown wire type");
}

static void append_col_def(std::vector<uint8_t> &out, const ColMeta &col) {
    if (col.name.empty() || col.name.size() > UINT16_MAX) {
        throw RMDBError("invalid column name");
    }
    put_u16(out, static_cast<uint16_t>(col.name.size()));
    out.insert(out.end(), col.name.begin(), col.name.end());
    out.push_back(col_type_to_wire(col.type));
}

static void append_cell(std::vector<uint8_t> &out, const ColMeta &col, const uint8_t *raw) {
    out.push_back(1);
    if (col.type == TYPE_INT) {
        int32_t v;
        memcpy(&v, raw, sizeof(v));
        put_u32(out, static_cast<uint32_t>(v));
    } else if (col.type == TYPE_FLOAT) {
        uint32_t bits;
        memcpy(&bits, raw, sizeof(bits));
        put_u32(out, bits);
    } else {
        size_t n = strnlen(reinterpret_cast<const char *>(raw), col.len);
        put_u32(out, static_cast<uint32_t>(n));
        out.insert(out.end(), raw, raw + n);
    }
}

static std::string sql_string_literal(const std::string &s) {
    std::string out = "'";
    for (char c : s) {
        if (c == '\'') out += "''";
        else out.push_back(c);
    }
    out.push_back('\'');
    return out;
}

static std::string parse_bound_literal(const std::vector<uint8_t> &p, size_t &off, uint8_t type) {
    uint8_t present = 0;
    if (off >= p.size()) throw RMDBError("truncated cell");
    present = p[off++];
    if (present == 0) {
        return "0";
    }
    if (present != 1) throw RMDBError("invalid cell present flag");
    if (type == 0x01) {
        uint32_t raw = get_u32(p, off);
        return std::to_string(static_cast<int32_t>(raw));
    }
    if (type == 0x02) {
        uint32_t raw = get_u32(p, off);
        float f;
        memcpy(&f, &raw, sizeof(f));
        if (!std::isfinite(f)) throw RMDBError("non-finite float bind");
        char buf[64];
        snprintf(buf, sizeof(buf), "%.9g", f);
        return buf;
    }
    if (type == 0x03) {
        uint32_t len = get_u32(p, off);
        if (off + len > p.size()) throw RMDBError("truncated char cell");
        std::string s(reinterpret_cast<const char *>(p.data() + off), len);
        off += len;
        return sql_string_literal(s);
    }
    throw RMDBError("unknown bind type");
}

static std::string bind_sql(const PreparedStmt &stmt, const std::vector<std::string> &params) {
    std::string out;
    for (size_t i = 0; i < stmt.sql.size(); ++i) {
        if (stmt.sql[i] == '$' && i + 1 < stmt.sql.size() && std::isdigit(static_cast<unsigned char>(stmt.sql[i + 1]))) {
            size_t j = i + 1;
            int ord = 0;
            while (j < stmt.sql.size() && std::isdigit(static_cast<unsigned char>(stmt.sql[j]))) {
                ord = ord * 10 + (stmt.sql[j] - '0');
                ++j;
            }
            if (ord <= 0 || static_cast<size_t>(ord) > params.size()) {
                throw RMDBError("parameter ordinal out of range");
            }
            out += params[ord - 1];
            i = j - 1;
        } else {
            out.push_back(stmt.sql[i]);
        }
    }
    return out;
}

static std::string dummy_literal(uint8_t type) {
    if (type == 0x01) return "0";
    if (type == 0x02) return "0.0";
    if (type == 0x03) return "''";
    throw RMDBError("unknown prepared parameter type");
}

static void release_finished_txn(txn_id_t *txn_id, Context *context) {
    if (context->txn_ == nullptr) {
        return;
    }
    txn_id_t finished_id = context->txn_->get_transaction_id();
    TransactionState state = context->txn_->get_state();
    if (state == TransactionState::COMMITTED || state == TransactionState::ABORTED) {
        txn_manager->release_transaction(finished_id);
        if (*txn_id == finished_id) {
            *txn_id = INVALID_TXN_ID;
        }
    }
}

static bool is_sql_ident_start(unsigned char ch) {
    return std::isalpha(ch) || ch == '_';
}

static bool is_sql_ident_char(unsigned char ch) {
    return std::isalnum(ch) || ch == '_';
}

static void skip_sql_spaces(const std::string &sql, size_t *pos) {
    while (*pos < sql.size() && std::isspace(static_cast<unsigned char>(sql[*pos]))) {
        ++(*pos);
    }
}

static bool match_keyword_at(const std::string &sql, size_t pos, const char *keyword) {
    size_t kw_len = std::strlen(keyword);
    if (pos + kw_len > sql.size()) {
        return false;
    }
    if (pos > 0 && is_sql_ident_char(static_cast<unsigned char>(sql[pos - 1]))) {
        return false;
    }
    if (pos + kw_len < sql.size() &&
        is_sql_ident_char(static_cast<unsigned char>(sql[pos + kw_len]))) {
        return false;
    }
    for (size_t i = 0; i < kw_len; ++i) {
        if (std::tolower(static_cast<unsigned char>(sql[pos + i])) !=
            std::tolower(static_cast<unsigned char>(keyword[i]))) {
            return false;
        }
    }
    return true;
}

static bool parse_identifier_token(const std::string &sql, size_t *pos, std::string *ident) {
    skip_sql_spaces(sql, pos);
    if (*pos >= sql.size() || !is_sql_ident_start(static_cast<unsigned char>(sql[*pos]))) {
        return false;
    }
    size_t start = *pos;
    ++(*pos);
    while (*pos < sql.size() && is_sql_ident_char(static_cast<unsigned char>(sql[*pos]))) {
        ++(*pos);
    }
    *ident = sql.substr(start, *pos - start);
    return true;
}

static std::string trim_sql_copy(const std::string &text) {
    size_t left = 0;
    while (left < text.size() && std::isspace(static_cast<unsigned char>(text[left]))) {
        ++left;
    }
    size_t right = text.size();
    while (right > left && std::isspace(static_cast<unsigned char>(text[right - 1]))) {
        --right;
    }
    return text.substr(left, right - left);
}

static size_t find_char_outside_string(const std::string &sql, size_t start, char target) {
    bool in_string = false;
    for (size_t i = start; i < sql.size(); ++i) {
        if (sql[i] == '\'') {
            in_string = !in_string;
        } else if (!in_string && sql[i] == target) {
            return i;
        }
    }
    return std::string::npos;
}

static size_t find_keyword_outside_string(const std::string &sql, size_t start, const char *keyword) {
    bool in_string = false;
    for (size_t i = start; i < sql.size(); ++i) {
        if (sql[i] == '\'') {
            in_string = !in_string;
        } else if (!in_string && match_keyword_at(sql, i, keyword)) {
            return i;
        }
    }
    return std::string::npos;
}

static bool parse_sql_col_ref(const std::string &text, size_t *pos, std::shared_ptr<ast::Col> *col,
                              std::string *col_sql) {
    std::string first;
    if (!parse_identifier_token(text, pos, &first)) {
        return false;
    }
    skip_sql_spaces(text, pos);
    if (*pos < text.size() && text[*pos] == '.') {
        ++(*pos);
        std::string second;
        if (!parse_identifier_token(text, pos, &second)) {
            return false;
        }
        *col = std::make_shared<ast::Col>(first, second);
        *col_sql = first + "." + second;
    } else {
        *col = std::make_shared<ast::Col>("", first);
        *col_sql = first;
    }
    return true;
}

static bool parse_sql_value_literal(const std::string &text, size_t *pos,
                                    std::shared_ptr<ast::Value> *value, std::string *literal_sql) {
    skip_sql_spaces(text, pos);
    if (*pos >= text.size()) {
        return false;
    }
    if (text[*pos] == '\'') {
        size_t start = *pos;
        ++(*pos);
        size_t value_start = *pos;
        while (*pos < text.size() && text[*pos] != '\'') {
            ++(*pos);
        }
        if (*pos >= text.size()) {
            return false;
        }
        std::string content = text.substr(value_start, *pos - value_start);
        ++(*pos);
        *value = std::make_shared<ast::StringLit>(content);
        *literal_sql = text.substr(start, *pos - start);
        return true;
    }

    size_t start = *pos;
    if (text[*pos] == '+' || text[*pos] == '-') {
        ++(*pos);
    }
    size_t digits_start = *pos;
    while (*pos < text.size() && std::isdigit(static_cast<unsigned char>(text[*pos]))) {
        ++(*pos);
    }
    bool has_digits = *pos > digits_start;
    bool is_float = false;
    if (*pos < text.size() && text[*pos] == '.') {
        is_float = true;
        ++(*pos);
        size_t frac_start = *pos;
        while (*pos < text.size() && std::isdigit(static_cast<unsigned char>(text[*pos]))) {
            ++(*pos);
        }
        has_digits = has_digits || *pos > frac_start;
    }
    if (has_digits && *pos < text.size() && (text[*pos] == 'e' || text[*pos] == 'E')) {
        size_t exp_pos = *pos;
        ++(*pos);
        if (*pos < text.size() && (text[*pos] == '+' || text[*pos] == '-')) {
            ++(*pos);
        }
        size_t exp_digits = *pos;
        while (*pos < text.size() && std::isdigit(static_cast<unsigned char>(text[*pos]))) {
            ++(*pos);
        }
        if (*pos == exp_digits) {
            *pos = exp_pos;
        } else {
            is_float = true;
        }
    }
    if (!has_digits || (*pos < text.size() && is_sql_ident_char(static_cast<unsigned char>(text[*pos])))) {
        *pos = start;
        return false;
    }
    std::string literal = text.substr(start, *pos - start);
    if (is_float) {
        char *end = nullptr;
        float v = std::strtof(literal.c_str(), &end);
        if (end == nullptr || *end != '\0') {
            return false;
        }
        *value = std::make_shared<ast::FloatLit>(v, literal);
    } else {
        char *end = nullptr;
        long v = std::strtol(literal.c_str(), &end, 10);
        if (end == nullptr || *end != '\0' ||
            v < std::numeric_limits<int>::min() || v > std::numeric_limits<int>::max()) {
            return false;
        }
        *value = std::make_shared<ast::IntLit>(static_cast<int>(v));
    }
    *literal_sql = literal;
    return true;
}

static bool is_numeric_ast_value(const std::shared_ptr<ast::Value> &value) {
    return std::dynamic_pointer_cast<ast::IntLit>(value) != nullptr ||
           std::dynamic_pointer_cast<ast::FloatLit>(value) != nullptr;
}

static void normalize_update_term(char *op, std::shared_ptr<ast::Value> *value) {
    if (auto int_lit = std::dynamic_pointer_cast<ast::IntLit>(*value)) {
        if (int_lit->val < 0 && int_lit->val != std::numeric_limits<int>::min()) {
            int_lit->val = -int_lit->val;
            *op = *op == '-' ? '+' : '-';
        }
    } else if (auto float_lit = std::dynamic_pointer_cast<ast::FloatLit>(*value)) {
        if (float_lit->val < 0) {
            float_lit->val = -float_lit->val;
            if (!float_lit->raw.empty() && (float_lit->raw[0] == '-' || float_lit->raw[0] == '+')) {
                float_lit->raw.erase(float_lit->raw.begin());
            }
            *op = *op == '-' ? '+' : '-';
        }
    }
}

static std::string ast_value_to_sql(const std::shared_ptr<ast::Value> &value) {
    if (auto int_lit = std::dynamic_pointer_cast<ast::IntLit>(value)) {
        return std::to_string(int_lit->val);
    }
    if (auto float_lit = std::dynamic_pointer_cast<ast::FloatLit>(value)) {
        if (!float_lit->raw.empty()) {
            return float_lit->raw;
        }
        return std::to_string(float_lit->val);
    }
    if (auto str_lit = std::dynamic_pointer_cast<ast::StringLit>(value)) {
        return "'" + str_lit->val + "'";
    }
    return "0";
}

struct ParsedUpdateAssignment {
    std::shared_ptr<ast::SetClause> clause;
    std::string parser_sql;
    bool has_chained_arithmetic = false;
};

static bool parse_update_assignment(const std::string &assignment, ParsedUpdateAssignment *parsed) {
    size_t eq_pos = find_char_outside_string(assignment, 0, '=');
    if (eq_pos == std::string::npos) {
        return false;
    }
    std::string lhs = trim_sql_copy(assignment.substr(0, eq_pos));
    std::string rhs = trim_sql_copy(assignment.substr(eq_pos + 1));
    size_t lhs_pos = 0;
    std::string lhs_ident;
    if (!parse_identifier_token(lhs, &lhs_pos, &lhs_ident)) {
        return false;
    }
    skip_sql_spaces(lhs, &lhs_pos);
    if (lhs_pos != lhs.size()) {
        return false;
    }

    size_t value_pos = 0;
    std::shared_ptr<ast::Value> direct_value;
    std::string value_sql;
    if (parse_sql_value_literal(rhs, &value_pos, &direct_value, &value_sql)) {
        skip_sql_spaces(rhs, &value_pos);
        if (value_pos == rhs.size()) {
            parsed->clause = std::make_shared<ast::SetClause>(lhs_ident, direct_value);
            parsed->parser_sql = lhs_ident + " = " + value_sql;
            return true;
        }
    }

    size_t rhs_pos = 0;
    std::shared_ptr<ast::Col> rhs_col;
    std::string rhs_col_sql;
    if (!parse_sql_col_ref(rhs, &rhs_pos, &rhs_col, &rhs_col_sql)) {
        return false;
    }
    std::vector<ast::SetRhsTerm> terms;
    while (true) {
        skip_sql_spaces(rhs, &rhs_pos);
        if (rhs_pos == rhs.size()) {
            break;
        }
        if (rhs[rhs_pos] != '+' && rhs[rhs_pos] != '-') {
            return false;
        }
        char op = rhs[rhs_pos++];
        std::shared_ptr<ast::Value> term_value;
        std::string term_sql;
        if (!parse_sql_value_literal(rhs, &rhs_pos, &term_value, &term_sql) ||
            !is_numeric_ast_value(term_value)) {
            return false;
        }
        normalize_update_term(&op, &term_value);
        terms.push_back({op, term_value});
    }

    parsed->clause = std::make_shared<ast::SetClause>(lhs_ident, rhs_col, terms);
    parsed->has_chained_arithmetic = terms.size() > 1;
    parsed->parser_sql = lhs_ident + " = " + rhs_col_sql;
    if (!terms.empty()) {
        parsed->parser_sql += " ";
        parsed->parser_sql.push_back(terms.front().op == '-' ? '-' : '+');
        parsed->parser_sql += ast_value_to_sql(terms.front().val);
    }
    return true;
}

static std::vector<std::string> split_assignments_outside_string(const std::string &set_body) {
    std::vector<std::string> assignments;
    bool in_string = false;
    size_t start = 0;
    for (size_t i = 0; i < set_body.size(); ++i) {
        if (set_body[i] == '\'') {
            in_string = !in_string;
        } else if (!in_string && set_body[i] == ',') {
            assignments.push_back(set_body.substr(start, i - start));
            start = i + 1;
        }
    }
    assignments.push_back(set_body.substr(start));
    return assignments;
}

static bool prepare_update_set_rewrite(const std::string &sql, std::string *parser_sql,
                                       std::vector<std::shared_ptr<ast::SetClause>> *set_clauses) {
    size_t pos = 0;
    skip_sql_spaces(sql, &pos);
    if (!match_keyword_at(sql, pos, "UPDATE")) {
        return false;
    }
    size_t set_pos = find_keyword_outside_string(sql, pos + std::strlen("UPDATE"), "SET");
    if (set_pos == std::string::npos) {
        return false;
    }
    size_t semicolon_pos = find_char_outside_string(sql, set_pos, ';');
    size_t where_pos = find_keyword_outside_string(sql, set_pos + std::strlen("SET"), "WHERE");
    if (where_pos != std::string::npos && semicolon_pos != std::string::npos && where_pos > semicolon_pos) {
        where_pos = std::string::npos;
    }
    size_t set_end = where_pos != std::string::npos ? where_pos :
                     (semicolon_pos != std::string::npos ? semicolon_pos : sql.size());
    std::string set_body = sql.substr(set_pos + std::strlen("SET"), set_end - (set_pos + std::strlen("SET")));
    std::vector<std::string> assignment_texts = split_assignments_outside_string(set_body);
    std::vector<ParsedUpdateAssignment> parsed_assignments;
    parsed_assignments.reserve(assignment_texts.size());
    bool needs_rewrite = false;
    for (auto &assignment : assignment_texts) {
        if (trim_sql_copy(assignment).empty()) {
            return false;
        }
        ParsedUpdateAssignment parsed;
        if (!parse_update_assignment(assignment, &parsed)) {
            return false;
        }
        needs_rewrite = needs_rewrite || parsed.has_chained_arithmetic;
        parsed_assignments.push_back(std::move(parsed));
    }
    if (!needs_rewrite) {
        return false;
    }

    std::string rewritten = sql.substr(0, set_pos + std::strlen("SET"));
    rewritten += " ";
    for (size_t i = 0; i < parsed_assignments.size(); ++i) {
        if (i > 0) {
            rewritten += ", ";
        }
        rewritten += parsed_assignments[i].parser_sql;
        set_clauses->push_back(parsed_assignments[i].clause);
    }
    rewritten += sql.substr(set_end);
    *parser_sql = std::move(rewritten);
    return true;
}

static std::string normalize_sql(const std::string &sql) {
    std::string normalized_sql = sql;
    while (!normalized_sql.empty() && std::isspace(static_cast<unsigned char>(normalized_sql.back()))) {
        normalized_sql.pop_back();
    }
    if (!normalized_sql.empty() && normalized_sql.back() != ';') {
        normalized_sql.push_back(';');
    }
    return normalized_sql;
}

static std::shared_ptr<ast::TreeNode> parse_sql_tree(const std::string &sql) {
    std::string parser_sql = sql;
    std::vector<std::shared_ptr<ast::SetClause>> rewritten_set_clauses;
    bool has_update_set_rewrite = prepare_update_set_rewrite(sql, &parser_sql, &rewritten_set_clauses);
    pthread_mutex_lock(buffer_mutex);
    YY_BUFFER_STATE buf = yy_scan_string(parser_sql.c_str());
    int parse_result = yyparse();
    std::shared_ptr<ast::TreeNode> parse_tree_local = parse_result == 0 ? ast::parse_tree : nullptr;
    yy_delete_buffer(buf);
    pthread_mutex_unlock(buffer_mutex);
    if (parse_result != 0 || parse_tree_local == nullptr) {
        throw RMDBError("parse failure");
    }
    if (has_update_set_rewrite) {
        auto update = std::dynamic_pointer_cast<ast::UpdateStmt>(parse_tree_local);
        if (update == nullptr) {
            throw RMDBError("parse failure");
        }
        update->set_clauses = std::move(rewritten_set_clauses);
    }
    return parse_tree_local;
}

static std::vector<ColMeta> describe_prepared_statement(const std::string &sql, uint8_t result_kind) {
    std::string normalized_sql = normalize_sql(sql);
    char scratch[1];
    int offset = 0;
    Context context(lock_manager.get(), log_manager.get(), nullptr, scratch, &offset);
    auto parse_tree_local = parse_sql_tree(normalized_sql);
    Analyze local_analyze(sm_manager.get());
    std::shared_ptr<Query> query = local_analyze.do_analyze(parse_tree_local);
    std::shared_ptr<Plan> plan = optimizer->plan_query(query, &context);
    bool is_select = false;
    if (auto dml = std::dynamic_pointer_cast<DMLPlan>(plan)) {
        is_select = dml->tag == T_select;
    }
    if (result_kind == 0) {
        if (is_select) {
            throw RMDBError("prepared command is a query");
        }
        return {};
    }
    if (result_kind != 1 || !is_select) {
        throw RMDBError("prepared query has no schema");
    }
    std::shared_ptr<PortalStmt> stmt = portal->start(plan, &context);
    return stmt->root->cols();
}

static ExecResult execute_sql(const std::string &sql, txn_id_t *txn_id, bool *session_serializable,
                              bool keep_txn_open = false) {
    std::string normalized_sql = normalize_sql(sql);
    char scratch[BUFFER_LENGTH];
    int offset = 0;
    Context context(lock_manager.get(), log_manager.get(), nullptr, scratch, &offset);
    context.session_serializable_ = *session_serializable;
    context.skip_wal_flush_ = true;
    bool static_checkpoint_request = IsStaticCheckpointSql(normalized_sql.c_str());
    std::unique_lock<std::shared_mutex> checkpoint_unique_lock(checkpoint_mutex, std::defer_lock);
    std::shared_lock<std::shared_mutex> checkpoint_shared_lock(checkpoint_mutex, std::defer_lock);
    if (static_checkpoint_request) {
        checkpoint_unique_lock.lock();
    } else {
        checkpoint_shared_lock.lock();
    }
    SetTransaction(txn_id, &context);
    try {
        auto parse_tree_local = parse_sql_tree(normalized_sql);
        Analyze local_analyze(sm_manager.get());
        std::shared_ptr<Query> query = local_analyze.do_analyze(parse_tree_local);
        std::shared_ptr<Plan> plan = optimizer->plan_query(query, &context);
        std::shared_ptr<PortalStmt> stmt = portal->start(plan, &context);
        ExecResult result;
        if (stmt->tag == PORTAL_ONE_SELECT) {
            result.is_query = true;
            result.cols = stmt->root->cols();
            for (stmt->root->beginTuple(); !stmt->root->is_end(); stmt->root->nextTuple()) {
                auto rec = stmt->root->Next();
                std::vector<std::vector<uint8_t>> row;
                for (auto &col : result.cols) {
                    const uint8_t *ptr = reinterpret_cast<const uint8_t *>(rec->data + col.offset);
                    row.emplace_back(ptr, ptr + col.len);
                }
                result.rows.push_back(std::move(row));
            }
        } else {
            portal->run(stmt, ql_manager.get(), txn_id, &context);
            result.is_query = false;
        }
        *session_serializable = context.session_serializable_;
        portal->drop();
        if (!keep_txn_open && context.txn_ != nullptr && context.txn_->get_txn_mode() == false &&
            context.txn_->get_state() != TransactionState::COMMITTED &&
            context.txn_->get_state() != TransactionState::ABORTED) {
            txn_manager->commit(context.txn_, context.log_mgr_);
        }
        release_finished_txn(txn_id, &context);
        return result;
    } catch (...) {
        if (context.txn_ != nullptr &&
            context.txn_->get_state() != TransactionState::COMMITTED &&
            context.txn_->get_state() != TransactionState::ABORTED) {
            txn_manager->abort(context.txn_, log_manager.get());
        }
        *txn_id = INVALID_TXN_ID;
        release_finished_txn(txn_id, &context);
        throw;
    }
}

static void send_exec_stream_result(int fd, const ExecResult &result) {
    if (!result.is_query) {
        write_frame(fd, TAG_COMMAND_OK, {});
        return;
    }
    std::vector<uint8_t> meta;
    put_u16(meta, static_cast<uint16_t>(result.cols.size()));
    for (auto &col : result.cols) {
        append_col_def(meta, col);
    }
    write_frame(fd, TAG_META, meta);
    for (auto &row : result.rows) {
        std::vector<uint8_t> payload;
        for (size_t i = 0; i < result.cols.size(); ++i) {
            append_cell(payload, result.cols[i], row[i].data());
        }
        write_frame(fd, TAG_ROW, payload);
    }
    std::vector<uint8_t> end;
    put_u64(end, result.rows.size());
    write_frame(fd, TAG_RESULT_END, end);
}

static void send_error_frame(int fd, uint8_t tag, const std::string &msg) {
    std::vector<uint8_t> payload(msg.begin(), msg.end());
    if (payload.size() > 64 * 1024) payload.resize(64 * 1024);
    write_frame(fd, tag, payload);
}

static void handle_prepare_set(int fd, const Frame &frame, std::unordered_map<uint16_t, PreparedStmt> &dict,
                               txn_id_t *txn_id, bool *session_serializable) {
    if (frame.flags != 0) throw RMDBError("PREPARE_SET flags must be zero");
    size_t off = 0;
    uint16_t count = get_u16(frame.payload, off);
    if (count == 0 || count > 256) throw RMDBError("invalid statement count");
    std::unordered_map<uint16_t, PreparedStmt> next;
    std::vector<uint16_t> order;
    for (uint16_t i = 0; i < count; ++i) {
        PreparedStmt stmt;
        stmt.id = get_u16(frame.payload, off);
        if (stmt.id == 0 || next.count(stmt.id)) throw RMDBError("invalid statement id");
        stmt.result_kind = get_u8(frame.payload, off);
        uint16_t param_count = get_u16(frame.payload, off);
        stmt.param_types.reserve(param_count);
        for (uint16_t p = 0; p < param_count; ++p) {
            uint8_t type = get_u8(frame.payload, off);
            wire_type_to_col(type);
            stmt.param_types.push_back(type);
        }
        uint32_t sql_len = get_u32(frame.payload, off);
        if (off + sql_len > frame.payload.size()) throw RMDBError("truncated prepared SQL");
        stmt.sql.assign(reinterpret_cast<const char *>(frame.payload.data() + off), sql_len);
        off += sql_len;
        std::vector<std::string> dummy;
        for (auto type : stmt.param_types) dummy.push_back(dummy_literal(type));
        std::string analyzable_sql = bind_sql(stmt, dummy);
        stmt.cols = describe_prepared_statement(analyzable_sql, stmt.result_kind);
        order.push_back(stmt.id);
        next.emplace(stmt.id, std::move(stmt));
    }
    if (off != frame.payload.size()) throw RMDBError("PREPARE_SET trailing bytes");
    std::vector<uint8_t> out;
    put_u16(out, count);
    for (auto id : order) {
        auto &stmt = next.at(id);
        put_u16(out, stmt.id);
        put_u16(out, static_cast<uint16_t>(stmt.cols.size()));
        for (auto &col : stmt.cols) append_col_def(out, col);
    }
    dict = std::move(next);
    write_frame(fd, TAG_PREPARE_OK, out);
}

static void send_batch_result(int fd, uint16_t executed, uint8_t status, uint16_t failed,
                              const std::string &diagnostic,
                              const std::vector<std::pair<uint16_t, ExecResult>> &results) {
    std::vector<uint8_t> out;
    put_u16(out, executed);
    out.push_back(status);
    put_u16(out, failed);
    std::string diag = diagnostic.substr(0, 64 * 1024);
    put_u32(out, static_cast<uint32_t>(diag.size()));
    out.insert(out.end(), diag.begin(), diag.end());
    put_u16(out, static_cast<uint16_t>(results.size()));
    for (auto &entry : results) {
        put_u16(out, entry.first);
        put_u32(out, static_cast<uint32_t>(entry.second.rows.size()));
        for (auto &row : entry.second.rows) {
            for (size_t i = 0; i < entry.second.cols.size(); ++i) {
                append_cell(out, entry.second.cols[i], row[i].data());
            }
        }
    }
    write_frame(fd, TAG_BATCH_RESULT, out);
}

static void handle_exec_batch(int fd, const Frame &frame, const std::unordered_map<uint16_t, PreparedStmt> &dict,
                              txn_id_t *txn_id, bool *session_serializable) {
    if (frame.flags != FLAG_AUTO_ABORT) throw RMDBError("EXEC_BATCH requires AUTO_ABORT");
    size_t off = 0;
    uint16_t op_count = get_u16(frame.payload, off);
    if (op_count == 0 || op_count > 256) throw RMDBError("invalid operation count");
    std::vector<std::pair<uint16_t, ExecResult>> results;
    uint16_t executed = 0;
    bool had_open_txn = false;
    if (*txn_id != INVALID_TXN_ID) {
        Transaction *open_txn = txn_manager->get_transaction(*txn_id);
        had_open_txn = open_txn != nullptr && open_txn->get_state() != TransactionState::COMMITTED &&
                       open_txn->get_state() != TransactionState::ABORTED;
    }
    try {
        for (uint16_t op = 0; op < op_count; ++op) {
            uint16_t stmt_id = get_u16(frame.payload, off);
            auto it = dict.find(stmt_id);
            if (it == dict.end()) throw RMDBError("unknown statement id");
            const PreparedStmt &stmt = it->second;
            std::vector<std::string> params;
            for (auto type : stmt.param_types) {
                params.push_back(parse_bound_literal(frame.payload, off, type));
            }
            ExecResult result = execute_sql(bind_sql(stmt, params), txn_id, session_serializable, true);
            if (stmt.result_kind == 1) {
                results.emplace_back(op, std::move(result));
            }
            executed++;
        }
        if (off != frame.payload.size()) throw RMDBError("EXEC_BATCH trailing bytes");
        if (!had_open_txn && *txn_id != INVALID_TXN_ID) {
            Transaction *open_txn = txn_manager->get_transaction(*txn_id);
            if (open_txn != nullptr && open_txn->get_state() != TransactionState::COMMITTED &&
                open_txn->get_state() != TransactionState::ABORTED) {
                txn_manager->commit(open_txn, log_manager.get());
            }
            txn_manager->release_transaction(*txn_id);
            *txn_id = INVALID_TXN_ID;
        }
        send_batch_result(fd, executed, 0, 0xffff, "", results);
    } catch (TransactionAbortException &e) {
        send_batch_result(fd, executed, 1, executed, e.GetInfo(), {});
    } catch (RMDBError &e) {
        send_batch_result(fd, executed, 2, executed, e.what(), {});
    }
}

static void handle_wire_connection(int fd) {
    uint8_t handshake[8];
    if (!read_exact(fd, handshake, sizeof(handshake))) return;
    if (memcmp(handshake, "RMDB", 4) != 0 || handshake[4] != 0 || handshake[5] != 3 ||
        handshake[6] != 0 || handshake[7] != 0) {
        return;
    }
    if (!write_all(fd, handshake, sizeof(handshake))) return;
    txn_id_t txn_id = INVALID_TXN_ID;
    bool session_serializable = false;
    std::unordered_map<uint16_t, PreparedStmt> prepared;
    while (true) {
        Frame frame;
        try {
            if (!read_frame(fd, frame)) break;
            if (frame.tag == TAG_EXEC_STREAM) {
                if (frame.flags != 0 || frame.payload.empty()) throw RMDBError("invalid EXEC_STREAM");
                std::string sql(reinterpret_cast<const char *>(frame.payload.data()), frame.payload.size());
                ExecResult result = execute_sql(sql, &txn_id, &session_serializable);
                send_exec_stream_result(fd, result);
            } else if (frame.tag == TAG_PREPARE_SET) {
                handle_prepare_set(fd, frame, prepared, &txn_id, &session_serializable);
            } else if (frame.tag == TAG_EXEC_BATCH) {
                handle_exec_batch(fd, frame, prepared, &txn_id, &session_serializable);
            } else {
                throw RMDBError("unknown frame tag");
            }
        } catch (TransactionAbortException &e) {
            send_error_frame(fd, TAG_TRANSACTION_ABORT, e.GetInfo());
        } catch (RMDBError &e) {
            send_error_frame(fd, TAG_ERROR, e.what());
        }
    }
    if (txn_id != INVALID_TXN_ID) {
        Transaction *open_txn = txn_manager->get_transaction(txn_id);
        if (open_txn != nullptr && open_txn->get_state() != TransactionState::COMMITTED &&
            open_txn->get_state() != TransactionState::ABORTED) {
            txn_manager->abort(open_txn, log_manager.get());
        }
        txn_manager->release_transaction(txn_id);
    }
}
}  // namespace wire

void *client_handler(void *sock_fd) {
    int fd = *((int *)sock_fd);
    pthread_mutex_unlock(sockfd_mutex);

    uint8_t peek[8];
    ssize_t peeked = recv(fd, peek, sizeof(peek), MSG_PEEK);
    if (peeked == 8 && memcmp(peek, "RMDB", 4) == 0) {
        wire::handle_wire_connection(fd);
        close(fd);
        pthread_exit(NULL);
    }

    int i_recvBytes;
    // 接收客户端发送的请求
    char data_recv[BUFFER_LENGTH];
    // 需要返回给客户端的结果
    char *data_send = new char[BUFFER_LENGTH];
    // 需要返回给客户端的结果的长度
    int offset = 0;
    // 记录客户端当前正在执行的事务ID
    txn_id_t txn_id = INVALID_TXN_ID;
    bool session_serializable = false;

    while (true) {
        memset(data_recv, 0, BUFFER_LENGTH);

        i_recvBytes = read(fd, data_recv, BUFFER_LENGTH);

        if (i_recvBytes == 0) {
            break;
        }
        if (i_recvBytes == -1) {
            break;
        }

        if (strcmp(data_recv, "exit") == 0) {
            break;
        }
        if (strcmp(data_recv, "crash") == 0) {
            exit(1);
        }

        memset(data_send, '\0', BUFFER_LENGTH);
        offset = 0;

        // 开启事务，初始化系统所需的上下文信息（包括事务对象指针、锁管理器指针、日志管理器指针、存放结果的buffer、记录结果长度的变量）
        Context *context = new Context(lock_manager.get(), log_manager.get(), nullptr, data_send, &offset);
        context->session_serializable_ = session_serializable;
        context->skip_wal_flush_ = true;
        std::string normalized_sql = wire::normalize_sql(data_recv);
        bool static_checkpoint_request = IsStaticCheckpointSql(normalized_sql.c_str());
        std::unique_lock<std::shared_mutex> checkpoint_unique_lock(checkpoint_mutex, std::defer_lock);
        std::shared_lock<std::shared_mutex> checkpoint_shared_lock(checkpoint_mutex, std::defer_lock);
        if (static_checkpoint_request) {
            checkpoint_unique_lock.lock();
        } else {
            checkpoint_shared_lock.lock();
        }
        SetTransaction(&txn_id, context);
        std::string parser_sql = normalized_sql;
        std::vector<std::shared_ptr<ast::SetClause>> rewritten_set_clauses;
        bool has_update_set_rewrite =
            wire::prepare_update_set_rewrite(normalized_sql, &parser_sql, &rewritten_set_clauses);

        // flex/bison 使用全局状态，解析必须串行；但语义分析及之后的阶段
        // 只读取共享 catalog，移出全局锁以提升多连接并发度
        pthread_mutex_lock(buffer_mutex);
        YY_BUFFER_STATE buf = yy_scan_string(parser_sql.c_str());
        int parse_result = yyparse();
        std::shared_ptr<ast::TreeNode> parse_tree_local =
            parse_result == 0 ? ast::parse_tree : nullptr;
        yy_delete_buffer(buf);
        pthread_mutex_unlock(buffer_mutex);
        if (parse_result == 0 && has_update_set_rewrite && parse_tree_local != nullptr) {
            auto update = std::dynamic_pointer_cast<ast::UpdateStmt>(parse_tree_local);
            if (update == nullptr) {
                parse_result = 1;
            } else {
                update->set_clauses = std::move(rewritten_set_clauses);
            }
        }
        if (parse_result == 0) {
            if (parse_tree_local != nullptr) {
                try {
                    // analyze and rewrite
                    // Analyze 内部有 per-query 状态，必须每条语句使用独立实例以保证线程安全
                    Analyze local_analyze(sm_manager.get());
                    std::shared_ptr<Query> query = local_analyze.do_analyze(parse_tree_local);
                    // 优化器
                    std::shared_ptr<Plan> plan = optimizer->plan_query(query, context);
                    // portal
                    std::shared_ptr<PortalStmt> portalStmt = portal->start(plan, context);
                    portal->run(portalStmt, ql_manager.get(), &txn_id, context);
                    session_serializable = context->session_serializable_;
                    portal->drop();
                } catch (TransactionAbortException &e) {
                    // 事务需要回滚，需要把abort信息返回给客户端并写入output.txt文件中
                    std::string str = "abort\n";
                    memcpy(data_send, str.c_str(), str.length());
                    data_send[str.length()] = '\0';
                    offset = str.length();

                    // 回滚事务
                    txn_manager->abort(context->txn_, log_manager.get());
                    txn_id = INVALID_TXN_ID;

                    std::fstream outfile;
                    if (output_file_enabled.load()) {
                        outfile.open("output.txt", std::ios::out | std::ios::app);
                        outfile << str;
                        outfile.close();
                    }
                } catch (RMDBError &e) {
                    // 遇到异常，需要打印failure到output.txt文件中，并发异常信息返回给客户端
                    memcpy(data_send, e.what(), e.get_msg_len());
                    data_send[e.get_msg_len()] = '\n';
                    data_send[e.get_msg_len() + 1] = '\0';
                    offset = e.get_msg_len() + 1;

                    // Any statement error invalidates the whole transaction;
                    // otherwise earlier writes could still be committed.
                    if (context->txn_ != nullptr &&
                        context->txn_->get_state() != TransactionState::COMMITTED &&
                        context->txn_->get_state() != TransactionState::ABORTED) {
                        txn_manager->abort(context->txn_, log_manager.get());
                    }
                    txn_id = INVALID_TXN_ID;

                    // 将报错信息写入output.txt
                    std::fstream outfile;
                    if (output_file_enabled.load()) {
                        outfile.open("output.txt",std::ios::out | std::ios::app);
                        outfile << "failure\n";
                        outfile.close();
                    }
                }
            }
        } else {
            std::string str = "failure\n";
            memcpy(data_send, str.c_str(), str.length());
            data_send[str.length()] = '\0';
            offset = str.length();

            std::fstream outfile;
            if (output_file_enabled.load()) {
                outfile.open("output.txt", std::ios::out | std::ios::app);
                outfile << str;
                outfile.close();
            }
        }
        // 如果是单条语句，需要按照一个完整的事务来执行，所以执行完当前语句后，自动提交事务
        // 注意：必须先提交再回复客户端，保证客户端收到成功响应时事务已提交（跨连接读己之写）
        if(context->txn_ != nullptr && context->txn_->get_txn_mode() == false &&
           context->txn_->get_state() != TransactionState::COMMITTED &&
           context->txn_->get_state() != TransactionState::ABORTED)
        {
            txn_manager->commit(context->txn_, context->log_mgr_);
        }
        // future TODO: 格式化 sql_handler.result, 传给客户端
        // send result with fixed format, use protobuf in the future
        bool write_failed = write(fd, data_send, offset + 1) == -1;
        // 回收已结束事务的对象，避免长时间压测下内存无限增长
        if (context->txn_ != nullptr) {
            txn_id_t finished_id = context->txn_->get_transaction_id();
            TransactionState state = context->txn_->get_state();
            if (state == TransactionState::COMMITTED || state == TransactionState::ABORTED) {
                txn_manager->release_transaction(finished_id);
                if (txn_id == finished_id) {
                    txn_id = INVALID_TXN_ID;
                }
            }
        }
        delete context;
        if (write_failed) {
            break;
        }
    }

    // 连接断开时回滚未结束的显式事务，避免其阻塞版本回收
    if (txn_id != INVALID_TXN_ID) {
        Transaction *open_txn = txn_manager->get_transaction(txn_id);
        if (open_txn != nullptr && open_txn->get_state() != TransactionState::COMMITTED &&
            open_txn->get_state() != TransactionState::ABORTED) {
            txn_manager->abort(open_txn, log_manager.get());
        }
        txn_manager->release_transaction(txn_id);
        txn_id = INVALID_TXN_ID;
    }

    // Clear
    close(fd);           // close a file descriptor.
    delete[] data_send;
    pthread_exit(NULL);  // terminate calling thread!
}

void start_server() {
    // init mutex
    buffer_mutex = (pthread_mutex_t *)malloc(sizeof(pthread_mutex_t));
    sockfd_mutex = (pthread_mutex_t *)malloc(sizeof(pthread_mutex_t));
    pthread_mutex_init(buffer_mutex, nullptr);
    pthread_mutex_init(sockfd_mutex, nullptr);

    int sockfd_server;
    int fd_temp;
    struct sockaddr_in s_addr_in {};

    // 初始化连接
    sockfd_server = socket(AF_INET, SOCK_STREAM, 0);  // ipv4,TCP
    assert(sockfd_server != -1);
    int val = 1;
    setsockopt(sockfd_server, SOL_SOCKET, SO_REUSEADDR, &val, sizeof(val));

    // before bind(), set the attr of structure sockaddr.
    memset(&s_addr_in, 0, sizeof(s_addr_in));
    s_addr_in.sin_family = AF_INET;
    s_addr_in.sin_addr.s_addr = htonl(INADDR_ANY);
    s_addr_in.sin_port = htons(SOCK_PORT);
    fd_temp = bind(sockfd_server, (struct sockaddr *)(&s_addr_in), sizeof(s_addr_in));
    if (fd_temp == -1) {
        std::cout << "Bind error!" << std::endl;
        exit(1);
    }

    fd_temp = listen(sockfd_server, MAX_CONN_LIMIT);
    if (fd_temp == -1) {
        std::cout << "Listen error!" << std::endl;
        exit(1);
    }

    while (!should_exit) {
        pthread_t thread_id;
        struct sockaddr_in s_addr_client {};
        int client_length = sizeof(s_addr_client);

        if (setjmp(jmpbuf)) {
            std::cout << "Break from Server Listen Loop\n";
            break;
        }

        // Block here. Until server accepts a new connection.
        pthread_mutex_lock(sockfd_mutex);
        int sockfd = accept(sockfd_server, (struct sockaddr *)(&s_addr_client), (socklen_t *)(&client_length));
        if (sockfd == -1) {
            std::cout << "Accept error!" << std::endl;
            continue;  // ignore current socket ,continue while loop.
        }
        // 禁用 Nagle 算法：TPCC 负载为高频小包请求-响应，Nagle+延迟ACK会显著放大每条语句的往返延迟
        int nodelay = 1;
        setsockopt(sockfd, IPPROTO_TCP, TCP_NODELAY, &nodelay, sizeof(nodelay));
        
        // 和客户端建立连接，并开启一个线程负责处理客户端请求
        if (pthread_create(&thread_id, nullptr, &client_handler, (void *)(&sockfd)) != 0) {
            std::cout << "Create thread fail!" << std::endl;
            break;  // break while loop
        }

    }

    // Clear
    std::cout << " Try to close all client-connection.\n";
    int ret = shutdown(sockfd_server, SHUT_WR);  // shut down the all or part of a full-duplex connection.
    if(ret == -1) { printf("%s\n", strerror(errno)); }
//    assert(ret != -1);
    sm_manager->close_db();
    std::cout << " DB has been closed.\n";
    std::cout << "Server shuts down." << std::endl;
}

int main(int argc, char **argv) {
    if (argc != 2) {
        // 需要指定数据库名称
        std::cerr << "Usage: " << argv[0] << " <database>" << std::endl;
        exit(1);
    }

    signal(SIGINT, sigint_handler);
    try {
        std::cout << "\n"
                     "  _____  __  __ _____  ____  \n"
                     " |  __ \\|  \\/  |  __ \\|  _ \\ \n"
                     " | |__) | \\  / | |  | | |_) |\n"
                     " |  _  /| |\\/| | |  | |  _ < \n"
                     " | | \\ \\| |  | | |__| | |_) |\n"
                     " |_|  \\_\\_|  |_|_____/|____/ \n"
                     "\n"
                     "Welcome to RMDB!\n"
                     "Type 'help;' for help.\n"
                     "\n";
        // Database name is passed by args
        std::string db_name = argv[1];
        if (!sm_manager->is_dir(db_name)) {
            // Database not found, create a new one
            sm_manager->create_db(db_name);
        }
        // Open database
        sm_manager->open_db(db_name, false);
        ql_manager->set_recovery_manager(recovery.get());

        // recovery database
        recovery->analyze();
        recovery->redo();
        recovery->undo();
        
        // 开启服务端，开始接受客户端连接
        start_server();
    } catch (RMDBError &e) {
        std::cerr << e.what() << std::endl;
        exit(1);
    }
    return 0;
}
