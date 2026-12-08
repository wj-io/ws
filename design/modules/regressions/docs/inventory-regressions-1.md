# regressions 实现文件与符号索引

基线 HEAD `9492372c896a1489b9218b21fe82fbe12fbb291b`；工作区文件哈希是本次同步捕获的实际字节。

符号为词法提取的定位辅助（含内部函数），不等同公开 API 或完整语义分析。完整接口契约见功能节点。

## tests/build_paths.py

大小 519 字节；行数 12；SHA-256 `a9243276d2caa85a025dbd35153dbb81dd9cb5286b6b6e040ecbda2ce63cdbea`。

## tests/fixture_extension.c

大小 2098 字节；行数 68；SHA-256 `5d79448abbead513122bf4d140f194a2dbeeee802d00ba448fb0f8c159eb6343`。

`add` L19；`ws_extension_entry_v1` L65；`fixture_nonentry` L67

## tests/fixtures/wcp_peer.go

大小 1355 字节；行数 55；SHA-256 `3d1fc4f6aabf5eea5997531bdd028ad75e8e1edb687c19f57727ce9c80cc7eb8`。

## tests/hot_model_README.md

大小 5202 字节；行数 62；SHA-256 `624dc567f06f9430286133a8731d758b85a2dab8256339d9268314c81e99602f`。

## tests/test_admin_compiler.c

大小 9042 字节；行数 113；SHA-256 `870e912e030d2b91cf097c9e291d434ad5bdac4bb56fb07d81ca8e31418256a5`。

`write_file` L15；`fixture_native` L19；`fixture_library` L22；`fixture_contains` L25；`compile_error` L26；`main` L33

## tests/test_admin_runtime.py

大小 18742 字节；行数 381；SHA-256 `92e2ecef3cfd3e29331fff095fbccc5d6ae609e2ad40c7e1768eb19c2f4de6a8`。

`literal` L18；`run_case` L25；`success` L81；`test_default_stats_and_exact_authorization` L87；`test_target_vm_output_private_imports_and_retained_closure` L114；`test_errors_and_catch_loops_are_bounded` L138；`test_shared_render_budget_and_rooted_files` L160；`test_echo_print_is_opt_in_safe_and_stops_with_retained_closure` L175；`test_echo_print_uses_capture_budget_and_file_execution` L196；`test_echo_print_closed_and_full_stdout_do_not_fail_or_block_script` L208；`test_expected_incarnation_rejects_before_any_script_execution` L237；`test_nested_if_elseif_and_branch_local_arity_cannot_be_disabled` L247；`test_raw_render_and_file_types_do_not_invoke_or_block` L270；`setup` L273；`test_stop_cancels_waiting_script` L291；`test_native_module_vm_has_builtins_without_business_source_capture` L299；`test_external_string_allocator_outlives_request_and_restores_vm_allocator` L313；`test_restart_releases_old_vm_script_attachment_budget` L328；`test_native_job_ledger_survives_permanent_allocator_failures` L349

## tests/test_build_all.py

大小 19078 字节；行数 356；SHA-256 `83fb4709313dd97ee326be32762a4e7878dd3b12351613689c1d6bac58f5aa8c`。

`setUp` L26；`plan` L33；`test_default_plan_separates_native_macos_and_real_linux_container` L38；`test_linux_arch_all_builds_both_real_container_platforms` L53；`test_target_only_modes_and_unsupported_macos_on_linux_are_explicit` L62；`test_recursive_make_and_generic_flags_do_not_cross_target_boundaries` L74；`test_recipe_changes_invalidate_cached_image_without_randomizing_tag` L90；`test_invalid_configuration_is_rejected_before_execution` L98；`fake_commands` L104；`run` L108；`execute_fake` L127；`test_cached_container_image_builds_offline_and_preserves_uid_mapping` L134；`test_missing_image_bootstraps_before_any_native_build` L150；`test_rootful_podman_preserves_uid_without_unsupported_keep_id` L160；`test_unknown_podman_security_and_docker_never_assume_keep_id` L170；`test_unavailable_engine_does_not_fall_back_or_build_macos_only` L183；`test_wrong_container_architecture_fails_before_native_builds` L193；`test_linux_failure_cannot_report_partial_all_build_as_success` L200；`write_artifacts` L207；`test_artifact_identity_checks_cpu_format_and_platform_stamp` L222；`test_plan_cli_returns_json_without_probing_engine` L243；`setUp` L259；`make` L275；`invocation` L295；`test_all_macos_and_linux_forward_defaults_to_the_requested_target` L299；`test_command_line_selectors_are_forwarded_without_shell_word_splitting` L307；`test_environment_selectors_can_be_overridden_on_the_command_line` L313；`test_build_overrides_are_rejected_before_the_orchestrator_runs` L319；`test_undefined_target_compiler_variables_are_absent_not_empty` L330；`test_only_explicit_target_compiler_variables_are_exported_verbatim` L334；`test_ordinary_make_defaults_to_complete_local_build_without_running_it` L343

## tests/test_build_paths.py

大小 10012 字节；行数 157；SHA-256 `abedcd1533e4a92ae1f77b2e6deba7c5269d75af56cab485e63b3bb1561acae4`。

