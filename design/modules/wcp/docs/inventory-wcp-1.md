# wcp 实现文件与符号索引

基线 HEAD `9492372c896a1489b9218b21fe82fbe12fbb291b`；工作区文件哈希是本次同步捕获的实际字节。

符号为词法提取的定位辅助（含内部函数），不等同公开 API 或完整语义分析。完整接口契约见功能节点。

## src/wcp/runtime_adapter.inc

大小 21417 字节；行数 525；SHA-256 `cca51a9c31241311f81c80160be98dc0273a7b659ba68b24235e1c650d377a93`。

`wcp_log_context` L15；`wcp_log_protected` L21；`wcp_log_failure` L42；`wcp_return_error` L78；`wcp_failure` L83；`wcp_require` L93；`wcp_object` L103；`wcp_push` L111；`wcp_known_keys` L117；`wcp_options` L131；`wcp_task_clear` L230；`wcp_result` L240；`wcp_continue` L280；`wcp_wait` L297；`wcp_open_impl` L309；`wcp_listen` L327；`wcp_connect` L328；`wcp_accept` L329；`wcp_recv` L335；`wcp_send` L341；`wcp_reconnect` L354；`wcp_finalize` L363；`wcp_close` L373；`wcp_address_impl` L380；`wcp_local` L390；`wcp_peer` L391；`wcp_stats` L392；`wcp_guarded_done` L422；`wcp_guarded` L432；`push_wcp_api` L441；`runtime_wcp_log` L477；`runtime_wcp_poll` L490
