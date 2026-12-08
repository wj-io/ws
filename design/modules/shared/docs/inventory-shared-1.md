# shared 实现文件与符号索引

基线 HEAD `9492372c896a1489b9218b21fe82fbe12fbb291b`；工作区文件哈希是本次同步捕获的实际字节。

符号为词法提取的定位辅助（含内部函数），不等同公开 API 或完整语义分析。完整接口契约见功能节点。

## src/shared/shared.c

大小 35429 字节；行数 971；SHA-256 `814d4eb8b54182aee5336634e12f4de5fd23c9ad24924f9b9b2d29972c5f7d9a`。

`check_execution` L116；`ws_shared_set_guard` L124；`lock_registry` L131；`unlock_registry` L136；`copy_string` L142；`find_dataset` L149；`reserve_bytes` L155；`return_bytes` L164；`version_release` L171；`version_create` L199；`version_allocate` L216；`copy_bytes` L239；`compare_keys` L249；`compare_entries` L257；`build_node` L261；`set_metatable` L382；`lease_close` L387；`lease_retain` L394；`lease_release` L398；`acquire_lease` L412；`check_lease` L440；`guard_lease` L448；`guard_release` L459；`guard_gc` L464；`builder_gc` L465；`snapshot_gc` L472；`view_gc` L479；`iterator_gc` L486；`key_from_lua` L494；`find_node` L508；`resolve_path` L521；`push_node` L531；`readonly_error` L552；`handle_get` L554；`handle_snapshot` L574；`snapshot_get` L586；`snapshot_root` L596；`snapshot_version` L604；`snapshot_close` L611；`view_index` L616；`view_length` L627；`iterator_next` L636；`view_pairs` L651；`writer_check_locked` L667；`writer_version` L674；`writer_publish` L685；`api_context` L745；`api_dataset` L748；`api_open` L758；`api_writer` L768；`integer_field` L787；`api_info` L791；`create_metatable` L811；`ws_shared_create` L828；`ws_shared_define` L836；`ws_shared_attach` L869；`ws_shared_revoke` L881；`ws_shared_stats` L892；`ws_shared_destroy` L912；`ws_shared_push_api` L931

## src/shared/shared.h

大小 2014 字节；行数 46；SHA-256 `75f6c9b72c9147d8900e0364fae599378184aec953deff4a3560eeab777a6c65`。
