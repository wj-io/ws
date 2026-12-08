# 会话与可靠消息 API

WCP 可靠 UDP的功能主题。逐项契约保留在所属模块文档，本节点用于按职责导航。

## 功能与契约

- [wcp.listen](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-1#module-documents)：创建WCP监听器。（implemented）
  `wcp.listen(host, port[, options]) -> listener|nil, error`
- [wcp.connect](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-1#module-documents)：连接并等待WCP握手。（implemented）
  `wcp.connect(host, port[, options[, timeout_ms]]) -> session|nil, error`
- [WcpListener:accept](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-1#module-documents)：等待一个完成服务器握手的会话。（implemented）
  `WcpListener:accept([timeout_ms]) -> session|nil, error`
- [WcpSession:send](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-2#module-documents)：将完整消息接纳到有界发送队列。（implemented）
  `WcpSession:send(buffer[, link_id]) -> true|nil, error`
- [WcpSession:recv](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-1#module-documents)：等待并取出一条完整消息。（implemented）
  `WcpSession:recv([timeout_ms]) -> buffer|nil, error, link_id|nil`
- [WcpSession:reconnect](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-1#module-documents)：显式发起客户端原会话重连。（implemented）
  `WcpSession:reconnect([timeout_ms]) -> true|nil, error`
- [WcpListener:local_address](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-1#module-documents)：查询本地UDP地址。（implemented）
  `WcpListener:local_address() -> address|nil, error`
- [WcpListener:close](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-2#module-documents)：幂等关闭本地资源。（implemented）
  `WcpListener:close() -> true`
- [WcpListener:stats](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-1#module-documents)：读取对象的有界协议统计。（implemented）
  `WcpListener:stats() -> statistics|nil, error`
- [WcpSession:local_address](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-2#module-documents)：查询本地UDP地址。（implemented）
  `WcpSession:local_address() -> address|nil, error`
- [WcpSession:close](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-2#module-documents)：幂等关闭本地资源。（implemented）
  `WcpSession:close() -> true`
- [WcpSession:stats](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-3#module-documents)：读取对象的有界协议统计。（implemented）
  `WcpSession:stats() -> statistics|nil, error`
- [WcpSession:peer_address](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-2#module-documents)：查询远端UDP地址。（implemented）
  `WcpSession:peer_address() -> address|nil, error`
- [wcp.options](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-3#module-documents)：创建选项与默认值。（implemented）
  `options: WcpOptions`
- [wcp.link_options](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-2#module-documents)：每link策略选项。（implemented）
  `options.links[]: WcpLinkOptions`
- [wcp.statistics](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-2#module-documents)：统计字段。（implemented）
  `statistics: WcpStats`

## 完整文档

- [WCP 可靠 UDP：WCP](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-1#module-documents)
- [WCP 可靠 UDP：WCP（文档 2）](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-2#module-documents)
- [WCP 可靠 UDP：WCP（文档 3）](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-3#module-documents)