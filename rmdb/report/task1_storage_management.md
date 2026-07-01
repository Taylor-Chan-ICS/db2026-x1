# 第一题：存储管理修改报告

## 1. 修改目标

本次修改针对 2026 年数据库管理系统设计赛题目一“存储管理”，在 RMDB 框架中补全以下模块的核心接口：

- 磁盘管理器 `DiskManager`
- 缓冲池替换策略 `LRUReplacer`
- 缓冲池管理器 `BufferPoolManager`
- 记录管理器 `RmFileHandle`
- 表扫描器 `RmScan`

修改目标是实现文件级页面读写、缓冲池页面换入换出、LRU 淘汰、记录插入/删除/更新/读取，以及记录文件顺序扫描。

## 2. 修改文件清单

本题相关改动涉及以下文件：

- `src/storage/disk_manager.cpp`
- `src/storage/buffer_pool_manager.cpp`
- `src/storage/page.h`
- `src/replacer/lru_replacer.cpp`
- `src/record/rm_file_handle.cpp`
- `src/record/rm_file_handle.h`
- `src/record/rm_scan.cpp`

## 3. 磁盘管理器修改

修改文件：`src/storage/disk_manager.cpp`

实现接口：

- `DiskManager::create_file`
- `DiskManager::open_file`
- `DiskManager::close_file`
- `DiskManager::destroy_file`
- `DiskManager::write_page`
- `DiskManager::read_page`

主要实现内容：

- 使用 `open`、`close`、`unlink` 实现文件创建、打开、关闭和删除。
- 使用 `path2fd_` 和 `fd2path_` 维护已打开文件映射。
- 防止重复创建、重复打开、删除未关闭文件、关闭未打开文件。
- 使用 `lseek(fd, page_no * PAGE_SIZE, SEEK_SET)` 定位页面偏移。
- 使用 `write` 和 `read` 完成页面写入与读取。
- 对系统调用返回值进行检查，异常时抛出框架已有错误类型。

实现效果：

- 支持以页为单位对磁盘文件进行读写。
- 为缓冲池和记录管理器提供可靠的底层文件操作。

## 4. LRU 替换器修改

修改文件：`src/replacer/lru_replacer.cpp`

实现接口：

- `LRUReplacer::victim`
- `LRUReplacer::pin`
- `LRUReplacer::unpin`
- `LRUReplacer::Size`

主要实现内容：

- 使用 `LRUlist_` 保存当前可淘汰 frame。
- 使用 `LRUhash_` 保存 frame 到链表迭代器的映射，避免重复插入。
- `unpin(frame_id)` 将可淘汰 frame 加入 LRU 队首。
- `pin(frame_id)` 将 frame 从 replacer 中移除，使其不可淘汰。
- `victim(frame_id)` 从队尾淘汰最久未使用的 frame。
- 使用 `std::scoped_lock` 保护内部结构，支持并发访问。

实现效果：

- 缓冲池满时可以按 LRU 策略选择可淘汰页面。
- 避免被 pin 的页面被错误淘汰。

## 5. 缓冲池管理器修改

修改文件：`src/storage/buffer_pool_manager.cpp`、`src/storage/page.h`

实现接口：

- `BufferPoolManager::new_page`
- `BufferPoolManager::fetch_page`
- `BufferPoolManager::find_victim_page`
- `BufferPoolManager::update_page`
- `BufferPoolManager::unpin_page`
- `BufferPoolManager::delete_page`
- `BufferPoolManager::flush_page`
- `BufferPoolManager::flush_all_pages`

辅助修改：

- 在 `src/storage/page.h` 中给 `PageId::fd` 增加默认无效值 `-1`，避免空 frame 初次使用时 fd 未初始化。

主要实现内容：

