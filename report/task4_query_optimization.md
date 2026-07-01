# 第四题：查询优化修改报告

## 1. 题目要求

第四题要求在前面任务已经完成的存储管理、查询执行和唯一索引能力基础上，继续补充 RMDB 的查询优化相关功能，使系统能够处理更复杂的查询形式，并能输出查询执行过程的分析结果。

本题实现的主要功能包括：

- 支持 `EXPLAIN ANALYZE SELECT ...` 语句。
- 支持表别名，例如 `select a.id from warehouse a;`。
- 支持 `JOIN ... ON ...` 形式的连接条件，同时兼容原有 `JOIN` 写法。
- 在语义分析、查询计划和执行器中正确区分表显示名和真实表名。
- 生成并输出查询执行树，包括 `Scan`、`Filter`、`Project`、`Join` 节点。
- 统计各执行节点的输出行数，用于分析查询执行过程。
- 保持原有普通 `select`、索引扫描、投影和连接执行路径可用。

## 2. 修改文件

本次任务四主要修改和新增了以下文件：

- `src/parser/ast.h`
- `src/parser/ast_printer.h`
- `src/parser/lex.l`
- `src/parser/yacc.y`
- `src/parser/lex.yy.cpp`
- `src/parser/yacc.tab.cpp`
- `src/parser/yacc.tab.h`
- `src/analyze/analyze.h`
- `src/analyze/analyze.cpp`
- `src/optimizer/optimizer.h`
- `src/optimizer/plan.h`
- `src/optimizer/planner.cpp`
- `src/execution/execution_manager.h`
- `src/execution/execution_manager.cpp`
- `src/execution/executor_seq_scan.h`
- `src/execution/executor_index_scan.h`
- `src/execution/explain_analyze.h`
- `src/portal.h`
- `src/system/sm_manager.h`

其中 `src/execution/explain_analyze.h` 为本题新增文件，用于集中实现 `EXPLAIN ANALYZE` 的执行树构造、模拟执行和格式化输出逻辑。

## 3. Parser 与 AST 修改

修改文件：

- `src/parser/ast.h`
- `src/parser/ast_printer.h`
- `src/parser/lex.l`
- `src/parser/yacc.y`
- `src/parser/lex.yy.cpp`
- `src/parser/yacc.tab.cpp`
- `src/parser/yacc.tab.h`

实现内容：

- 新增关键字 `EXPLAIN`、`ANALYZE`、`ON`。
- 新增 AST 节点 `ExplainAnalyze`，用于包裹被分析的 `SelectStmt`。
- 将 `SelectStmt` 中的表列表从简单字符串列表扩展为 `TableRef` 列表。
- 新增 `TableRef`，保存真实表名和别名。
- 新增 `TableList`，同时保存表列表和 `JOIN ... ON ...` 中解析出的连接条件。
- 新增语法：

```sql
explain analyze select ...;
```

- 支持表别名写法：

```sql
select a.w_id from warehouse a;
```

- 支持 `JOIN ... ON ...`：

```sql
select * from warehouse w join district d on w.w_id = d.d_w_id;
```

- 保留原有裸 `JOIN` 写法，避免破坏已有 parser 测试：

```sql
select x.a, y.b from x join y where x.a = y.b;
```

- 在 AST 打印器中增加 `EXPLAIN_ANALYZE` 和表别名的输出支持。
- 重新生成 `lex.yy.cpp`、`yacc.tab.cpp` 和 `yacc.tab.h`，保证生成文件与 `lex.l`、`yacc.y` 一致。

实现效果：

- parser 可以识别任务四新增 SQL 语法。
- 旧有 SQL 测试仍然可以通过。
- `JOIN ... ON ...` 条件会被合并进查询条件列表，后续语义分析和 planner 可以统一处理。

## 4. Analyze 语义分析修改

修改文件：

- `src/analyze/analyze.h`
- `src/analyze/analyze.cpp`

实现内容：

