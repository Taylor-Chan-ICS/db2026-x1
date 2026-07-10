#include "rm_file_handle.h"

std::unique_ptr<RmRecord> RmFileHandle::get_record(const Rid &rid, Context *context) const {
    (void)context;
    std::shared_lock<std::shared_mutex> lock(latch_);
    if (rid.slot_no < 0 || rid.slot_no >= file_hdr_.num_records_per_page) {
        throw RecordNotFoundError(rid.page_no, rid.slot_no);
    }

    RmPageHandle page_handle = fetch_page_handle(rid.page_no);
    if (!Bitmap::is_set(page_handle.bitmap, rid.slot_no)) {
        buffer_pool_manager_->unpin_page(page_handle.page->get_page_id(), false);
        throw RecordNotFoundError(rid.page_no, rid.slot_no);
    }

    auto record = std::make_unique<RmRecord>(file_hdr_.record_size, page_handle.get_slot(rid.slot_no));
    buffer_pool_manager_->unpin_page(page_handle.page->get_page_id(), false);
    return record;
}

std::unique_ptr<RmRecord> RmFileHandle::get_record_if_exists(const Rid &rid, Context *context) const {
    (void)context;
    std::shared_lock<std::shared_mutex> lock(latch_);
    if (rid.page_no < RM_FIRST_RECORD_PAGE || rid.page_no >= file_hdr_.num_pages ||
        rid.slot_no < 0 || rid.slot_no >= file_hdr_.num_records_per_page) {
        return nullptr;
    }

    RmPageHandle page_handle = fetch_page_handle(rid.page_no);
    if (!Bitmap::is_set(page_handle.bitmap, rid.slot_no)) {
        buffer_pool_manager_->unpin_page(page_handle.page->get_page_id(), false);
        return nullptr;
    }

    auto record = std::make_unique<RmRecord>(file_hdr_.record_size, page_handle.get_slot(rid.slot_no));
    buffer_pool_manager_->unpin_page(page_handle.page->get_page_id(), false);
    return record;
}

Rid RmFileHandle::insert_record(char *buf, Context *context) {
    (void)context;
    std::unique_lock<std::shared_mutex> lock(latch_);
    RmPageHandle page_handle = create_insert_page_handle();
    Rid rid = insert_record_to_page(page_handle, buf);
    unpin_insert_page(page_handle, true);
    return rid;
}

Rid RmFileHandle::insert_record_with_log(char *buf, Context *context, const std::string &tab_name) {
    std::unique_lock<std::shared_mutex> lock(latch_);
    RmPageHandle page_handle = create_page_handle();

    int slot_no = Bitmap::first_bit(false, page_handle.bitmap, file_hdr_.num_records_per_page);
    if (slot_no == file_hdr_.num_records_per_page) {
        buffer_pool_manager_->unpin_page(page_handle.page->get_page_id(), false);
        throw InternalError("RmFileHandle::insert_record_with_log failed to find free slot");
    }

    Rid rid{page_handle.page->get_page_id().page_no, slot_no};
    if (context != nullptr && context->txn_ != nullptr && context->log_mgr_ != nullptr) {
        RmRecord rec(file_hdr_.record_size, buf);
        InsertLogRecord log_record(context->txn_->get_transaction_id(), rec, rid, tab_name);
        log_record.prev_lsn_ = context->txn_->get_prev_lsn();
        lsn_t lsn = context->log_mgr_->add_log_to_buffer(&log_record);
        context->txn_->set_prev_lsn(lsn);
        if (!context->skip_wal_flush_) {
            context->log_mgr_->flush_log_to_disk();
        }
    }

    memcpy(page_handle.get_slot(slot_no), buf, file_hdr_.record_size);
    Bitmap::set(page_handle.bitmap, slot_no);
    page_handle.page_hdr->num_records++;

    if (page_handle.page_hdr->num_records == file_hdr_.num_records_per_page) {
        file_hdr_.first_free_page_no = page_handle.page_hdr->next_free_page_no;
        page_handle.page_hdr->next_free_page_no = RM_NO_PAGE;
    }

    buffer_pool_manager_->unpin_page(page_handle.page->get_page_id(), true);
    return rid;
}

RmPageHandle RmFileHandle::create_insert_page_handle() {
    return create_page_handle();
}

Rid RmFileHandle::insert_record_to_page(RmPageHandle &page_handle, char *buf) {
    int slot_no = Bitmap::first_bit(false, page_handle.bitmap, file_hdr_.num_records_per_page);
    if (slot_no == file_hdr_.num_records_per_page) {
        throw InternalError("RmFileHandle::insert_record_to_page failed to find free slot");
    }

    memcpy(page_handle.get_slot(slot_no), buf, file_hdr_.record_size);
    Bitmap::set(page_handle.bitmap, slot_no);
    page_handle.page_hdr->num_records++;

    if (page_handle.page_hdr->num_records == file_hdr_.num_records_per_page) {
        file_hdr_.first_free_page_no = page_handle.page_hdr->next_free_page_no;
        page_handle.page_hdr->next_free_page_no = RM_NO_PAGE;
    }

    return Rid{page_handle.page->get_page_id().page_no, slot_no};
}

bool RmFileHandle::is_insert_page_full(const RmPageHandle &page_handle) const {
    return page_handle.page_hdr->num_records == file_hdr_.num_records_per_page;
}

void RmFileHandle::unpin_insert_page(RmPageHandle &page_handle, bool is_dirty) {
    buffer_pool_manager_->unpin_page(page_handle.page->get_page_id(), is_dirty);
}

