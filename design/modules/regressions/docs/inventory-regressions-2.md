大小 12802 字节；行数 198；SHA-256 `f504a4cef15e055beb6c96745be22202c8fbd568d9401edcf108561195ede793`。

`mark` L22；`create` L27；`init` L30；`destroy` L31；`add` L32；`echo` L33；`optional` L34；`ws_native_module_v1` L56；`setUp` L61；`tearDown` L69；`compile_plugin` L71；`command` L79；`export` L82；`accepted` L84；`test_explicit_export_has_no_instance_side_effect_and_is_reproducible` L85；`test_immutable_output_preserves_unrelated_and_rejects_symlinks` L101；`test_bad_metadata_and_cli_leave_no_export` L113；`project` L122；`check` L128；`test_generated_proxy_strict_types_and_no_implicit_library_loading` L132；`test_record_names_do_not_capture_renderer_type_aliases` L142；`test_real_rpc_proxy_validates_records_buffers_nullable_and_bad_remote_returns` L149；`C` L156；`T` L157；`M` L159；`M.init` L159；`main` L188

## tests/test_native_library.c

大小 14475 字节；行数 319；SHA-256 `2caef19af1d51607462d243af5497fc2e40d0c16441edb7404898371f757d4ae`。

`ws_native_fixture_without_entry` L9；`handler` L11；`forbidden_create` L16；`forbidden_init` L25；`forbidden_destroy` L30；`ws_native_module_v1` L40；`mode` L161；`open_library` L162；`rejected` L171；`validate` L180；`main` L198

## tests/test_native_modules.py

大小 21734 字节；行数 388；SHA-256 `8ef9ab5cd6df0d94b199284b0e52c76fb45ab969eed98bc3bf662f357016cd2e`。

`setUp` L22；`compile` L29；`ws_module` L41；`run_ws` L49；`test_singleton_ready_wait_and_c_to_ws_call` L66；`test_multi_instance_numbers_and_fixed_mode` L80；`test_concurrent_loads_wait_same_singleton_without_reinitializing` L94；`test_bytebuf_echo_snapshot_and_schema_rejection` L106；`test_fail_auto_restart_and_explicit_stop_restart` L117；`test_load_timeout_does_not_replay_initialization` L133；`test_load_dependency_cycle_is_diagnosed` L144；`test_initializer_rpc_load_cycle_is_detected_at_the_waiting_task` L155；`test_startup_child_may_wait_for_its_own_module_ready` L170；`test_bad_abi_and_partial_create_cleanup` L184；`test_catalog_names_and_private_require_cannot_bypass_boundaries` L199；`test_caught_load_failures_reach_named_logger_without_leaking_arguments` L208；`test_export_is_idempotent_and_preserves_stale_or_unrelated_files` L232；`test_ready_instance_can_idempotently_load_itself` L250；`test_abandoned_native_continuation_runs_cancel_once_before_restart` L258；`test_generated_client_executes_typed_rpc_and_rejects_contract_mismatch` L275；`test_early_invoke_rejection_cancels_owned_context_once` L308；`test_native_fixture_runs_through_test_rpc_without_initializing_during_collection` L326；`main` L374

## tests/test_net.py

大小 14762 字节；行数 300；SHA-256 `582dfcee18d879f9708ce42c1a6407dec9fe215e14ffe130dea730a9878f98f7`。

`run_fixture` L19；`test_tcp_echo_shutdown_eof_and_addresses` L40；`test_tcp_reads_are_bounded_and_do_not_consume_write_source` L64；`test_accept_and_read_timeouts_release_pending_operations` L80；`test_close_while_wait_and_same_direction_busy` L93；`test_udp_connected_echo_empty_and_truncated_datagrams` L106；`test_prepare_and_unmanaged_coroutines_cannot_create_or_wait` L122；`test_cross_module_bytebuf_snapshot_is_readonly_and_survives_source_close` L134；`test_bytebuf_snapshot_survives_publisher_vm_failure_and_restart` L153；`test_stop_cancels_pending_accept_and_allows_module_drain` L172；`test_bytebuf_pool_trim_and_range_errors_release_native_storage` L188；`run_suite` L204；`test_test_executor_detects_socket_and_bytebuf_leaks_and_allows_cleanup` L219；`test_micro_benchmark_rejects_network_creation_before_side_effects` L243；`test_network_backpressure_rejects_before_acceptance_and_releases_capacity` L255；`test_native_owner_budget_failure_can_be_caught_without_leaking` L272；`main` L285

