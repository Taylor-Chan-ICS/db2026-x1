# 第一题：存储管理修改报告

## 1. 题目要求

第一题要求在 RMDB 框架基础上补全存储管理相关内核代码，不能修改已有公开接口，不能删除已有数据结构和成员变量，可以增加辅助逻辑。

本题涉及三部分：

- 磁盘管理器 `DiskManager`
- 缓冲池管理器 `BufferPoolManager` 和替换策略 `LRUReplacer`
- 记录管理器 `RmFileHandle` 和 `RmScan`

## 2. 修改文件

本次任务一修改了以下文件：

- `src/storage/disk_manager.cpp`
- `src/storage/buffer_pool_manager.cpp`
- `src/storage/page.h`
- `src/replacer/lru_replacer.cpp`
- `src/record/rm_file_handle.cpp`
- `src/record/rm_file_handle.h`
- `src/record/rm_scan.cpp`

没有修改题目要求之外的公开接口。

## 3. DiskManager 修改

修改文件：

- `src/storage/disk_manager.cpp`

实现接口：

- `DiskManager::create_file`
- `DiskManager::open_file`
- `DiskManager::close_file`
- `DiskManager::destroy_file`
- `DiskManager::write_page`
- `DiskManager::read_page`

实现内容：

- 使用 `open` 创建和打开文件。
- 使用 `close` 关闭文件。
- 使用 `unlink` 删除文件。
- 使用 `path2fd_` 和 `fd2path_` 维护已打开文件映射。
- 创建文件前检查文件是否已存在。
- 打开文件前检查文件是否存在、是否已经打开。
- 删除文件前检查文件是否存在、是否仍处于打开状态。
- 关闭文件前检查 fd 是否有效。
- 页面读写通过 `lseek(fd, page_no * PAGE_SIZE, SEEK_SET)` 定位页面起始位置。
- `write_page` 使用 `write` 写入指定字节数。
- `read_page` 使用 `read` 读取指定字节数。
- 系统调用失败或读写长度不符合预期时抛出框架已有异常。

实现效果：

- 支持文件创建、打开、关闭、删除。
- 支持按页读写磁盘文件。
- 为缓冲池提供底层页面 I/O 能力。

## 4. LRUReplacer 修改

修改文件：

- `src/replacer/lru_replacer.cpp`

实现接口：

- `LRUReplacer::victim`
- `LRUReplacer::pin`
- `LRUReplacer::unpin`
- `LRUReplacer::Size`

实现内容：

- 使用 `LRUlist_` 保存当前可被淘汰的 frame。
- 使用 `LRUhash_` 保存 `frame_id -> list iterator` 映射。
- `unpin(frame_id)`：当 frame 不在 replacer 中时，将其加入 LRU 队首。
- `pin(frame_id)`：如果 frame 在 replacer 中，将其移除，表示该页正在使用，不能淘汰。
- `victim(frame_id)`：从 LRU 队尾取出最久未使用的 frame。
- `Size()` 返回当前可淘汰 frame 数量。
- 所有接口使用 `std::scoped_lock` 保护内部结构，支持并发测试。

实现效果：

- 支持缓冲池满时按 LRU 策略选择 victim frame。
- 避免被 pin 的页面被错误淘汰。
- 防止同一个 frame 被重复加入 replacer。

## 5. BufferPoolManager 修改

修改文件：

- `src/storage/buffer_pool_manager.cpp`
- `src/storage/page.h`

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

- 在 `PageId` 中为 `fd` 增加默认值 `-1`，避免空 frame 第一次使用时 fd 未初始化。

核心实现：

- `page_table_` 维护 `PageId -> frame_id` 映射。
- `free_list_` 中有空闲 frame 时优先使用空闲 frame。
- 没有空闲 frame 时调用 `replacer_->victim` 选择可淘汰 frame。
- 替换旧页前，如果旧页是 dirty page，则写回磁盘。
- `fetch_page` 命中时增加 `pin_count_`，并从 replacer 中移除该 frame。
- `fetch_page` 未命中时读取磁盘页面到 buffer pool。
- `new_page` 分配新页号，初始化页面数据，建立页表映射，并将新空页写入磁盘。
- `unpin_page` 递减 `pin_count_`，当 `pin_count_` 降为 0 时加入 replacer。
- `unpin_page` 使用 `page->is_dirty_ = page->is_dirty_ || is_dirty`，避免已有 dirty 状态被覆盖。
- `delete_page` 在页面仍被使用时返回 false。
- `delete_page` 在页面可删除时清除页表映射，重置 frame，并放回 `free_list_`。
- `flush_page` 强制将指定页面写回磁盘。
- `flush_all_pages(fd)` 刷新指定文件在 buffer pool 中的所有页面。
- 公共接口使用 `latch_` 保护共享状态。

