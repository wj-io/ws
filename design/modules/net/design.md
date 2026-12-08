# TCP、UDP 与 reactor

非阻塞网络、managed Task 等待、单对象读写互斥、超时/取消/关闭和 ByteBuf 传输。

系统：网络系统；公开名称：ws.net。

协程等待式TCP/UDP NIO；socket单module VM所有，数字IP，不提供DNS/TLS。 原生核心独立维护于clib/wsio；动态C宿主通过版本化WsIoApiV1调用，WS继续使用本页的ws.*接口。

## 实现范围

implemented：69 项。完整逐项契约见本模块所附功能文档。

功能状态按当前 API 数据保留；implemented 表示该入口已存在，仍需阅读其限制（例如热更新端点可以明确返回不支持），不表示全部架构目标已落地。

## 功能目录

- [net.tcp_listen](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-2#module-documents) — 创建非阻塞TCP监听器。（implemented）
- [net.tcp_connect](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-1#module-documents) — 连接数字IP的TCP端点。（implemented）
- [net.udp_bind](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-3#module-documents) — 创建绑定本地地址的UDP对象。（implemented）
- [net.udp_connect](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-3#module-documents) — 创建已连接UDP对象。（implemented）
- [TcpListener:accept](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-2#module-documents) — 等待并接受一个TCP连接。（implemented）
- [TcpStream:read](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-4#module-documents) — 读取当前可用的一段TCP字节。（implemented）
- [TcpStream:write](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-4#module-documents) — 完整写出ByteBuf可读区。（implemented）
- [TcpStream:shutdown_write](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-1#module-documents) — 关闭TCP写方向，保留读方向。（implemented）
- [UdpSocket:recvfrom](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-3#module-documents) — 等待一条UDP报文。（implemented）
- [UdpSocket:send](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-3#module-documents) — 发送一条UDP报文。（implemented）
- [UdpSocket:sendto](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-3#module-documents) — 发送一条UDP报文。（implemented）
- [TcpListener:local_address](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-5#module-documents) — 查询本地数字地址。（implemented）
- [TcpListener:close](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-5#module-documents) — 幂等关闭本VM网络对象。（implemented）
- [TcpStream:local_address](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-5#module-documents) — 查询本地数字地址。（implemented）
- [TcpStream:peer_address](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-5#module-documents) — 查询对端数字地址。（implemented）
- [TcpStream:close](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-5#module-documents) — 幂等关闭本VM网络对象。（implemented）
- [UdpSocket:local_address](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-5#module-documents) — 查询本地数字地址。（implemented）
- [UdpSocket:peer_address](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-5#module-documents) — 查询对端数字地址。（implemented）
- [UdpSocket:close](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-5#module-documents) — 幂等关闭本VM网络对象。（implemented）
- [net.stats](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-6#module-documents) — 取得当前module网络资源统计。（implemented）
- [network 配置](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-11#module-documents) — 设置网络资源预算。（implemented）
- [ws_net_limits_default](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-7#module-documents) — 内部原生接口：ws_net_limits_default（implemented）
- [ws_net_limits_validate](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-7#module-documents) — 内部原生接口：ws_net_limits_validate（implemented）
- [ws_net_create](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-7#module-documents) — 内部原生接口：ws_net_create（implemented）
- [ws_net_destroy](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-7#module-documents) — 内部原生接口：ws_net_destroy（implemented）
- [ws_net_address_parse](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-7#module-documents) — 内部原生接口：ws_net_address_parse（implemented）
- [ws_net_address_format](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-7#module-documents) — 内部原生接口：ws_net_address_format（implemented）
- [ws_net_tcp_listen](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-7#module-documents) — 内部原生接口：ws_net_tcp_listen（implemented）
- [ws_net_udp_bind](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-7#module-documents) — 内部原生接口：ws_net_udp_bind（implemented）
- [ws_net_udp_connect](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-7#module-documents) — 内部原生接口：ws_net_udp_connect（implemented）
- [ws_net_local_address](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-8#module-documents) — 内部原生接口：ws_net_local_address（implemented）
- [ws_net_peer_address](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-7#module-documents) — 内部原生接口：ws_net_peer_address（implemented）
- [ws_net_submit_accept](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-7#module-documents) — 内部原生接口：ws_net_submit_accept（implemented）
- [ws_net_submit_connect](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-8#module-documents) — 内部原生接口：ws_net_submit_connect（implemented）
- [ws_net_submit_read](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-7#module-documents) — 内部原生接口：ws_net_submit_read（implemented）
- [ws_net_submit_write](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-8#module-documents) — 内部原生接口：ws_net_submit_write（implemented）
- [ws_net_submit_recvfrom](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-8#module-documents) — 内部原生接口：ws_net_submit_recvfrom（implemented）
- [ws_net_submit_sendto](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-8#module-documents) — 内部原生接口：ws_net_submit_sendto（implemented）
- [ws_net_poll](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-8#module-documents) — 内部原生接口：ws_net_poll（implemented）
- [ws_net_take_completion](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-7#module-documents) — 内部原生接口：ws_net_take_completion（implemented）
- [ws_net_op_context](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-8#module-documents) — 内部原生接口：ws_net_op_context（implemented）
- [ws_net_op_owner](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-8#module-documents) — 内部原生接口：ws_net_op_owner（implemented）
- [ws_net_op_kind](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-7#module-documents) — 内部原生接口：ws_net_op_kind（implemented）
- [ws_net_op_done](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-8#module-documents) — 内部原生接口：ws_net_op_done（implemented）
- [ws_net_op_error](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-9#module-documents) — 内部原生接口：ws_net_op_error（implemented）
- [ws_net_op_system_error](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-8#module-documents) — 内部原生接口：ws_net_op_system_error（implemented）
- [ws_net_op_bytes](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-8#module-documents) — 内部原生接口：ws_net_op_bytes（implemented）
- [ws_net_op_truncated](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-8#module-documents) — 内部原生接口：ws_net_op_truncated（implemented）
- [ws_net_op_address](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-8#module-documents) — 内部原生接口：ws_net_op_address（implemented）
- [ws_net_op_socket](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-8#module-documents) — 内部原生接口：ws_net_op_socket（implemented）
- [ws_net_op_buffer](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-9#module-documents) — 内部原生接口：ws_net_op_buffer（implemented）
- [ws_net_op_take_socket](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-9#module-documents) — 内部原生接口：ws_net_op_take_socket（implemented）
- [ws_net_op_take_buffer](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-10#module-documents) — 内部原生接口：ws_net_op_take_buffer（implemented）
- [ws_net_op_cancel](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-9#module-documents) — 内部原生接口：ws_net_op_cancel（implemented）
- [ws_net_op_release](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-9#module-documents) — 内部原生接口：ws_net_op_release（implemented）
- [ws_net_shutdown_write](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-9#module-documents) — 内部原生接口：ws_net_shutdown_write（implemented）
- [ws_net_close](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-9#module-documents) — 内部原生接口：ws_net_close（implemented）
- [ws_net_close_owner](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-9#module-documents) — 内部原生接口：ws_net_close_owner（implemented）
- [ws_net_close_owner_reason](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-10#module-documents) — 内部原生接口：ws_net_close_owner_reason（implemented）
- [ws_net_stats](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-9#module-documents) — 内部原生接口：ws_net_stats（implemented）
- [ws_net_next_deadline](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-9#module-documents) — 内部原生接口：ws_net_next_deadline（implemented）
- [ws_net_has_live](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-9#module-documents) — 内部原生接口：ws_net_has_live（implemented）
- [原生net类型](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-9#module-documents) — 内部句柄、限制与统计数据结构。（implemented）
- [ws_reactor_create](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-9#module-documents) — 创建kqueue/epoll LT，失败NULL并写有界error。（implemented）
- [ws_reactor_destroy](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-9#module-documents) — 注销并释放reactor内核对象；监控的业务fd由net层管理，不由该API接管。（implemented）
- [ws_reactor_update](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-9#module-documents) — 更新LT兴趣；fd必须已nonblocking，token复制到event不解引用。previous为旧兴趣，interests为新READ/WRITE位。（implemented）
- [ws_reactor_remove](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-9#module-documents) — 撤销fd兴趣，不关闭fd；在fd关闭/复用前调用。（implemented）
- [ws_reactor_wait](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-9#module-documents) — 等待就绪事件，不执行Lua/回调；每次最多capacity项。（implemented）
- [WsReactor / WsReactorEvent](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-9#module-documents) — reactor句柄与就绪事件。（implemented）

## 组件与功能导航

- [TCP 监听与读写](http://127.0.0.1:8770/p/ws/?node=topic-net-tcp#module-design)：TCP 监听与读写，包含 6 项已记录接口/功能；实现状态与限制见完整契约。
- [UDP 通信](http://127.0.0.1:8770/p/ws/?node=topic-net-udp#module-design)：UDP 通信，包含 5 项已记录接口/功能；实现状态与限制见完整契约。
- [地址、资源与原生接口](http://127.0.0.1:8770/p/ws/?node=topic-net-resources#module-design)：地址、资源与原生接口，包含 58 项已记录接口/功能；实现状态与限制见完整契约。