# language_compiler 实现文件与符号索引

基线 HEAD `9492372c896a1489b9218b21fe82fbe12fbb291b`；工作区文件哈希是本次同步捕获的实际字节。

符号为词法提取的定位辅助（含内部函数），不等同公开 API 或完整语义分析。完整接口契约见功能节点。

## src/compiler/compiler.c

大小 59032 字节；行数 818；SHA-256 `35cc628a7754ba213cc9f5f9392e15558df8bf40d84499286a2f73417bb78d5b`。

`milliseconds` L49；`fail` L50；`path_join` L51；`within` L52；`utf8_path` L54；`safe_relative` L59；`blobs_free` L66；`blob_new` L67；`same_stat` L71；`read_blob` L79；`source_name` L98；`capture_directory` L99；`capture` L127；`allocate` L135；`timeout_hook` L140；`hash_api` L141；`scan_directives_operation` L146；`ws_compiler_scan_gen_directives` L161；`copy_lua_string` L174；`executable_name` L177；`canonical_test_name` L178；`test_name` L179；`gen_name` L180；`set_string` L181；`operation` L182；`mkdirs` L252；`write_bytes` L260；`matches_file` L266；`utf8_width` L273；`manifest_space` L284；`manifest_char` L287；`hex_digit` L290；`manifest_hex4` L293；`manifest_append` L298；`manifest_string` L302；`manifest_number` L334；`manifest_value` L343；`lowercase_digest` L360；`owned_manifest` L368；`verify_current_manifest` L390；`verify_generation` L396；`publish` L414；`json_string` L462；`print_failure` L471；`print_report` L476；`config_compile_operation` L480；`ws_compiler_loadfile` L516；`ws_compiler_print_version` L552；`integer_option` L557；`canonical_output` L558；`run_invocation` L577；`ws_compiler_prepare_source` L631；`ws_compiler_main` L648；`ws_compiler_build_project_report` L690；`ws_compiler_build_project` L707；`ws_compiler_admin_clear` L715；`admin_first_diagnostic` L721；`admin_compile_operation` L745；`ws_compiler_compile_admin` L784

## src/compiler/compiler.h

大小 4254 字节；行数 71；SHA-256 `59b8da7891186e55dd413550cd7a433e80d26317010a3ad95fbc61f9418f0131`。

## src/compiler/core_bootstrap.lua

大小 1718 字节；行数 39；SHA-256 `e1db71689a06b572fded1b2cf11c59c5a8a82e64ddf46d0b3cc31b678ae21c6a`。

`M` L5；`M.install` L5；`searcher` L9

## src/compiler/directives.lua

大小 4075 字节；行数 82；SHA-256 `05652f45c6193d82db3e35e8efd0c1a94426fd0a5b4218ee5b9ba5ee922cd039`。

`long_open` L5；`M` L14；`M.scan` L14

## src/compiler/driver.lua

大小 8328 字节；行数 153；SHA-256 `2384b520f9c45da27403bf54e2027731ad676d9781121d7b4795214afbe74d1f`。

`array` L4；`quote` L5；`json` L28；`sorted_keys` L45；`source_map_bytes` L48；`M` L75；`M.finalize` L75；`M` L132；`M.failure` L132；`M` L139；`M.report_json` L139；`M` L144；`M.report_text` L144

## src/compiler/frontend.lua

大小 48304 字节；行数 836；SHA-256 `c047c843883877cca8812d4907127c9cf1360bb773f845d677603f4ac7cd51a8`。

`semantic_version` L20；`identifiers` L22；`sorted_keys` L58；`copy` L65；`valid_path` L71；`dirname` L79；`basename` L81；`is_declaration` L82；`is_metadata` L83；`is_source` L84；`is_canonical_test` L85；`is_test` L86；`is_gen` L87；`output_path` L88；`line_count` L89；`package_declaration` L93；`space` L95；`char` L105；`word` L111；`name` L117；`module_path` L153；`literal_name` L161；`has_errors` L175；`capture_origins` L183；`origin` L184；`mapped_bindings` L194；`add` L201；`primitive_default` L245；`initialize_primitives` L258；`M` L284；`M.compile` L284；`diagnostic` L293；`finish` L302；`ownership` L384；`candidates` L466；`resolve` L475；`new_environment` L662；`check_in_environment` L686；`M` L824；`M.compile_admin` L824

## src/compiler/generator.lua

大小 31251 字节；行数 949；SHA-256 `398df03e3a2aa509777befd0f8d30ad2b4fe78f38f1f79be91ef1e40f1e12ff8`。

`lua_generator` L119；`lua_generator.generate` L119；`increment_indent` L124；`decrement_indent` L142；`add_string` L155；`add_child` L164；`concat_output` L197；`emit` L200；`flatten` L233；`print_record_def` L259；`emit_exactly` L302；`starts_with_longstring` L317；`drop_initial_indentation` L322；`add_block` L337；`after_function` L364

## tools/build_ws_compiler.py

大小 15964 字节；行数 267；SHA-256 `3cc4f1069e570d65b078a363ecdd25b3be1ab404ba9faac098a36e378f132657`。

`invalid` L17；`relative_name` L20；`verify_stdlib` L25；`content` L28；`verify` L36；`module_name` L114；`literal` L119；`atomic` L126；`lua_data` L139；`main` L152；`source_text` L206

## tools/embed_lua.py

大小 1822 字节；行数 50；SHA-256 `8e660283031b8fe6bc29f16eedbf56b38f1b134adebfed9a01ba1d59653456f8`。

`main` L10
