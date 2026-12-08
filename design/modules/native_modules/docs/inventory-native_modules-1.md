# native_modules 实现文件与符号索引

基线 HEAD `9492372c896a1489b9218b21fe82fbe12fbb291b`；工作区文件哈希是本次同步捕获的实际字节。

符号为词法提取的定位辅助（含内部函数），不等同公开 API 或完整语义分析。完整接口契约见功能节点。

## modules/c/counter/module.c

大小 5974 字节；行数 125；SHA-256 `627c59d55b9b2cf6fa4dc52fd37d4d87629af6c10610f74b2f76d5bc32aa08d6`。

`release_wait` L10；`cancel_wait` L16；`resumed` L20；`initialized` L29；`initialize` L34；`add` L46；`get` L56；`echo` L60；`wait_value` L64；`forward` L76；`fail` L83；`create` L87；`destroy` L99；`ws_native_module_v1` L125

## modules/ws/counter/main.ws

大小 1064 字节；行数 39；SHA-256 `f317470340e7efb668b102e351be251d4cf85aa91bcfa9d5f66aed34181c9f2a`。

`T` L2；`Options` L4；`init` L9；`dispatch` L14

## modules/ws/counter/package.wd

大小 29 字节；行数 1；SHA-256 `90f731ab38deff198866269ded51c21dc0c4554d0cffc530b38f195e5e224134`。

## src/native/catalog.inc

大小 30361 字节；行数 698；SHA-256 `2d2afb1389d17c42f5a3c29510ba72078532f927b3fa8bc5902261ef3f376348`。

`native_regular` L8；`native_below` L12；`native_default_roots` L16；`configure_module_paths` L45；`native_resolve_config_library` L72；`SystemRole` L92；`system_builtin` L104；`system_validate_startup` L113；`system_definition` L127；`system_prepare_startup` L242；`system_start_modules` L297；`native_startup_task` L313；`native_load_cycle` L322；`native_load_continue` L345；`native_load_option_unknown` L365；`api_load_impl` L384；`load_error_code` L651；`load_logged_result` L669；`api_load` L690

## src/native/export.c

大小 14943 字节；行数 433；SHA-256 `88033957f993f2337dd4cc0f7f6d3b2a8434aa75d2943f5a32036923a9233039`。

`fail` L46；`io_fail` L50；`milliseconds` L55；`allocate` L60；`timeout` L76；`render` L82；`mkdir_parents` L108；`output_path` L136；`compare_file` L167；`existing` L205；`rename_exclusive` L273；`publish` L286；`usage` L358；`ws_native_main` L363

## src/native/export.h

大小 440 字节；行数 10；SHA-256 `db4f9e13ad47e9944872f52cba53cdedd99fdc50699ccee0cbf98afb5014d1ad`。

## src/native/generate.lua

大小 13177 字节；行数 190；SHA-256 `f9d39e3e9579ed2e86c0e14e2252d48702ab1982257c740df1f344de2e623a01`。

`normalized` L3；`quote` L20；`json_quote` L23；`json` L30；`comment` L41；`minimum` L42；`parse` L51；`one` L54；`key` L74；`include` L81；`ws_type` L85；`emit` L120

## src/native/library.c

大小 33095 字节；行数 830；SHA-256 `5e57420a8727b7536f4d8e65aeb662f89ad017f0183d39f4207ff50c52fc63a5`。

`TypeKind` L30；`TypeKind` L32；`fail` L53；`letter` L62；`digit` L63；`identifier` L64；`primitive` L80；`utf8` L87；`copy_text` L110；`record_index` L137；`space` L149；`new_type` L153；`parse_type` L169；`append_type` L252；`bounded_type` L287；`compile_type` L292；`clone_fields` L320；`free_fields` L355；`ws_native_library_release` L365；`hash_byte` L407；`hash_string` L411；`record_order` L418；`method_order` L421；`field_order` L424；`fingerprint` L427；`snapshot` L473；`ws_native_library_open` L547；`ws_native_library_path` L591；`ws_native_library_descriptor` L592；`ws_native_method_find` L595；`ws_native_contract_id` L602；`invalid_value` L612；`plain_table` L615；`codec_value` L629；`accepts_nil` L667；`typed_value` L670；`ws_native_validate_values` L747；`set_string` L785；`push_fields` L789；`ws_native_push_schema` L799

## src/native/library.h

大小 2063 字节；行数 35；SHA-256 `48785c47bafbe4337cf3e001043127622baf824a8f47e9bef5acea150cd7dfaf`。

## src/native/runtime_adapter.inc

大小 20825 字节；行数 529；SHA-256 `392b8b1fc83e1c1ca9b1bc9514659cf692926a1df62e6475d4b8017b0ef2d244`。

`native_stack` L26；`native_instance` L27；`native_identity` L30；`native_top` L33；`native_set_top` L36；`native_kind` L42；`native_get_integer` L62；`native_get_number` L68；`native_get_boolean` L74；`native_get_string` L79；`native_room` L85；`native_push_nil` L89；`native_push_integer` L93；`native_push_number` L97；`native_push_boolean` L103；`native_push_string` L107；`native_push_value` L113；`native_new_table` L120；`native_get_field` L124；`native_set_field` L134；`native_get_index` L145；`native_set_index` L152；`native_length` L160；`native_ref` L167；`native_push_ref` L171；`native_unref` L175；`native_error` L178；`native_callback` L182；`native_push_function` L194；`native_invocation_cancel` L203；`native_invocation_release` L211；`native_task_cleanup` L222；`native_drain_invocations` L233；`native_invocation_gc` L243；`native_create_guard` L253；`native_invoke_continue` L267；`native_invoke_reject` L290；`native_invoke_common` L296；`native_invoke` L395；`native_invoke_method` L400；`native_return_continue` L438；`native_dispatch` L450；`native_bootstrap` L479；`native_destroy_instance` L518

## src/native/ws_native.h

大小 6720 字节；行数 159；SHA-256 `7482516058cccf796465c516bf00bc64d4e74e7035a6067d682d1ad637101409`。

`WsNativeStatus` L33；`WsNativeValueKind` L35；`WsNativeValueKind` L68

## tools/build_framework_modules.py

大小 10704 字节；行数 209；SHA-256 `013abe4894f6f840ef791a975460c613796ba488283cf411645bf03251948f9e`。

`compile_counter` L19；`_shared_flags` L72；`_run_output` L81；`_mariadb_flags` L85；`_libvalkey_flags` L104；`_compile_native` L114；`build` L150；`main` L185