## tests/test_net_native.c

大小 13313 字节；行数 324；SHA-256 `a4602d0e38305ca519785aaac20a930ffda392a4b8c5f9a489bc7e04f3900529`。

`clock_ms` L10；`await` L15；`success` L23；`buffer` L30；`text` L37；`pair` L44；`tcp_roundtrip` L72；`udp_roundtrip` L133；`cancellation_and_limits` L176；`quotas_and_stale_handles` L249；`main` L287

## tests/test_profiler.c

大小 12257 字节；行数 309；SHA-256 `5478e24f435e8f542f46af3006c79b18d041828e01ad1f9c70f4dfe1b16e0bbf`。

`field` L17；`source` L25；`run` L31；`coroutine` L39；`result` L45；`test_samples` L54；`test_waiting_and_calls` L86；`test_tail_and_error` L121；`test_bounded_collection` L137；`test_retired_slots_are_reused` L157；`test_symbol_and_control_output_bounds` L183；`mapped_source` L205；`test_exact_instance_reservoir_and_mapped_lines` L212；`test_combined_cpu_counts_and_yield_wait` L248；`main` L296

## tests/test_reactor.c

大小 1793 字节；行数 49；SHA-256 `ffa5a9cd5d46ab3fbdcf5f5bd81b94994de4778ce41c905cec2f6e4596ed37cc`。

`main` L10

## tests/test_restart.py

大小 22763 字节；行数 417；SHA-256 `2e1969bf4b4825fb6991b5cf1f7389952a5905de150e5515418177d4df0b5129`。

`T` L24；`Args` L25；`init` L35；`dispatch` L43；`setUp` L56；`version` L66；`shutdown_source` L69；`build` L86；`start` L91；`collect` L108；`stop` L122；`api` L129；`info` L138；`wait` L142；`execute` L150；`call` L154；`route_lifecycle_log` L160；`assert_lifecycle_log` L166；`spawn` L173；`restart` L185；`test_running_restart_reloads_ws_private_dependency_and_original_arguments` L192；`test_only_selected_multiple_instance_changes_code_and_replays_its_own_args` L205；`test_supervised_restart_also_refreshes_code_and_preserves_original_arguments` L217；`test_new_init_waits_for_the_old_capture_shutdown_callback` L224；`test_stop_waits_for_shutdown_callback_and_does_not_call_it_twice` L231；`test_stop_during_restart_shutdown_reuses_callback_without_booting_candidate` L239；`test_shutdown_error_is_logged_and_forced_close_still_starts_the_new_vm` L251；`test_shutdown_sleep_timeout_is_logged_before_starting_replacement` L265；`test_shutdown_lua_busy_loop_has_a_preemptible_deadline` L277；`test_duplicate_restart_rejection_is_logged` L289；`test_shutdown_deadline_cannot_be_swallowed_by_repeated_pcall` L300；`test_shutdown_deadline_covers_a_previously_created_coroutine` L311；`shutdown` L314；`test_compile_failure_keeps_old_vm_and_state_then_can_retry` L323；`test_wrong_module_metadata_is_rejected_before_switching_old_vm` L334；`test_restart_cache_cannot_overwrite_the_deployed_published_output` L342；`test_definitions_cannot_share_one_restart_output` L352；`test_new_init_failure_is_visible_and_retry_still_uses_original_args` L361；`test_refresh_published_current_without_source_compile_configuration` L377；`test_self_restart_is_deferred_until_old_lua_resume_is_safe` L387；`test_restart_cancels_an_active_management_script_in_old_vm` L394；`test_stop_cancels_a_preparation_and_does_not_resurrect_instance` L404

