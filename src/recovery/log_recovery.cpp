#include "log_recovery.h"

#include <fstream>

#include "index/ix.h"
#include "record/rm_scan.h"

namespace {

std::string LogTableName(LogRecord* log_record) {
    switch (log_record->log_type_) {
        case LogType::INSERT: {
            auto* record = static_cast<InsertLogRecord*>(log_record);
            return std::string(record->table_name_, record->table_name_size_);
        }
        case LogType::DELETE: {
            auto* record = static_cast<DeleteLogRecord*>(log_record);
            return std::string(record->table_name_, record->table_name_size_);
        }
        case LogType::UPDATE: {
            auto* record = static_cast<UpdateLogRecord*>(log_record);
            return std::string(record->table_name_, record->table_name_size_);
        }
        default:
            return "";
    }
}

void DeleteIndexes(SmManager* sm_manager, const std::string& tab_name, const RmRecord& rec, const Rid& rid) {
    TabMeta& tab = sm_manager->db_.get_table(tab_name);
    for (auto& index : tab.indexes) {
        auto ih = sm_manager->ihs_.at(sm_manager->get_ix_manager()->get_index_name(tab_name, index.cols)).get();
        auto key = SmManager::make_index_key(index, rec.data);
        ih->delete_entry(key.data(), nullptr);
    }
}

void InsertIndexes(SmManager* sm_manager, const std::string& tab_name, const RmRecord& rec, const Rid& rid) {
    TabMeta& tab = sm_manager->db_.get_table(tab_name);
    for (auto& index : tab.indexes) {
        auto ih = sm_manager->ihs_.at(sm_manager->get_ix_manager()->get_index_name(tab_name, index.cols)).get();
        auto key = SmManager::make_index_key(index, rec.data);
        std::vector<Rid> existing;
        if (!ih->get_value(key.data(), &existing, nullptr)) {
            ih->insert_entry(key.data(), rid, nullptr);
        }
    }
}

}  // namespace

int RecoveryManager::checkpoint_offset() {
    std::ifstream ifs(RESTART_FILE_NAME);
    int offset = 0;
    if (ifs.good()) {
        ifs >> offset;
    }
    if (offset < 0 || offset > disk_manager_->get_file_size(LOG_FILE_NAME)) {
        return 0;
    }
    return offset;
}

std::unique_ptr<LogRecord> RecoveryManager::deserialize_log(const char* data) {
    LogType type = *reinterpret_cast<const LogType*>(data + OFFSET_LOG_TYPE);
    std::unique_ptr<LogRecord> log_record;
    switch (type) {
        case LogType::UPDATE:
            log_record = std::make_unique<UpdateLogRecord>();
            break;
        case LogType::INSERT:
            log_record = std::make_unique<InsertLogRecord>();
            break;
        case LogType::DELETE:
            log_record = std::make_unique<DeleteLogRecord>();
            break;
        case LogType::begin:
            log_record = std::make_unique<BeginLogRecord>();
            break;
        case LogType::commit:
            log_record = std::make_unique<CommitLogRecord>();
            break;
        case LogType::ABORT:
            log_record = std::make_unique<AbortLogRecord>();
            break;
        case LogType::CHECKPOINT:
            log_record = std::make_unique<CheckpointLogRecord>();
            break;
        default:
            throw InternalError("unknown log record type");
    }
    log_record->deserialize(data);
    return log_record;
}

void RecoveryManager::load_logs() {
    logs_.clear();
    undo_list_.clear();
    redo_list_.clear();

    int offset = checkpoint_offset();
    int bytes = 0;
    while ((bytes = disk_manager_->read_log(buffer_.buffer_, LOG_HEADER_SIZE, offset)) == LOG_HEADER_SIZE) {
        uint32_t len = *reinterpret_cast<uint32_t*>(buffer_.buffer_ + OFFSET_LOG_TOT_LEN);
        if (len < LOG_HEADER_SIZE || len > LOG_BUFFER_SIZE) {
            break;
        }
        int read_bytes = disk_manager_->read_log(buffer_.buffer_, len, offset);
        if (read_bytes != static_cast<int>(len)) {
            break;
        }
        logs_.push_back(deserialize_log(buffer_.buffer_));
        offset += len;
    }
}

void RecoveryManager::ensure_page_exists(RmFileHandle* fh, page_id_t page_no) {
    while (fh->file_hdr_.num_pages <= page_no) {
        RmPageHandle page_handle = fh->create_new_page_handle();
        buffer_pool_manager_->unpin_page(page_handle.page->get_page_id(), true);
        disk_manager_->write_page(fh->GetFd(), RM_FILE_HDR_PAGE, reinterpret_cast<char*>(&fh->file_hdr_),
                                  sizeof(fh->file_hdr_));
    }
}

bool RecoveryManager::record_exists(RmFileHandle* fh, const Rid& rid) {
    if (rid.page_no < RM_FIRST_RECORD_PAGE || rid.page_no >= fh->file_hdr_.num_pages) {
        return false;
    }
    return fh->is_record(rid);
}

void RecoveryManager::analyze() {
    load_logs();
    for (auto& log_record : logs_) {
        switch (log_record->log_type_) {
            case LogType::begin:
                undo_list_.insert(log_record->log_tid_);
                break;
            case LogType::commit:
                undo_list_.erase(log_record->log_tid_);
                redo_list_.insert(log_record->log_tid_);
                break;
            case LogType::ABORT:
                break;
            default:
                break;
        }
    }
}

