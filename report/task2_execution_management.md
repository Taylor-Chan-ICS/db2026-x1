# 第二题：查询分析与执行管理修改报告

## 1. 题目要求

第二题要求在 RMDB 框架基础上补全 SQL 语义分析、查询计划生成和执行器相关代码，使系统能够正确执行基础 DML 查询语句，并与已有的存储管理、记录管理、系统管理模块协同工作。

本题主要涉及以下功能：

- 语义分析：检查表名、列名、条件表达式和类型兼容性。
- 查询计划：为 `select`、`insert`、`delete`、`update` 等语句生成执行计划。
- 执行算子：实现顺序扫描、投影、嵌套循环连接、删除和更新。
- 执行输出：将查询结果写入客户端缓冲区和 `output.txt`。
- 事务入口：支持基础的 `begin`、`commit`、`abort` 状态流转。

## 2. 修改文件

本次任务二主要修改了以下文件：

- `src/analyze/analyze.cpp`
- `src/execution/execution_manager.cpp`
- `src/execution/executor_common.h`
- `src/execution/executor_delete.h`
- `src/execution/executor_nestedloop_join.h`
- `src/execution/executor_projection.h`
- `src/execution/executor_seq_scan.h`
- `src/execution/executor_update.h`
- `src/optimizer/planner.cpp`
- `src/system/sm_manager.cpp`
- `src/transaction/transaction_manager.cpp`

没有修改题目要求之外的公开接口，新增的公共辅助逻辑集中在 `executor_common.h` 中。

## 3. Analyze 语义分析修改

修改文件：

- `src/analyze/analyze.cpp`

实现内容：

- 在 `Analyze::do_analyze` 中分别处理 `select`、`update`、`delete`、`insert` 语句。
- 对查询涉及的表名调用系统元数据进行存在性检查。
- 对 `select *` 自动展开为所有列。
- 对显式选择列调用 `check_column` 补全表名，并检查列是否存在。
- 当列名未带表名前缀且多表中存在同名列时，抛出二义性列异常。
- 将 AST 中的字面量转换为执行层 `Value`。
- 将 AST 中的比较运算符转换为执行层 `CompOp`。
- 将 AST 中的 `where` 条件转换为 `Condition`。
- 检查条件表达式左右两侧的列和值类型是否兼容。
- 支持 `int` 到 `float` 的隐式转换，使 `float` 列可以和整数常量比较或赋值。
- 为常量调用 `init_raw`，提前生成执行阶段可直接比较或写入的二进制表示。

实现效果：

- 能够在执行前发现表不存在、列不存在、列名二义性和类型不兼容等错误。
- 为后续 planner 和 executor 提供已经规范化的表、列、条件和值信息。

## 4. 执行器公共条件判断

修改文件：

- `src/execution/executor_common.h`

实现内容：

- 新增 `compare_record_values`，统一比较 `int`、`float`、`char` 字段。
- 新增 `compare_result`，根据 `OP_EQ`、`OP_NE`、`OP_LT`、`OP_GT`、`OP_LE`、`OP_GE` 判断比较结果。
- 新增 `record_satisfies_conds`，根据记录内容、列元数据和条件列表判断一条记录是否满足查询条件。
- 支持右侧为常量值和右侧为另一列两种条件形式。

实现效果：

- 顺序扫描和嵌套循环连接可以复用同一套条件判断逻辑。
- 避免在多个 executor 中重复实现字段比较代码。

## 5. SeqScanExecutor 修改

修改文件：

- `src/execution/executor_seq_scan.h`

实现内容：

- 构造时从系统管理器中取得表元数据和记录文件句柄。
- 维护当前扫描位置 `rid_` 和底层 `RmScan`。
- `beginTuple` 从表的第一条有效记录开始扫描。
- `nextTuple` 移动到下一条满足条件的记录。
- 使用 `record_satisfies_conds` 判断当前记录是否满足 `where` 条件。
- `Next` 根据当前 `rid_` 返回实际记录。
- `is_end` 判断扫描是否结束。
- `cols`、`tupleLen` 和 `get_col_offset` 为上层投影、连接和输出提供列布局信息。

实现效果：

- 支持单表顺序扫描。
- 支持带 `where` 条件的过滤。
- 能够作为 `delete`、`update` 和 `select` 的基础扫描算子。

## 6. ProjectionExecutor 修改

修改文件：

- `src/execution/executor_projection.h`

实现内容：

- 根据选择列列表，从子执行器的列元数据中找到对应列。
- 重新计算投影结果中每一列的 offset。
- 记录被选择列在子执行器输出记录中的下标。
- `Next` 从子执行器取得完整记录后，只复制需要输出的列。
- `beginTuple`、`nextTuple` 和 `is_end` 直接转发给子执行器。

实现效果：

- 支持 `select col1, col2 from ...` 形式的列裁剪。
- 支持 `select *` 在语义分析展开后按完整列集输出。
- 输出记录的列布局与最终显示结果一致。

## 7. NestedLoopJoinExecutor 修改

修改文件：

- `src/execution/executor_nestedloop_join.h`

实现内容：

- 保存左右两个子执行器。
- 合并左右子执行器的列元数据。
- 将右表列的 offset 加上左表记录长度，形成连接后记录布局。
- `make_join_record` 将左右记录拼接为一条完整 joined record。
- `advance_to_valid` 负责推进左右游标，直到找到满足连接条件的记录。
- 支持连接条件过滤，也支持无条件连接。
- `beginTuple` 初始化左表扫描并重置右表。
- `nextTuple` 推进右表，右表结束后推进左表并重新扫描右表。

实现效果：