## tests/test_run.py

大小 11716 字节；行数 232；SHA-256 `e9c3da6902515088cef4b7af2d3ed28725c7754240aed0f7730ca4b6fc743e4d`。

`setUp` L27；`write` L33；`run_ws` L39；`test_no_metadata_hello_and_helper_preserve_cwd_and_canonical_arg_zero` L46；`test_arguments_after_file_are_unchanged_with_optional_separator` L63；`test_explicit_project_anchors_relative_file_and_permits_owned_helpers` L71；`test_run_configuration_table_never_starts_services_or_other_generators` L77；`test_gen_entry_is_allowed_but_generator_imports_are_not` L84；`test_type_errors_prevent_every_side_effect_and_keep_source_diagnostics` L93；`test_runtime_error_is_one_and_stdio_is_inherited` L104；`test_output_streams_are_not_report_buffers_or_truncated` L114；`test_test_declaration_metadata_and_symlink_entries_are_rejected` L120；`test_native_business_api_and_cross_module_access_are_not_available` L131；`test_invalid_options_and_outside_project_fail_without_execution` L140；`test_wall_timeout_covers_busy_lua_and_blocked_stdin` L153；`test_script_lua_heap_limit_is_resource_failure` L166；`test_cancellation_forwards_signal_reaps_child_and_preserves_live_output` L171；`test_interactive_tty_input_handoff_and_foreground_restoration` L181；`controlling_terminal` L187

## tests/test_runtime.py

大小 50214 字节；行数 1203；SHA-256 `eff5802e39d3c3713c1f6fb7081bdb3dde13550dfb1dde25f429efa921de73ee`。

`module_definition` L16；`run_fixture` L28；`assert_success` L71；`run_config_fixture` L76；`test_cli_version_and_argument_validation` L98；`test_default_scheduler_budget_allows_more_than_one_million_rounds` L120；`test_explicit_scheduler_budget_still_limits_idle_waits` L133；`test_production_rejects_test_entries_and_transitive_imports_before_execution` L150；`test_production_config_rejects_test_filenames_and_symlink_targets` L171；`test_production_config_nested_loaders_reject_test_sources_before_execution` L188；`test_production_config_require_rejects_test_library_even_if_cached_or_preloaded` L219；`test_production_config_still_loads_normal_helpers` L236；`test_demo_shared_live_snapshot_rpc_wait_and_routing` L246；`test_rpc_preserves_nil_binary_values_and_nested_data` L258；`test_same_module_call_yields_without_reentering_vm` L284；`test_function_payload_and_function_response_cannot_cross_vms` L312；`test_unknown_exact_instance_never_falls_back_to_group` L342；`test_spawn_number_reservations_and_singleton_deduplication` L365；`test_framework_scope_and_native_lua_loaders_inside_runtime` L408；`test_startup_error_is_an_observable_process_failure` L472；`test_queue_backpressure_rejects_without_losing_accepted_messages` L481；`test_full_exact_instance_does_not_redirect_but_group_can_select_another` L510；`test_timeout_removes_unclaimed_request_and_does_not_replay_claimed_request` L533；`test_pull_credits_unassigned_timeout_and_exact_instance_are_separate` L579；`consume` L586；`test_pull_singleton_uses_consumer_and_claimed_handler_survives_registration_change` L653；`newer` L660；`original` L666；`test_publisher_auto_restart_keeps_data_and_replaces_incarnation` L707；`test_stop_during_restart_backoff_prevents_automatic_resurrection` L756；`test_nonstring_handler_errors_are_errors_and_caught_calls_can_continue` L784；`test_non_yieldable_c_callback_rejects_rpc_before_enqueue` L812；`test_entry_export_lookup_errors_are_protected_from_lua_panic` L843；`test_managed_coroutines_cannot_be_resumed_or_closed_by_business_tasks` L856；`test_spawn_child_preserves_same_vm_references_nil_arguments_and_large_stack` L890；`test_error_close_callback_can_spawn_without_losing_other_tasks` L937；`test_pull_group_capacity_covers_claimed_work_until_handler_finishes` L969；`test_traffic_and_load_strategies_avoid_the_busier_instance` L1034；`test_address_nul_and_nonstring_values_cannot_alias_valid_targets` L1070；`test_named_start_routing_reservations_and_restart` L1100；`ready` L1108；`test_named_start_number_identity_and_global_singleton_collision` L1141；`test_named_start_cannot_impersonate_builtin_debug_module` L1170；`main` L1187