void RecoveryManager::apply_redo(LogRecord* log_record) {
    std::string tab_name = LogTableName(log_record);
    if (tab_name.empty() || !sm_manager_->db_.is_table(tab_name)) {
        return;
    }
    RmFileHandle* fh = sm_manager_->fhs_.at(tab_name).get();

    switch (log_record->log_type_) {
        case LogType::INSERT: {
            auto* record = static_cast<InsertLogRecord*>(log_record);
            ensure_page_exists(fh, record->rid_.page_no);
            if (!record_exists(fh, record->rid_)) {
                fh->insert_record(record->rid_, record->insert_value_.data);
                InsertIndexes(sm_manager_, tab_name, record->insert_value_, record->rid_);
            }
            break;
        }
        case LogType::DELETE: {
            auto* record = static_cast<DeleteLogRecord*>(log_record);
            if (record_exists(fh, record->rid_)) {
                auto cur = fh->get_record(record->rid_, nullptr);
                DeleteIndexes(sm_manager_, tab_name, *cur, record->rid_);
                fh->delete_record(record->rid_, nullptr);
            }
            break;
        }
        case LogType::UPDATE: {
            auto* record = static_cast<UpdateLogRecord*>(log_record);
            ensure_page_exists(fh, record->rid_.page_no);
            if (record_exists(fh, record->rid_)) {
                auto cur = fh->get_record(record->rid_, nullptr);
                DeleteIndexes(sm_manager_, tab_name, *cur, record->rid_);
                fh->update_record(record->rid_, record->new_value_.data, nullptr);
                InsertIndexes(sm_manager_, tab_name, record->new_value_, record->rid_);
            }
            break;
        }
        default:
            break;
    }
}

void RecoveryManager::redo() {
    for (auto& log_record : logs_) {
        if (redo_list_.count(log_record->log_tid_) == 0) {
            continue;
        }
        apply_redo(log_record.get());
    }
}

void RecoveryManager::apply_undo(LogRecord* log_record) {
    std::string tab_name = LogTableName(log_record);
    if (tab_name.empty() || !sm_manager_->db_.is_table(tab_name)) {
        return;
    }
    RmFileHandle* fh = sm_manager_->fhs_.at(tab_name).get();

    switch (log_record->log_type_) {
        case LogType::INSERT: {
            auto* record = static_cast<InsertLogRecord*>(log_record);
            if (record_exists(fh, record->rid_)) {
                auto cur = fh->get_record(record->rid_, nullptr);
                DeleteIndexes(sm_manager_, tab_name, *cur, record->rid_);
                fh->delete_record(record->rid_, nullptr);
            }
            break;
        }
        case LogType::DELETE: {
            auto* record = static_cast<DeleteLogRecord*>(log_record);
            ensure_page_exists(fh, record->rid_.page_no);
            if (!record_exists(fh, record->rid_)) {
                fh->insert_record(record->rid_, record->delete_value_.data);
            } else {
                fh->update_record(record->rid_, record->delete_value_.data, nullptr);
            }
            InsertIndexes(sm_manager_, tab_name, record->delete_value_, record->rid_);
            break;
        }
        case LogType::UPDATE: {
            auto* record = static_cast<UpdateLogRecord*>(log_record);
            ensure_page_exists(fh, record->rid_.page_no);
            if (record_exists(fh, record->rid_)) {
                auto cur = fh->get_record(record->rid_, nullptr);
                DeleteIndexes(sm_manager_, tab_name, *cur, record->rid_);
                fh->update_record(record->rid_, record->old_value_.data, nullptr);
                InsertIndexes(sm_manager_, tab_name, record->old_value_, record->rid_);
            }
            break;
        }
        default:
            break;
    }
}

void RecoveryManager::undo() {
    for (auto it = logs_.rbegin(); it != logs_.rend(); ++it) {
        if (undo_list_.count((*it)->log_tid_) == 0) {
            continue;
        }
        apply_undo(it->get());
    }
    flush_all_table_pages();
}

void RecoveryManager::flush_all_table_pages() {
    for (auto& entry : sm_manager_->fhs_) {
        RmFileHandle* fh = entry.second.get();
        disk_manager_->write_page(fh->GetFd(), RM_FILE_HDR_PAGE, reinterpret_cast<char*>(&fh->file_hdr_),
                                  sizeof(fh->file_hdr_));
        buffer_pool_manager_->flush_all_pages(fh->GetFd());
    }
    for (auto& table_entry : sm_manager_->fhs_) {
        TabMeta& tab = sm_manager_->db_.get_table(table_entry.first);
        for (auto& index : tab.indexes) {
            sm_manager_->rebuild_index(table_entry.first, index);
        }
    }
    sm_manager_->flush_meta();
}

void RecoveryManager::create_static_checkpoint(LogManager* log_manager) {
    log_manager->flush_log_to_disk();
    int offset = disk_manager_->get_file_size(LOG_FILE_NAME);
    CheckpointLogRecord checkpoint;
    log_manager->add_log_to_buffer(&checkpoint);
    log_manager->flush_log_to_disk();
    flush_all_table_pages();

    std::ofstream ofs(RESTART_FILE_NAME, std::ios::trunc);
    ofs << offset;
    ofs.close();
}
