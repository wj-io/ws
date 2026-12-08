# wsio 实现文件与符号索引

基线 HEAD `9492372c896a1489b9218b21fe82fbe12fbb291b`；工作区文件哈希是本次同步捕获的实际字节。

符号为词法提取的定位辅助（含内部函数），不等同公开 API 或完整语义分析。完整接口契约见功能节点。

## clib/wsio/.gitignore

大小 16 字节；行数 2；SHA-256 `49c26750db91feb1bb16a5792dafcb03edcb71aeb86926ddda42fb4821cb0f5d`。

## clib/wsio/Makefile

大小 9405 字节；行数 232；SHA-256 `3d17c0044d2f94b87b17d8a9a6a45d946791c270f22c79cde3a6c4ca7d3bc56c`。

## clib/wsio/README.md

大小 6968 字节；行数 89；SHA-256 `7e474b2749f9e834a740a9a0732fd989b90d6dbb7673aa6c9c83863a6224d37a`。

## clib/wsio/extension.json

大小 1868 字节；行数 100；SHA-256 `a565a385c7ab539d64fe79c7f19ccade3072328bcdbcd33674934839411bc0a5`。

## clib/wsio/include/wsio/api.def

大小 10430 字节；行数 108；SHA-256 `52b370e921e1d0d217adbced789305221f2c74f60559624fcf1ca3a665e0edef`。

## clib/wsio/include/wsio/api.h

大小 1830 字节；行数 50；SHA-256 `1faf887a84dfadbe5f1c68b566bb8be07b29ec4e8311fba058db91b6e38944e8`。

## clib/wsio/include/wsio/bytebuf.h

大小 5465 字节；行数 99；SHA-256 `86885c675e351cb99c0700ff80788631f988bb8848b088024e4afc2d91626346`。

## clib/wsio/include/wsio/net.h

大小 5569 字节；行数 100；SHA-256 `a8390b78325fdc887b3c7eb9e0cfe8d3670f370b72e09300ef0533978e3dd5a6`。

`WsNetOpKind` L31；`WsNetOpKind` L74

## clib/wsio/include/wsio/reactor.h

大小 905 字节；行数 21；SHA-256 `c9de5f9ea0ab563e4e9d9eddd3087163494986814e27593e6fbf16a4f7c34521`。

## clib/wsio/include/wsio/wcp.h

大小 3551 字节；行数 65；SHA-256 `78160d5213f71919b650b3cff9c2dc52c496c11c868568bde441abe49bce7c0e`。

## clib/wsio/src/api.c

大小 837 字节；行数 24；SHA-256 `34978d985079c2147ed9bff08cc8cebb483f5c76a1cb22f3489fe4715a4b60e3`。

`ws_io_get_api_v1` L24

## clib/wsio/src/api_internal.h

大小 210 字节；行数 6；SHA-256 `ab976986e44248af26e6dfe8e76ff5cede2dbf76b7d8d818cebb3bf0778f7288`。

## clib/wsio/src/bytebuf.c

大小 27038 字节；行数 886；SHA-256 `92ec391a9c6607a283b51d2963ea2cf218f8db90c9b1296c6522d1621e89b7ce`。