## tests/test_runtime_faults.c

大小 2885 字节；行数 54；SHA-256 `d131057655e414916990fe3a5dd5c8b2b1c2c744e8b0f57d07a81aa512723dea`。

`allocate` L15；`main` L25

## tests/test_shared.c

大小 15201 字节；行数 320；SHA-256 `d5db79ff016009f072862e3c42e4f060050c8af8fcc57d19a71889ed691c1160`。

`run` L12；`new_state` L21；`define` L36；`test_basics` L44；`execution_allowed` L155；`test_guard_and_budget` L157；`test_pinned_budget` L189；`read_thread` L219；`test_concurrency` L236；`failing_allocator` L260；`test_lua_allocation_failures` L271；`main` L304

## tests/test_signal_debug.py

大小 9598 字节；行数 176；SHA-256 `1ae5dec83830a13a157c827799266b88df24dc0402c90ec899482c1f714da86d`。

`server` L25；`collect` L51；`wait` L64；`listening` L73；`test_default_missing_file_loads_telnet_without_a_startup_mod` L77；`test_http_selection_uses_config_from_initial_working_directory` L90；`test_repeated_signals_reuse_ready_instance_and_can_reopen_after_stop` L102；`test_usr2_selection` L119；`test_disabled_feature_preserves_inherited_signal_disposition` L124；`test_invalid_selector_failure_is_safe_and_does_not_stop_business` L131；`test_debug_init_failure_does_not_make_business_exit_a_failure` L142；`test_rejects_nonregular_and_oversized_configuration_without_hanging` L150；`test_cli_validation_and_help` L164

## tests/test_source_cache.py

大小 12635 字节；行数 177；SHA-256 `948c10b6ec6e5abfee0643f79e31b6c964f163fa509a38e8a71d74bb650570b0`。

`setUp` L8；`source` L11；`configuration` L15；`run_ws` L20；`okay` L22；`entries` L24；`test_source_only_readonly_directory_hit_and_dependency_change` L25；`test_corrupt_cache_never_executes_and_is_rebuilt` L37；`test_fifo_completion_is_repaired_without_blocking` L42；`test_invalid_new_source_never_falls_back_to_old_cache` L47；`test_dynamic_source_load_and_restart_observe_new_source` L52；`controller` L70；`test_cross_process_live_pins_and_explicit_prune` L79；`test_startup_prune_and_unknown_paths_are_preserved` L87；`test_startup_prunes_expired_generation_without_source_writes` L92；`test_failed_restart_keeps_old_ready_vm_and_original_source` L99；`test_cancelled_initial_preparation_does_not_start_or_revive` L117；`test_closed_vm_releases_pin_before_runtime_exits` L129；`test_quota_applies_across_batches_and_corrupt_ledger_recovers` L145；`test_parallel_processes_publish_one_shared_generation` L156；`test_failed_source_preparation_does_not_block_scheduler` L164

## tests/test_source_maps.c

大小 9338 字节；行数 128；SHA-256 `b40cc88961681344239577e5ee958dbc800b1bbb4310a074759ae2186ec587f0`。

`write_file` L19；`u32` L23；`make_map_path` L26；`make_map` L35；`rejected` L38；`main` L42

## tests/test_system_modules.py

大小 8967 字节；行数 193；SHA-256 `ef25f055446ca7d8c82e50591ddb8ed4531c009514f5681ccb14b444f0e304c5`。

