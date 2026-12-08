# testing 实现文件与符号索引

基线 HEAD `9492372c896a1489b9218b21fe82fbe12fbb291b`；工作区文件哈希是本次同步捕获的实际字节。

符号为词法提取的定位辅助（含内部函数），不等同公开 API 或完整语义分析。完整接口契约见功能节点。

## lualib/ws/test.lua

大小 20764 字节；行数 477；SHA-256 `c2cab12b336a056df63c7e301f1f8dc746f2f884c8662bda925c82ca381c1a7e`。

`argument` L16；`plain` L20；`text` L27；`positive` L33；`dense` L42；`render` L57；`add` L60；`context` L99；`message` L105；`record` L111；`assertion` L118；`Context` L128；`Context:fail` L128；`Context` L132；`Context:eq` L132；`deep_equal` L141；`Context` L170；`Context:deep_eq` L170；`Context` L180；`Context:truthy` L180；`Context` L186；`Context:raises` L186；`Context` L200；`Context:skip` L200；`Context` L209；`Context:defer` L209；`Context` L217；`Context:eventually` L217；`Context` L242；`Context:mock_import` L242；`Context` L248；`Context:write_file` L248；`descriptor` L254；`M` L277；`M.case` L277；`M` L279；`M.bench` L279；`M` L280；`M.suite` L280；`M` L308；`M._collect` L308；`invoke` L331；`micro_run` L341；`rpc_run` L368；`benchmark` L416；`M` L436；`M._run` L436

## src/testing/loader.c

大小 139 字节；行数 3；SHA-256 `393c85afc4f2465cbbfe049f17e747bb612b1c86db0c95da32f89f141e46c1e0`。

## src/testing/loader_names.inc

大小 1813 字节；行数 30；SHA-256 `141d729c7a0027d4bce9f762d07a3360b4b99548ce7c7164906a5efb9d9708c0`。

## src/testing/runner.c

大小 70202 字节；行数 1272；SHA-256 `163cc77c506891d36ceacc45f3c464e95a06d1dacc93b1981eaecf2a9726a3b2`。

`monotonic_ms` L72；`reserve` L78；`append` L91；`write_all` L98；`send_frame` L109；`child_phase` L115；`set_string` L122；`set_integer` L127；`string_field` L132；`number_field` L141；`relative_path` L154；`path_join` L167；`resolve_path` L172；`directory_of` L179；`clone_data` L185；`hash_bytes` L195；`hash_key_order` L200；`hash_value` L209；`set_hash` L247；`load_table` L254；`dense_array` L265；`add_fixture_files` L279；`discovery_error` L321；`discovery_join` L324；`path_prefix` L327；`discovery_selected` L330；`discover_directory` L336；`source_order` L374；`add_build_entry` L375；`prepare_discovery` L384；`prepare_plan` L456；`decode_payload` L609；`invoke_runtime` L614；`send_result` L621；`error_result` L632；`make_directories` L636；`prepare_case_files` L653；`remove_tree` L676；`nonblocking` L692；`phase_order` L697；`consume_control` L704；`run_child` L738；`destroy_child` L842；`parse_positive` L847；`usage` L854；`parse_options` L862；`add_child_result` L896；`status_success` L993；`environment_file_fingerprint` L998；`add_environment` L1028；`tag_case_result` L1107；`new_spec_instance` L1126；`ws_testing_main` L1142

## src/testing/runtime.c

大小 584 字节；行数 18；SHA-256 `cf3d53ed523dff6b09073b97b2981f60a882570fdb6c91a8cb6ff6796f2a361a`。

## src/testing/runtime_api.inc

大小 7340 字节；行数 179；SHA-256 `bc7a15fc8b4c9fd93eedfad0b074cf858dfb3ba97eeca09c22ef98d63486a330`。

`test_binding` L2；`test_native_phase` L10；`test_native_mark` L29；`test_native_now` L50；`test_native_remaining` L56；`test_native_mock` L64；`test_native_micro_begin` L75；`test_native_micro_end` L82；`test_native_no_yield` L87；`test_relative_path` L97；`test_native_write` L110；`push_test_api` L154

## src/testing/runtime_execute.inc

大小 14606 字节；行数 300；SHA-256 `4709988a1bf26dfd048c8e62fd14ced8b77914c358c010967bfe7bbcdf4cc24c`。

`test_budget` L2；`test_spec_string` L17；`test_phase` L26；`test_iteration` L31；`test_fixture` L47；`test_collect_entry` L69；`test_execute_inner` L78；`test_decode_result` L237；`ws_runtime_test_execute` L241

## src/testing/runtime_types.inc

大小 2451 字节；行数 62；SHA-256 `95f52cb281506b84de4d37b5a4f062482e6d01bb27bf6d8d48cd8ef8e144375c`。

`test_error` L21；`clock_ns` L29；`test_warning` L35

## src/testing/testing.h

大小 795 字节；行数 22；SHA-256 `fc03fee0a5a180a197932ce3e849bbc1ddbe24621aa1cc4f40f9b4cff76128ab`。