- 使用 `page_table_` 维护 `PageId -> frame_id` 映射。
- 优先从 `free_list_` 获取空闲 frame；没有空闲 frame 时调用 `LRUReplacer::victim`。
- 淘汰 dirty page 前调用 `DiskManager::write_page` 写回磁盘。
- `fetch_page` 命中时增加 `pin_count_` 并从 replacer 移除。
- `fetch_page` 未命中时读取磁盘页面到 victim frame。
- `new_page` 分配新页号、初始化 frame，并将新页标记为 dirty，保证空页被淘汰时也能落盘。
- `unpin_page` 递减 `pin_count_`，降为 0 时加入 replacer。
- `delete_page` 在页面未被使用时删除映射、重置 frame 并放回 `free_list_`。
- `flush_page` 和 `flush_all_pages` 将页面强制写回磁盘。
- 公共接口使用 `latch_` 保护共享结构，保证并发测试下状态一致。

实现效果：

- 支持页面创建、读取、释放、删除和刷新。
- 支持缓冲池满时淘汰页面。
- 支持 dirty page 写回，避免数据丢失。
- 支持并发访问缓冲池核心结构。

## 6. 记录管理器修改

修改文件：`src/record/rm_file_handle.cpp`、`src/record/rm_file_handle.h`

实现接口：

- `RmFileHandle::get_record`
- `RmFileHandle::insert_record(char *buf, Context *context)`
- `RmFileHandle::insert_record(const Rid &rid, char *buf)`
- `RmFileHandle::delete_record`
- `RmFileHandle::update_record`
- `RmFileHandle::fetch_page_handle`
- `RmFileHandle::create_new_page_handle`
- `RmFileHandle::create_page_handle`
- `RmFileHandle::release_page_handle`

辅助修改：

- 修复 `RmFileHandle::is_record` 中 fetch 页面后未 unpin 的问题。

主要实现内容：

- 使用 `Bitmap` 判断 slot 是否存放有效记录。
- `get_record` 根据 `Rid` 定位页面和 slot，并拷贝数据生成 `RmRecord`。
- `insert_record` 从 `first_free_page_no` 指向的空闲页链表中找页面，写入第一个空 slot。
- 页面插满后从空闲页链表中摘除，并更新 `file_hdr_.first_free_page_no`。
- 指定位置插入用于恢复或回滚场景，按给定 `Rid` 写入记录。
- `delete_record` 删除 bitmap 位并减少页内记录数。
- 页面从满变为未满时，通过 `release_page_handle` 重新挂入空闲页链表。
- `update_record` 覆盖指定 slot 中的记录数据。
- 所有通过缓冲池获取的页面在使用后调用 `unpin_page`，并按是否修改数据设置 dirty 标记。

实现效果：

- 支持记录的增删改查。
- 支持记录文件空闲页复用。
- 保证记录页 bitmap、页头记录数和文件头空闲页链表一致。

## 7. 记录扫描器修改

修改文件：`src/record/rm_scan.cpp`

实现接口：

- `RmScan::RmScan`
- `RmScan::next`
- `RmScan::is_end`

主要实现内容：

- 构造时从第一个记录页开始寻找第一条有效记录。
- `next` 使用 bitmap 查找当前记录之后的下一个有效 slot。
- 当前页扫描结束后继续扫描后续页面。
- 找不到后将 `rid_` 设置到文件末尾位置。
- 扫描过程中及时 unpin 页面，避免页面长期固定在缓冲池中。

实现效果：

- 支持遍历表文件中所有有效记录。
- 跳过空 slot 和空页。
- 与记录插入、删除后的 bitmap 状态保持一致。

## 8. 验证情况

已在 WSL 环境中完成构建和单元测试：

```bash
cmake -S . -B build
cmake --build build -j$(nproc)
./build/bin/unit_test
```

测试结果：

```text
[==========] Running 5 tests from 5 test suites.
[  PASSED  ] 5 tests.
```

通过的测试包括：

- `LRUReplacerTest.SampleTest`
- `BufferPoolManagerTest.SampleTest`
- `BufferPoolManagerConcurrencyTest.ConcurrencyTest`
- `StorageTest.SimpleTest`
- `RecordManagerTest.SimpleTest`

## 9. 当前分支

本次第一题代码修改位于分支：

```text
storage-task-1
```

## 10. 备注

- 本次没有修改题目要求之外的公开接口。
- 构建过程中 WSL 缺少 `bison`、`flex`、`readline` 依赖，已安装 `bison flex libreadline-dev` 后完成验证。
- 测试生成的 `build/` 和 `BufferPoolManagerTest_db/` 目录已清理。