`setUp` L25；`require_default_port` L31；`configuration` L41；`collect` L59；`stop` L64；`start` L75；`test_configless_alias_uses_default_port_and_has_admin` L99；`test_canonical_mod_with_config_executes_in_target_vm` L121；`test_repeated_aliases_initialize_one_canonical_singleton` L134；`test_startup_failure_exits_with_a_live_business_task` L140；`test_config_cannot_claim_a_reserved_system_name` L163；`test_unknown_mod_is_rejected_before_startup` L179

## tests/test_system_startup.c

大小 1964 字节；行数 56；SHA-256 `fe1f97db4dbf4575470819c1adbfd2015e3849b282d5ac79998e6e45bd669765`。

`allocate` L11；`rejected` L24；`main` L40

## tests/test_telnet_debug.py

大小 29369 字节；行数 566；SHA-256 `53202831b733b31fdcdd09c8c4c50dab3cdc2878dabbb2c4d4dfbbaf0e8dfd4d`。

`listening_address` L23；`__init__` L38；`close` L43；`until` L46；`command` L60；`setUp` L67；`start` L73；`lua_table` L154；`collect` L158；`stop` L163；`connect` L174；`terminal_options` L179；`unused_port` L191；`restart_terminal` L195；`test_conf_open_section_supplies_default_options_and_new_token` L213；`test_conf_load_ini_section_overrides_explicit_arguments` L224；`test_missing_telnet_section_ignores_http_section_and_keeps_args_and_defaults` L237；`test_invalid_cached_conf_section_is_not_ignored_as_missing` L247；`test_unknown_section_option_is_rejected_before_binding` L254；`test_conf_reload_applies_only_after_restart_and_preserves_original_load_args` L258；`test_default_stats_off_and_explicit_sampling` L288；`test_vm_globals_private_require_and_script_errors` L311；`test_managed_yield_file_and_multiline` L328；`test_script_budgets_do_not_fail_business_vm` L342；`test_escaped_closure_and_closed_capture_remain_safe` L353；`test_log_and_module_lifecycle_commands` L364；`incarnation` L376；`await_restart` L381；`test_authentication_and_session_limit` L409；`test_telnet_fragmentation_editing_and_negotiation` L423；`test_builtin_needs_no_explicit_admin_authorization` L447；`test_module_paths_cannot_replace_trusted_builtin` L457；`test_stop_terminal_closes_idle_connections_and_exits` L477；`test_debug_tools_share_http_and_terminal_callbacks` L485；`test_history_arrows_draft_editing_and_sensitive_source_exclusion` L514；`receive` L518；`test_start_named_native_multiple_uses_registered_definition` L547

## tests/test_telnet_parser.py

大小 9526 字节；行数 199；SHA-256 `06342b82d55b6c0900a4482c75de24dc2fa7d58887ee98ccd6f475b1f6deb333`。

`test_help_overview_details_permissions_and_no_command_side_effects` L17；`P` L21；`text` L27；`contains` L34；`init` L38；`test_incremental_nvt_limits_editing_and_output` L99；`line` L103

## tests/test_test_discovery.py

大小 10415 字节；行数 184；SHA-256 `fbc7aedca0c7ca91601a033c155be46f7f470dbca62aa4555d1ccf5bee2f7542`。

`setUp` L18；`write` L28；`suite` L34；`run_ws` L40；`outcome` L44；`test_default_builds_and_runs_private_owner_without_runtime_or_main` L50；`test_sorted_repeatable_module_and_path_selectors` L58；`test_nested_inheritance_and_public_tests_are_not_privileged` L75；`test_helper_table_exports_are_skipped_and_tests_can_import_them` L83；`test_no_tests_is_success_but_explicit_filter_is_failure` L91；`test_unselected_test_type_error_does_not_block_selected_module` L97；`test_plain_sources_cannot_import_test_code` L106；`test_config_file_overrides_supply_integration_fixtures_and_ignore_production_root` L113；`test_optional_default_configuration_and_collect_watchdog` L126；`test_bench_automatic_discovery_preserves_reports` L132；`test_metadata_is_not_executed_and_symlink_candidates_are_rejected` L138；`test_hidden_and_dependency_sources_follow_compiler_capture_policy` L148；`test_explicit_manifest_cannot_treat_ordinary_ws_or_its_lua_artifact_as_a_suite` L158

