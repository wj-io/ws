# conf 实现文件与符号索引

基线 HEAD `9492372c896a1489b9218b21fe82fbe12fbb291b`；工作区文件哈希是本次同步捕获的实际字节。

符号为词法提取的定位辅助（含内部函数），不等同公开 API 或完整语义分析。完整接口契约见功能节点。

## lualib/ws/conf.lua

大小 67954 字节；行数 1328；SHA-256 `bf8d1f52c2a557f6d75d58a170f31179e219c77b1b6176a57d3b52010b9c4755`。

`trim` L13；`message` L15；`argument` L16；`fail` L17；`finite` L20；`integer` L21；`path_parts` L22；`copy_data` L38；`clone` L66；`checked_path` L70；`string_map` L80；`normalize_options` L98；`unquote` L160；`split_csv` L168；`duration` L199；`convert_scalar` L223；`convert` L245；`dense_array` L266；`at_path` L279；`auto_scalar` L288；`raw_csv` L300；`infer_ini` L315；`entry_target` L364；`ini_entry` L373；`charge_path` L388；`required_fields` L412；`config_environment` L426；`parse_ini_impl` L431；`expand` L460；`accept_entry` L508；`yaml_environment` L545；`expand` L549；`parse_yaml_ast` L574；`location` L579；`tag_of` L580；`collect` L586；`dereference` L602；`key_of` L610；`process_environment` L624；`mark_path` L657；`scalar_value` L669；`parse_yaml_impl` L833；`parse_impl` L839；`file_format` L844；`M` L851；`M.parse` L851；`file_state` L860；`operation` L866；`read_candidate` L883；`halt_watch` L893；`new_file` L909；`check_bindings` L923；`walk` L926；`binding_patches` L950；`append` L954；`diff` L958；`prepare_sections` L989；`check_sections` L994；`commit_sections` L998；`open_impl` L1005；`M` L1025；`M.open` L1025；`load_impl` L1034；`M` L1087；`M.load` L1087；`M` L1100；`M.load_section` L1100；`File` L1116；`File:get` L1116；`File` L1133；`File:values` L1133；`File` L1140；`File:publish` L1140；`File` L1161；`File:reload` L1161；`commit` L1177；`watch_options` L1199；`warn_file` L1213；`watch_loop` L1218；`continuing` L1220；`File` L1252；`File:watch` L1252；`File` L1267；`File:unwatch` L1267；`File` L1275；`File:close` L1275；`File` L1285；`File:status` L1285；`Controls` L1298；`Controls.capture` L1298；`Controls` L1307；`Controls.materialize` L1307

## src/conf/conf.c

大小 17355 字节；行数 438；SHA-256 `6295ac6dddbbe86fdc85696f95ff7b5bca1f65021c51a2c2d92c116a703c249e`。

`binding` L41；`api_check` L49；`io_error` L54；`same_stat` L59；`capture_file` L77；`api_read_file` L141；`api_environment` L196；`api_validate` L221；`push_patch` L248；`apply_work` L254；`rollback_apply` L316；`api_apply` L329；`api_yaml` L364；`conf_push_factory` L371；`ws_conf_push_api` L416；`ws_conf_push_registered_api` L421；`ws_conf_registry_preload` L426

## src/conf/conf.h

大小 2494 字节；行数 46；SHA-256 `430fdef992df1a607bb6b3e992fdcf8589f650de8968e6703345c9c7c3639cda`。

## src/conf/hook_guard.inc

大小 840 字节；行数 23；SHA-256 `abcf0837a05ff42cfc4783efac6e3bf6eefe0cda79b22fb56cd7bbb79ef782d2`。

`conf_hook_pause` L14；`conf_hook_restore` L20

## src/conf/registry.inc

大小 22284 字节；行数 473；SHA-256 `44d2e36b0e3f94dfef1901a97e5ed03fa1c7d5ed769928a7c0251480a75fe955`。

`conf_clock_ms` L66；`conf_control_allocate` L71；`conf_control_hook` L90；`conf_control_call` L97；`conf_generation_destroy` L119；`conf_registry_sweep` L131；`ws_conf_registry_create` L139；`ws_conf_registry_destroy` L140；`conf_wire_dispose` L155；`conf_wire_destroy` L166；`ws_conf_registry_release_vm` L167；`conf_wire_close` L183；`conf_wire` L188；`conf_wire_account` L204；`conf_ticket_close` L212；`conf_ticket` L220；`conf_find_source` L230；`conf_source_path` L235；`conf_control_initialize` L257；`conf_control_capture` L271；`conf_control_materialize` L305；`registry_prepare` L323；`registry_check` L390；`registry_commit` L406；`registry_section` L436

## src/conf/yaml.c

大小 8142 字节；行数 199；SHA-256 `7b99d5114adb43d4f6e2bf71d5093e95980012ff9865da27b38e2c1073116d2c`。

`parser_close` L25；`parser_metatable` L39；`error_at` L47；`next_event` L53；`bytes_field` L70；`string_field` L80；`new_node` L85；`push_node` L99；`ws_conf_parse_yaml` L153

## src/conf/yaml.h

大小 485 字节；行数 13；SHA-256 `c6f4ca33f80a69fdf1f0c630e7aa700796bdcb8b8fca80eefe3d6ea25cb3b35e`。