`test_host_aliases_and_other_safe_architectures` L18；`test_os_and_arch_defaults_never_share_a_directory` L28；`test_explicit_environment_is_exact_without_appending_host` L41；`test_stamp_is_stable_and_rejects_other_platform_without_deletion` L51；`test_unstamped_natives_and_stamp_symlinks_are_not_adopted` L65；`test_concurrent_same_platform_claims_preserve_one_complete_stamp` L81；`claim` L85；`test_make_prints_match_helper_and_explicit_build` L92；`test_linux_native_link_plan_uses_so_without_executing_compilers` L102；`test_make_rejects_cross_selectors_and_empty_build` L120；`test_make_platform_guard_blocks_native_objects_before_compilation` L130；`test_cli_ensure_uses_the_same_stamp_contract` L147

## tests/test_bytebuf.c

大小 11978 字节；行数 297；SHA-256 `ef76507df2c24c4b08aaeb0ea019cf358dcb5b30081ef96846e71609d5f226ac`。

`fault_alloc` L13；`run` L30；`state` L36；`push_borrowed` L45；`push_pin_borrowed` L49；`native_lifetimes` L53；`lua_contract` L120；`budgets_reservations_and_faults` L164；`lua_fault` L230；`lua_oom_guards` L245；`main` L289

## tests/test_clean.py

大小 16547 字节；行数 325；SHA-256 `5d269b56ab8c91e729804aeb13f856b2da0afd7be75e2864ab787df161f67c85`。

`load_cleaner` L17；`setUpClass` L28；`setUp` L30；`file` L35；`cache` L41；`test_full_clean_removes_all_platforms_legacy_and_standalone_builds` L50；`test_only_exact_owned_ws_cache_markers_are_removed` L69；`test_scan_prunes_private_vendor_dependency_and_unknown_hidden_trees` L87；`test_restart_cache_requires_the_original_project_marker` L93；`test_empty_restart_container_is_pruned_after_owned_cache_removal` L112；`test_build_leaf_symlinks_are_unlinked_without_touching_targets` L120；`test_internal_links_and_source_directory_aliases_are_never_followed` L131；`test_clib_library_directory_symlink_is_not_a_cleanup_root` L145；`test_invalid_build_root_fails_before_deleting_other_planned_outputs` L154；`test_pycache_only_removes_pyc_and_prunes_empty_directories` L162；`test_clean_build_is_precise_and_idempotent` L173；`test_clean_build_rejects_escape_source_roots_and_link_ancestors` L183；`test_real_io_failure_is_propagated_instead_of_reported_as_success` L195；`setUp` L206；`file` L220；`make` L226；`seed` L241；`assert_sources_preserved` L250；`assert_other_outputs_preserved` L255；`test_default_make_clean_removes_all_platform_and_clib_outputs` L261；`test_command_line_build_cleans_only_the_selected_directory` L269；`test_environment_build_cleans_only_the_selected_directory` L276；`test_clean_current_keeps_other_platforms_clib_and_source_caches` L283；`test_clean_all_ignores_an_explicit_build_selection` L292；`test_pure_clean_does_not_parse_broken_compiler_dependency_files` L302；`test_build_paths_with_spaces_and_apostrophes_are_shell_quoted` L310

## tests/test_codec_buffers.c

大小 3891 字节；行数 94；SHA-256 `96e3e671ad7586120e020da6afcd9d5450d9bd257346e945d888848e727e0ba0`。

`state` L10；`decode` L19；`protected_decode` L22；`script` L27；`main` L35

## tests/test_compiler.py

大小 54179 字节；行数 951；SHA-256 `4f4469888eb3c508b9442ab446119b3f3601299bec2e1567e107af916339f2d7`。

`read_source_map` L24；`setUp` L51；`tearDown` L58；`write` L61；`compile` L67；`accepted` L89；`rejected` L94；`basic` L104；`manifest` L107；`test_example_compiles_and_runs_real_multivm_rpc_and_language_features` L110；`test_source_map_preserves_captured_ws_and_tracks_erasure_and_loop_bindings` L130；`sample` L133；`test_trusted_ws_configuration_keeps_stdlib_and_runtime_import_guards` L171；`init` L174；`test_manifest_hashes_and_reproducible_generations` L203；`test_ws_defaults_execute_without_changing_explicit_nil_or_lua_return_adjustment` L254；`Count` L257；`Amount` L258；`Label` L259；`Enabled` L260；`State` L261；`Phase` L264；`values` L272；`test_current_atomic_switch_and_failed_build_preserves_old_generation` L334；`observe` L343；`test_whole_dependency_error_never_publishes_or_executes_sources` L375；`test_framework_and_sdk_rejections` L384；`test_private_import_type_import_and_public_reverse_import` L403；`test_production_test_rejection_and_test_profile_preserves_names` L418；`test_declarations_can_be_checked_but_are_not_runtime_implementations` L433；`test_package_metadata_check_migration_and_non_executable_roles` L444；`test_test_import_privileges_follow_original_caller_and_terminal_role` L464；`test_gen_compilation_is_strict_explicit_and_never_a_server_entry` L485；`test_legacy_declaration_extension_requires_migration_without_publishing` L512；`test_wd_test_declarations_obey_production_boundary_and_never_emit_lua` L535；`test_generated_files_and_foreign_output_are_never_silently_overwritten` L556；`test_generation_inventory_and_current_link_tampering_are_rejected` L575；`test_hash_shaped_foreign_generation_and_invalid_current_manifests_are_rejected` L593；`test_output_root_and_source_symlinks_are_rejected` L642；`test_entry_escape_and_output_ancestors_are_rejected` L661；`test_output_inside_project_is_excluded_from_future_snapshots` L676；`test_node_modules_does_not_enter_source_capture_or_build_identity` L686；`test_empty_and_invalid_cli_inputs_have_valid_json` L708；`test_utf8_diagnostics_preserve_file_and_byte_columns` L720；`test_native_failure_json_replaces_invalid_utf8_bytes` L731；`test_current_manifest_accepts_valid_utf8_and_escaped_project_roots` L749；`test_non_utf8_path_arguments_fail_before_creating_output` L762；`test_existing_non_utf8_project_source_and_output_paths_are_rejected` L780；`reject` L799；`test_binary_string_contents_do_not_require_utf8` L822；`test_gen_directives_are_lexical_comments_and_maps_keep_original_bytes` L829；`test_script_compilation_synthesizes_metadata_without_changing_sources` L855；`test_script_profile_keeps_role_type_and_native_api_boundaries` L871；`test_script_default_output_and_exclusive_flags` L888；`test_compiler_memory_and_time_quotas_preserve_existing_current` L898；`test_source_file_and_total_snapshot_limits` L912；`test_source_file_count_and_nonregular_file_limits` L924；`main` L935

