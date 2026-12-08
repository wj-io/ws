# loader_provenance 实现文件与符号索引

基线 HEAD `9492372c896a1489b9218b21fe82fbe12fbb291b`；工作区文件哈希是本次同步捕获的实际字节。

符号为词法提取的定位辅助（含内部函数），不等同公开 API 或完整语义分析。完整接口契约见功能节点。

## src/loader/config_policy.inc

大小 6899 字节；行数 153；SHA-256 `c9a9c356b28e7b97409f832c2f5909c4590fe61efbb2951f1a6ce808cff37394`。

`configuration_test_source_name` L5；`configuration_gen_source_path` L16；`configuration_test_source_path` L23；`configuration_check_source_path` L30；`configuration_delegate_continue` L36；`configuration_delegate` L45；`configuration_require` L53；`configuration_loadfile` L68；`configuration_dofile` L90；`configuration_lua_searcher` L103；`configuration_policy_install` L129

## src/loader/loader.c

大小 63819 字节；行数 1478；SHA-256 `ed86559a6722af6d7b8fe727ad393da3473fe3ae3027daeca8a5a831a051f360`。

`errorf` L93；`copy_string` L100；`contained` L107；`join_path` L114；`lua_filename` L121；`map_filename` L126；`base_name` L131；`test_source_path` L136；`canonical_test_path` L142；`gen_source_path` L145；`source_test` L148；`source_canonical_test` L149；`source_gen` L150；`source_free` L153；`capture_free` L167；`same_stat` L174；`read_source` L196；`append_source` L258；`scan_directory` L305；`skip_space` L388；`consume` L409；`word` L417；`identifier` L430；`quoted_name` L449；`parse_declaration` L470；`compare_sources` L506；`effective_declaration` L511；`capture_root` L536；`captures_equal` L570；`ws_loader_create` L586；`ws_loader_clear_admin` L640；`ws_loader_destroy` L652；`ws_loader_create_tool` L661；`ws_loader_create_script` L667；`ws_loader_project_package` L673；`ws_loader_set_native` L700；`ws_loader_set_library` L706；`library_source` L718；`admin_source` L724；`ws_loader_error` L731；`ws_loader_root` L735；`ws_loader_source_path` L739；`ws_loader_source_content` L757；`ws_loader_source_count` L780；`ws_loader_source_bytes` L784；`find_relative` L788；`project_display_source` L800；`display_source` L808；`ws_loader_executable_path` L814；`ws_loader_display_path` L820；`ws_loader_display_relative` L826；`ws_loader_display_content` L832；`ws_loader_display_line` L845；`ws_loader_has_source_map` L858；`ws_loader_source_line_exists` L864；`ws_loader_compiler_binding` L891；`ws_loader_source_owner` L902；`fingerprint_bytes` L908；`ws_loader_fingerprint` L919；`caller_source` L939；`caller_is_library` L956；`allowed` L967；`valid_relative_path` L974；`module_path` L989；`scope_root` L1007；`candidate` L1011；`library_name_conflict` L1029；`resolve` L1050；`load_source` L1103；`ws_loader_mock_import` L1170；`controlled_require` L1229；`resolved_export` L1285；`framework_searcher` L1290；`ws_loader_install` L1339；`ws_loader_load_entry` L1367；`ws_loader_load_admin` L1410

## src/loader/loader.h

大小 9769 字节；行数 159；SHA-256 `2e8666bee6031f726cdba41c381fc853703f594f861e2a6abf632dfd038507aa`。

## src/loader/source_map.inc

大小 5697 字节；行数 98；SHA-256 `f3a9d9f6ee70ede4858fd5ec513b0f7ebcf31e65ea3673db41e5de5d67a22d59`。

`map_u32` L4；`map_utf8` L7；`map_number` L17；`map_relative` L27；`map_find` L35；`parse_source_map` L41；`source_maps` L95
