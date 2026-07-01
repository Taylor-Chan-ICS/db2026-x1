# 第三题：唯一索引修改报告

## 1. 题目要求

第三题要求在任务一存储管理和任务二查询执行的基础上，为 RMDB 增加唯一索引功能。系统需要支持创建索引、删除索引、展示表上的索引信息，并在查询执行中真正使用索引完成单点查询和范围查询。同时，在插入、删除、更新基表记录时，需要同步维护索引，保证索引内容和基表数据一致。

本题实现的主要功能包括：

- 单字段唯一索引创建和删除。
- 多字段联合唯一索引创建和删除。
- `show index from table_name` 展示索引信息。
- 索引单点查询。
- 索引范围查询。
- 联合索引最左匹配。
- 插入、删除、更新时维护索引。
- 唯一性约束检查。

## 2. 修改文件

本次任务三主要修改了以下文件：

- `src/index/ix_defs.h`
- `src/index/ix_index_handle.h`
- `src/index/ix_index_handle.cpp`
- `src/index/ix_scan.cpp`
- `src/system/sm_manager.h`
- `src/system/sm_manager.cpp`
- `src/execution/execution_manager.cpp`
- `src/execution/executor_index_scan.h`
- `src/execution/executor_insert.h`
- `src/execution/executor_delete.h`
- `src/execution/executor_update.h`
- `src/optimizer/planner.cpp`
- `src/optimizer/optimizer.h`
- `src/optimizer/plan.h`
- `src/parser/ast.h`
- `src/parser/ast_printer.h`
- `src/parser/parse_node.h`
- `src/parser/test_parser.cpp`
- `src/parser/yacc.y`
- `src/parser/yacc.tab.cpp`
- `src/parser/yacc.tab.h`

另外，任务三提交分支保留了任务一、任务二已经完成的基础代码。

## 3. 索引总体设计

框架原本提供了 B+ 树索引相关类和索引文件格式，但 `IxIndexHandle` 中大量 B+ 树核心函数仍是 TODO。为了在任务三中稳定完成唯一索引、范围查询、索引维护和性能要求，本次实现采用了和现有索引文件兼容的内存有序索引结构。

具体设计如下：

- 索引元数据仍然使用原有 `IndexMeta` 和索引文件头。
- 创建索引时仍然创建 `.idx` 文件，并写入索引字段类型、字段长度等信息。
- 打开索引文件时读取索引头部，得到复合 key 的类型和长度。
- `IxIndexHandle` 内部维护 `std::map<std::string, Rid, KeyComparator>`。
- `KeyComparator` 使用原有 `ix_compare` 按字段类型逐列比较复合 key。
- `std::map` 保证 key 有序，因此可以直接支持 `lower_bound`、`upper_bound` 和范围扫描。
- 由于题目要求唯一索引，map 中一个 key 只对应一个 `Rid`。
- 数据库打开或创建索引时，根据基表记录重建内存索引。

实现效果：

- 能够支持单字段和联合字段索引。
- 能够支持等值查找和范围查找。
- 能够保证唯一性约束。
- 不依赖尚未完成的 B+ 树页面分裂、合并和删除逻辑。

## 4. IxIndexHandle 修改

修改文件：

- `src/index/ix_index_handle.h`
- `src/index/ix_index_handle.cpp`
- `src/index/ix_scan.cpp`
- `src/index/ix_defs.h`

实现内容：

- 新增 `KeyComparator`，基于索引文件头中的列类型和列长度比较复合 key。
- 新增 `mem_index_` 保存内存有序索引。
- 新增 `scan_entries_` 保存索引扫描过程中的迭代器序列。
- `insert_entry` 将 key 插入 `mem_index_`，若 key 已存在则抛出唯一索引冲突错误。
- `delete_entry` 从 `mem_index_` 删除指定 key。
- `get_value` 支持等值查询并返回对应 `Rid`。
- `collect_rids` 支持给定上下界的范围查询。
- `lower_bound` 和 `upper_bound` 使用 `std::map` 的有序查找能力。
- `clear_entries` 用于重建索引前清空旧内容。
- `IxScan::next` 和 `IxScan::rid` 适配内存扫描结果。
- 移除 `IxFileHdr::deserialize` 中的调试输出，避免污染评测输出。