## tests/test_compiler_core.py

大小 16268 字节；行数 294；SHA-256 `6b3a20a9d163543e6ca490f4ce1bbf0c10d6f11900e765dcad0d9898e7603eb6`。

`setUp` L21；`builder` L38；`origin` L44；`save_origin` L47；`identity` L50；`update_fixture_sdk_release` L53；`test_fork_verifies_and_bundle_compiles_with_only_preloaded_modules` L67；`test_changing_release_updates_bundle_header_and_identity_without_core_version_change` L108；`test_sdk_release_is_required_but_provenance_verification_needs_no_sdk` L134；`test_direct_frontend_uses_its_source_release_from_another_working_directory` L146；`test_catalog_and_leading_newline_sdk_literals_roundtrip_without_running_libraries` L169；`test_mutable_core_source_changes_build_identity_without_rewriting_provenance` L208；`test_missing_unlisted_and_symlink_sources_are_rejected` L231；`test_authored_core_modules_need_an_explicit_inventory_entry` L245；`test_namespace_regressions_cannot_reintroduce_external_fallbacks` L258；`test_schema_historical_hash_and_required_license_are_validated` L263；`test_missing_ws_core_never_uses_an_external_tree` L280

## tests/test_compiler_frontend.lua

大小 35677 字节；行数 599；SHA-256 `9fe1bbaa7e6c72709572dba0992a7d55d7b70a88eaa98ad1b6753b538381bf73`。

`run` L28；`project` L49；`execute` L54；`first` L75；`Item` L194；`Amount` L199；`Count` L200；`CountAgain` L201；`Text` L202；`Flag` L203；`Count` L207；`Item` L215；`Handle` L216；`Mode` L217；`missing` L229；`reset` L243；`echo` L253；`empty` L257；`Item` L261；`pair` L268；`Resource` L284；`Types` L301；`Amount` L302；`Types` L308；`Item` L309；`Item` L316；`sample` L358；`config` L392；`admin` L560

## tests/test_conf.py

大小 18155 字节；行数 425；SHA-256 `787e38b5081cfbed73c4189ee8b2eb744a3df28a4fec659180cdf8a673d3db8d`。

`fixture` L21；`run_code` L46；`success` L51；`test_reference_syntax_sections_types_arrays_and_durations` L55；`test_expansion_priority_local_env_and_cfg_override` L98；`test_invalid_input_required_defaults_and_validation` L119；`test_file_paths_values_copies_shared_snapshot_and_close` L146；`test_publisher_authority_and_cas_preserve_previous_shared_data` L180；`test_validation_cannot_yield_and_limits_reject_excess` L200；`test_configuration_construction_and_variable_maps_are_bounded` L220；`test_shared_budget_failure_keeps_local_and_shared_configuration` L236；`test_only_configured_publisher_can_publish` L258；`test_loading_and_nonregular_file_guards` L280；`test_long_interval_watcher_unwatch_exits_promptly` L293；`test_watcher_allows_module_stop_drain_and_vm_restart` L309；`wait_marker` L347；`test_watch_reload_atomic_replace_error_retention_and_recovery` L362

## tests/test_conf_load.py

大小 18630 字节；行数 441；SHA-256 `62c4357c43fe67ced91cfd59287d9162d88863e46274e56b17d7ce4bd78347ce`。

`run_code` L21；`success` L29；`test_user_dotted_path_without_header_updates_existing_object` L33；`test_ini_object_defaults_infer_types_and_named_sections` L49；`test_array_replacement_preserves_identity_and_removes_old_tail` L68；`test_failed_sections_or_conversion_leave_every_object_unchanged` L89；`test_bad_binding_arguments_return_false_and_keep_defaults` L110；`rejected` L117；`test_yaml_native_nested_data_scalars_and_named_section` L139；`test_yaml_explicit_conf_dotted_keys_and_case_insensitive_extension` L171；`test_yaml_env_is_processed_before_later_key_and_value_expansion` L186；`test_yaml_null_clears_map_field_and_empty_sequence_clears_array` L200；`test_yaml_rejections_are_atomic` L217；`test_yaml_backward_aliases_are_copied_and_standard_tags_preserved` L250；`test_yaml_explicit_tag_is_validated_before_default_string_coercion` L266；`test_legacy_ini_strings_and_explicit_yaml_parse_format` L286；`wait_marker` L303；`test_failed_shared_reload_rolls_back_bound_objects_and_new_keys` L318；`test_yaml_watch_updates_bound_objects_and_restores_initial_defaults` L373

