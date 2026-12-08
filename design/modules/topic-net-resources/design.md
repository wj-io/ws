# 地址、资源与原生接口

TCP、UDP 与 reactor的功能主题。逐项契约保留在所属模块文档，本节点用于按职责导航。

## 功能与契约

- [TcpListener:local_address](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-5#module-documents)：查询本地数字地址。（implemented）
  `TcpListener:local_address() -> address|nil, error`
- [TcpListener:close](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-5#module-documents)：幂等关闭本VM网络对象。（implemented）
  `TcpListener:close() -> true`
- [TcpStream:local_address](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-5#module-documents)：查询本地数字地址。（implemented）
  `TcpStream:local_address() -> address|nil, error`
- [TcpStream:peer_address](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-5#module-documents)：查询对端数字地址。（implemented）
  `TcpStream:peer_address() -> address|nil, error`
- [TcpStream:close](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-5#module-documents)：幂等关闭本VM网络对象。（implemented）
  `TcpStream:close() -> true`
- [UdpSocket:local_address](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-5#module-documents)：查询本地数字地址。（implemented）
  `UdpSocket:local_address() -> address|nil, error`
- [UdpSocket:peer_address](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-5#module-documents)：查询对端数字地址。（implemented）
  `UdpSocket:peer_address() -> address|nil, error`
- [UdpSocket:close](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-5#module-documents)：幂等关闭本VM网络对象。（implemented）
  `UdpSocket:close() -> true`
- [net.stats](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-6#module-documents)：取得当前module网络资源统计。（implemented）
  `net.stats() -> statistics`
- [network 配置](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-11#module-documents)：设置网络资源预算。（implemented）
  `return { network = { max_sockets=4096, max_sockets_per_owner=1024, max_pending=4096, max_write_bytes=67108864, max_write_bytes_per_owner=16777216, max_write_bytes_per_socket=4194304, default_timeout_ms=30000, max_ops_per_poll=128, max_bytes_per_poll=1048576 } }`
- [ws_net_limits_default](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-7#module-documents)：内部原生接口：ws_net_limits_default（implemented）
  `void ws_net_limits_default(WsNetLimits *);`
- [ws_net_limits_validate](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-7#module-documents)：内部原生接口：ws_net_limits_validate（implemented）
  `int ws_net_limits_validate(const WsNetLimits *, char *error, size_t capacity);`
- [ws_net_create](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-7#module-documents)：内部原生接口：ws_net_create（implemented）
  `WsNet * ws_net_create(const WsNetLimits *, char *error, size_t capacity);`
- [ws_net_destroy](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-7#module-documents)：内部原生接口：ws_net_destroy（implemented）
  `void ws_net_destroy(WsNet *);`
- [ws_net_address_parse](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-7#module-documents)：内部原生接口：ws_net_address_parse（implemented）
  `int ws_net_address_parse(const char *numeric, unsigned port, WsNetAddress *, WsNetError *);`
- [ws_net_address_format](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-7#module-documents)：内部原生接口：ws_net_address_format（implemented）
  `int ws_net_address_format(const WsNetAddress *, char *host, size_t capacity);`
- [ws_net_tcp_listen](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-7#module-documents)：内部原生接口：ws_net_tcp_listen（implemented）
  `int ws_net_tcp_listen(WsNet *, uint64_t owner, const WsNetAddress *, unsigned backlog, WsNetHandle *, WsNetError *);`
- [ws_net_udp_bind](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-7#module-documents)：内部原生接口：ws_net_udp_bind（implemented）
  `int ws_net_udp_bind(WsNet *, uint64_t owner, const WsNetAddress *, WsNetHandle *, WsNetError *);`
- [ws_net_udp_connect](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-7#module-documents)：内部原生接口：ws_net_udp_connect（implemented）
  `int ws_net_udp_connect(WsNet *, uint64_t owner, WsNetHandle, const WsNetAddress *, WsNetError *);`
- [ws_net_local_address](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-8#module-documents)：内部原生接口：ws_net_local_address（implemented）
  `int ws_net_local_address(WsNet *, uint64_t owner, WsNetHandle, WsNetAddress *, WsNetError *);`
- [ws_net_peer_address](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-7#module-documents)：内部原生接口：ws_net_peer_address（implemented）
  `int ws_net_peer_address(WsNet *, uint64_t owner, WsNetHandle, WsNetAddress *, WsNetError *);`
- [ws_net_submit_accept](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-7#module-documents)：内部原生接口：ws_net_submit_accept（implemented）
  `WsNetOp * ws_net_submit_accept(WsNet *, uint64_t owner, WsNetHandle, uint64_t now_ms, unsigned timeout_ms, void *context, WsNetError *);`
- [ws_net_submit_connect](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-8#module-documents)：内部原生接口：ws_net_submit_connect（implemented）
  `WsNetOp * ws_net_submit_connect(WsNet *, uint64_t owner, const WsNetAddress *, uint64_t now_ms, unsigned timeout_ms, void *context, WsNetError *);`
- [ws_net_submit_read](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-7#module-documents)：内部原生接口：ws_net_submit_read（implemented）
  `WsNetOp * ws_net_submit_read(WsNet *, uint64_t owner, WsNetHandle, WsBufOwner *, size_t max_bytes, uint64_t now_ms, unsigned timeout_ms, void *context, WsNetError *);`
- [ws_net_submit_write](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-8#module-documents)：内部原生接口：ws_net_submit_write（implemented）
  `WsNetOp * ws_net_submit_write(WsNet *, uint64_t owner, WsNetHandle, WsByteBuf *, uint64_t now_ms, unsigned timeout_ms, void *context, WsNetError *);`
- [ws_net_submit_recvfrom](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-8#module-documents)：内部原生接口：ws_net_submit_recvfrom（implemented）
  `WsNetOp * ws_net_submit_recvfrom(WsNet *, uint64_t owner, WsNetHandle, WsBufOwner *, size_t max_bytes, uint64_t now_ms, unsigned timeout_ms, void *context, WsNetError *);`
- [ws_net_submit_sendto](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-8#module-documents)：内部原生接口：ws_net_submit_sendto（implemented）
  `WsNetOp * ws_net_submit_sendto(WsNet *, uint64_t owner, WsNetHandle, WsByteBuf *, const WsNetAddress *destination, uint64_t now_ms, unsigned timeout_ms, void *context, WsNetError *);`
- [ws_net_poll](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-8#module-documents)：内部原生接口：ws_net_poll（implemented）
  `int ws_net_poll(WsNet *, uint64_t now_ms, int wait_ms, WsNetError *);`
- [ws_net_take_completion](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-7#module-documents)：内部原生接口：ws_net_take_completion（implemented）
  `WsNetOp * ws_net_take_completion(WsNet *);`
- [ws_net_op_context](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-8#module-documents)：内部原生接口：ws_net_op_context（implemented）
  `void * ws_net_op_context(const WsNetOp *);`
- [ws_net_op_owner](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-8#module-documents)：内部原生接口：ws_net_op_owner（implemented）
  `uint64_t ws_net_op_owner(const WsNetOp *);`
- [ws_net_op_kind](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-7#module-documents)：内部原生接口：ws_net_op_kind（implemented）
  `enum WsNetOpKind ws_net_op_kind(const WsNetOp *);`
- [ws_net_op_done](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-8#module-documents)：内部原生接口：ws_net_op_done（implemented）
  `bool ws_net_op_done(const WsNetOp *);`
- [ws_net_op_error](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-9#module-documents)：内部原生接口：ws_net_op_error（implemented）
  `const char * ws_net_op_error(const WsNetOp *);`
- [ws_net_op_system_error](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-8#module-documents)：内部原生接口：ws_net_op_system_error（implemented）
  `int ws_net_op_system_error(const WsNetOp *);`
- [ws_net_op_bytes](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-8#module-documents)：内部原生接口：ws_net_op_bytes（implemented）
  `size_t ws_net_op_bytes(const WsNetOp *);`
- [ws_net_op_truncated](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-8#module-documents)：内部原生接口：ws_net_op_truncated（implemented）
  `bool ws_net_op_truncated(const WsNetOp *);`
- [ws_net_op_address](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-8#module-documents)：内部原生接口：ws_net_op_address（implemented）
  `const WsNetAddress * ws_net_op_address(const WsNetOp *);`
- [ws_net_op_socket](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-8#module-documents)：内部原生接口：ws_net_op_socket（implemented）
  `WsNetHandle ws_net_op_socket(const WsNetOp *);`
- [ws_net_op_buffer](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-9#module-documents)：内部原生接口：ws_net_op_buffer（implemented）
  `WsByteBuf * ws_net_op_buffer(const WsNetOp *);`
- [ws_net_op_take_socket](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-9#module-documents)：内部原生接口：ws_net_op_take_socket（implemented）
  `WsNetHandle ws_net_op_take_socket(WsNetOp *);`
- [ws_net_op_take_buffer](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-10#module-documents)：内部原生接口：ws_net_op_take_buffer（implemented）
  `WsByteBuf * ws_net_op_take_buffer(WsNetOp *);`
- [ws_net_op_cancel](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-9#module-documents)：内部原生接口：ws_net_op_cancel（implemented）
  `void ws_net_op_cancel(WsNetOp *);`
- [ws_net_op_release](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-9#module-documents)：内部原生接口：ws_net_op_release（implemented）
  `void ws_net_op_release(WsNetOp *);`
- [ws_net_shutdown_write](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-9#module-documents)：内部原生接口：ws_net_shutdown_write（implemented）
  `int ws_net_shutdown_write(WsNet *, uint64_t owner, WsNetHandle, WsNetError *);`
- [ws_net_close](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-9#module-documents)：内部原生接口：ws_net_close（implemented）
  `int ws_net_close(WsNet *, uint64_t owner, WsNetHandle, WsNetError *);`
- [ws_net_close_owner](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-9#module-documents)：内部原生接口：ws_net_close_owner（implemented）
  `void ws_net_close_owner(WsNet *, uint64_t owner);`
- [ws_net_close_owner_reason](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-10#module-documents)：内部原生接口：ws_net_close_owner_reason（implemented）
  `void ws_net_close_owner_reason(WsNet *, uint64_t owner, const char *reason);`
- [ws_net_stats](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-9#module-documents)：内部原生接口：ws_net_stats（implemented）
  `void ws_net_stats(const WsNet *, uint64_t owner, WsNetStats *);`
- [ws_net_next_deadline](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-9#module-documents)：内部原生接口：ws_net_next_deadline（implemented）
  `uint64_t ws_net_next_deadline(const WsNet *);`
- [ws_net_has_live](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-9#module-documents)：内部原生接口：ws_net_has_live（implemented）
  `bool ws_net_has_live(const WsNet *);`
- [原生net类型](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-9#module-documents)：内部句柄、限制与统计数据结构。（implemented）
  `typedef struct WsNet WsNet;`
- [ws_reactor_create](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-9#module-documents)：创建kqueue/epoll LT，失败NULL并写有界error。（implemented）
  `WsReactor *ws_reactor_create(char *error,size_t capacity);`
- [ws_reactor_destroy](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-9#module-documents)：注销并释放reactor内核对象；监控的业务fd由net层管理，不由该API接管。（implemented）
  `void ws_reactor_destroy(WsReactor *reactor);`
- [ws_reactor_update](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-9#module-documents)：更新LT兴趣；fd必须已nonblocking，token复制到event不解引用。previous为旧兴趣，interests为新READ/WRITE位。（implemented）
  `int ws_reactor_update(WsReactor *reactor,int fd,uint64_t token,unsigned previous,unsigned interests);`
- [ws_reactor_remove](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-9#module-documents)：撤销fd兴趣，不关闭fd；在fd关闭/复用前调用。（implemented）
  `void ws_reactor_remove(WsReactor *reactor,int fd,unsigned previous);`
- [ws_reactor_wait](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-9#module-documents)：等待就绪事件，不执行Lua/回调；每次最多capacity项。（implemented）
  `int ws_reactor_wait(WsReactor *reactor,int wait_ms,WsReactorEvent *events,size_t capacity);`
- [WsReactor / WsReactorEvent](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-9#module-documents)：reactor句柄与就绪事件。（implemented）
  `typedef struct WsReactor WsReactor; typedef struct WsReactorEvent { uint64_t token; unsigned events; } WsReactorEvent;`

## 完整文档

- [TCP、UDP 与 reactor：地址与释放（文档 5）](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-5#module-documents)
- [TCP、UDP 与 reactor：资源统计（文档 6）](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-6#module-documents)
- [TCP、UDP 与 reactor：启动配置（文档 11）](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-11#module-documents)
- [TCP、UDP 与 reactor：内部C接口（文档 7）](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-7#module-documents)
- [TCP、UDP 与 reactor：内部C接口（文档 8）](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-8#module-documents)
- [TCP、UDP 与 reactor：内部C接口（文档 9）](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-9#module-documents)
- [TCP、UDP 与 reactor：内部C接口（文档 10）](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-10#module-documents)