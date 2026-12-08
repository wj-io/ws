# WS 检查与编译

同一 ws 提供 check/build；严格 profile、声明与导入检查、原子 generation、报告和来源映射。

系统：WS 语言编译系统；公开名称：编译命令、产物与内部入口。

WS 0.1 使用本项目维护的WS编译器核心（从Teal正式fork），将.ws编译为Lua 5.5；提供静态检查、受控构建和可追溯生成物，完整热更新仍未实现。

## 实现范围

implemented：6 项；internal：7 项。完整逐项契约见本模块所附功能文档。

功能状态按当前 API 数据保留；implemented 表示该入口已存在，仍需阅读其限制（例如热更新端点可以明确返回不支持），不表示全部架构目标已落地。

## 功能目录

- [ws check](http://127.0.0.1:8770/p/ws/?node=language_compiler&document=contracts-language_compiler-4#module-documents) — 在独立编译控制 VM 中检查 WS 源码和依赖，不写构建目录，不执行业务入口。（implemented）
- [ws build](http://127.0.0.1:8770/p/ws/?node=language_compiler&document=contracts-language_compiler-4#module-documents) — 全图检查成功后发布一个内容寻址的 Lua generation，并原子更新 current 链接。（implemented）
- [WS 编译 JSON 报告](http://127.0.0.1:8770/p/ws/?node=language_compiler&document=contracts-language_compiler-6#module-documents) — 向编辑器和构建工具输出诊断、版本、候选文件与发布位置。（implemented）
- [WS generation 与 .ws-build.json](http://127.0.0.1:8770/p/ws/?node=language_compiler&document=contracts-language_compiler-3#module-documents) — 说明编译输出的目录所有权、内容身份、依赖和来源记录。（implemented）
- [编译资源与捕获边界](http://127.0.0.1:8770/p/ws/?node=language_compiler&document=contracts-language_compiler-1#module-documents) — 给出控制 VM、源捕获与生成物的独立限制，避免将 Lua 配额误解为进程资源上限。（implemented）
- [ws_compiler_main](http://127.0.0.1:8770/p/ws/?node=language_compiler&document=contracts-language_compiler-2#module-documents) — 以check/build语义调用独立的WS编译控制VM，供ws命令分发使用。（internal）
- [ws_compiler_print_version](http://127.0.0.1:8770/p/ws/?node=language_compiler&document=contracts-language_compiler-2#module-documents) — 输出WS语言、当前核心版本和原始来源信息，不创建编译VM。（internal）
- [ws_compiler_loadfile](http://127.0.0.1:8770/p/ws/?node=language_compiler&document=contracts-language_compiler-2#module-documents) — 将可信.ws配置隔离编译并在调用方state上装载函数，兼容Lua文本文件；不执行该函数。（internal）
- [ws_compiler_build_project](http://127.0.0.1:8770/p/ws/?node=language_compiler&document=contracts-language_compiler-2#module-documents) — 静默检查并发布隔离构建，供测试和生成命令调用。（internal）
- [ws_compiler_build_project_report](http://127.0.0.1:8770/p/ws/?node=language_compiler&document=contracts-language_compiler-2#module-documents) — 隔离构建并返回由调用者释放的编译JSON报告。（internal）
- [WsGenDirectiveCallback](http://127.0.0.1:8770/p/ws/?node=language_compiler&document=contracts-language_compiler-2#module-documents) — 接收源文件中真实行首--ws:gen的原始命令字节。（internal）
- [ws_compiler_scan_gen_directives](http://127.0.0.1:8770/p/ws/?node=language_compiler&document=contracts-language_compiler-2#module-documents) — 通过共享有界词法扫描器发现真实--ws:gen指令。（internal）
- [VSCode源码导航与文档注释](http://127.0.0.1:8770/p/ws/?node=language_compiler&document=contracts-language_compiler-5#module-documents) — 按源码作用域和静态导入导航到WS函数、类型、字段及SDK声明，读取EmmyLua风格文档。（implemented）

## 组件实现文档

- [自维护 WS 编译核心](http://127.0.0.1:8770/p/ws/?node=language_compiler&document=merged-compiler-core-overview#module-documents)

## 组件与功能导航

- [自维护 WS 编译核心](http://127.0.0.1:8770/p/ws/?node=compiler-core#module-design)：从 Teal 正式 fork 的可维护 Lua 源码；ORIGIN/LICENSE/inventory 可追溯，不依赖外部 Teal 或旧二进制自举。
- [检查、构建与机器报告](http://127.0.0.1:8770/p/ws/?node=topic-language_compiler-cli#module-design)：检查、构建与机器报告，包含 3 项已记录接口/功能；实现状态与限制见完整契约。
- [编译产物与捕获边界](http://127.0.0.1:8770/p/ws/?node=topic-language_compiler-artifacts#module-design)：编译产物与捕获边界，包含 2 项已记录接口/功能；实现状态与限制见完整契约。
- [前端与编辑器接口](http://127.0.0.1:8770/p/ws/?node=topic-language_compiler-frontend#module-design)：前端与编辑器接口，包含 8 项已记录接口/功能；实现状态与限制见完整契约。