## tests/test_conf_native.c

大小 26374 字节；行数 525；SHA-256 `bb92b20cf9937bafc21487abfe8e83eea4630742333cb8c44b3fb9a30d55e325`。

`guard` L22；`nothing` L23；`module_self` L24；`failing_allocator` L26；`run` L37；`fd_count` L46；`new_state` L53；`path_join` L75；`write_config` L80；`expose_private_helpers` L93；`test_object_transaction` L110；`test_transaction_allocation_failures` L129；`test_yaml_allocation_failures` L162；`test_load_allocation_failures` L181；`test_guards_and_file_boundaries` L228；`test_reload_and_shared_atomicity` L261；`test_allocation_failures` L297；`registered_state` L334；`section_file` L345；`test_process_sections` L351；`test_process_section_allocation_failures` L386；`transaction_count_hook` L409；`test_transaction_hook_countdown` L414；`test_transaction_hook_atomicity` L431；`test_registered_reload_allocation_failures` L450；`main` L497

## tests/test_conf_sections.py

大小 18718 字节；行数 390；SHA-256 `71daf092aeea45d01236533283b11fac08e1bd51bd38bd62ed71b71637af7aaf`。

`lua` L20；`run_runtime` L34；`collect` L70；`test_cross_vm_ini_defaults_and_unbound_sections_use_original_source` L111；`test_yaml_quotes_tags_null_arrays_and_aliases_survive_retention` L150；`test_env_is_private_and_expansion_is_frozen_without_rereading_source` L179；`test_whole_section_override_delete_fallback_and_publisher_lifetime` L209；`test_failed_load_and_reload_keep_objects_shared_and_global_source_atomic` L242；`test_noop_and_stale_watcher_cannot_steal_section_priority` L273；`test_bad_default_objects_fail_without_mutating_them` L299；`rejected` L305；`test_large_files_keep_caller_limits_when_retaining_and_reloading_sections` L322；`test_runtime_conf_files_and_cli_conf_are_preloaded_before_first_init` L369

## tests/test_db_native.py

大小 33565 字节；行数 682；SHA-256 `41ba781ad292f47b3c6d2f52462cee492d696b8d252749492ecbc3256bd3a800`。

`Startup` L20；`free_port` L163；`le` L169；`packet` L173；`lenenc` L177；`lenenc_string` L187；`ok_packet` L191；`__init__` L198；`_loop` L206；`_packet` L216；`_handle` L232；`_query` L262；`close` L293；`__init__` L302；`_loop` L315；`_line` L325；`_command` L333；`_bulk` L349；`_array` L353；`_integer` L357；`_reply` L359；`_handle` L496；`close` L519；`__init__` L528；`lines_until` L554；`close` L565；`test_mysql_and_redis_modules` L579；`main` L666

## tests/test_debug_signal.c

大小 2600 字节；行数 52；SHA-256 `8c1d5d90d85d30cc38b0746caabcdff3936a42906d5f7166f5ad91f40f14d87d`。

`main` L9

## tests/test_debugger.py

大小 19949 字节；行数 399；SHA-256 `776365575af021f376be930ad749d235d5def46fe2701c387295ed9628c79513`。

`helper` L24；`run` L28；`__init__` L40；`line` L47；`receive` L56；`request` L73；`event` L90；`configure` L100；`server` L118；`stopped` L167；`test_breakpoint_inspection_capture_and_steps` L172；`test_sleeping_pause_freezes_logical_deadline` L212；`test_embedded_ws_and_lua_sources_use_reference_without_project_path` L239；`test_nested_ordinary_coroutine_and_rejected_breakpoint_transaction` L282；`test_disconnect_and_peer_loss_resume` L313；`test_breakpoint_failure_preserves_all_sources` L326；`test_oversized_protocol_header_detaches_before_business_load` L349；`test_coroutines_and_multiple_processes_are_independent` L356；`test_cli_rejects_missing_and_insecure_listener` L375

## tests/test_examples.py

大小 3829 字节；行数 74；SHA-256 `68e0f512dfeb6484626b043fbdc5f70c2575919db6f52740006f14ffca851c36`。

`run` L14；`live` L22；`main` L42

## tests/test_extension.c

大小 3985 字节；行数 56；SHA-256 `c481dfa71ece75be21e9cf3e2eae05f65f57a65667835380c87d41e5df4f99a3`。

`rejected` L15；`initialize` L19；`main` L22

## tests/test_faults.py

大小 7119 字节；行数 133；SHA-256 `2ebed850f4613907020fea4d5e0d7c71f941fd1ebef849c684395ffeb6e20ea7`。

`fixture` L17；`run_ws` L25；`test_error_trace_has_source_and_runtime_boundary` L29；`test_close_errors_are_reported_without_process_signal` L36；`test_caught_nonstring_and_nan_errors_are_not_new_close_errors` L41；`test_gc_errors_are_reported_but_ordinary_warning_is_not_failure` L53；`test_native_fatal_signal_records_and_preserves_signal_exit` L61；`test_all_runtime_lua_growth_allocation_boundaries` L78；`test_network_result_adoption_and_buffer_growth_allocation_boundaries` L87；`test_native_module_loading_rpc_and_continuation_allocation_boundaries` L110

