# log 实现文件与符号索引

基线 HEAD `9492372c896a1489b9218b21fe82fbe12fbb291b`；工作区文件哈希是本次同步捕获的实际字节。

符号为词法提取的定位辅助（含内部函数），不等同公开 API 或完整语义分析。完整接口契约见功能节点。

## src/log/log.c

大小 42818 字节；行数 1053；SHA-256 `996491f25dd267437b9b2a6adb37b2111626809129e74b6030b49646b6f2ae88`。

`io_error` L176；`pipe_signal_begin` L186；`pipe_signal_end` L203；`utf8_prefix` L229；`append_bytes` L243；`append_text` L265；`utf8_width` L269；`append_escaped` L283；`append_limited_string` L303；`node_limit` L317；`append_u64` L322；`render_value` L328；`binding` L408；`check_name` L415；`check_level` L425；`find_name` L434；`ensure_name` L440；`switched_on` L456；`enabled` L461；`selected_output` L467；`period_bucket` L472；`create_parent_directories` L479；`open_file` L502；`close_output` L540；`archive_path` L548；`prune_archives` L555；`rotate_file` L607；`write_output` L636；`console_mirror_needed` L698；`write_record` L705；`valid_token` L723；`valid_format` L743；`format_has_fields` L757；`append_global` L772；`thread_identity` L793；`coroutine_identity` L811；`render_format` L845；`raw_field` L891；`canonical_directory` L912；`canonical_filename` L954；`archive_overlap` L998；`conflicts` L1008；`same_file` L1022；`inode_conflicts` L1029；`flush_output` L1037

## src/log/log.h

大小 2448 字节；行数 53；SHA-256 `33eabd155917a4e0a973f5b60378018a63c2da01f97ad1f4b99efb28856c3aa4`。

## src/log/log_controls.inc

大小 57121 字节；行数 1190；SHA-256 `3c1fe603e8b238dd28d1209e400b53344bdded190a5a2bba4bf741f2bdf29c51`。

`monotonic_ms` L13；`sat_add` L19；`config_release` L23；`config_new` L35；`config_clone` L52；`guard_release` L74；`config_guard_gc` L83；`new_guard` L91；`config_merge` L104；`output_equal` L149；`prepare_output` L158；`prepare_config` L185；`strict_keys` L195；`boolean_value` L209；`integer_value` L214；`string_value` L221；`parse_output` L229；`parse_limits` L288；`parse_rate` L306；`parse_config` L329；`clear_sites` L415；`reset_rate_sites` L427；`commit_patch` L453；`parse_config_protected` L484；`ws_log_apply_config` L489；`push_count` L511；`push_output` L515；`push_config` L530；`push_config_protected` L578；`ws_log_push_config` L586；`ws_log_push_state` L604；`expire_mutes` L628；`muted` L637；`parse_mute` L650；`mute_rule` L674；`unmute_rule` L700；`push_mute` L713；`list_mutes` L726；`site_hash` L741；`summary_record` L749；`summary_site` L762；`tick_locked` L795；`ws_log_tick` L808；`ws_log_next_deadline` L816；`flood_filtered` L831；`render_record_protected` L881；`log_write` L920；`api_configure` L976；`api_get_config` L980；`api_status` L981；`api_mute` L982；`api_unmute` L983；`api_list_mutes` L984；`api_reset` L986；`api_set_simple` L996；`api_set_format` L1002；`api_set_level` L1006；`api_set_enabled` L1007；`clear_override` L1009；`api_set_name_field` L1026；`api_set_name_level` L1037；`api_set_name_enabled` L1038；`api_is_enabled` L1040；`api_set_limits` L1049；`api_get_limits` L1054；`api_set_output` L1066；`api_flush` L1081；`ws_log_create` L1104；`ws_log_destroy` L1117；`ws_log_push_api` L1126；`ws_log_control` L1155

## src/log/section_config.c

大小 6634 字节；行数 165；SHA-256 `e263689fdf98ec7e55dce79a55f35cf78e51d16a38d8ce4329bbe5fb8db8b743`。

`record_attempt` L29；`allocate` L39；`load_candidate` L49；`record_failure` L76；`ws_log_config_reload` L92；`ws_log_config_create` L137；`ws_log_config_destroy` L150；`ws_log_config_push_state` L154

## src/log/section_config.h

大小 1337 字节；行数 23；SHA-256 `d96d64e61c20050f8737c5651e1c182aab122ddfcee0ddf36c11c39204a2adfa`。