## tests/test_testing.py

大小 20148 字节；行数 389；SHA-256 `fce61c1aa432d10386882017f3614db7e8179686bc93522a3d6df94f344535b3`。

`setUp` L20；`write` L37；`runtime` L43；`manifest` L48；`run_ws` L52；`assert_status` L56；`report` L61；`test_unit_uses_real_owner_and_default_does_not_write_report` L67；`test_ws_default_manifest_and_runtime_with_explicit_lua_priority_and_fallback` L86；`test_list_and_filter_do_not_run_other_cases` L103；`test_mock_keeps_identity_and_preserves_private_permissions` L114；`test_mock_rejects_already_loaded_source_during_setup` L132；`test_swallowed_assertion_stays_failed_and_expected_error_passes` L142；`test_before_failure_runs_after_and_all_defer_in_reverse_order` L157；`test_raw_comparison_and_rendering_do_not_call_metamethods` L174；`test_skip_is_reported_without_overriding_earlier_failure` L190；`test_cpu_timeout_does_not_prevent_next_case` L205；`test_collection_loop_is_bounded` L219；`test_manifest_and_runtime_lua_are_also_under_watchdog` L227；`test_background_error_and_task_leak_are_failures` L239；`test_case_processes_reset_globals_and_logger` L256；`test_integration_starts_fixture_in_order_and_uses_real_rpc` L266；`test_optional_report_escapes_error_and_print_cannot_fake_result` L284；`test_conf_fixture_write_reload_and_old_snapshot` L298；`test_benchmark_repeats_and_default_has_no_report` L328；`test_micro_benchmark_rejects_async_side_effects` L344；`test_production_cannot_require_test_library` L355；`test_test_and_bench_commands_allow_test_suffix_and_test_library` L365

## tests/test_testing_edges.py

大小 16926 字节；行数 303；SHA-256 `a04051fb92ba5ae896361dbabef3559e4210e909eca7beca7fa7f7cc1eaae7df`。

`setUp` L21；`write` L30；`runtime` L36；`manifest` L41；`run_ws` L46；`assert_exit` L51；`shared_fixture` L56；`test_snapshot_and_view_retention_are_detected` L63；`test_fixture_first_init_failure_is_sticky_even_with_restart` L81；`test_close_and_finalizer_failures_are_reported` L99；`test_handled_business_warning_is_not_a_finalizer_failure` L123；`test_cleanup_cpu_loop_is_bounded_and_next_case_runs` L131；`test_ordinary_coroutine_profile_exports_valid_structure` L142；`work` L145；`test_source_change_after_plan_is_not_silently_accepted` L165；`edit` L173；`test_report_write_failure_returns_infrastructure_error` L183；`test_profile_without_report_does_not_write_files` L191；`baseline_report` L202；`report_cli` L217；`test_report_comparison_uses_repetition_median_and_is_opt_in` L221；`test_report_gate_and_inconclusive_have_distinct_exit_codes` L234；`test_report_comparison_tracks_provider_bytes_and_requires_legacy_metadata` L247；`test_report_environment_hashes_executable_relative_provider_without_loading_parent` L259；`test_offline_report_parser_rejects_code_duplicate_keys_and_invalid_json` L270；`test_offline_report_preserves_unicode_null_and_blocks_script_artifact` L279；`test_absolute_tmp_report_directory_is_supported` L289

## tests/test_upstream_fixes.lua

大小 1194 字节；行数 30；SHA-256 `562c3a1be13617b2db62748abc2b7ff10b4c1dfabe6cd99ee701e2cdb79d4928`。

## tests/test_version.py

大小 6797 字节；行数 112；SHA-256 `aad82bca21cc3ca55a6cd70df75a8ba1c92e8798757cddf7e4c4f7c7117efff6`。

