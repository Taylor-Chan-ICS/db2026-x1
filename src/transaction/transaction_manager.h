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

#include <atomic>
#include <deque>
#include <map>
#include <set>
#include <unordered_map>
#include <optional>
#include <functional>
#include <shared_mutex>

#include "transaction.h"
#include "watermark.h"
#include "recovery/log_manager.h"
#include "concurrency/lock_manager.h"
#include "system/sm_manager.h"
#include "common/exception.h"

/* 系统采用的并发控制算法，当前题目中要求两阶段封锁并发控制算法 */
enum class ConcurrencyMode { TWO_PHASE_LOCKING = 0, BASIC_TO, MVCC };

/// 版本链中的第一个撤销链接，将表堆元组链接到撤销日志。
struct VersionUndoLink {
    /** 版本链中的下一个版本。 */
    UndoLink prev_;
    bool in_progress_{false};

    friend auto operator==(const VersionUndoLink &a, const VersionUndoLink &b) {
        return a.prev_ == b.prev_ && a.in_progress_ == b.in_progress_;
    }

    friend auto operator!=(const VersionUndoLink &a, const VersionUndoLink &b) { return !(a == b); }

    inline static std::optional<VersionUndoLink> FromOptionalUndoLink(std::optional<UndoLink> undo_link) {
        if (undo_link.has_value()) {
            return VersionUndoLink{*undo_link};
        }
        return std::nullopt;
    }
};

class TransactionManager{
public:
    explicit TransactionManager(LockManager *lock_manager, SmManager *sm_manager,
                             ConcurrencyMode concurrency_mode = ConcurrencyMode::TWO_PHASE_LOCKING) {
        sm_manager_ = sm_manager;
        lock_manager_ = lock_manager;
        concurrency_mode_ = concurrency_mode;
    }
    
    ~TransactionManager() = default;

    Transaction* begin(Transaction* txn, LogManager* log_manager);

    void commit(Transaction* txn, LogManager* log_manager);

    void abort(Transaction* txn, LogManager* log_manager);

    void abort_running_transactions(LogManager* log_manager);

    ConcurrencyMode get_concurrency_mode() { return concurrency_mode_; }

    void set_concurrency_mode(ConcurrencyMode concurrency_mode) { concurrency_mode_ = concurrency_mode; }

    LockManager* get_lock_manager() { return lock_manager_; }

    void set_default_serializable(bool serializable) { default_serializable_ = serializable; }

    bool is_default_serializable() const { return default_serializable_; }

    std::unique_ptr<RmRecord> get_visible_record(const std::string &tab_name, const Rid &rid,
                                                 Context *context, bool *deleted = nullptr);

    bool is_visible_record(const std::string &tab_name, const Rid &rid, Context *context);

    std::vector<Rid> get_all_rids(const std::string &tab_name, Context *context);

    void append_visible_version_rids(const std::string &tab_name, const std::vector<Condition> &conds,
                                     const std::vector<ColMeta> &cols, std::vector<Rid> *rids,
                                     Context *context);

    void record_select_read(const std::string &tab_name, const std::vector<Condition> &conds,
                            const std::vector<ColMeta> &cols, const std::vector<Rid> &rids, Context *context);

    bool before_write(const std::string &tab_name, const Rid &rid, const RmRecord *old_rec,
                      const RmRecord *new_rec, bool is_insert, Context *context);

    void check_insert_write_conflict(const std::string &tab_name, const RmRecord *rec, Context *context);

    void record_write(const std::string &tab_name, const Rid &rid, const RmRecord *rec, bool deleted,
                      Context *context);

    /**
     * @description: 获取事务ID为txn_id的事务对象
     * @return {Transaction*} 事务对象的指针
     * @param {txn_id_t} txn_id 事务ID
     */    
    Transaction* get_transaction(txn_id_t txn_id) {
        if(txn_id == INVALID_TXN_ID) return nullptr;
        
        std::unique_lock<std::mutex> lock(latch_);
        auto it = TransactionManager::txn_map.find(txn_id);
        if (it == TransactionManager::txn_map.end()) {
            return nullptr;
        }
        return it->second;
    }

    // 由拥有该事务的连接线程在事务结束且不再使用后调用，回收事务对象内存
    void release_transaction(txn_id_t txn_id);

    static std::unordered_map<txn_id_t, Transaction *> txn_map;     // 全局事务表，存放事务ID与事务对象的映射关系
    std::shared_mutex txn_map_mutex_;
    /** ------------------------以下函数仅可能在MVCC当中使用------------------------------------------*/

    /**
    * @brief 更新一个撤销链接，该链接将表堆元组与第一个撤销日志连接起来。
    * 在更新之前，将调用 `check` 函数以确保有效性。
    */
    bool UpdateUndoLink(Rid rid, std::optional<UndoLink> prev_link,
                        std::function<bool(std::optional<UndoLink>)> &&check = nullptr);

