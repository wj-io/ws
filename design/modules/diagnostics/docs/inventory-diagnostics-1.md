# diagnostics 实现文件与符号索引

基线 HEAD `9492372c896a1489b9218b21fe82fbe12fbb291b`；工作区文件哈希是本次同步捕获的实际字节。

符号为词法提取的定位辅助（含内部函数），不等同公开 API 或完整语义分析。完整接口契约见功能节点。

## src/diagnostics/monitor.c

大小 32691 字节；行数 712；SHA-256 `11e93f893fff53d0fc5b07748e12e38abc9c3a65a01e87e32f490cc84b0c5f0a`。

`ClientState` L32；`ClientState` L41；`monitor_allocate` L54；`monotonic_ns` L64；`process_cpu_ns` L70；`resident_bytes` L76；`socket_options` L100；`send_bytes` L108；`error_text` L116；`ws_monitor_create` L120；`disconnect_client` L157；`ws_monitor_destroy` L168；`decode_request` L180；`encode_response` L227；`make_failure` L245；`failure_response` L254；`call_finish` L264；`integer_field` L280；`slow_value` L287；`append_slow_functions` L291；`decorate_response` L336；`finish_collection` L367；`resource_window` L392；`resource_limit` L402；`poll_client` L410；`ws_monitor_poll` L491；`integer_option` L526；`wait_socket` L533；`transfer` L548；`decode_cli_response` L560；`set_integer` L565；`ws_monitor_main` L569

## src/diagnostics/monitor.h

大小 1379 字节；行数 27；SHA-256 `0081db0376b30c3c367972276df9e662b4293a89f669ba71dc33c0b8e31eba07`。

## src/diagnostics/profiler.c

大小 31513 字节；行数 744；SHA-256 `dd580e88f1c8dde4c5b724d66b850510d386cf720fb79f0e74cde48d61eb82ff`。

`Mode` L28；`Completion` L30；`Completion` L73；`Mode` L83；`tracks_calls` L102；`tracks_samples` L103；`now_ns` L105；`cpu_ns` L111；`difference` L123；`text_copy` L127；`lost` L135；`find_coroutine` L140；`profile_selected` L146；`trace_slice` L150；`accumulate` L166；`finish_activation` L186；`symbol_for` L233；`visible_stack` L285；`open_activation` L302；`sync_stack` L317；`ws_profiler_hook` L327；`profile_hook` L386；`ws_profiler_hook_mask` L390；`ws_profiler_hook_count` L395；`ws_profiler_create` L399；`ws_profiler_memory_required` L418；`ws_profiler_select_instance` L420；`ws_profiler_destroy` L426；`ws_profiler_register_coroutine` L432；`ws_profiler_resume` L465；`ws_profiler_suspend` L487；`ws_profiler_unregister_coroutine` L511；`ws_profiler_unregister_vm` L523；`ws_profiler_event` L530；`string_field` L542；`number_field` L546；`push_frames` L551；`push_samples` L586；`push_invocations` L600；`push_trace` L621；`ws_profiler_push_result` L647

## src/diagnostics/profiler.h

大小 3463 字节；行数 60；SHA-256 `368e1d9f573ab089c108b0dca403c4ff80b2047f6f2aa714432ef24d10d69de9`。

## src/diagnostics/report.c

大小 26718 字节；行数 495；SHA-256 `1a922cae39f284cfee947cc64b4dc3c242b01e7ce51fcc945d3076a5ea0535aa`。

`make_directories` L24；`utf8_length` L41；`json_string` L51；`table_is_array` L76；`json_value_kind` L87；`json_value` L144；`create_file` L148；`write_json_file` L156；`export_profile` L164；`html_text` L190；`html_field` L202；`artifact_path` L209；`html_number` L223；`html_comparison` L230；`ws_report_write` L258；`parse_threshold` L360；`report_usage` L366；`report_options` L373；`report_tools` L402；`read_report` L409；`report_command` L435；`ws_report_main` L481

## src/diagnostics/report.h

大小 496 字节；行数 13；SHA-256 `146afa170ddd36c865d0efc66ba9f09ffa06aff7065220bbaec5e4eb6adb252b`。

## src/diagnostics/report.js

大小 12507 字节；行数 179；SHA-256 `a47e2d2831a6d9e984692cce60f68c59cc666f24fb97e6aabdb68d32e338c22a`。

## src/diagnostics/report_tools.lua

大小 13677 字节；行数 243；SHA-256 `d2780e05ca4154cb3f6e002f89514f86c0bb1c1399f67f16d7331bb87f8bd2fa`。

`M` L6；`M.decode` L6；`bad` L11；`space` L12；`quoted` L19；`numeric` L56；`finite` L120；`array` L122；`scalar` L123；`median` L124；`same_scenario` L130；`groups` L137；`M` L174；`M.validate` L174；`M` L179；`M.compare` L179

## src/diagnostics/runtime_adapter.inc

大小 9010 字节；行数 199；SHA-256 `01cb9caec06d8c2e493da37eb756dcfad6726929587359b581d4d9fcb7a61eba`。

`runtime_diagnostic_enter` L5；`runtime_diagnostic_leave` L12；`runtime_profile_source` L18；`runtime_diagnostic_hook` L25；`runtime_set_diagnostic_hook` L40；`runtime_observe_coroutine` L62；`runtime_observe_vm_close` L89；`runtime_profile_all` L94；`runtime_profile_start` L125；`runtime_profile_serialize` L145；`runtime_profile_finish` L150；`runtime_monitor_poll` L181；`coroutine_observed_create` L188