`test_semver_is_explicit_and_has_no_fallback` L23；`test_manifest_sync_and_check_keep_unrelated_fields` L37；`test_cli_reads_its_source_root_from_another_working_directory` L58；`test_version_change_rebuilds_runtime_metadata_and_header` L64；`test_built_runtime_compiler_sdk_and_document_versions_agree` L89

## tests/test_version_packaging.py

大小 5154 字节；行数 97；SHA-256 `585c7839266aecd375d931fd637880daa8b4cd1d414bfbe590af12258ec1acc9`。

`setUp` L20；`build` L32；`assert_version` L46；`test_release_bump_updates_both_vsix_names_and_embedded_identity` L59；`test_custom_output_keeps_release_identity_and_invalid_version_does_not_write` L71；`test_mixed_release_sdk_does_not_overwrite_existing_vsix` L84

## tests/test_vscode_debug.js

大小 23651 字节；行数 400；SHA-256 `46977e6be5d25e8ea0b561c6acaba3b73fa1adeb5855632305c1b866202d481d`。

`eventually` L16；`eventually` L17；`peer` L28；`peer` L29

## tests/test_wcp.py

大小 12163 字节；行数 224；SHA-256 `15545a99e0b24f297d3290cf38dc0d541d4f53049e17b7331ce8d5e1a918b468`。

`test_echo_fragment_cow_empty_multilink_reconnect` L12；`test_reliable_loss_duplicate_and_reorder` L31；`command` L42；`pump` L49；`test_go_reference_bidirectional` L86；`test_wait_busy_timeouts_and_close` L127；`test_latest_lossy_and_transactional_queue_failure` L140；`test_invalid_options_logged_and_prepare_guard` L157；`test_log_failure_preserves_original_exception` L175；`test_unreachable_connect_cleans_candidate_and_logs` L191；`test_module_stop_releases_native_objects_without_gc` L202

## tests/test_ws_emmy.js

大小 7702 字节；行数 114；SHA-256 `bec9f267e35aeba6af319d81c630514d29b36cbff0db68efe3dfcb02b465cde4`。

## tests/test_ws_language_docs.py

大小 5002 字节；行数 99；SHA-256 `e7f278869920647d3b76a33f754bc85bc4aa08f4074f008ac93a35e720adccab`。

`lua_literal` L20；`main` L36

## tests/test_ws_language_html.js

大小 7872 字节；行数 141；SHA-256 `ba84c94f08702cd9e9e1e00b02593a2bf150bb517fdf30bb464d517f1a9a9a01`。

`page` L40

## tests/test_ws_language_sdk.lua

大小 9307 字节；行数 194；SHA-256 `0e90c7b911fe4d2824da7c9e4eb9d5f014b7d45f3fc220c38e74ecef03fc18f1`。

`check` L21；`append` L36；`T` L62；`App` L63；`App` L66；`App.init` L66

## tests/test_ws_language_vscode.js

大小 49237 字节；行数 715；SHA-256 `41935086a2a29d87230dcabe235d54ca6b59d5b3dc191942cece4a979944725a`。

`fakeChild` L18；`fakeChild` L19；`deferred` L27；`deferred` L28；`document` L34；`document` L35；`mockVscode` L44

## tests/test_ws_navigation.js

大小 14154 字节；行数 209；SHA-256 `c57ab1eb82746d4772b3fa1ec365f3bdfe81f49d2bfbbb2c7f0438c16db5e53d`。

`document` L9；`document` L10；`mock` L19；`fixture` L66

## tests/test_ws_symbols.js

大小 13598 字节；行数 205；SHA-256 `9af2ed0d3ded297f5a751ac9b9ff95931aa64f5ac103174bddd724049642e09f`。

## tests/wsio_test.h

大小 323 字节；行数 13；SHA-256 `a75ef82abd2aab77e02d5dd47536662af47f8380815dbe0b5e305e8a8a458093`。

`initialize_test_wsio` L6