- 支持多表查询中的嵌套循环连接。
- 支持形如 `t1.a = t2.b` 的列间比较条件。
- 支持连接结果继续交给投影和输出模块处理。

## 8. DeleteExecutor 和 UpdateExecutor 修改

修改文件：

- `src/execution/executor_delete.h`
- `src/execution/executor_update.h`

删除执行实现：

- 根据 planner 传入的 `Rid` 列表逐条删除记录。
- 删除记录前读取原记录内容。
- 如果表上存在索引，先根据旧记录构造索引 key 并删除索引项。
- 调用 `RmFileHandle::delete_record` 删除记录本体。

更新执行实现：

- 根据 planner 传入的 `Rid` 列表逐条更新记录。
- 更新前读取旧记录，并删除旧索引项。
- 按 `set_clauses` 修改记录中对应列的二进制内容。
- 调用 `RmFileHandle::update_record` 写回记录。
- 更新后根据新记录内容重新插入索引项。

实现效果：

- 支持带条件的 `delete from ... where ...`。
- 支持带条件的 `update ... set ... where ...`。
- 在存在索引的情况下，维护记录数据和索引项的一致性。

## 9. Planner 查询计划生成修改

修改文件：

- `src/optimizer/planner.cpp`

实现内容：

- 为 `create table`、`drop table`、`create index`、`drop index` 生成 DDL plan。
- 为 `insert`、`delete`、`update`、`select` 生成 DML plan。
- `generate_select_plan` 先执行逻辑优化和物理优化，再添加投影节点。
- `make_one_rel` 根据查询表列表生成扫描节点。
- 单表查询直接返回扫描节点。
- 多表查询根据条件构造嵌套循环连接计划。
- 将单表条件尽量下推到对应扫描节点。
- 将跨表条件放入 join 节点。
- 支持剩余未连接表继续接入 join tree。
- `generate_sort_plan` 为带 `order by` 的查询添加排序节点。
- 支持通过 `set enable_nestedloop` 和 `set enable_sortmerge` 控制 planner 开关。

实现效果：

- 能够把语义分析后的 `Query` 转换为可执行的计划树。
- 支持单表查询、多表连接查询、投影和排序的组合。
- 为执行管理器提供统一的 plan 入口。

## 10. ExecutionManager 修改

修改文件：

- `src/execution/execution_manager.cpp`

实现内容：

- `run_mutli_query` 根据 DDL plan 调用系统管理器执行建表、删表、建索引、删索引。
- `run_cmd_utility` 支持 `help`、`show tables`、`desc table`、事务命令和 planner knob。
- `select_from` 执行 executor tree，并将结果写入客户端缓冲区。
- `select_from` 同时把查询结果追加写入 `output.txt`。
- 输出时根据列类型将二进制字段转换为字符串。
- 字符串列会根据实际 C 字符串长度裁剪末尾填充字符。
- `run_dml` 统一调用 DML executor 的 `Next` 完成插入、删除或更新。

实现效果：

- SQL 执行结果能够正确返回客户端。
- 查询结果格式符合测试脚本对 `output.txt` 的要求。
- DDL、DML 和辅助命令可以通过统一执行入口调度。

## 11. SystemManager 和 TransactionManager 辅助修改

修改文件：

- `src/system/sm_manager.cpp`
- `src/transaction/transaction_manager.cpp`

SystemManager 实现内容：

- 打开数据库时加载元数据，并打开所有表文件和已有索引文件。
- 关闭数据库时刷新元数据，并关闭表文件、索引文件和日志文件。
- `show_tables` 将表列表写入客户端缓冲区和 `output.txt`。
- `desc_table` 输出表字段名、字段类型和索引状态。
- `create_table` 创建表元数据、记录文件，并打开文件句柄。
- `drop_table` 删除表前关闭相关文件句柄和索引句柄，并清理元数据。

TransactionManager 实现内容：

- `begin` 创建或初始化事务，设置事务状态为 `GROWING`，记录开始时间戳。
- `commit` 将事务状态设置为 `COMMITTED`。
- `abort` 将事务状态设置为 `ABORTED`。
- 使用 `txn_map` 保存事务编号到事务对象的映射。

实现效果：

- 查询执行依赖的数据库、表文件和元数据能够正确加载和释放。
- 基础事务命令可以被执行管理器正确调用。

## 12. 验证结果

本地执行过编译验证：

```bash
cmake -S . -B build
cmake --build build -j2
```

本地编译结果：

```text
[100%] Built target rmdb
```

编译过程中仍有若干框架已有的 warning，例如格式化输出类型不匹配、符号类型比较等，但不影响本题功能编译通过。

评测平台任务二结果：

```text
任务二评测满分
```

说明当前任务二实现已经通过平台对应测试点。

## 13. 分支说明

开发分支：

```text
execution-task-2
```

评测提交分支：

```text
execution-task-2-submit
```

注意：评测平台应提交 `execution-task-2-submit` 分支，因为该分支的仓库根目录直接包含：

```text
CMakeLists.txt
src/
deps/
rmdb_client/
report/
```

如果提交 `execution-task-2`，仓库根目录是外层 `db2026`，其中还套了一层 `rmdb/`，评测脚本可能找不到根目录下的 `src/`。

## 14. 后续注意事项

- 任务二已经在评测平台取得满分，不建议再修改核心执行逻辑。
- 如果只补充报告，需要同步更新 `execution-task-2-submit` 分支中的 `report/` 目录。
- 测试生成的 `build/`、数据库临时目录和 `output.txt` 不应提交。
- 若重新提交评测，应确认仓库根目录仍然是 `rmdb` 文件夹内部内容，而不是外层 `db2026`。