## tests/test_framework_extension_deployment.py

大小 2557 字节；行数 58；SHA-256 `3fa2f17b63ab4805f13b7428f3c8c15b4a43d69d2c1995b428d6df43d362cd8d`。

`main` L9；`run` L29

## tests/test_framework_extensions.py

大小 14370 字节；行数 237；SHA-256 `37e8699fa5819f3ae104d8ade70839ce82ddd1403de7897e44fc4b99436f3fde`。

`elf_library` L25；`setUp` L35；`tearDown` L58；`write_manifest` L61；`generated` L64；`test_only_implemented_host_adapters_grant_ws_value_bindings` L70；`test_pure_capability_provider_does_not_create_a_lua_factory` L86；`test_sdk_provenance_reuses_declarations_and_keeps_api_count` L98；`test_release_lock_uses_binary_platform_and_current_sdk_bytes` L115；`test_stale_sdk_or_modified_release_is_preserved` L138；`test_unknown_files_symlinks_and_failed_replacement_do_not_erase_release` L153；`fail_final` L169；`test_vsix_contains_provider_wd_metadata_and_no_native_payload` L176；`test_executable_or_unknown_binary_is_not_packaged_as_provider` L188；`test_frontend_uses_trusted_bindings_and_cannot_invent_factories` L200

## tests/test_generation.py

大小 19844 字节；行数 351；SHA-256 `76e9829d99ec8ef194ffaddd4ce6a294eeb40b391beea4376e4906eb140f3cd1`。

`setUp` L23；`tearDown` L26；`write` L29；`package` L34；`gen` L37；`test_discovery_order_filters_and_list_do_not_execute` L47；`test_check_then_execute_io_arguments_package_cwd_and_environment` L62；`test_private_public_display_name_does_not_change_scope_or_worker_environment` L89；`test_all_selected_tools_compile_before_any_execution` L105；`test_runtime_error_stops_later_generators_and_preserves_prior_writes` L114；`test_tool_profile_rejects_process_dynamic_loading_and_business_apis` L124；`test_helpers_are_captured_with_normal_package_permissions` L133；`test_timeout_memory_and_output_limits` L144；`test_build_does_not_run_or_publish_tools_and_production_rejects_tool_entry` L167；`test_selectors_and_generator_symlinks_are_not_followed` L180；`test_concurrent_metadata_changes_never_execute_with_a_mixed_owner_plan` L188；`change_metadata` L193；`test_interrupt_reaps_worker_and_stops_remaining_tools` L223；`test_directive_arguments_environment_cwd_and_no_implicit_shell` L243；`test_scanner_ignores_pseudo_directives_and_old_slash_spelling` L264；`test_all_directive_syntax_is_validated_before_any_execution` L285；`test_directive_nonzero_exit_is_failure_not_a_lua_heap_limit` L295；`test_external_timeout_and_output_are_supervised` L306；`test_self_directive_and_explicit_run_target_suppress_legacy_auto_only` L318；`test_directive_discovery_limits_and_test_source_comments` L338

## tests/test_hot_model.lua

大小 16045 字节；行数 372；SHA-256 `3be216a43bb8596629514971299d3b3e1b665af0dce4d8958532c79be4ed4f09`。

`check` L4；`rejects` L11；`publish` L17；`resume` L23；`versions` L29；`increment` L203

## tests/test_http_debug.py

大小 52002 字节；行数 840；SHA-256 `a5b25fcf0592f65439838f9175c78b913b43551af2e1cabcf388f074e3c55f48`。

`lua` L24；`setUp` L38；`start` L44；`profile_hotspot` L73；`limit_regular_files` L116；`collect` L122；`wait_for_listener` L136；`stop` L151；`request` L158；`api` L169；`test_profile_deadline_samples_exact_vm_and_uninstalls_idle_hooks` L173；`probe` L176；`test_profile_function_metrics_can_be_disabled_and_option_is_strict` L237；`test_profile_rejection_logs_only_safe_operation_metadata` L254；`test_profile_deadline_unhooks_cpu_bound_lua_before_task_returns` L266；`test_profile_empty_waiting_vm_and_get_security_do_not_start_collection` L278；`test_profile_stops_on_target_restart_and_preserves_security_checks` L289；`wait_for_terminal` L304；`route_http_errors` L312；`http_errors` L320；`unused_port` L325；`execute_in_app` L329；`assert_client_limit` L335；`restart_debug` L353；`test_configless_cli_aliases_use_one_debug_vm` L362；`test_embedded_assets_version_and_default_stats` L370；`test_auth_host_origin_and_simple_request_blocked` L386；`test_yaml_section_overrides_load_args_and_keeps_http_security_checks` L397；`test_ini_load_publishes_unbound_http_section_without_explicit_args` L420；`test_missing_http_section_keeps_args_and_default_host` L434；`assert_invalid_section` L442；`test_invalid_cached_type_is_rejected_before_http_bind` L449；`test_unknown_cached_option_is_rejected_before_http_bind` L452；`test_cached_non_loopback_host_requires_a_secure_token_before_bind` L455；`test_invalid_cached_allowed_hosts_are_rejected_before_http_bind` L458；`test_conf_reload_waits_for_restart_and_deleted_section_restores_original_args` L461；`test_cli_conf_preloads_http_section_before_configless_mod_start` L499；`test_runtime_conf_files_preload_http_section_before_mod_start` L506；`test_stats_logs_load_lifecycle_and_ws_exec` L514；`test_print_is_captured_and_echoed_to_running_terminal` L536；`test_require_only_script_succeeds_without_output_in_the_debug_vm` L557；`test_snapshot_execution_supports_system_native_and_multiple_instances` L575；`execute` L585；`test_expected_incarnation_prevents_executing_in_another_vm_generation` L599；`test_http_failures_are_logged_with_safe_metadata_without_request_secrets` L611；`test_http_observed_lifecycle_errors_are_deduplicated_without_raw_causes` L657；`test_http_logger_failure_preserves_the_response_and_server` L688；`test_http_module_load_accepts_telnet_alias_without_reinitializing` L703；`test_spoofed_mq_request_is_denied_without_extra_transport_vm` L719；`test_json_object_validation_and_uncertain_oversized_response` L730；`register_debug_tools` L741；`test_debug_tools_shared_callback_arguments_confirmation_and_yield` L764；`test_debug_tools_errors_budgets_privacy_and_stale_generation` L784；`test_debug_tools_unregister_and_restart_remove_old_directory` L804；`test_start_named_multiple_returns_actual_instance` L822