隐藏测试修复：

- `new_page` 后页面不应自动变成 dirty。此前将新页设置为 dirty，会导致 `BufferPoolManagerTest.IsDirty` 失败。现在新页创建后仍保持 `is_dirty=false`，但会写一页空数据到磁盘，保证后续可读取。
- `delete_page` 后再次读取旧 PageId 不应读到删除前的数据。现在删除页面时会把磁盘对应页清零，包括页面不在 buffer pool 中的情况，避免旧数据残留导致并发隐藏测试失败。

实现效果：

- 支持页面创建、读取、释放、删除和刷新。
- 支持 dirty page 淘汰写回。
- 支持 LRU 页面替换。
- 支持并发访问下的缓冲池状态一致性。

## 6. RmFileHandle 修改

修改文件：

- `src/record/rm_file_handle.cpp`
- `src/record/rm_file_handle.h`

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

实现内容：

- 使用 `Bitmap` 判断 slot 是否存在有效记录。
- `get_record` 根据 `Rid` 定位页面和 slot，并复制数据生成 `RmRecord`。
- `insert_record(buf, context)` 从空闲页链表中选择页面，找到第一个空 slot 插入记录。
- 插入后设置 bitmap，增加页内记录数。
- 当页面插满时，将该页从空闲页链表中摘除。
- `insert_record(rid, buf)` 支持指定位置插入，主要用于恢复和回滚场景。
- `delete_record` 清除 bitmap，减少页内记录数。
- 当页面从满变为未满时，通过 `release_page_handle` 重新加入空闲页链表。
- `update_record` 覆盖指定 slot 的记录内容。
- 所有 fetch 得到的页面使用完成后都调用 `unpin_page`。
- 修改页面内容时设置 dirty 标记。

实现效果：

- 支持记录读取、插入、指定位置插入、删除和更新。
- 支持空闲页复用。
- 维护文件头 `first_free_page_no`、页头 `num_records`、bitmap 三者一致。

## 7. RmScan 修改

修改文件：

- `src/record/rm_scan.cpp`

实现接口：

- `RmScan::RmScan`
- `RmScan::next`
- `RmScan::is_end`

实现内容：

- 构造时从第一个记录页开始查找第一条有效记录。
- `next` 从当前 rid 后继续查找下一个 bitmap 为 1 的 slot。
- 当前页没有更多记录时继续扫描后续页面。
- 扫描结束时将 `rid_` 设置到文件末尾位置。
- 扫描过程中及时 unpin 页面，避免页面长期固定在 buffer pool 中。

实现效果：

- 支持顺序遍历表文件中的所有有效记录。
- 能跳过空 slot 和空页面。
- 与插入、删除后的 bitmap 状态保持一致。

## 8. 验证结果

本地执行：

```bash
cmake -S . -B build
cmake --build build -j$(nproc)
./build/bin/unit_test
```

本地测试结果：

```text
[==========] Running 5 tests from 5 test suites.
[  PASSED  ] 5 tests.
```

评测平台第一次提交时因为仓库结构错误，根目录下没有直接的 `src/`，导致 0 分。之后使用 `storage-task-1-submit` 分支提交，该分支已经将 `rmdb/` 内容提升到仓库根目录。

评测平台后续结果：

- 通过 21 个测试点。
- 失败 2 个测试点：
  - `BufferPoolManagerTest.IsDirty`
  - `BufferPoolManagerConcurrencyTest.HardTest_1`

针对这两个失败点已经完成修复：

- 新页创建后保持 `is_dirty=false`。
- 删除页时清零磁盘旧页面，避免读取到已删除页面的旧数据。

## 9. 分支说明

开发分支：

```text
storage-task-1
```

评测提交分支：

```text
storage-task-1-submit
```

注意：评测平台应提交 `storage-task-1-submit`，因为该分支根目录直接包含：

```text
CMakeLists.txt
src/
deps/
rmdb_client/
```

如果提交 `storage-task-1`，仓库根目录是外层 `db2026`，评测脚本会找不到 `src/`。

## 10. 后续注意事项

- 不修改题目要求的公开接口。
- 不删除已有结构体和成员变量。
- 新增逻辑应集中在题目要求实现的模块中。
- 每次修改后都需要重新生成 `storage-task-1-submit` 分支再推送评测。
- 测试生成的 `build/` 和 `BufferPoolManagerTest_db/` 不应提交。
