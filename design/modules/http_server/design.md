# 可选 HTTP MQ 适配器

ws.http_server 复用 HTTP 基础组件，按配置路由跨 module 调用，不自动获得管理权限。

系统：HTTP 服务 module；公开名称：ws.http_server。

可选的独立具名MQ适配module，内部复用ws.http基础组件；需要独立VM/固定路由时显式加载，不是使用HTTP的必要步骤。

## 实现范围

implemented：5 项。完整逐项契约见本模块所附功能文档。

功能状态按当前 API 数据保留；implemented 表示该入口已存在，仍需阅读其限制（例如热更新端点可以明确返回不支持），不表示全部架构目标已落地。

## 功能目录

- [ws.http_server](http://127.0.0.1:8770/p/ws/?node=http_server&document=contracts-http_server-1#module-documents) — 可选：在独立VM内包装ws.http并经固定MQ路由派发请求。（implemented）
- [http_server request handler](http://127.0.0.1:8770/p/ws/?node=http_server&document=contracts-http_server-2#module-documents) — 通过固定路由把完整 HTTP 请求交给业务 module 的 lua 协议。（implemented）
- [http_server response](http://127.0.0.1:8770/p/ws/?node=http_server&document=contracts-http_server-2#module-documents) — 返回完整响应表，由 HTTP server 校验 framing 并发送。（implemented）
- [http_server status](http://127.0.0.1:8770/p/ws/?node=http_server&document=contracts-http_server-4#module-documents) — 查询实际监听端口、基本计数和当前关键限额。（implemented）
- [http_server HTTP/1.1 protocol](http://127.0.0.1:8770/p/ws/?node=http_server&document=contracts-http_server-3#module-documents) — 提供严格 framing、有界 chunked 解码及明确的协议能力范围。（implemented）