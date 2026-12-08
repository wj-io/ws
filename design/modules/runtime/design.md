# 进程入口与启动配置

服务命令、可信启动配置、目录归属、定义与实例参数、消息载荷和 Lua 兼容 require。

系统：运行与装载系统；公开名称：命令行、配置与加载。

ws 的进程入口、源码目录约定、module 启动配置和业务回调。此处描述当前 M1 实现；配置文件是受信任的启动代码，业务模块使用受控加载器。 Lua兼容片段未逐条独立严格WS类型检查；完整WS业务示例与构建方式见examples/README.md。

## 实现范围

implemented：20 项。完整逐项契约见本模块所附功能文档。

功能状态按当前 API 数据保留；implemented 表示该入口已存在，仍需阅读其限制（例如热更新端点可以明确返回不支持），不表示全部架构目标已落地。

现状校正：普通服务 source_root/module_paths.ws 可以直接指向 WS 源码，由 runtime 准备私有编译缓存；本 API 模块旧 intro 中要求事先 build/指向产物的描述已经滞后，显式构建属于可选预检/兼容路径。

## 功能目录

- [WS统一发布版本](http://127.0.0.1:8770/p/ws/?node=runtime&document=contracts-runtime-1#module-documents) — 以仓库根VERSION作为WS发布版本的唯一手工维护入口。（implemented）
- [Make本机原生产物与路径查询](http://127.0.0.1:8770/p/ws/?node=runtime&document=contracts-runtime-1#module-documents) — 按真实本机OS/CPU隔离原生产物，并查询精确构建目录。（implemented）
- [make install](http://127.0.0.1:8770/p/ws/?node=runtime&document=contracts-runtime-1#module-documents) — 将本机ws与配套运行库、系统module安装到用户前缀，提供PATH中的ws入口。（implemented）
- [make all / macos / linux](http://127.0.0.1:8770/p/ws/?node=runtime&document=contracts-runtime-1#module-documents) — 用macOS本机与Linux builder容器生成实际双系统产物。（implemented）
- [Make清理生成物](http://127.0.0.1:8770/p/ws/?node=runtime&document=contracts-runtime-1#module-documents) — 默认清除全项目标准生成物，并保留显式定点清理入口。（implemented）
- [ws](http://127.0.0.1:8770/p/ws/?node=runtime&document=contracts-runtime-2#module-documents) — 运行单worker、多独立VM的框架进程，可按需启动内置系统module。（implemented）
- [ws --help](http://127.0.0.1:8770/p/ws/?node=runtime&document=contracts-runtime-2#module-documents) — 显示用法及当前运行模型。（implemented）
- [ws --version](http://127.0.0.1:8770/p/ws/?node=runtime&document=contracts-runtime-2#module-documents) — 查询 ws、Lua 基线、补丁和构建身份。（implemented）
- [runtime 配置](http://127.0.0.1:8770/p/ws/?node=runtime&document=contracts-runtime-3#module-documents) — 定义源码根、模块集合、启动列表和进程级共享数据。（implemented）
- [ModuleDefinition](http://127.0.0.1:8770/p/ws/?node=runtime&document=contracts-runtime-3#module-documents) — 定义一个 module 的入口、实例模式、预算和路由。（implemented）
- [RoutingPolicy](http://127.0.0.1:8770/p/ws/?node=runtime&document=contracts-runtime-3#module-documents) — 配置省略实例编号时的工作分发方式。（implemented）
- [RestartPolicy](http://127.0.0.1:8770/p/ws/?node=runtime&document=contracts-runtime-3#module-documents) — 为单例 auto_restart 设置指数退避与累计尝试上限。（implemented）
- [RestartSourceOptions](http://127.0.0.1:8770/p/ws/?node=runtime&document=contracts-runtime-3#module-documents) — 显式授权指定WS定义在手动/自动重启时严格编译原始项目。（implemented）
- [SharedDefinition](http://127.0.0.1:8770/p/ws/?node=runtime&document=contracts-runtime-3#module-documents) — 登记一个公开只读、单发布者的数据集。（implemented）
- [StartItem](http://127.0.0.1:8770/p/ws/?node=runtime&document=contracts-runtime-3#module-documents) — 配置启动时创建的具名实例。（implemented）
- [entry.init](http://127.0.0.1:8770/p/ws/?node=runtime&document=contracts-runtime-4#module-documents) — 在初次代码装载后执行一次启动任务。（implemented）
- [entry.dispatch](http://127.0.0.1:8770/p/ws/?node=runtime&document=contracts-runtime-4#module-documents) — 处理 lua 协议请求或单向消息；请求正常返回时自动回复。（implemented）
- [require](http://127.0.0.1:8770/p/ws/?node=runtime&document=contracts-runtime-5#module-documents) — Lua 原生 require，附带提供框架 API 与捕获代码的 WS 回退搜索器。（implemented）
- [package.wd](http://127.0.0.1:8770/p/ws/?node=runtime&document=contracts-runtime-5#module-documents) — 给目录及继承该声明的子目录指定代码归属。（implemented）
- [MessageValues](http://127.0.0.1:8770/p/ws/?node=runtime&document=contracts-runtime-6#module-documents) — 跨VM消息、RPC与启动参数的数据和ByteBuf边界。（implemented）