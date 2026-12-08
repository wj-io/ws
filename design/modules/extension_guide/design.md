# 扩展开发与注册流程

类库、具名 module、能力库的实现选择、元数据、绑定、文档、SDK 和验证要求。

系统：扩展开发指南；公开名称：类库、具名 module 与原生能力。

把“VM 内类库、系统 module、纯 C 能力库”三套机制分开说明，并给出从目录、清单、声明、构建到装载验证的完整步骤。先读本系统，再进入具体 API 参考。

## 实现范围

implemented：9 项。完整逐项契约见本模块所附功能文档。

功能状态按当前 API 数据保留；implemented 表示该入口已存在，仍需阅读其限制（例如热更新端点可以明确返回不支持），不表示全部架构目标已落地。

## 功能目录

- [类库 vs 具名 module vs C 能力库](http://127.0.0.1:8770/p/ws/?node=extension_guide&document=contracts-extension_guide-1#module-documents) — 三套扩展机制的装载边界、实例身份和发布方式完全不同；先选对机制，再写代码。（implemented）
- [扩展选型清单](http://127.0.0.1:8770/p/ws/?node=extension_guide&document=contracts-extension_guide-1#module-documents) — 用一组是非问题确定实现放在哪个目录、走哪条构建和装载路径。（implemented）
- [添加类库（lualib）](http://127.0.0.1:8770/p/ws/?node=extension_guide&document=contracts-extension_guide-2#module-documents) — 从目录、清单、实现、声明到构建和 require 的完整步骤。（implemented）
- [类库声明、SDK 与编辑器发布](http://127.0.0.1:8770/p/ws/?node=extension_guide&document=contracts-extension_guide-2#module-documents) — 让编译器、SDK 和 VSIX 使用与运行时同一份类库接口，不手改生成文件。（implemented）
- [添加 WS 具名 module](http://127.0.0.1:8770/p/ws/?node=extension_guide&document=contracts-extension_guide-3#module-documents) — 创建有独立 VM、实例名、MQ 和生命周期管理的 WS 模块。（implemented）
- [添加 C 具名 module](http://127.0.0.1:8770/p/ws/?node=extension_guide&document=contracts-extension_guide-3#module-documents) — 用版本化 C SDK 实现与 WS module 共享 VM/MQ/监督生命周期的原生模块。（implemented）
- [module.load 选项与实例生命周期](http://127.0.0.1:8770/p/ws/?node=extension_guide&document=contracts-extension_guide-3#module-documents) — 理解单例/多例、启动参数、READY 等待和重复加载的行为。（implemented）
- [扩展的构建、注册与验证](http://127.0.0.1:8770/p/ws/?node=extension_guide&document=contracts-extension_guide-4#module-documents) — 把清单、实现、声明、SDK、文档和测试放进同一次可重复构建。（implemented）
- [添加纯 C 能力库（extension.json）](http://127.0.0.1:8770/p/ws/?node=extension_guide&document=contracts-extension_guide-5#module-documents) — 把不依赖 Lua 的 C 核心作为独立共享库发布，再通过宿主适配器暴露 WS 接口。（implemented）