## tests/test_http_library.py

大小 8731 字节；行数 178；SHA-256 `98b28b92bb96f072584ad60f4e6cf45bcdf284433eafa792803c3e29411db81b`。

`H` L27；`T` L28；`handle` L35；`setUp` L67；`collect` L101；`stop` L106；`connect` L117；`request` L122；`test_callbacks_share_business_vm_private_require_and_can_yield` L127；`test_bytebuf_borrow_transfer_and_invalid_header_cleanup` L133；`test_close_is_idempotent_closes_clients_and_keeps_other_listener_alive` L154

## tests/test_http_parser.py

大小 5393 字节；行数 108；SHA-256 `39c7d8abbd09beb07f2b961af4c5ce9b8216cf2ea5e75afe285da8a8a66fc538`。

`head` L18；`main` L65

## tests/test_http_server.py

大小 18016 字节；行数 373；SHA-256 `b4ce30dfa35148a6995c5960f8c4d68bc3a82823464043c0d47c537cafb9debe`。

`lua` L22；`__init__` L37；`close` L41；`send` L44；`response` L47；`setUp` L72；`start` L78；`collect` L147；`stop` L152；`connect` L163；`request` L168；`test_fragmented_request_duplicate_headers_and_pipeline` L173；`test_chunked_extensions_trailers_and_continue` L187；`test_ambiguous_framing_invalid_syntax_and_host_close` L197；`test_head_and_no_body_status_keep_pipeline_synchronized` L223；`test_body_chunk_trailer_header_limits_and_recovery` L237；`test_header_and_body_deadlines_do_not_reset_on_each_byte` L255；`test_handler_errors_timeout_invalid_response_and_connection_reset` L272；`test_routes_http10_max_requests_and_default_empty_routes` L286；`test_empty_router` L300；`test_owner_stop_closes_idle_connection_and_listener` L304；`test_owner_restart_reloads_owned_adapter_on_the_same_port` L316；`test_same_owner_same_generation_listeners_do_not_retire_each_other` L343；`test_max_clients_and_idle_timeout_release_capacity` L353

## tests/test_install_deployment.py

大小 5741 字节；行数 128；SHA-256 `9dde8e73917161ea17b9e8904c43198187dd5484abe8cab050c1d16b174be5c0`。

`main` L18；`run` L60；`T` L82

## tests/test_install_ws.py

大小 20803 字节；行数 373；SHA-256 `b4860d7d60c26147336b62729acd71a6ffa30386ba9ed9630e162956eba52984`。

`native` L20；`setUp` L35；`write` L77；`install` L81；`upgrade` L84；`set_version` L90；`test_runtime_is_self_contained_and_same_install_is_idempotent` L103；`test_upgrade_keeps_old_release_and_switches_one_current_link` L130；`test_full_versions_have_readable_names_and_new_versions_keep_the_previous_alias` L144；`test_legacy_real_release_directories_are_migrated_without_modification` L157；`test_same_version_activation_failure_restores_its_previous_alias` L182；`validate` L188；`test_unknown_real_version_entries_and_malformed_aliases_are_not_overwritten` L199；`test_link_updates_refuse_to_overwrite_ordinary_files` L227；`test_unknown_entry_or_install_directory_is_never_overwritten` L234；`test_missing_stale_wrong_platform_or_corrupt_inputs_preserve_active_runtime` L246；`test_source_mutation_and_escaping_generation_links_are_rejected_before_publish` L264；`test_current_switch_failure_keeps_the_previous_runtime` L277；`replace` L283；`test_staged_executable_mismatch_never_publishes_or_replaces_current` L294；`test_modified_installed_files_or_launcher_are_not_silently_replaced` L305；`test_library_program_headers_and_release_names_are_validated` L322；`test_launcher_preserves_cwd_and_arguments_and_execs_the_physical_release` L341；`test_real_version_output_must_match_all_embedded_identities` L360

## tests/test_json.lua

