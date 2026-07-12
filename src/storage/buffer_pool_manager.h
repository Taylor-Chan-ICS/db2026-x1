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
#include <fcntl.h>
#include <unistd.h>

#include <cassert>
#include <list>
#include <memory>
#include <unordered_map>
#include <vector>

#include "disk_manager.h"
#include "errors.h"
#include "page.h"
#include "replacer/lru_replacer.h"
#include "replacer/replacer.h"

/**
 * 缓冲池按 PageId 哈希分成多个分片，每个分片有独立的页表、空闲链表、
 * LRU 替换器和互斥锁，避免所有线程竞争同一把全局锁（尤其是持锁磁盘 I/O）。
 */
class BufferPoolManager {
   private:
    static constexpr size_t NUM_SHARDS = 32;

    struct Shard {
        std::unordered_map<PageId, frame_id_t, PageIdHash> page_table_;
        std::list<frame_id_t> free_list_;
        std::unique_ptr<Replacer> replacer_;
        std::mutex latch_;
    };

    size_t pool_size_;      // buffer_pool中可容纳页面的个数，即帧的个数
    Page *pages_;           // buffer_pool中的Page对象数组，大小为pool_size_
    DiskManager *disk_manager_;
    Shard shards_[NUM_SHARDS];

    Shard &get_shard(const PageId &page_id) {
        return shards_[PageIdHash()(page_id) % NUM_SHARDS];
    }

   public:
    BufferPoolManager(size_t pool_size, DiskManager *disk_manager)
        : pool_size_(pool_size), disk_manager_(disk_manager) {
        pages_ = new Page[pool_size_];
        for (size_t s = 0; s < NUM_SHARDS; ++s) {
            shards_[s].replacer_ = std::make_unique<LRUReplacer>(pool_size_);
        }
        // 帧编号按轮转方式均分到各个分片
        for (size_t i = 0; i < pool_size_; ++i) {
            shards_[i % NUM_SHARDS].free_list_.emplace_back(static_cast<frame_id_t>(i));
        }
    }

    ~BufferPoolManager() {
        delete[] pages_;
    }

    /**
     * @description: 将目标页面标记为脏页
     * @param {Page*} page 脏页
     */
    static void mark_dirty(Page* page) { page->is_dirty_ = true; }

   public: 
    Page* fetch_page(PageId page_id);

    bool unpin_page(PageId page_id, bool is_dirty);

    bool flush_page(PageId page_id);

    Page* new_page(PageId* page_id);

    bool delete_page(PageId page_id);

    void flush_all_pages(int fd);

   private:
    bool find_victim_page(Shard &shard, frame_id_t* frame_id);

    void update_page(Shard &shard, Page* page, PageId new_page_id, frame_id_t new_frame_id);
};
