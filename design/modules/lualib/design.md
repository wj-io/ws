# 静态/嵌入类库 catalog

library.json 注册 C/WS/Lua 类库，当前 VM require；统一运行时、编译器、SDK、VSIX catalog。

系统：类库扩展系统；公开名称：静态类库、嵌入源码与SDK发布。

通过lualib清单在当前VM直接使用的C/WS/Lua扩展；构建、类型声明与编辑器发布共享同一catalog。

## 实现范围

implemented：5 项；internal：11 项。完整逐项契约见本模块所附功能文档。

功能状态按当前 API 数据保留；implemented 表示该入口已存在，仍需阅读其限制（例如热更新端点可以明确返回不支持），不表示全部架构目标已落地。

## 功能目录

- [lualib/library.json](http://127.0.0.1:8770/p/ws/?node=lualib&document=contracts-lualib-1#module-documents) — 显式声明需要链接或嵌入的外部类库。（implemented）
- [make lualib](http://127.0.0.1:8770/p/ws/?node=lualib&document=contracts-lualib-1#module-documents) — 在同一构建中编译类库并链接到唯一ws可执行文件。（implemented）
- [lualib.require](http://127.0.0.1:8770/p/ws/?node=lualib&document=contracts-lualib-1#module-documents) — 直接在当前VM使用已登记的静态类库。（implemented）
- [lualib SDK publication](http://127.0.0.1:8770/p/ws/?node=lualib&document=contracts-lualib-1#module-documents) — 自动将扩展声明合并进SDK和VSCode扩展。（implemented）
- [example.*](http://127.0.0.1:8770/p/ws/?node=lualib&document=contracts-lualib-1#module-documents) — 可运行的C、WS与Lua三种类库示例。（implemented）
- [WsLuaLibraryProfile](http://127.0.0.1:8770/p/ws/?node=lualib&document=contracts-lualib-2#module-documents) — 构建catalog与运行时共用的profile位值。（internal）
- [WsLuaLibrary](http://127.0.0.1:8770/p/ws/?node=lualib&document=contracts-lualib-2#module-documents) — 生成的不可变静态类库描述。（internal）
- [WsLoaderLibrarySource](http://127.0.0.1:8770/p/ws/?node=lualib&document=contracts-lualib-2#module-documents) — 嵌入源码的不可变字节及来源映射。（internal）
- [WsLibrarySourceLookup](http://127.0.0.1:8770/p/ws/?node=lualib&document=contracts-lualib-2#module-documents) — loader静态类库挂接的只读回调类型。（internal）
- [ws_loader_set_library](http://127.0.0.1:8770/p/ws/?node=lualib&document=contracts-lualib-2#module-documents) — 给一个loader挂接受信静态类库解析、名称探测和来源查询。（internal）
- [ws_lualib_find](http://127.0.0.1:8770/p/ws/?node=lualib&document=contracts-lualib-2#module-documents) — 按名称查询生成的进程级只读catalog。（internal）
- [ws_lualib_require](http://127.0.0.1:8770/p/ws/?node=lualib&document=contracts-lualib-2#module-documents) — 在当前VM惰性初始化并缓存登记类库。（internal）
- [ws_lualib_loader_require](http://127.0.0.1:8770/p/ws/?node=lualib&document=contracts-lualib-2#module-documents) — 将VM内类库初始化适配到WsNativeRequire协议。（internal）
- [ws_lualib_contains](http://127.0.0.1:8770/p/ws/?node=lualib&document=contracts-lualib-2#module-documents) — 只读判断名称是否属于生成catalog。（internal）
- [ws_lualib_source_lookup](http://127.0.0.1:8770/p/ws/?node=lualib&document=contracts-lualib-2#module-documents) — 按精确虚拟路径或chunk标记查询嵌入源码。（internal）
- [ws_lualib_is_caller](http://127.0.0.1:8770/p/ws/?node=lualib&document=contracts-lualib-2#module-documents) — 识别当前是否处于类库工厂或最近Lua调用帧属于嵌入库。（internal）