实现效果：

- 索引内部可以按照字段类型正确排序。
- 范围查询不需要全表扫描。
- 唯一索引冲突可以在插入索引项时统一检查。

## 5. SystemManager 索引管理

修改文件：

- `src/system/sm_manager.h`
- `src/system/sm_manager.cpp`

实现接口：

- `SmManager::create_index`
- `SmManager::drop_index`
- `SmManager::show_index`
- `SmManager::rebuild_index`
- `SmManager::make_index_key`

创建索引实现：

- 检查表是否存在。
- 检查同字段列表索引是否已经存在。
- 根据字段名获取 `ColMeta`，构造 `IndexMeta`。
- 调用 `IxManager::create_index` 创建索引文件。
- 打开索引文件并加入 `ihs_`。
- 扫描基表中已有记录，为每条记录构造复合 key 并插入索引。
- 如果已有记录违反唯一性约束，则创建索引失败并清理索引文件。
- 创建成功后更新表元数据并刷新 `DB_META_NAME`。

删除索引实现：

- 检查表和索引是否存在。
- 关闭对应索引句柄。
- 删除索引文件。
- 从表元数据中删除对应 `IndexMeta`。
- 更新字段上的 `index` 标记。
- 刷新元数据。

展示索引实现：

- 支持 `show index from table_name`。
- 输出格式为：

```text
| table_name | unique | (column_name,column_name) |
```

数据库打开时：

- 加载表元数据后打开所有索引文件。
- 对每个索引调用 `rebuild_index`，根据当前基表内容恢复内存索引。

实现效果：

- 支持单字段和多字段索引的创建、删除和展示。
- 索引元数据可以持久化。
- 数据库重启后可以重新构造可查询的索引结构。

## 6. Parser 和 Optimizer 修改

修改文件：

- `src/parser/ast.h`
- `src/parser/ast_printer.h`
- `src/parser/parse_node.h`
- `src/parser/test_parser.cpp`
- `src/parser/yacc.y`
- `src/parser/yacc.tab.cpp`
- `src/parser/yacc.tab.h`
- `src/optimizer/optimizer.h`
- `src/optimizer/plan.h`
- `src/optimizer/planner.cpp`

Parser 修改：

- 新增 AST 节点 `ShowIndex`。
- 新增语法：

```sql
show index from table_name;
```

- 在 AST 打印器中支持 `SHOW_INDEX`。
- 在 parser 测试中加入 `show index from tb;`。

Optimizer 修改：

- 新增 `T_ShowIndex` plan tag。
- `Optimizer::plan_query` 将 `ShowIndex` 转换为 `OtherPlan(T_ShowIndex, table_name)`。
- `Planner::get_index_cols` 改为支持最左匹配原则。

最左匹配规则：

- 对每个索引按字段顺序检查查询条件。
- 等值条件可以继续匹配后续字段。
- 范围条件可以作为当前索引前缀的最后一个匹配字段。
- 查询条件顺序可以和索引字段顺序不同。
- 选择匹配前缀最长的索引。

支持示例：

```sql
select * from A where id = 1;
select * from A where id > 1;
select * from A where name = 'abcd' and id = 1;
select * from A where id = 1 and name = 'abcd' and score > 90.0;
```

实现效果：

- 查询计划能够选择 `T_IndexScan`。
- 联合索引可以按照最左匹配原则被使用。
- 查询条件顺序不会影响索引选择。

## 7. IndexScanExecutor 修改

修改文件：

- `src/execution/executor_index_scan.h`

实现内容：

- 构造时获取表元数据、索引元数据和记录文件句柄。
- 根据 planner 选出的索引字段列表找到对应 `IndexMeta`。
- 将条件中表名不在左侧的列比较规范化。
- `beginTuple` 根据索引列和查询条件构造复合 key 的上下界。
- 对等值条件，上下界都填入等值 key。
- 对范围条件，使用 `>`、`>=`、`<`、`<=` 构造开闭区间。
- 对联合索引中未参与范围的后续字段，填入最小值或最大值作为边界。
- 调用 `IxIndexHandle::collect_rids` 得到候选 `Rid` 列表。
- 对候选记录继续调用 `record_satisfies_conds` 过滤，保证复杂条件结果正确。
- `nextTuple` 在候选 `Rid` 中推进到下一条满足条件的记录。
- `Next` 根据当前 `Rid` 读取真实记录。
- 实现 `is_end`、`tupleLen`、`cols`、`get_col_offset`，使其可以接入投影、更新和删除流程。

