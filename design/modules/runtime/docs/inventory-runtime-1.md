# runtime 实现文件与符号索引

基线 HEAD `9492372c896a1489b9218b21fe82fbe12fbb291b`；工作区文件哈希是本次同步捕获的实际字节。

符号为词法提取的定位辅助（含内部函数），不等同公开 API 或完整语义分析。完整接口契约见功能节点。

## src/common/sha256.inc

大小 2800 字节；行数 41；SHA-256 `6dc4048fbdc86f84946aa1c3256e40881273b4013821a2a78755d8cd3ac5811c`。

`rotate` L4；`digest_block` L5；`digest_update` L30；`sha256` L35

## src/main.c

大小 6577 字节；行数 126；SHA-256 `e58d61e7d8f704d42afba9d400ada531a9c5a8cec7ca6311bc7a15331c418134`。

`main` L17

## src/runtime.c

大小 104476 字节；行数 2426；SHA-256 `b703391525cdf163a20e110808c5229cec9cafed13e8ee80ed949017ede1e58e`。

`ModuleState` L59；`TaskState` L61；`TaskKind` L62；`Strategy` L67；`SystemRole` L68；`SystemRole` L95；`Strategy` L98；`ModuleState` L114；`TaskKind` L177；`TaskState` L178；`state_name` L287；`clock_ms` L292；`runtime_clock_ms` L298；`runtime_debug_paused` L303；`runtime_new_state` L307；`deadline_after` L314；`report` L353；`copy_error` L361；`lua_error_text` L365；`runtime_warning` L370；`payload_copy` L392；`queue_push` L396；`queue_pop` L405；`find_definition` L416；`find_module` L422；`valid_definition_name` L428；`number_from_name` L436；`call_release` L451；`message_destroy` L461；`remove_call_from_queue` L468；`call_settle` L483；`api_module` L501；`api_task` L509；`test_async_guard` L517；`test_wait_guard` L522；`checked_name` L530；`shared_guard` L539；`log_guard` L545；`log_context` L550；`queue_accepts` L573；`update_traffic` L578；`route_push` L584；`enqueue` L612；`task_entry_continue` L655；`task_entry` L660；`initialize_thread` L687；`new_task` L705；`close_task_thread` L753；`task_free` L808；`decode_call_response` L853；`api_call_continue` L858；`call_impl` L881；`api_call` L934；`api_call_timeout` L935；`api_send` L937；`api_sleep_continue` L965；`api_sleep` L970；`api_self` L984；`api_now_ms` L990；`api_caller` L996；`api_status` L1012；`api_list` L1031；`api_stop` L1044；`api_fail` L1057；`api_consume` L1067；`api_pause_consumer` L1089；`api_resume_consumer` L1092；`api_stats` L1096；`api_start_impl` L1115；`start_logged_result` L1135；`api_start` L1153；`api_spawn` L1160；`api_spawn_child` L1193；`api_restart` L1218；`push_module_api` L1245；`native_require` L1285；`coroutine_control_continue` L1320；`coroutine_control` L1332；`bootstrap` L1358；`module_boot` L1451；`instance_number_reserved` L1534；`create_instance` L1539；`create_instance_named` L1543；`finish_task` L1616；`dispatch_one` L1679；`close_module` L1718；`schedule_restart` L1775；`run_iteration` L1791；`field_string` L1956；`field_positive` L1972；`field_boolean` L1980；`configure_conf_files` L1994；`configure` L2035；`runtime_destroy` L2254；`configure_protected` L2313；`ws_runtime_run_options` L2323；`ws_runtime_run_monitored` L2409；`ws_runtime_run` L2415；`ws_runtime_print_version` L2419

## src/runtime.h

大小 2365 字节；行数 50；SHA-256 `090d1b9ff77cbb790f737d37a83cc1fd2dbd61560d79eacb994f01709799a86b`。