`errorf` L48；`lock` L53；`unlock` L58；`system_allocate` L63；`ws_buf_limits_default` L72；`ws_buf_limits_validate` L80；`allocate_locked` L92；`free_locked` L105；`ws_buf_pool_create` L110；`ws_buf_pool_retain` L139；`trim_locked` L147；`ws_buf_pool_trim` L156；`ws_buf_pool_release` L163；`ws_buf_pool_stats` L178；`ws_buf_owner_create` L191；`ws_buf_owner_retain` L210；`ws_buf_owner_close` L218；`owner_drop_locked` L225；`ws_buf_owner_release` L235；`ws_buf_owner_limits` L245；`owner_charge` L254；`class_capacity` L262；`class_index` L270；`block_create` L276；`block_dispose` L303；`block_drop` L316；`usable` L321；`range` L330；`segments_charge` L337；`view_create` L343；`ws_buf_new` L379；`ws_buf_retain` L404；`ws_buf_release` L412；`ws_buf_capacity` L434；`ws_buf_max_capacity` L437；`ws_buf_reader_index` L440；`ws_buf_writer_index` L443；`ws_buf_readable_bytes` L446；`ws_buf_reader_set` L449；`ws_buf_clear` L460；`writable` L471；`ws_buf_write` L521；`ws_buf_set` L539；`copy_range` L551；`ws_buf_get` L569；`clip` L578；`ws_buf_slice` L597；`ws_buf_compose` L617；`ws_buf_copy` L653；`ws_buf_reserve` L682；`ws_buf_commit` L701；`ws_buf_freeze` L718；`ws_buf_read_pin` L741；`ws_buf_pin_retain` L786；`ws_buf_pin_release` L794；`ws_buf_pin_size` L816；`ws_buf_pin_retained_bytes` L819；`ws_buf_pin_iov` L822；`ws_buf_from_pin` L842；`ws_buf_owner` L860；`ws_buf_owner_pool` L863；`ws_buf_pin_copy` L866

## clib/wsio/src/extension.c

大小 814 字节；行数 28；SHA-256 `e181c3948056eabe27c8bc4a551e58bac1084a705af97688c68eb1ebd5d4f0d8`。

`ws_extension_entry_v1` L26

## clib/wsio/src/net.c

大小 35193 字节；行数 1004；SHA-256 `3da02528a82081761df86ac1e44b5738fe2b83ef7f82f65b9e851a85b28a4811`。

`WsNetOpKind` L31；`failed` L50；`clear_error` L57；`ws_net_limits_default` L63；`ws_net_limits_validate` L67；`ws_net_create` L79；`find_socket` L108；`owned_socket` L115；`write_kind` L127；`queued_bytes` L130；`ws_net_stats` L133；`arm` L152；`finish` L160；`close_socket` L191；`configure_fd` L202；`adopt` L215；`ws_net_address_parse` L240；`ws_net_address_format` L271；`sockaddr_of` L286；`address_of` L309；`open_socket` L324；`bind_socket` L354；`ws_net_tcp_listen` L380；`ws_net_udp_bind` L384；`ws_net_udp_connect` L387；`socket_address` L403；`ws_net_local_address` L419；`ws_net_peer_address` L422；`new_op` L425；`again` L462；`send_flags` L463；`drive` L470；`start` L644；`ws_net_submit_accept` L658；`ws_net_submit_connect` L670；`submit_read` L700；`ws_net_submit_read` L733；`ws_net_submit_recvfrom` L737；`submit_write` L741；`WsNetOpKind` L743；`ws_net_submit_write` L802；`ws_net_submit_sendto` L806；`timeout_op` L810；`monotonic_ms` L817；`ws_net_poll` L822；`ws_net_take_completion` L869；`ws_net_op_context` L880；`ws_net_op_owner` L881；`WsNetOpKind` L882；`ws_net_op_kind` L882；`ws_net_op_done` L883；`ws_net_op_error` L884；`ws_net_op_system_error` L885；`ws_net_op_bytes` L886；`ws_net_op_truncated` L887；`ws_net_op_address` L888；`ws_net_op_socket` L889；`ws_net_op_buffer` L890；`ws_net_op_take_socket` L891；`ws_net_op_take_buffer` L898；`ws_net_op_cancel` L905；`ws_net_op_release` L909；`ws_net_shutdown_write` L942；`ws_net_close` L958；`ws_net_close_owner_reason` L968；`ws_net_close_owner` L983；`ws_net_next_deadline` L984；`ws_net_has_live` L992；`ws_net_destroy` L993

## clib/wsio/src/reactor.c

大小 4059 字节；行数 128；SHA-256 `177e62e290f85f5525680188716a355039e2f6a1fc38e11d87c386470d69a5df`。

