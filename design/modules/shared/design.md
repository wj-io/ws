# 原生共享只读数据

原生不可变树、单精确发布者、当前读取与固定快照、pin 和安全回收。

系统：共享数据系统；公开名称：ws.shared。

进程原生不可变数据层：单个精确实例发布，所有 VM 通过只读句柄直接查询；加载/prepare 期间禁止 live 读写。以下 Lua 功能已实现，配置、格式、预算和生命周期均按当前源码说明。 Lua兼容片段未逐条独立严格WS类型检查；完整WS业务示例与构建方式见examples/README.md。

## 实现范围

implemented：14 项。完整逐项契约见本模块所附功能文档。

功能状态按当前 API 数据保留；implemented 表示该入口已存在，仍需阅读其限制（例如热更新端点可以明确返回不支持），不表示全部架构目标已落地。

## 功能目录

- [shared.open](http://127.0.0.1:8770/p/ws/?node=shared&document=contracts-shared-3#module-documents) — 取得可反复读取最新版本的只读句柄。（implemented）
- [shared.writer](http://127.0.0.1:8770/p/ws/?node=shared&document=contracts-shared-2#module-documents) — 取得当前实际发布者的写句柄。（implemented）
- [shared.info](http://127.0.0.1:8770/p/ws/?node=shared&document=contracts-shared-1#module-documents) — 查询数据集版本、原生内存和读取租约统计。（implemented）
- [SharedHandle:get](http://127.0.0.1:8770/p/ws/?node=shared&document=contracts-shared-7#module-documents) — 一次获取当前根，在同一版本中解析整条路径。（implemented）
- [SharedHandle:snapshot](http://127.0.0.1:8770/p/ws/?node=shared&document=contracts-shared-4#module-documents) — 固定取得时的数据版本，供多个字段或跨等待保持一致读取。（implemented）
- [WriterHandle:version](http://127.0.0.1:8770/p/ws/?node=shared&document=contracts-shared-2#module-documents) — 读取当前有效写句柄对应数据集的最新版本号。（implemented）
- [WriterHandle:publish](http://127.0.0.1:8770/p/ws/?node=shared&document=contracts-shared-2#module-documents) — 验证并构建整棵新树，以版本比较后一次切换当前根。（implemented）
- [SharedSnapshot:get](http://127.0.0.1:8770/p/ws/?node=shared&document=contracts-shared-4#module-documents) — 在快照固定版本中解析路径。（implemented）
- [SharedSnapshot:root](http://127.0.0.1:8770/p/ws/?node=shared&document=contracts-shared-4#module-documents) — 取得快照的根只读视图。（implemented）
- [SharedSnapshot:version](http://127.0.0.1:8770/p/ws/?node=shared&document=contracts-shared-4#module-documents) — 返回快照已固定的数据版本。（implemented）
- [SharedSnapshot:close](http://127.0.0.1:8770/p/ws/?node=shared&document=contracts-shared-5#module-documents) — 幂等关闭整个读取租约及其派生视图。（implemented）
- [SharedView 索引](http://127.0.0.1:8770/p/ws/?node=shared&document=contracts-shared-6#module-documents) — 在视图固定版本中读取一个字段。（implemented）
- [pairs(SharedView)](http://127.0.0.1:8770/p/ws/?node=shared&document=contracts-shared-6#module-documents) — 遍历该固定视图的键和值。（implemented）
- [#SharedView](http://127.0.0.1:8770/p/ws/?node=shared&document=contracts-shared-6#module-documents) — 取得连续数组视图的元素数。（implemented）

## 组件与功能导航

- [数据集与只读视图](http://127.0.0.1:8770/p/ws/?node=topic-shared-access#module-design)：数据集与只读视图，包含 5 项已记录接口/功能；实现状态与限制见完整契约。
- [发布与版本监控](http://127.0.0.1:8770/p/ws/?node=topic-shared-publish#module-design)：发布与版本监控，包含 4 项已记录接口/功能；实现状态与限制见完整契约。
- [一致快照与释放](http://127.0.0.1:8770/p/ws/?node=topic-shared-snapshot#module-design)：一致快照与释放，包含 5 项已记录接口/功能；实现状态与限制见完整契约。