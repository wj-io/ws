# 显式生成 ws gen

精确识别真实代码行首 --ws:gen；独立 gen profile 与预算，普通构建不执行指令。

系统：WS 生成工具系统；公开名称：显式生成命令。

独立严格WS工具环境、自动发现及进程监管，不由普通构建隐式执行。

## 实现范围

implemented：2 项；internal：1 项。完整逐项契约见本模块所附功能文档。

功能状态按当前 API 数据保留；implemented 表示该入口已存在，仍需阅读其限制（例如热更新端点可以明确返回不支持），不表示全部架构目标已落地。

## 功能目录

- [ws gen](http://127.0.0.1:8770/p/ws/?node=generation&document=contracts-generation-2#module-documents) — 显式发现--ws:gen注释命令和*.gen.ws工具，按计划逐项执行。（implemented）
- [ws_generation_main](http://127.0.0.1:8770/p/ws/?node=generation&document=contracts-generation-1#module-documents) — 同步执行生成命令的发现、检查和监管流程。（internal）
- [VSCode WS生成命令](http://127.0.0.1:8770/p/ws/?node=generation&document=contracts-generation-3#module-documents) — 显式选择并监管生成工具，不在保存或构建时自动运行。（implemented）