# restart 实现文件与符号索引

基线 HEAD `9492372c896a1489b9218b21fe82fbe12fbb291b`；工作区文件哈希是本次同步捕获的实际字节。

符号为词法提取的定位辅助（含内部函数），不等同公开 API 或完整语义分析。完整接口契约见功能节点。

## src/restart/log.inc

大小 5769 字节；行数 119；SHA-256 `a007e7e23d1ae21f0141c6add1252d03cf5163001a0a01deefc274c1c8d6cb8e`。

`lifecycle_log_context` L13；`lifecycle_log_protected` L24；`lifecycle_write` L53；`lifecycle_error` L88；`load_request_error` L96；`start_request_error` L103；`profile_request_error` L114

## src/restart/runtime_adapter.inc

大小 26319 字节；行数 510；SHA-256 `bfc92b5b05952112a2a91911bab737998e50458509864fc099afcf9a4c836469`。

`restart_job_free` L25；`restart_join_path` L34；`restart_absolute` L39；`restart_ordinary_ws` L45；`restart_registration` L61；`configure_restart_sources` L67；`restart_inputs` L111；`restart_resolve` L132；`restart_canonical_output` L151；`restart_cache_allowed` L176；`restart_json_string_end` L214；`restart_json_member` L222；`restart_json_text` L241；`restart_compile_error` L255；`restart_build` L285；`restart_preflight_allocate` L317；`restart_preflight` L328；`restart_worker` L359；`restart_capture_current` L383；`restart_request` L393；`restart_cancel` L433；`restart_poll` L443；`restart_shutdown` L502

## src/restart/shutdown.inc

大小 4487 字节；行数 95；SHA-256 `8f1ea1fe18692d131b4e02174d20b49de08fe054fa59b76aea478566be85222b`。

`shutdown_problem` L3；`shutdown_request` L9；`shutdown_start_protected` L35；`shutdown_poll` L46；`shutdown_finish_task` L62；`shutdown_context` L72；`shutdown_hook_count` L83；`shutdown_hook` L87
