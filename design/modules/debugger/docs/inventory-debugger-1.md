# debugger 实现文件与符号索引

基线 HEAD `9492372c896a1489b9218b21fe82fbe12fbb291b`；工作区文件哈希是本次同步捕获的实际字节。

符号为词法提取的定位辅助（含内部函数），不等同公开 API 或完整语义分析。完整接口契约见功能节点。

## extensions/ws-lua-debug/README.md

大小 5170 字节；行数 43；SHA-256 `2f8fc6d7a9d9b7a20ca9c4659a94bbb640c23beb44a53a3d846d1a292990ca07`。

## extensions/ws-lua-debug/extension.js

大小 3296 字节；行数 75；SHA-256 `73d83e0d5377c32ce18d845d79ef5395d0b13e9c3d1123d68d914a9fc9bcf8ea`。

`workspaceFor` L10；`workspaceFor` L11；`activate` L19；`activate` L20；`deactivate` L68；`deactivate` L69

## extensions/ws-lua-debug/hub.js

大小 2007 字节；行数 48；SHA-256 `a495ccabb416ae139251a33178ea0f062a1bb8df4df3d4dddb8ebce49ac6d9e0`。

`acquireDebugHub` L9

## extensions/ws-lua-debug/listener.js

大小 13186 字节；行数 311；SHA-256 `a61360474f858625567e15f135d72295567d4a20e0d98c32d5591f00d3886e0d`。

`defaultSocketPath` L15；`defaultSocketPath` L16；`decodeJson` L20；`decodeJson` L21；`frame` L24；`frame` L25

## extensions/ws-lua-debug/package.json

大小 2224 字节；行数 82；SHA-256 `345fb1bb995a5b0fe957765f0b8008af95a0668c58328c17c3bf2dd20e0f5bb8`。

## src/debugger/debugger.c

大小 27991 字节；行数 563；SHA-256 `2a957d0d15fcb9bffb5476cc3419f276ca297ccb9117264f3373c09e2ee2573c`。

`dbg_clock` L35；`dbg_alloc` L41；`dbg_detach` L51；`json_space` L63；`json_hex` L66；`json_u16` L72；`json_string` L80；`json_value` L129；`json_write` L191；`json_quote` L196；`json_encode` L218；`dbg_string` L259；`dbg_int` L262；`dbg_bool` L265；`dbg_encode_message` L268；`dbg_queue` L282；`dbg_envelope` L291；`dbg_dispatch` L297；`dbg_process` L355；`dbg_flush` L388；`ws_debugger_connect` L407；`dbg_hello` L451；`ws_debugger_destroy` L461；`ws_debugger_poll` L467；`dbg_process_bytes` L516；`dbg_event` L524；`ws_debugger_stop` L536；`ws_debugger_exited` L545；`ws_debugger_connected` L551；`ws_debugger_waiting` L552；`ws_debugger_stopped` L553；`ws_debugger_pause_requested` L554；`ws_debugger_step` L555；`ws_debugger_step_thread` L556；`ws_debugger_hook_mask` L557；`ws_debugger_hook_count` L558；`ws_debugger_extension` L559

## src/debugger/debugger.h

大小 1599 字节；行数 33；SHA-256 `d186e9a36b393cfcad5bc0c06ec38c1f0402af2ceddee4caf6d034d070653691`。

## src/debugger/runtime_adapter.inc

大小 34311 字节；行数 637；SHA-256 `607717da2630724638daec53d66911367d980a583396d35e3b6fa8b364966364`。

`runtime_debug_data` L53；`rd_string` L56；`rd_integer` L59；`rd_boolean` L62；`rd_array` L65；`rd_argument` L66；`rd_next_id` L72；`rd_thread` L77；`rd_thread_id` L81；`rd_live` L88；`rd_prune` L104；`runtime_debug_observe_coroutine` L109；`runtime_debug_vm_close` L129；`rd_relative` L137；`rd_source` L140；`rd_push_source` L151；`rd_reference` L183；`rd_add_ref` L187；`rd_key` L194；`rd_key_equal` L210；`rd_resolve` L224；`rd_format` L257；`rd_value` L278；`rd_expandable` L282；`rd_threads` L284；`rd_stack` L294；`rd_scopes` L328；`rd_shadowed_local` L343；`rd_variables` L350；`rd_normalize` L418；`rd_live_line_exists` L444；`rd_breakpoints` L455；`rd_source_utf8` L510；`rd_source_request` L518；`runtime_debug_request` L530；`runtime_debug_poll` L558；`rd_depth` L580；`rd_pause` L585；`runtime_debug_hook` L600；`runtime_debug_task_failed` L623；`runtime_debug_wait` L629

## tools/package_vscode_debug.py

大小 6214 字节；行数 106；SHA-256 `15d4ea1236aa385b416c256897d957e9c4320fea4215e00796ae14c8dbce6c8f`。

`xml_bytes` L21；`build` L26