`ws_reactor_create` L20；`ws_reactor_destroy` L46；`ws_reactor_update` L52；`ws_reactor_remove` L83；`ws_reactor_wait` L87

## clib/wsio/src/wcp.c

大小 49437 字节；行数 1475；SHA-256 `f6de1200a230044d25d91f045ad5feba04aefd2cf46d74bd18e0dc945bf870c1`。

`wa` L114；`wf` L124；`fail` L131；`after` L136；`min_u` L137；`max_u` L138；`address_equal` L139；`diagnostic` L143；`ws_wcp_take_failure` L162；`ws_wcp_config_default` L176；`ws_wcp_layout` L190；`ws_wcp_config_validate` L193；`ws_wcp_create` L206；`endpoint` L216；`session` L222；`release_frame` L230；`clear_link` L237；`discard_outputs` L268；`close_session` L288；`endpoint_failure` L317；`stop_endpoint` L327；`get_link` L344；`new_session` L362；`random_value` L392；`ack_mask` L412；`output` L422；`control` L484；`session_destroy` L498；`endpoint_destroy` L511；`ws_wcp_destroy` L533；`ws_wcp_open` L540；`ws_wcp_accept` L586；`ws_wcp_status` L601；`ws_wcp_address` L630；`ws_wcp_send` L648；`ws_wcp_receive` L737；`ws_wcp_reconnect` L760；`ws_wcp_close` L773；`ws_wcp_close_owner` L789；`observe_ack` L800；`append_part` L846；`deliver_ordered` L877；`receive_data` L913；`fill_packet` L973；`send_frame` L985；`flush_link` L1011；`handshake_probe` L1103；`process_packet` L1128；`ws_wcp_complete` L1320；`step_session` L1361；`ws_wcp_step` L1416；`ws_wcp_next_deadline` L1475

## clib/wsio/src/wcp/ORIGIN.json

大小 1476 字节；行数 21；SHA-256 `dfb4654f520d542456c2870754849fd2d6a47e6f8541116594149d0a8f97c3b7`。

## clib/wsio/src/wcp/wire.h

大小 3295 字节；行数 102；SHA-256 `794afe22dde367463147d17911fb50d13cf52a844afb9d9c2cc9238fa4b12c05`。

`w_int` L29；`w_long` L41；`r_int` L45；`r_long` L62；`w_header` L69；`r_packet` L82

## clib/wsio/tests/test_api.c

大小 4219 字节；行数 79；SHA-256 `ca33c342604919e92b2a66cdedae526204308dbc2c2f7c3569ac191c90214584`。

`main` L9

## clib/wsio/tests/test_bytebuf.c

大小 5994 字节；行数 152；SHA-256 `72661e98a20ef9745857bf3e57011f81a54635e46cb918e6f2bdff80fb4a897b`。

`fault_alloc` L11；`native_lifetimes` L28；`budgets_reservations_and_faults` L85；`main` L147

## clib/wsio/tests/test_net_native.c

大小 13261 字节；行数 322；SHA-256 `be7e0c1518c57e7c04b103db282685b84d06ea81828a515cfc1b3c012b8110b5`。

`clock_ms` L10；`await` L15；`success` L23；`buffer` L30；`text` L37；`pair` L44；`tcp_roundtrip` L72；`udp_roundtrip` L133；`cancellation_and_limits` L176；`quotas_and_stale_handles` L249；`main` L286

## clib/wsio/tests/test_reactor.c

大小 1743 字节；行数 47；SHA-256 `13f7cd279f066e6f692e3dec6f0f68fefd4bdb2568b6a0538cf42f371e4dabdd`。

`main` L9

## clib/wsio/tests/test_wcp.c

大小 9626 字节；行数 254；SHA-256 `aeae09e1897923d411cd8e275c18fff288e50cbd8c488624a7288980e5dc9a82`。

`tick` L9；`wire_vectors` L18；`fault_allocate` L66；`allocation_failures` L83；`main` L136