- 在 `Query` 中新增 `alias_to_table` 和 `table_to_alias`，保存别名与真实表名之间的映射。
- 在 `Query` 中新增 `explain_analyze` 标记，用于标识当前查询是否来自 `EXPLAIN ANALYZE`。
- `Analyze::do_analyze` 在遇到 `ExplainAnalyze` 节点时，会取出内部 `SelectStmt` 执行普通查询语义分析。
- 表存在性检查使用真实表名。
- 查询内部的表列表使用显示名，也就是别名优先；没有别名时使用真实表名。
- `get_all_cols` 取元数据时使用真实表名，但返回的 `ColMeta::tab_name` 改为显示名。
- 条件表达式类型检查时，左右两侧列都通过别名映射转换回真实表名，再访问系统元数据。

实现效果：

- 支持 `select a.id from table_a a` 这类别名查询。
- where 条件、join 条件、投影列都可以使用别名。
- 对执行器暴露的列名与 SQL 中用户使用的表名保持一致，对系统元数据访问仍然使用真实表名。

## 5. Optimizer 与 Plan 修改

修改文件：

- `src/optimizer/optimizer.h`
- `src/optimizer/plan.h`
- `src/optimizer/planner.cpp`

实现内容：

- 在 `PlanTag` 中新增 `T_ExplainAnalyze`。
- 新增 `ExplainAnalyzePlan`，保存已经完成语义分析的 `Query`。
- `Optimizer::plan_query` 在识别到 `ast::ExplainAnalyze` 后生成 `ExplainAnalyzePlan`。
- `ScanPlan` 新增 `real_tab_name_` 字段。
- `ScanPlan` 构造时使用真实表名读取元数据和计算列布局，同时把输出列的表名改回显示名。
- `Planner::make_one_rel` 在构造扫描计划时，根据 `alias_to_table` 将别名转换为真实表名。
- 索引选择仍然基于真实表名完成，避免因为别名导致找不到表或索引。

实现效果：

- `EXPLAIN ANALYZE` 拥有独立 plan 类型，不会混入普通 `select` 输出路径。
- 普通查询和 explain 查询都能正确处理别名。
- 别名查询仍然可以使用索引扫描。

## 6. SeqScan 与 IndexScan 修改

修改文件：

- `src/execution/executor_seq_scan.h`
- `src/execution/executor_index_scan.h`

实现内容：

- `SeqScanExecutor` 构造函数新增可选真实表名参数。
- `IndexScanExecutor` 构造函数新增可选真实表名参数。
- 扫描器内部使用真实表名访问 `sm_manager_->db_`、`fhs_` 和 `ihs_`。
- 扫描器输出列的 `tab_name` 使用查询中的显示名。
- 索引扫描在查找索引句柄时使用真实表名，避免别名导致索引文件名不匹配。

实现效果：

- 表别名不会影响底层表文件和索引文件访问。
- 上层投影、连接和条件判断仍然使用别名后的列名进行匹配。
- 原有顺序扫描和索引扫描行为保持兼容。

## 7. EXPLAIN ANALYZE 执行实现

修改文件：

- `src/execution/explain_analyze.h`
- `src/execution/execution_manager.h`
- `src/execution/execution_manager.cpp`
- `src/portal.h`

实现内容：

- 新增 `ExplainNode`，表示 explain 输出树中的一个节点。
- 支持以下节点类型：
  - `Scan`
  - `Filter`
  - `Project`
  - `Join`
- 新增 `ExplainAnalyzeRunner`，负责构建 explain 树、执行统计和格式化输出。
- `build_tree` 根据查询表列表和条件列表生成树形结构。
- 单表常量条件下推为 `Filter`。
- 多表条件作为 `Join` 条件。
- 如果不是 `select *`，会在扫描节点之后尝试加入列裁剪 `Project`。
- 根节点始终生成最终 `Project`，表示 SQL 最终输出列。
- `execute` 会遍历记录并复用 `record_satisfies_conds` 判断过滤和连接条件。
- 每个节点的 `rows` 记录该节点输出的记录数。
- `format` 将树格式化为缩进文本输出。
- `QlManager::explain_analyze` 调用 runner，并将结果写入客户端缓冲区和 `output.txt`。
- `Portal` 新增 `PORTAL_EXPLAIN_ANALYZE`，把 explain plan 分发到新的执行入口。

