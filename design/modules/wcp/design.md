# WCP 可靠 UDP

已实现 listener/session、多链路策略、重传/重连与有界协议驱动；复用 wsio 和 ByteBuf。

系统：网络通信；公开名称：wcp。

当前VM原生WCP可靠UDP消息组件，复用ws.bytebuf与ws.net调度。

## 实现范围

implemented：35 项。完整逐项契约见本模块所附功能文档。

功能状态按当前 API 数据保留；implemented 表示该入口已存在，仍需阅读其限制（例如热更新端点可以明确返回不支持），不表示全部架构目标已落地。

## 功能目录

- [wcp.listen](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-1#module-documents) — 创建WCP监听器。（implemented）
- [wcp.connect](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-1#module-documents) — 连接并等待WCP握手。（implemented）
- [WcpListener:accept](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-1#module-documents) — 等待一个完成服务器握手的会话。（implemented）
- [WcpSession:send](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-2#module-documents) — 将完整消息接纳到有界发送队列。（implemented）
- [WcpSession:recv](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-1#module-documents) — 等待并取出一条完整消息。（implemented）
- [WcpSession:reconnect](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-1#module-documents) — 显式发起客户端原会话重连。（implemented）
- [WcpListener:local_address](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-1#module-documents) — 查询本地UDP地址。（implemented）
- [WcpListener:close](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-2#module-documents) — 幂等关闭本地资源。（implemented）
- [WcpListener:stats](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-1#module-documents) — 读取对象的有界协议统计。（implemented）
- [WcpSession:local_address](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-2#module-documents) — 查询本地UDP地址。（implemented）
- [WcpSession:close](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-2#module-documents) — 幂等关闭本地资源。（implemented）
- [WcpSession:stats](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-3#module-documents) — 读取对象的有界协议统计。（implemented）
- [WcpSession:peer_address](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-2#module-documents) — 查询远端UDP地址。（implemented）
- [wcp.options](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-3#module-documents) — 创建选项与默认值。（implemented）
- [wcp.link_options](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-2#module-documents) — 每link策略选项。（implemented）
- [wcp.statistics](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-2#module-documents) — 统计字段。（implemented）
- [ws_wcp_config_default](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-4#module-documents) — 内部原生接口：ws_wcp_config_default（implemented）
- [ws_wcp_layout](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-4#module-documents) — 内部原生接口：ws_wcp_layout（implemented）
- [ws_wcp_config_validate](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-4#module-documents) — 内部原生接口：ws_wcp_config_validate（implemented）
- [ws_wcp_create](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-4#module-documents) — 内部原生接口：ws_wcp_create（implemented）
- [ws_wcp_destroy](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-4#module-documents) — 内部原生接口：ws_wcp_destroy（implemented）
- [ws_wcp_open](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-4#module-documents) — 内部原生接口：ws_wcp_open（implemented）
- [ws_wcp_accept](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-4#module-documents) — 内部原生接口：ws_wcp_accept（implemented）
- [ws_wcp_send](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-4#module-documents) — 内部原生接口：ws_wcp_send（implemented）
- [ws_wcp_receive](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-4#module-documents) — 内部原生接口：ws_wcp_receive（implemented）
- [ws_wcp_status](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-4#module-documents) — 内部原生接口：ws_wcp_status（implemented）
- [ws_wcp_address](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-5#module-documents) — 内部原生接口：ws_wcp_address（implemented）
- [ws_wcp_reconnect](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-4#module-documents) — 内部原生接口：ws_wcp_reconnect（implemented）
- [ws_wcp_close](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-5#module-documents) — 内部原生接口：ws_wcp_close（implemented）
- [ws_wcp_close_owner](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-4#module-documents) — 内部原生接口：ws_wcp_close_owner（implemented）
- [ws_wcp_step](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-4#module-documents) — 内部原生接口：ws_wcp_step（implemented）
- [ws_wcp_complete](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-4#module-documents) — 内部原生接口：ws_wcp_complete（implemented）
- [ws_wcp_next_deadline](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-4#module-documents) — 内部原生接口：ws_wcp_next_deadline（implemented）
- [ws_wcp_take_failure](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-5#module-documents) — 内部原生接口：ws_wcp_take_failure（implemented）
- [原生WCP类型](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-5#module-documents) — 原生WCP句柄与公开结构。（implemented）

## 组件与功能导航

- [会话与可靠消息 API](http://127.0.0.1:8770/p/ws/?node=topic-wcp-sessions#module-design)：会话与可靠消息 API，包含 16 项已记录接口/功能；实现状态与限制见完整契约。
- [WCP 原生协议接口](http://127.0.0.1:8770/p/ws/?node=topic-wcp-native#module-design)：WCP 原生协议接口，包含 19 项已记录接口/功能；实现状态与限制见完整契约。