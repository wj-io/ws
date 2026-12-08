# 业务测试与 benchmark

*.test.ws 自动发现、隔离构建、suite/case/fixtures、mock_import、预算/watchdog 和显式报告。

系统：测试与基准系统；公开名称：ws.test 与 ws test/bench。

真实框架中的WS业务测试（保留Lua兼容）、私有owner隔离、自动发现/构建、断言/fixture、基准及可选离线报告。默认终端汇总；--report-dir才生成文件。WS测试统一*.test.ws，普通代码不能导入测试或ws.test；完整可运行WS样例见examples/README.md。

## 实现范围

implemented：16 项；internal：4 项。完整逐项契约见本模块所附功能文档。

功能状态按当前 API 数据保留；implemented 表示该入口已存在，仍需阅读其限制（例如热更新端点可以明确返回不支持），不表示全部架构目标已落地。

## 功能目录

- [ws test](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-2#module-documents) — 自动发现WS测试，在真实框架的隔离进程中执行；默认显示终端汇总。（implemented）
- [TestPlan](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-5#module-documents) — 可选测试配置，补充runtime、fixture和预算；自动发现不要求手写文件清单。（implemented）
- [test.suite](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-3#module-documents) — 声明具名的正确性测试和基准测试。（implemented）
- [test.case](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-3#module-documents) — 构造一条测试，函数在真实 managed task 中执行。（implemented）
- [ws bench](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-2#module-documents) — 在真实框架中运行显式声明的基准场景。（implemented）
- [test.bench](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-1#module-documents) — 声明同步短操作或真实RPC闭环场景。（implemented）
- [t:eq](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-4#module-documents) — 使用raw equality比较值；不调用__eq。（implemented）
- [t:deep_eq](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-4#module-documents) — 原始数据深比较，支持环；不触发__index/__eq等元方法。（implemented）
- [t:truthy](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-4#module-documents) — 按Lua真值检查，只有false/nil失败。（implemented）
- [t:raises](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-4#module-documents) — 检查普通业务异常，可指定字面子串；不消除已有测试失败。（implemented）
- [t:fail](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-4#module-documents) — 显式记录sticky断言失败并抛错。（implemented）
- [t:skip](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-4#module-documents) — 动态跳过当前执行体，仍清理；不会覆盖此前的失败。（implemented）
- [t:defer](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-4#module-documents) — 登记LIFO清理，单条清理失败不会阻止其余项。（implemented）
- [t:eventually](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-4#module-documents) — 在单调时间预算内轮询不yield的状态谓词。（implemented）
- [t:mock_import](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-4#module-documents) — unit setup首次导入前替换当前VM内可访问的源码依赖。（implemented）
- [t:write_file](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-4#module-documents) — 原子替换case临时配置目录中的文件。（implemented）
- [test._collect / test._run](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-6#module-documents) — 可信内置Lua库与C执行器之间的内部方法。（internal）
- [WsTestHooks](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-6#module-documents) — 测试子进程到父watchdog的阶段通知。（internal）
- [ws_runtime_test_execute](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-6#module-documents) — 执行一份冻结测试计划并压入结构化结果。（internal）
- [ws_testing_main](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-6#module-documents) — 分派test/bench命令的父监督器。（internal）

## 组件与功能导航

- [测试运行与配置隔离](http://127.0.0.1:8770/p/ws/?node=topic-testing-runner#module-design)：测试运行与配置隔离，包含 3 项已记录接口/功能；实现状态与限制见完整契约。
- [用例、基准与断言](http://127.0.0.1:8770/p/ws/?node=topic-testing-cases#module-design)：用例、基准与断言，包含 13 项已记录接口/功能；实现状态与限制见完整契约。
- [内部测试执行桥](http://127.0.0.1:8770/p/ws/?node=topic-testing-bridge#module-design)：内部测试执行桥，包含 4 项已记录接口/功能；实现状态与限制见完整契约。