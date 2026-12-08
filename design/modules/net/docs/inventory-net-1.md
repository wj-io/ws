# net 实现文件与符号索引

基线 HEAD `9492372c896a1489b9218b21fe82fbe12fbb291b`；工作区文件哈希是本次同步捕获的实际字节。

符号为词法提取的定位辅助（含内部函数），不等同公开 API 或完整语义分析。完整接口契约见功能节点。

## src/net/net.h

大小 137 字节；行数 5；SHA-256 `7282dcdce167e88da24d1235ec4474a23fd8b94b0acbb3a71bf5d41a66e012fc`。

## src/net/reactor.h

大小 149 字节；行数 5；SHA-256 `bd3668f2c157cd0f8a580cc2d8aa62e618aefee6ebba2558918a1eb38a20dece`。

## src/net/runtime_adapter.inc

大小 17912 字节；行数 526；SHA-256 `e961464842eb3ddc80fc49dcaf1c407695c94925ceb782bc8a502be2d7ecd364`。

`net_failure` L9；`net_live` L15；`net_module` L25；`net_require` L35；`net_socket` L45；`net_push_socket` L52；`net_timeout` L63；`net_address` L70；`net_push_address` L86；`net_close` L109；`net_finalize` L121；`net_push_result` L135；`WsNetOpKind` L139；`net_continue` L200；`net_await` L217；`net_tcp_listen` L226；`net_tcp_connect` L243；`net_udp_create` L257；`net_udp_bind` L280；`net_udp_connect` L281；`net_accept` L283；`net_read_impl` L297；`net_read` L322；`net_recvfrom` L323；`net_send_impl` L325；`net_write` L354；`net_send` L355；`net_sendto` L356；`net_shutdown_write` L358；`net_get_address` L367；`net_local_address` L381；`net_peer_address` L382；`net_stats` L384；`push_net_api` L405；`runtime_net_poll` L441；`net_config_size` L462；`configure_network` L476
