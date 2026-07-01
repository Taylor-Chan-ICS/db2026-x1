#pragma once

#include <map>
#include <memory>
#include <set>
#include <unordered_map>
#include <vector>
#include <functional>

#include "log_manager.h"
#include "storage/disk_manager.h"
#include "system/sm_manager.h"

static const std::string RESTART_FILE_NAME = "db.restart";

class RedoLogsInPage {
public:
    RedoLogsInPage() { table_file_ = nullptr; }
    RmFileHandle* table_file_;
    std::vector<lsn_t> redo_logs_;
};

class RecoveryManager {
public:
    RecoveryManager(DiskManager* disk_manager, BufferPoolManager* buffer_pool_manager, SmManager* sm_manager) {
        disk_manager_ = disk_manager;
        buffer_pool_manager_ = buffer_pool_manager;
        sm_manager_ = sm_manager;
    }

    void analyze();
    void redo();
    void undo();
    void create_static_checkpoint(LogManager* log_manager);

private:
    int checkpoint_offset();
    void load_logs();
    void scan_logs(const std::function<void(std::unique_ptr<LogRecord>)>& visitor);
    std::unique_ptr<LogRecord> deserialize_log(const char* data);
    void apply_redo(LogRecord* log_record);
    void apply_undo(LogRecord* log_record);
    void flush_all_table_pages(bool rebuild_indexes);
    void ensure_page_exists(RmFileHandle* fh, page_id_t page_no);
    bool record_exists(RmFileHandle* fh, const Rid& rid);

    std::vector<std::unique_ptr<LogRecord>> logs_;
    std::set<txn_id_t> undo_list_;
    std::set<txn_id_t> redo_list_;

    LogBuffer buffer_;
    DiskManager* disk_manager_;
    BufferPoolManager* buffer_pool_manager_;
    SmManager* sm_manager_;
};
