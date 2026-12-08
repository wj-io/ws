# 当前 VM HTTP 基础组件

ws.http 在本 VM 调用 handler，复用 ws.net，不要求 MQ 或管理权限。

系统：HTTP 协议组件；公开名称：ws.http。

与 ws.net 同层使用的 VM 内 HTTP/1.1 基础组件；在调用方 VM 执行 WS 协议解析和 handler，不创建额外 MQ/module/VM。

## 实现范围

implemented：6 项。完整逐项契约见本模块所附功能文档。

功能状态按当前 API 数据保留；implemented 表示该入口已存在，仍需阅读其限制（例如热更新端点可以明确返回不支持），不表示全部架构目标已落地。

## 功能目录

- [http.listen](http://127.0.0.1:8770/p/ws/?node=http&document=contracts-http-4#module-documents) — 在当前 module VM 创建独立 HTTP listener，并直接调用可 yield 的处理器。（implemented）
- [http handler request](http://127.0.0.1:8770/p/ws/?node=http&document=contracts-http-2#module-documents) — 通过固定路由把完整 HTTP 请求交给业务 module 的 lua 协议。（implemented）
- [http handler response](http://127.0.0.1:8770/p/ws/?node=http&document=contracts-http-2#module-documents) — 返回完整响应表，由 HTTP server 校验 framing 并发送。（implemented）
- [http.Server:status](http://127.0.0.1:8770/p/ws/?node=http&document=contracts-http-1#module-documents) — 同步查询当前listener的地址、计数、限额与关闭状态。（implemented）
- [http.Server:close](http://127.0.0.1:8770/p/ws/?node=http&document=contracts-http-1#module-documents) — 幂等关闭一个listener及其全部连接socket，不停止所在module。（implemented）
- [http HTTP/1.1 protocol](http://127.0.0.1:8770/p/ws/?node=http&document=contracts-http-3#module-documents) — 提供严格 framing、有界 chunked 解码及明确的协议能力范围。（implemented）