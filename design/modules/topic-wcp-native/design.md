# WCP 原生协议接口

WCP 可靠 UDP的功能主题。逐项契约保留在所属模块文档，本节点用于按职责导航。

## 功能与契约

- [ws_wcp_config_default](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-4#module-documents)：内部原生接口：ws_wcp_config_default（implemented）
  `void ws_wcp_config_default(WsWcpConfig *config);`
- [ws_wcp_layout](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-4#module-documents)：内部原生接口：ws_wcp_layout（implemented）
  `int ws_wcp_layout(size_t config_size, size_t stats_size, size_t failure_size);`
- [ws_wcp_config_validate](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-4#module-documents)：内部原生接口：ws_wcp_config_validate（implemented）
  `int ws_wcp_config_validate(const WsWcpConfig *config);`
- [ws_wcp_create](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-4#module-documents)：内部原生接口：ws_wcp_create（implemented）
  `WsWcp * ws_wcp_create(WsNet *net);`
- [ws_wcp_destroy](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-4#module-documents)：内部原生接口：ws_wcp_destroy（implemented）
  `void ws_wcp_destroy(WsWcp *engine);`
- [ws_wcp_open](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-4#module-documents)：内部原生接口：ws_wcp_open（implemented）
  `int ws_wcp_open(WsWcp *engine, uint64_t owner, WsBufOwner *buffers, const WsNetAddress *address, const WsWcpConfig *config, bool listener, uint64_t now_ms, WsWcpHandle *out, const char **error);`
- [ws_wcp_accept](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-4#module-documents)：内部原生接口：ws_wcp_accept（implemented）
  `int ws_wcp_accept(WsWcp *engine, uint64_t owner, WsWcpHandle listener, WsWcpHandle *out, const char **error);`
- [ws_wcp_send](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-4#module-documents)：内部原生接口：ws_wcp_send（implemented）
  `int ws_wcp_send(WsWcp *engine, uint64_t owner, WsWcpHandle session, WsByteBuf *buffer, unsigned link_id, uint64_t now_ms, const char **error);`
- [ws_wcp_receive](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-4#module-documents)：内部原生接口：ws_wcp_receive（implemented）
  `int ws_wcp_receive(WsWcp *engine, uint64_t owner, WsWcpHandle session, WsByteBuf **out, unsigned *link_id, const char **error);`
- [ws_wcp_status](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-4#module-documents)：内部原生接口：ws_wcp_status（implemented）
  `int ws_wcp_status(WsWcp *engine, uint64_t owner, WsWcpHandle handle, WsWcpStats *out, const char **error);`
- [ws_wcp_address](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-5#module-documents)：内部原生接口：ws_wcp_address（implemented）
  `int ws_wcp_address(WsWcp *engine, uint64_t owner, WsWcpHandle handle, bool peer, WsNetAddress *out, const char **error);`
- [ws_wcp_reconnect](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-4#module-documents)：内部原生接口：ws_wcp_reconnect（implemented）
  `int ws_wcp_reconnect(WsWcp *engine, uint64_t owner, WsWcpHandle session, uint64_t now_ms, const char **error);`
- [ws_wcp_close](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-5#module-documents)：内部原生接口：ws_wcp_close（implemented）
  `void ws_wcp_close(WsWcp *engine, uint64_t owner, WsWcpHandle handle);`
- [ws_wcp_close_owner](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-4#module-documents)：内部原生接口：ws_wcp_close_owner（implemented）
  `void ws_wcp_close_owner(WsWcp *engine, uint64_t owner);`
- [ws_wcp_step](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-4#module-documents)：内部原生接口：ws_wcp_step（implemented）
  `void ws_wcp_step(WsWcp *engine, uint64_t now_ms);`
- [ws_wcp_complete](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-4#module-documents)：内部原生接口：ws_wcp_complete（implemented）
  `bool ws_wcp_complete(WsWcp *engine, WsNetOp *operation, uint64_t now_ms);`
- [ws_wcp_next_deadline](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-4#module-documents)：内部原生接口：ws_wcp_next_deadline（implemented）
  `uint64_t ws_wcp_next_deadline(const WsWcp *engine);`
- [ws_wcp_take_failure](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-5#module-documents)：内部原生接口：ws_wcp_take_failure（implemented）
  `bool ws_wcp_take_failure(WsWcp *engine, WsWcpFailure *out);`
- [原生WCP类型](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-5#module-documents)：原生WCP句柄与公开结构。（implemented）
  `typedef struct WsWcp WsWcp;`

## 完整文档

- [WCP 可靠 UDP：内部C接口（文档 4）](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-4#module-documents)
- [WCP 可靠 UDP：内部C接口（文档 5）](http://127.0.0.1:8770/p/ws/?node=wcp&document=contracts-wcp-5#module-documents)