大小 7802 字节；行数 160；SHA-256 `80d7c82d448ac47c02773ccc1edda894399ae38018335db4630078de7aade8ff`。

`equal` L5；`raises` L9；`invalid` L15；`callback` L67

## tests/test_json.py

大小 3390 字节；行数 88；SHA-256 `d5d88de5aa57dd88386a34f506eb82a6696bbe3ebba13396b2b5f36f908a49e1`。

`run_lua` L19；`test_invalid_inputs_resources_and_callback_boundaries` L26；`test_independent_python_json_round_trip` L29；`value` L33；`test_numeric_locale_does_not_change_json_grammar` L65

## tests/test_loader.c

大小 17438 字节；行数 436；SHA-256 `9325ce88edd7bb4e69a4041e44b500496e4a83b2c9e1145219d89f6e3265a438`。

`path_for` L25；`directory` L30；`write_file` L36；`remove_tree` L46；`new_state` L66；`entry` L79；`function` L87；`call_error` L92；`native_library` L104；`make_fixture` L113；`test_runtime_capture` L178；`test_invalid_declarations` L264；`test_unclassified_and_outside` L291；`forbidden_test_native` L312；`test_production_test_sources_forbidden` L319；`custom_native_export` L380；`test_native_searcher_integration` L387；`main` L428

## tests/test_log.c

大小 20041 字节；行数 468；SHA-256 `f1175a1f30dc5f20b427301b6352f729db658e344369c145bcdad3184f7424d0`。

`guard` L23；`context_of` L25；`run` L34；`new_state` L42；`output_file` L51；`test_filter_order` L65；`write_worker` L102；`test_concurrent_lines` L119；`failing_allocator` L174；`push_api` L185；`test_allocation_failures` L191；`test_broken_console` L233；`apply_baseline` L296；`test_controls` L301；`test_control_oom` L370；`generation_worker` L404；`test_configuration_generations` L420；`main` L446

## tests/test_log.py

大小 46377 字节；行数 1024；SHA-256 `fd9ef62fb5a037a24fff57415dd5022fafe56e16e6602345a0327dadfcf5ce80`。

`run_fixture` L23；`assert_success` L97；`test_default_level_name_and_context` L101；`test_global_and_name_filters_run_before_field_validation` L125；`test_rendering_uses_raw_values_escapes_lines_and_bounds_cycles` L153；`test_format_global_values_caller_location_and_configuration_validation` L185；`test_binary_strings_names_and_format_cannot_break_output_encoding` L217；`test_limits_defaults_partial_updates_reset_and_detached_result` L239；`equal` L248；`test_limits_validation_is_atomic_and_options_are_read_raw` L275；`test_table_depth_is_root_based_and_configurable` L312；`test_table_item_limits_apply_to_each_table` L345；`test_string_byte_limit_preserves_utf8_and_escapes` L369；`test_node_budget_is_shared_by_fields_and_all_global_placeholders` L396；`test_record_byte_limit_includes_newline_and_caps_utf8` L434；`test_deep_cycle_and_combined_limits_remain_bounded` L455；`test_multiple_module_identity_and_ordinary_coroutine_identity` L481；`test_process_configuration_with_vm_local_global_values` L506；`test_loading_guard` L545；`test_logger_configuration_survives_module_vm_restart` L559；`test_console_stream_override_and_file_default_route` L607；`test_file_append_and_transactional_configuration_failure` L633；`test_output_override_and_default_can_be_reset` L657；`test_size_rotation_retention_and_oversized_record` L680；`test_size_boundary_is_checked_before_write` L698；`test_lowered_retention_removes_previous_excess_archives` L712；`test_zero_retention_removes_old_current_without_archives` L729；`test_file_and_independent_console_receive_one_record_each` L745；`test_console_targets_are_deduplicated_and_filters_are_shared` L769；`test_broken_console_does_not_drop_file_record_or_replay_summary` L796；`test_file_failure_still_delivers_to_console` L815；`test_rate_summary_is_sent_to_file_and_console` L830；`test_file_output_creates_nested_directories` L847；`test_rejected_configuration_does_not_create_directories` L859；`test_archive_age_cleanup_is_scoped_and_runs_without_rotation` L872；`test_expired_current_file_is_removed_after_calendar_rotation` L891；`test_age_cleanup_is_disabled_by_default_and_validates_input` L904；`test_calendar_rotation_uses_existing_file_mtime` L924；`test_output_path_collisions_are_rejected` L941；`test_nonregular_file_destination_is_rejected_without_blocking` L959；`test_rotation_failure_reports_error_and_preserves_current_file` L971；`test_closed_console_pipe_returns_io_error_without_terminating_runtime` L989；`main` L1008

## tests/test_log_config.py

大小 9398 字节；行数 157；SHA-256 `206c999df3de7a0796c7c3fd0fc2156f68b3f9ce4f7fe37de50bc8879c1830a8`。

`fixture` L14；`run_fixture` L26；`test_yaml_and_ini_sections_are_loaded_before_entry_execution` L31；`test_startup_file_output_creates_directories_and_splits_by_size` L44；`test_startup_console_is_independent_and_reset_restores_baseline` L55；`test_absent_section_uses_defaults_and_other_sections_do_not_leak` L69；`test_invalid_initial_section_fails_before_business` L78；`test_cli_conf_has_section_priority_after_root_conf_files` L87；`test_removed_runtime_logging_and_cli_options_are_rejected` L94；`test_preload_failure_happens_before_logger_section_validation` L106；`test_explicit_reload_uses_accepted_cache_and_preserves_overlay` L114；`write` L120；`test_removing_section_restores_defaults_on_explicit_reload` L141

