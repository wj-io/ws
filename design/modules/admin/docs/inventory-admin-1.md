# admin 实现文件与符号索引

基线 HEAD `9492372c896a1489b9218b21fe82fbe12fbb291b`；工作区文件哈希是本次同步捕获的实际字节。

符号为词法提取的定位辅助（含内部函数），不等同公开 API 或完整语义分析。完整接口契约见功能节点。

## src/admin/runtime_adapter.inc

大小 50075 字节；行数 1041；SHA-256 `f8485934fc4d76b0d8cef659a207e40fc3b0d267b6144fc4dbd0d0214c5c45f4`。

`ws_runtime_admin_jobs_live_for_testing` L11；`admin_monotonic_ns` L16；`admin_allowed` L22；`admin_caller` L32；`admin_job_retain` L38；`admin_job_release` L40；`admin_vm_closed` L57；`admin_pending_release` L73；`admin_call_release` L79；`admin_error` L90；`admin_allocate` L94；`admin_budget_enter` L124；`admin_budget_leave` L142；`admin_prepare_vm_close` L155；`admin_same_vm` L161；`admin_hook_count` L166；`admin_hook` L171；`admin_write` L197；`admin_literal` L204；`admin_echo_print` L212；`admin_render` L257；`admin_print_gc` L311；`admin_print` L322；`admin_task_entry` L343；`admin_finish` L386；`admin_task_abandon` L417；`admin_cancel_poll` L427；`admin_push_result` L442；`admin_result_protected` L461；`admin_continue` L463；`admin_pending_gc` L479；`admin_option` L487；`admin_relative_path` L495；`admin_forbidden_file` L507；`admin_read_file` L514；`admin_exec` L572；`admin_exec_api` L711；`admin_exec_file_api` L712；`ModuleState` L717；`admin_snapshot` L724；`admin_push_snapshot` L744；`admin_modules_api` L770；`admin_status_api` L792；`admin_set_stats_api` L802；`admin_stats_status_api` L824；`admin_profile_impl` L835；`admin_profile_api` L909；`admin_runtime_info_api` L929；`admin_thread_cpu` L943；`admin_log_control` L955；`admin_log_api` L973；`push_admin_api` L988；`configure_admin` L996

## src/admin/runtime_types.inc

大小 2066 字节；行数 50；SHA-256 `548b44cc07eb70211cd602a52bf63c52f3a9f6040503180e549769ea0fc25ac7`。

## src/diagnostics/web_profile.inc

大小 4294 字节；行数 100；SHA-256 `39106ed2e593e7a59adb3b14b8586a80c23baf7fada9bd135d804effa67b3116`。

`web_profile_allocate` L5；`web_profile_clear` L15；`web_profile_finish_protected` L30；`web_profile_finish` L40；`web_profile_start_protected` L58；`web_profile_poll` L66
