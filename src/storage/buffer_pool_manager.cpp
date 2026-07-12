#include "buffer_pool_manager.h"

bool BufferPoolManager::find_victim_page(Shard &shard, frame_id_t *frame_id) {
    if (!shard.free_list_.empty()) {
        *frame_id = shard.free_list_.front();
        shard.free_list_.pop_front();
        return true;
    }
    return shard.replacer_->victim(frame_id);
}

void BufferPoolManager::update_page(Shard &shard, Page *page, PageId new_page_id, frame_id_t new_frame_id) {
    if (page->id_.page_no != INVALID_PAGE_ID) {
        if (page->is_dirty_) {
            disk_manager_->write_page(page->id_.fd, page->id_.page_no, page->data_, PAGE_SIZE);
            page->is_dirty_ = false;
        }
        shard.page_table_.erase(page->id_);
    }

    page->reset_memory();
    page->id_ = new_page_id;
    page->is_dirty_ = false;
    page->pin_count_ = 1;
    shard.page_table_[new_page_id] = new_frame_id;
}

Page *BufferPoolManager::fetch_page(PageId page_id) {
    Shard &shard = get_shard(page_id);
    std::scoped_lock lock{shard.latch_};

    auto iter = shard.page_table_.find(page_id);
    if (iter != shard.page_table_.end()) {
        Page *page = &pages_[iter->second];
        page->pin_count_++;
        shard.replacer_->pin(iter->second);
        return page;
    }

    frame_id_t frame_id;
    if (!find_victim_page(shard, &frame_id)) {
        return nullptr;
    }

    Page *page = &pages_[frame_id];
    update_page(shard, page, page_id, frame_id);
    disk_manager_->read_page(page_id.fd, page_id.page_no, page->data_, PAGE_SIZE);
    return page;
}

bool BufferPoolManager::unpin_page(PageId page_id, bool is_dirty) {
    Shard &shard = get_shard(page_id);
    std::scoped_lock lock{shard.latch_};

    auto iter = shard.page_table_.find(page_id);
    if (iter == shard.page_table_.end()) {
        return false;
    }

    Page *page = &pages_[iter->second];
    if (page->pin_count_ <= 0) {
        return false;
    }

    page->is_dirty_ = page->is_dirty_ || is_dirty;
    page->pin_count_--;
    if (page->pin_count_ == 0) {
        shard.replacer_->unpin(iter->second);
    }
    return true;
}

bool BufferPoolManager::flush_page(PageId page_id) {
    Shard &shard = get_shard(page_id);
    std::scoped_lock lock{shard.latch_};

    auto iter = shard.page_table_.find(page_id);
    if (iter == shard.page_table_.end()) {
        return false;
    }

    Page *page = &pages_[iter->second];
    disk_manager_->write_page(page_id.fd, page_id.page_no, page->data_, PAGE_SIZE);
    page->is_dirty_ = false;
    return true;
}

Page *BufferPoolManager::new_page(PageId *page_id) {
    PageId new_page_id = *page_id;
    new_page_id.page_no = disk_manager_->allocate_page(new_page_id.fd);

    Shard &shard = get_shard(new_page_id);
    std::scoped_lock lock{shard.latch_};

    frame_id_t frame_id;
    if (!find_victim_page(shard, &frame_id)) {
        return nullptr;
    }

    Page *page = &pages_[frame_id];
    update_page(shard, page, new_page_id, frame_id);
    disk_manager_->write_page(new_page_id.fd, new_page_id.page_no, page->data_, PAGE_SIZE);
    *page_id = new_page_id;
    return page;
}

bool BufferPoolManager::delete_page(PageId page_id) {
    Shard &shard = get_shard(page_id);
    std::scoped_lock lock{shard.latch_};

    auto iter = shard.page_table_.find(page_id);
    if (iter == shard.page_table_.end()) {
        char empty_page[PAGE_SIZE] = {};
        disk_manager_->write_page(page_id.fd, page_id.page_no, empty_page, PAGE_SIZE);
        disk_manager_->deallocate_page(page_id.page_no);
        return true;
    }

    frame_id_t frame_id = iter->second;
    Page *page = &pages_[frame_id];
    if (page->pin_count_ > 0) {
        return false;
    }

    shard.replacer_->pin(frame_id);
    shard.page_table_.erase(iter);
    page->reset_memory();
    disk_manager_->write_page(page_id.fd, page_id.page_no, page->data_, PAGE_SIZE);
    page->id_ = PageId{};
    page->is_dirty_ = false;
    page->pin_count_ = 0;
    shard.free_list_.push_back(frame_id);
    disk_manager_->deallocate_page(page_id.page_no);
    return true;
}

void BufferPoolManager::flush_all_pages(int fd) {
    for (size_t s = 0; s < NUM_SHARDS; ++s) {
        Shard &shard = shards_[s];
        std::scoped_lock lock{shard.latch_};
        for (auto &entry : shard.page_table_) {
            const PageId &page_id = entry.first;
            if (page_id.fd != fd) {
                continue;
            }
            Page *page = &pages_[entry.second];
            disk_manager_->write_page(page_id.fd, page_id.page_no, page->data_, PAGE_SIZE);
            page->is_dirty_ = false;
        }
    }
}