    /**
     * @brief 更新一个撤销链接，该链接将表堆元组与第一个撤销日志连接起来。
     * 在更新之前，将调用 `check` 函数以确保有效性。
     */
    bool UpdateVersionLink(Rid rid, std::optional<VersionUndoLink> prev_version,
                           std::function<bool(std::optional<VersionUndoLink>)> &&check = nullptr);

    /** @brief 获取表堆元组的第一个撤销日志。 */
    std::optional<UndoLink> GetUndoLink(Rid rid);

    /** @brief 获取表堆元组的第一个撤销日志。*/
    std::optional<VersionUndoLink> GetVersionLink(Rid rid);

    /** @brief 访问事务撤销日志缓冲区并获取撤销日志。如果事务不存在，返回 nullopt。
     * 如果索引超出范围仍然会抛出异常。 */
    std::optional<UndoLog> GetUndoLogOptional(UndoLink link);

    /** @brief 访问事务撤销日志缓冲区并获取撤销日志。除非访问当前事务缓冲区，
     * 否则应该始终调用此函数以获取撤销日志，而不是手动检索事务 shared_ptr 并访问缓冲区。 */
    UndoLog GetUndoLog(UndoLink link);

    /** @brief 获取系统中的最低读时间戳。 */
    timestamp_t GetWatermark();

    /** @brief 垃圾回收。仅在所有事务都未访问时调用。 */
    void GarbageCollection();

    struct PageVersionInfo {
        std::shared_mutex mutex_;
        /** 存储所有槽的先前版本信息。注意：不要使用 `[x]` 来访问它，因为
         * 即使不存在也会创建新元素。请使用 `find` 来代替。
         */
        std::unordered_map<slot_offset_t, VersionUndoLink> prev_version_;
    };

    /** 保护版本信息 */
    std::shared_mutex version_info_mutex_;
    /** 存储表堆中每个元组的先前版本。 */
    std::unordered_map<page_id_t, std::shared_ptr<PageVersionInfo>> version_info_;


private:
    ConcurrencyMode concurrency_mode_;      // 事务使用的并发控制算法，目前只需要考虑2PL
    std::atomic<txn_id_t> next_txn_id_{0};  // 用于分发事务ID
    std::mutex latch_;  // 用于txn_map的并发
    SmManager *sm_manager_;
    LockManager *lock_manager_;

    std::atomic<timestamp_t> last_commit_ts_{0};    // 最后提交的时间戳,仅用于MVCC
    Watermark running_txns_{0};             // 存储所有正在运行事务的读取时间戳，以便于垃圾回收，仅用于MVCC
    bool default_serializable_ = false;

    struct VersionKey {
        std::string tab_name;
        Rid rid;

        bool operator<(const VersionKey &other) const {
            return std::tie(tab_name, rid.page_no, rid.slot_no) <
                   std::tie(other.tab_name, other.rid.page_no, other.rid.slot_no);
        }
    };

    struct VersionRecord {
        txn_id_t txn_id;
        timestamp_t commit_ts;
        bool deleted;
        std::shared_ptr<RmRecord> record;
    };

    struct PredicateRead {
        txn_id_t txn_id;
        std::string tab_name;
        std::vector<Condition> conds;
        std::vector<ColMeta> cols;
        std::set<std::pair<int, int>> rids;
    };

    std::shared_mutex mvcc_latch_;
    std::map<VersionKey, std::vector<VersionRecord>> versions_;
    std::map<txn_id_t, std::vector<VersionKey>> txn_version_keys_;
    std::vector<PredicateRead> predicate_reads_;
    std::map<txn_id_t, std::set<txn_id_t>> ssi_rw_in_;
    std::map<txn_id_t, std::set<txn_id_t>> ssi_rw_out_;
    std::map<txn_id_t, timestamp_t> ssi_start_ts_;
    std::map<txn_id_t, timestamp_t> ssi_finish_ts_;
    std::set<txn_id_t> ssi_aborted_;

    // 活跃事务的 start_ts 集合（受 mvcc_latch_ 保护），用于计算版本回收水位线
    std::multiset<timestamp_t> active_start_ts_;
    // 等待回收的版本键（记录版本的 commit_ts），当水位线越过 commit_ts 后即可尝试回收
    std::deque<std::pair<timestamp_t, VersionKey>> gc_queue_;

    // 调用方须持有 mvcc_latch_ 独占锁
    timestamp_t watermark_unlocked() const {
        return active_start_ts_.empty() ? last_commit_ts_.load() : *active_start_ts_.begin();
    }
    // 调用方须持有 mvcc_latch_ 独占锁：回收所有快照都不再需要的已提交版本
    void gc_versions_unlocked();
    void gc_ssi_history_unlocked();

    bool add_rw_dependency(txn_id_t reader, txn_id_t writer);
    void remove_txn_metadata(Transaction *txn);};