## tests/test_lua_oom.c

大小 4739 字节；行数 142；SHA-256 `dc4ae0976d9a33ac0ed482ade9a9b5fbce4438b61e3ad35bdf3ff8b12ad0059e`。

`allocate` L18；`state` L39；`arm` L45；`formatted` L52；`raw_formatter` L60；`auxiliary_error` L74；`complete` L82；`check_report_only` L92；`check_auxiliary_error` L106；`main` L131

## tests/test_lualib.c

大小 14628 字节；行数 345；SHA-256 `512dee5d3e2165c4ea388ee9bd9c74036c49fa0d2915c37652cab8c3d5e07111`。

`open_counter` L21；`open_retry` L29；`open_false` L34；`open_empty` L39；`open_borrow` L40；`request` L90；`require_ok` L96；`require_error` L106；`builtin_require` L116；`new_state` L124；`write_file` L139；`allocate` L149；`oom_retries` L165；`finalizer_require` L188；`cache_creation_reentry` L193；`main` L217

## tests/test_lualib.py

大小 12751 字节；行数 236；SHA-256 `b81da5afea128ae76f4781e298ce475681bdc53aad8b928c5b6eb5339dd90c4f`。

`command` L20；`setUp` L27；`ws` L34；`test_strict_run_and_types` L39；`test_two_vm_states_and_detached_executable` L55；`test_generator_and_test_profiles` L75；`T` L80；`test_config_requires_opt_in_in_both_languages` L89；`test_project_source_cannot_be_silently_shadowed` L98；`test_project_declaration_cannot_grant_implementation` L114；`test_sdk_and_catalog_are_published_together` L119；`setUp` L137；`build_catalog` L151；`save` L156；`test_static_archive_link_init_and_incremental_dependencies` L159；`luaopen_archive_value` L174；`main` L197；`test_ws_contract_and_macro_errors_and_lua_non_execution` L217

## tests/test_lualib_build.py

大小 8675 字节；行数 183；SHA-256 `71104e0603ee0872ba31e49e7eda5ea3d87a9c65bd994d56a9be4854a955edaa`。

`setUp` L21；`save` L31；`test_only_explicit_manifests_are_discovered` L34；`test_headers_updates_and_deletion_change_identity` L46；`test_reserved_and_unsafe_names_fail` L60；`test_case_colliding_names_and_duplicate_ids_fail` L69；`test_unknown_fields_and_invalid_profile_fail` L82；`test_paths_cannot_escape_or_use_symlinks` L97；`test_test_generator_metadata_and_old_declaration_sources_fail` L109；`test_c_requires_explicit_input_and_real_entry_symbol` L119；`test_package_root_is_a_valid_include_directory_only` L136；`test_thin_archives_are_not_self_contained_inputs` L145；`test_dependency_paths_use_make_escaping_instead_of_shell_quotes` L152；`test_publication_failure_restores_changed_and_deleted_files` L157；`fail_once` L164；`test_config_is_explicit_opt_in` L175

## tests/test_lualib_sdk.py

大小 9056 字节；行数 175；SHA-256 `de07632999b67289faf7d5a39b1c913aa87d8c263dea187c99510188dcff6c76`。

`LibrarySdkTests` L13；`setUp` L19；`tearDown` L42；`write_manifest` L45；`rendered` L48；`test_verbatim_declarations_and_precise_catalog_members` L52；`test_deleted_export_cleanup_is_owned_and_checked_before_changes` L73；`test_modified_obsolete_declaration_is_preserved` L91；`test_catalog_cannot_shadow_builtin_names_or_paths` L105；`test_captured_declarations_and_removed_library_refresh_catalog` L113；`test_publication_plan_preflights_every_file_without_writing` L127；`test_declaration_lookup_does_not_guess_aliases_or_literals` L142；`test_vsix_bundles_current_catalog_only_and_rejects_stale_sdk` L153

## tests/test_monitor.py

大小 16851 字节；行数 312；SHA-256 `794837f51b017b59553e7af79eb2cb7bf7bffee77123c615c92ec0a7339625d1`。

`slow_function` L25；`test_coroutine_observation_oom_uses_active_protected_frame` L35；`server` L59；`monitor` L96；`assert_ok` L106；`test_removed_log_protocol_is_rejected` L110；`string` L115；`test_fragmented_client_does_not_block_collection` L132；`test_second_collection_is_rejected_without_stopping_first` L139；`test_cli_validation_and_existing_path` L156；`test_default_monitor_creates_no_report` L176；`test_busy_lua_can_start_and_stop_sampling` L184；`test_calls_report_has_completed_and_observed_functions` L200；`test_existing_nested_coroutine_can_be_sampled` L214；`test_slow_threshold_separates_completed_and_incomplete` L225；`test_memory_guards_refuse_without_stopping_service` L238；`test_cpu_guard_stops_collection_and_next_session_works` L250；`test_rss_growth_stops_without_building_large_snapshot` L265；`test_disconnected_client_releases_session` L284；`test_normal_shutdown_unlinks_own_socket` L299

## tests/test_native_export.py