输出格式示例：

```text
Project(columns=[*], rows=3)
	Join(tables=[warehouse, district], condition=[w.w_id=d.d_w_id], rows=3)
		Filter(condition=[w.w_id=1], rows=1)
			Scan(table=warehouse, type=SeqScan, rows=10)
		Scan(table=district, type=SeqScan, rows=30)
```

实现效果：

- 可以观察查询被拆成哪些执行节点。
- 可以看到每个节点实际产生的行数。
- explain 输出不会走普通 select 的表格结果输出逻辑。

## 8. Portal 与执行入口修改

修改文件：

- `src/portal.h`
- `src/execution/execution_manager.h`
- `src/execution/execution_manager.cpp`

实现内容：

- `Portal::start` 识别 `ExplainAnalyzePlan` 并生成 `PORTAL_EXPLAIN_ANALYZE`。
- `Portal::run` 对 `PORTAL_EXPLAIN_ANALYZE` 调用 `QlManager::explain_analyze`。
- `Portal::convert_plan_executor` 在构造 `SeqScanExecutor` 和 `IndexScanExecutor` 时传入真实表名。
- `QlManager::explain_analyze` 将 explain 输出同时写入：
  - `context->data_send_`
  - 数据库目录下的 `output.txt`

实现效果：

- explain 查询拥有完整执行入口。
- 普通 SQL 执行路径不受影响。
- 结果输出方式与现有系统命令、查询输出保持一致。

## 9. 兼容性处理

本题实现中特别处理了以下兼容性问题：

- 保留原有 `JOIN` 语法，避免已有测试中的 `select ... from x join y where ...` 失败。
- 生成 parser 文件后重新编译，保证提交内容中 `yacc.y`、`lex.l` 与生成文件一致。
- `ScanPlan`、`SeqScanExecutor`、`IndexScanExecutor` 的真实表名参数带默认值，因此不影响旧调用方式。
- 别名只影响 SQL 层可见表名，底层文件、元数据和索引仍然使用真实表名。

## 10. 验证结果

本地在 WSL Ubuntu 环境执行编译验证：

```bash
cd /root/db2026
cmake -S . -B build-wsl
cmake --build build-wsl -j2
```

编译结果：

```text
[100%] Built target rmdb
```

本地执行已有测试：

```bash
ctest --test-dir build-wsl --output-on-failure
```

测试结果：

```text
100% tests passed, 0 tests failed out of 1
```

构建过程中仍然存在框架原有 warning，例如日志格式化参数类型不匹配、符号类型比较等，这些 warning 与任务四新增功能无关，不影响编译和测试结果。

## 11. 分支说明

任务四提交分支为：

```text
query-opt-task-4-submit
```

推荐提交命令：

```bash
cd /root/db2026
git add src/analyze src/execution src/optimizer src/parser src/portal.h src/system/sm_manager.h report/task4_query_optimization.md
git commit -m "finish query optimization task 4"
git push mygitlab query-opt-task-4-submit
```

## 12. 后续注意事项

- `build/`、`build-wsl/`、数据库运行目录和 `output.txt` 不应提交。
- 如果后续继续修改 parser 语法，需要重新运行 CMake 构建，使 `lex.yy.cpp`、`yacc.tab.cpp` 和 `yacc.tab.h` 与源语法文件保持一致。
- 当前 `EXPLAIN ANALYZE` 主要用于展示执行树和行数统计，输出中的扫描类型目前按 explain runner 的模拟执行路径展示为 `SeqScan`。
- 表别名映射已经贯穿 analyze、planner 和 executor，后续新增执行器时需要继续遵守“SQL 层使用显示名、元数据层使用真实表名”的约定。
