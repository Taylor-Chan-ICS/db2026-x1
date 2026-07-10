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

#include <assert.h>

#include <memory>
#include <shared_mutex>

#include "bitmap.h"
#include "common/context.h"
#include "rm_defs.h"

class RmManager;
class RecoveryManager;

/* 瀵硅〃鏁版嵁鏂囦欢涓殑椤甸潰杩涜灏佽 */
struct RmPageHandle {
    const RmFileHdr *file_hdr;  // 褰撳墠椤甸潰鎵€鍦ㄦ枃浠剁殑鏂囦欢澶存寚閽?
    Page *page;                 // 椤甸潰鐨勫疄闄呮暟鎹紝鍖呮嫭椤甸潰瀛樺偍鐨勬暟鎹€佸厓淇℃伅绛?
    RmPageHdr *page_hdr;        // page->data鐨勭涓€閮ㄥ垎锛屽瓨鍌ㄩ〉闈㈠厓淇℃伅锛屾寚閽堟寚鍚戦鍦板潃锛岄暱搴︿负sizeof(RmPageHdr)
    char *bitmap;               // page->data鐨勭浜岄儴鍒嗭紝瀛樺偍椤甸潰鐨刡itmap锛屾寚閽堟寚鍚戦鍦板潃锛岄暱搴︿负file_hdr->bitmap_size
    char *slots;                // page->data鐨勭涓夐儴鍒嗭紝瀛樺偍琛ㄧ殑璁板綍锛屾寚閽堟寚鍚戦鍦板潃锛屾瘡涓猻lot鐨勯暱搴︿负file_hdr->record_size

    RmPageHandle(const RmFileHdr *fhdr_, Page *page_) : file_hdr(fhdr_), page(page_) {
        page_hdr = reinterpret_cast<RmPageHdr *>(page->get_data() + page->OFFSET_PAGE_HDR);
        bitmap = page->get_data() + sizeof(RmPageHdr) + page->OFFSET_PAGE_HDR;
        slots = bitmap + file_hdr->bitmap_size;
    }

    // 杩斿洖鎸囧畾slot_no鐨剆lot瀛樺偍鏀跺湴鍧€
    char* get_slot(int slot_no) const {
        return slots + slot_no * file_hdr->record_size;  // slots鐨勯鍦板潃 + slot涓暟 * 姣忎釜slot鐨勫ぇ灏?姣忎釜record鐨勫ぇ灏?
    }
};

/* 姣忎釜RmFileHandle瀵瑰簲涓€涓〃鐨勬暟鎹枃浠讹紝閲岄潰鏈夊涓猵age锛屾瘡涓猵age鐨勬暟鎹皝瑁呭湪RmPageHandle涓?*/
class RmFileHandle {
    friend class RmScan;
    friend class RmManager;
    friend class RecoveryManager;

   private:
    DiskManager *disk_manager_;
    BufferPoolManager *buffer_pool_manager_;
    int fd_;        // 鎵撳紑鏂囦欢鍚庝骇鐢熺殑鏂囦欢鍙ユ焺
    RmFileHdr file_hdr_;    // 鏂囦欢澶达紝缁存姢褰撳墠琛ㄦ枃浠剁殑鍏冩暟鎹?

    mutable std::shared_mutex latch_;

   public:
    RmFileHandle(DiskManager *disk_manager, BufferPoolManager *buffer_pool_manager, int fd)
        : disk_manager_(disk_manager), buffer_pool_manager_(buffer_pool_manager), fd_(fd) {
        // 娉ㄦ剰锛氳繖閲屼粠纾佺洏涓鍑烘枃浠舵弿杩扮涓篺d鐨勬枃浠剁殑file_hdr锛岃鍒板唴瀛樹腑
        // 杩欓噷瀹為檯灏辨槸鍒濆鍖杅ile_hdr锛屽彧涓嶈繃鏄粠纾佺洏涓鍑鸿繘琛屽垵濮嬪寲
        // init file_hdr_
        disk_manager_->read_page(fd, RM_FILE_HDR_PAGE, (char *)&file_hdr_, sizeof(file_hdr_));
        // disk_manager绠＄悊鐨刦d瀵瑰簲鐨勬枃浠朵腑锛岃缃粠file_hdr_.num_pages寮€濮嬪垎閰峱age_no
        disk_manager_->set_fd2pageno(fd, file_hdr_.num_pages);
    }

    RmFileHdr get_file_hdr() {
        std::shared_lock<std::shared_mutex> lock(latch_);
        return file_hdr_;
    }
    int GetFd() { return fd_; }
    void flush_file_hdr() {
        std::shared_lock<std::shared_mutex> lock(latch_);
        disk_manager_->write_page(fd_, RM_FILE_HDR_PAGE, reinterpret_cast<char *>(&file_hdr_), sizeof(file_hdr_));
    }

    /* 鍒ゆ柇鎸囧畾浣嶇疆涓婃槸鍚﹀凡缁忓瓨鍦ㄤ竴鏉¤褰曪紝閫氳繃Bitmap鏉ュ垽鏂?*/
    bool is_record(const Rid &rid) const {
        std::shared_lock<std::shared_mutex> lock(latch_);
        RmPageHandle page_handle = fetch_page_handle(rid.page_no);
        bool exists = Bitmap::is_set(page_handle.bitmap, rid.slot_no);  // page鐨剆lot_no浣嶇疆涓婃槸鍚︽湁record
        buffer_pool_manager_->unpin_page(page_handle.page->get_page_id(), false);
        return exists;
    }

    std::unique_ptr<RmRecord> get_record(const Rid &rid, Context *context) const;

    std::unique_ptr<RmRecord> get_record_if_exists(const Rid &rid, Context *context) const;

    Rid insert_record(char *buf, Context *context);

    Rid insert_record_with_log(char *buf, Context *context, const std::string &tab_name);

    RmPageHandle create_insert_page_handle();

    Rid insert_record_to_page(RmPageHandle &page_handle, char *buf);

    bool is_insert_page_full(const RmPageHandle &page_handle) const;

    void unpin_insert_page(RmPageHandle &page_handle, bool is_dirty);

    void insert_record(const Rid &rid, char *buf);

    void delete_record(const Rid &rid, Context *context);

    void update_record(const Rid &rid, char *buf, Context *context);

    RmPageHandle create_new_page_handle();

    RmPageHandle fetch_page_handle(int page_no) const;

   private:
    RmPageHandle create_page_handle();

    void release_page_handle(RmPageHandle &page_handle);
};
