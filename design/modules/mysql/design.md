# MySQL 原生 module

MariaDB Connector/C 动态依赖、实例连接池、查询与结构化操作、预算和无隐式重试。

系统：MySQL 原生 module；公开名称：ws.mysql。

系统原生 module；每个实例持有自己的连接池与 worker 线程，通过 MariaDB Connector/C 访问 MySQL。通过 module.load("ws.mysql") 直接使用，无需在 runtime 配置中定义。

## 实现范围

implemented：14 项。完整逐项契约见本模块所附功能文档。

功能状态按当前 API 数据保留；implemented 表示该入口已存在，仍需阅读其限制（例如热更新端点可以明确返回不支持），不表示全部架构目标已落地。

## 功能目录

- [module.load(ws.mysql)](http://127.0.0.1:8770/p/ws/?node=mysql&document=contracts-mysql-2#module-documents) — 从可信系统目录装载 MySQL 原生 module 实例；不需要 runtime 定义。（implemented）
- [init / 配置](http://127.0.0.1:8770/p/ws/?node=mysql&document=contracts-mysql-3#module-documents) — 初始化实例配置；读取 host/port/认证和连接池参数。（implemented）
- [module.call(instance, config)](http://127.0.0.1:8770/p/ws/?node=mysql&document=contracts-mysql-3#module-documents) — 读取当前非敏感连接、配置段名和池参数。（implemented）
- [module.call(instance, configure)](http://127.0.0.1:8770/p/ws/?node=mysql&document=contracts-mysql-3#module-documents) — 更新连接/池参数并重启实例 worker；Web 表单使用该入口。（implemented）
- [module.call(instance, query)](http://127.0.0.1:8770/p/ws/?node=mysql&document=contracts-mysql-1#module-documents) — 在一个池化连接上执行单条 SQL，返回文本结果集或 OK 字段。（implemented）
- [module.call(instance, execute)](http://127.0.0.1:8770/p/ws/?node=mysql&document=contracts-mysql-1#module-documents) — 与 query 相同；名称用于无结果集语句。（implemented）
- [module.call(instance, insert)](http://127.0.0.1:8770/p/ws/?node=mysql&document=contracts-mysql-4#module-documents) — 用字段/值参数插入一行，标识符和字符串值都不会直接拼接原始 SQL。（implemented）
- [module.call(instance, update)](http://127.0.0.1:8770/p/ws/?node=mysql&document=contracts-mysql-4#module-documents) — 用字段/值参数更新满足等值条件的行。（implemented）
- [module.call(instance, select)](http://127.0.0.1:8770/p/ws/?node=mysql&document=contracts-mysql-1#module-documents) — 查询指定列并用参数化等值条件过滤，返回与 query 相同的结果结构。（implemented）
- [module.call(instance, create_table)](http://127.0.0.1:8770/p/ws/?node=mysql&document=contracts-mysql-7#module-documents) — 用结构化列定义创建表，类型白名单校验后再生成 DDL。（implemented）
- [module.call(instance, ping)](http://127.0.0.1:8770/p/ws/?node=mysql&document=contracts-mysql-5#module-documents) — 借出一个池化连接执行 mysql_ping。（implemented）
- [module.call(instance, stats)](http://127.0.0.1:8770/p/ws/?node=mysql&document=contracts-mysql-6#module-documents) — 返回池计数快照。（implemented）
- [module.call(instance, close)](http://127.0.0.1:8770/p/ws/?node=mysql&document=contracts-mysql-8#module-documents) — 关闭实例的空闲连接；module 仍可继续使用。（implemented）
- [Result 字段](http://127.0.0.1:8770/p/ws/?node=mysql&document=contracts-mysql-9#module-documents) — query/execute 的返回结构。（implemented）