# cache 实现文件与符号索引

基线 HEAD `9492372c896a1489b9218b21fe82fbe12fbb291b`；工作区文件哈希是本次同步捕获的实际字节。

符号为词法提取的定位辅助（含内部函数），不等同公开 API 或完整语义分析。完整接口契约见功能节点。

## src/cache/cache.c

大小 24197 字节；行数 344；SHA-256 `57a0b1b1c1a161fa87f8d68620623a4f14fcdfbd97cd23a3f0b743ccfeef20bd`。

`ws_cache_live_for_testing` L24；`now_ms` L27；`error_set` L28；`join` L29；`hash_name` L30；`private_dir` L31；`mkdirs` L32；`lock_open` L41；`regular_open` L48；`quota_recount` L55；`quota_open` L67；`quota_write` L81；`quota_adjust` L85；`entry_bytes` L91；`marker` L98；`ws_cache_open` L108；`ws_cache_close` L135；`ws_cache_directory` L136；`ws_cache_output` L137；`ws_cache_generation` L138；`ws_cache_release` L139；`compare_names` L140；`scan_names` L141；`proof_walk` L158；`proof` L183；`complete` L192；`remove_tree_limited` L203；`remove_tree_fd` L224；`ws_cache_acquire` L226；`ws_cache_publish` L253；`oldest_first` L273；`ws_cache_prune` L274

## src/cache/cache.h

大小 1932 字节；行数 37；SHA-256 `0ceb09f557cb1c8ef5f358d092435d3db9702baa77c3faf45bd4e513393c8ee5`。

## src/cache/runtime_adapter.inc

大小 15912 字节；行数 242；SHA-256 `6b7f63e71157fd588728fec1fadded24c217a2f832d960b647205b5e0f372363`。

`cache_error_protected` L16；`cache_error` L30；`configure_cache_impl` L39；`configure_cache_protected` L74；`configure_cache` L75；`source_diagnostic` L79；`source_initial_needed` L84；`source_poll` L100；`source_shutdown` L146；`cache_prune_worker` L149；`cache_job_free` L154；`cache_push_result` L158；`cache_prune_continue` L168；`admin_cache_prune_impl` L175；`cache_request_result` L201；`admin_cache_prune_api` L207；`admin_cache_status_api` L211；`cache_task_abandon` L217；`cache_jobs_poll` L218；`cache_jobs_shutdown` L235
