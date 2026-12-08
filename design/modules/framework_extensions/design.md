# 动态纯 C 能力库

extension.json 可信目录、版本化描述符/函数表、布局校验、provider 唯一性与驻留。

系统：框架扩展系统；公开名称：动态纯C能力与wsio provider。

启动装载独立共享引擎；现有WS Lua/Task/MQ绑定保留宿主薄桥，不是actor module或任意Lua插件SPI。

## 实现范围

implemented：17 项。完整逐项契约见本模块所附功能文档。

功能状态按当前 API 数据保留；implemented 表示该入口已存在，仍需阅读其限制（例如热更新端点可以明确返回不支持），不表示全部架构目标已落地。

## 功能目录

- [WsExtensionV1](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=contracts-framework_extensions-1#module-documents) — 描述纯C框架能力provider及依赖。（implemented）
- [WsExtensionCapabilityV1](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=contracts-framework_extensions-1#module-documents) — 发布一个版本化的只读C函数表。（implemented）
- [WsExtensionDependencyV1](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=contracts-framework_extensions-1#module-documents) — 声明必须预先装载的能力依赖。（implemented）
- [ws_extension_entry_v1](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=contracts-framework_extensions-1#module-documents) — 动态库唯一约定的descriptor入口。（implemented）
- [WsExtensionRequirements](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=contracts-framework_extensions-1#module-documents) — 设置宿主装载校验，不提供Lua绑定权限。（implemented）
- [ws_extension_load](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=contracts-framework_extensions-1#module-documents) — 显式加载受信任能力库并登记canonical provider。（implemented）
- [ws_extension_query](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=contracts-framework_extensions-1#module-documents) — 查询兼容能力表，不执行表中函数。（implemented）
- [ws_extension_provider_id](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=contracts-framework_extensions-1#module-documents) — 读取已接纳provider的标识。（implemented）
- [ws_extension_provider_version](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=contracts-framework_extensions-1#module-documents) — 读取已接纳provider的版本。（implemented）
- [ws_extension_provider_path](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=contracts-framework_extensions-1#module-documents) — 读取已接纳provider的规范库路径。（implemented）
- [ws_io_initialize](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=contracts-framework_extensions-1#module-documents) — 按可执行文件位置初始化必需的wsio provider。（implemented）
- [ws_io_initialize_at](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=contracts-framework_extensions-1#module-documents) — 由C宿主或测试明确选择wsio共享库路径。（implemented）
- [ws_io_api](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=contracts-framework_extensions-1#module-documents) — 取得已经初始化的canonical wsio函数表。（implemented）
- [WsIoApiV1](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=contracts-framework_extensions-1#module-documents) — wsio纯C引擎的版本化函数表及布局证明。（implemented）
- [ws_io_get_api_v1](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=contracts-framework_extensions-1#module-documents) — 从wsio库实例直接借用静态API表。（implemented）
- [WsExtensionProvider](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=contracts-framework_extensions-2#module-documents) — 宿主登记的进程寿命不透明provider句柄。（implemented）
- [WsExtensionEntryV1](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=contracts-framework_extensions-1#module-documents) — 共享库descriptor入口的C函数指针类型。（implemented）

## 组件实现文档

- [独立 wsio 原生 provider](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)

## 组件与功能导航

- [独立 wsio 原生 provider](http://127.0.0.1:8770/p/ws/?node=wsio#module-design)：纯 C ByteBuf/net/reactor/WCP 核心，不依赖 Lua 或 Runtime；ws 仅通过版本化动态函数表加载。