void RmFileHandle::insert_record(const Rid &rid, char *buf) {
    std::unique_lock<std::shared_mutex> lock(latch_);
    if (rid.slot_no < 0 || rid.slot_no >= file_hdr_.num_records_per_page) {
        throw RecordNotFoundError(rid.page_no, rid.slot_no);
    }

    RmPageHandle page_handle = fetch_page_handle(rid.page_no);
    if (Bitmap::is_set(page_handle.bitmap, rid.slot_no)) {
        buffer_pool_manager_->unpin_page(page_handle.page->get_page_id(), false);
        throw InternalError("RmFileHandle::insert_record target slot is occupied");
    }

    memcpy(page_handle.get_slot(rid.slot_no), buf, file_hdr_.record_size);
    Bitmap::set(page_handle.bitmap, rid.slot_no);
    page_handle.page_hdr->num_records++;

    if (page_handle.page_hdr->num_records == file_hdr_.num_records_per_page) {
        if (file_hdr_.first_free_page_no == rid.page_no) {
            file_hdr_.first_free_page_no = page_handle.page_hdr->next_free_page_no;
        } else {
            int prev_page_no = file_hdr_.first_free_page_no;
            while (prev_page_no != RM_NO_PAGE) {
                RmPageHandle prev_handle = fetch_page_handle(prev_page_no);
                if (prev_handle.page_hdr->next_free_page_no == rid.page_no) {
                    prev_handle.page_hdr->next_free_page_no = page_handle.page_hdr->next_free_page_no;
                    buffer_pool_manager_->unpin_page(prev_handle.page->get_page_id(), true);
                    break;
                }
                int next_page_no = prev_handle.page_hdr->next_free_page_no;
                buffer_pool_manager_->unpin_page(prev_handle.page->get_page_id(), false);
                prev_page_no = next_page_no;
            }
        }
        page_handle.page_hdr->next_free_page_no = RM_NO_PAGE;
    }

    buffer_pool_manager_->unpin_page(page_handle.page->get_page_id(), true);
}

void RmFileHandle::delete_record(const Rid &rid, Context *context) {
    (void)context;
    std::unique_lock<std::shared_mutex> lock(latch_);
    if (rid.slot_no < 0 || rid.slot_no >= file_hdr_.num_records_per_page) {
        throw RecordNotFoundError(rid.page_no, rid.slot_no);
    }

    RmPageHandle page_handle = fetch_page_handle(rid.page_no);
    if (!Bitmap::is_set(page_handle.bitmap, rid.slot_no)) {
        buffer_pool_manager_->unpin_page(page_handle.page->get_page_id(), false);
        throw RecordNotFoundError(rid.page_no, rid.slot_no);
    }

    bool was_full = page_handle.page_hdr->num_records == file_hdr_.num_records_per_page;
    Bitmap::reset(page_handle.bitmap, rid.slot_no);
    page_handle.page_hdr->num_records--;
    if (was_full) {
        release_page_handle(page_handle);
    }

    buffer_pool_manager_->unpin_page(page_handle.page->get_page_id(), true);
}

void RmFileHandle::update_record(const Rid &rid, char *buf, Context *context) {
    (void)context;
    std::unique_lock<std::shared_mutex> lock(latch_);
    if (rid.slot_no < 0 || rid.slot_no >= file_hdr_.num_records_per_page) {
        throw RecordNotFoundError(rid.page_no, rid.slot_no);
    }

    RmPageHandle page_handle = fetch_page_handle(rid.page_no);
    if (!Bitmap::is_set(page_handle.bitmap, rid.slot_no)) {
        buffer_pool_manager_->unpin_page(page_handle.page->get_page_id(), false);
        throw RecordNotFoundError(rid.page_no, rid.slot_no);
    }

    memcpy(page_handle.get_slot(rid.slot_no), buf, file_hdr_.record_size);
    buffer_pool_manager_->unpin_page(page_handle.page->get_page_id(), true);
}

RmPageHandle RmFileHandle::fetch_page_handle(int page_no) const {
    if (page_no < RM_FIRST_RECORD_PAGE || page_no >= file_hdr_.num_pages) {
        throw PageNotExistError(disk_manager_->get_file_name(fd_), page_no);
    }

    PageId page_id{fd_, page_no};
    Page *page = buffer_pool_manager_->fetch_page(page_id);
    if (page == nullptr) {
        throw InternalError("RmFileHandle::fetch_page_handle failed");
    }
    return RmPageHandle(&file_hdr_, page);
}

RmPageHandle RmFileHandle::create_new_page_handle() {
    PageId page_id{fd_, INVALID_PAGE_ID};
    Page *page = buffer_pool_manager_->new_page(&page_id);
    if (page == nullptr) {
        throw InternalError("RmFileHandle::create_new_page_handle failed");
    }

    RmPageHandle page_handle(&file_hdr_, page);
    page_handle.page_hdr->num_records = 0;
    page_handle.page_hdr->next_free_page_no = file_hdr_.first_free_page_no;
    Bitmap::init(page_handle.bitmap, file_hdr_.bitmap_size);

    if (page_id.page_no >= file_hdr_.num_pages) {
        file_hdr_.num_pages = page_id.page_no + 1;
    }
    file_hdr_.first_free_page_no = page_id.page_no;
    return page_handle;
}

RmPageHandle RmFileHandle::create_page_handle() {
    if (file_hdr_.first_free_page_no == RM_NO_PAGE) {
        return create_new_page_handle();
    }
    return fetch_page_handle(file_hdr_.first_free_page_no);
}

void RmFileHandle::release_page_handle(RmPageHandle &page_handle) {
    page_handle.page_hdr->next_free_page_no = file_hdr_.first_free_page_no;
    file_hdr_.first_free_page_no = page_handle.page->get_page_id().page_no;
}