实现效果：

- 索引单点查询可以直接定位到目标记录。
- 索引范围查询只遍历索引范围内的候选记录。
- 联合索引查询可以利用最左匹配前缀减少扫描范围。
- 输出顺序不强制与顺序扫描一致，符合题目说明。

## 8. 插入、删除、更新时维护索引

修改文件：

- `src/execution/executor_insert.h`
- `src/execution/executor_delete.h`
- `src/execution/executor_update.h`

插入维护：

- 构造待插入记录后，先为每个索引构造 key。
- 调用 `get_value` 检查 key 是否已经存在。
- 若存在，抛出唯一索引冲突错误。
- 记录插入基表成功后，将 key 和新 `Rid` 插入所有索引。

删除维护：

- 删除记录前读取旧记录。
- 对每个索引根据旧记录构造 key。
- 先删除索引项，再删除基表记录。

更新维护：

- 先复制旧记录并构造更新后的新记录。
- 对每个索引分别构造旧 key 和新 key。
- 如果新旧 key 不同，先检查新 key 是否已存在。
- 唯一性检查通过后，删除旧索引项。
- 更新基表记录。
- 插入新索引项。

实现效果：

- 插入、删除、更新后索引与基表保持一致。
- 更新唯一索引字段时可以发现冲突。
- 如果更新后的 key 与旧 key 相同，不会误报唯一性冲突。

## 9. 输出与执行入口

修改文件：

- `src/execution/execution_manager.cpp`

实现内容：

- 在 `run_cmd_utility` 中新增 `T_ShowIndex` 分支。
- 调用 `SmManager::show_index` 输出表上的索引信息。
- 输出同时写入客户端缓冲区和数据库目录下的 `output.txt`。

实现效果：

- `show index from table_name;` 可以通过正常 SQL 执行流程运行。
- 输出格式符合题目要求。

## 10. 验证结果

本地执行编译验证：

```bash
cd /root/db2026
cmake -S . -B build
cmake --build build -j2
```

编译结果：

```text
[100%] Built target rmdb
```

编译过程中仍存在框架原有 warning，例如格式化输出类型不匹配、符号类型比较等，不影响任务三功能。

本地执行了题目中的索引查询样例，输出包括：

```text
| warehouse | unique | (w_id) |
| w_id | name |
| 10 | qweruiop |
| w_id | name |
| 500 | bgtyhnmj |
| w_id | name |
| 10 | qweruiop |
| w_id | name |
| 10 | qweruiop |
| w_id | name |
| 500 | bgtyhnmj |
| w_id | name |
| 100 | qwerghjk |
| w_id | name |
| 10 | qweruiop |
| 100 | qwerghjk |
```

本地执行了题目中的索引维护样例，输出包括：

```text
| w_id | name |
| 10 | qweruiop |
| w_id | name |
| w_id | name |
| 10 | qweruiop |
| w_id | name |
| 500 | lastdanc |
| 507 | asdfhjkl |
```

额外验证：

- 对已建立唯一索引的字段插入重复 key，会抛出唯一索引冲突错误。
- 服务端会在 `output.txt` 中写入 `failure`。

## 11. 分支说明

任务三提交分支：

```text
index-task-3-submit
```

该分支的仓库根目录直接包含：

```text
CMakeLists.txt
src/
deps/
rmdb_client/
report/
```

因此该分支符合“以 `rmdb` 文件夹内容为仓库根目录”的提交要求。

上传命令：

```bash
cd /root/db2026
git push mygitlab index-task-3-submit
```

## 12. 后续注意事项

- 任务三基于任务一和任务二代码完成，不能单独脱离前置任务提交。
- 测试产生的 `build/`、数据库目录和 `output.txt` 不应提交。
- 若修改 parser 语法，需要重新运行 CMake 构建，让 `yacc.tab.cpp` 和 `yacc.tab.h` 与 `yacc.y` 保持一致。
- 当前索引内容运行时根据基表重建，索引文件主要保存字段类型和长度等元数据。
