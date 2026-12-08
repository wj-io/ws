# compiler-core 实现文件与符号索引

基线 HEAD `9492372c896a1489b9218b21fe82fbe12fbb291b`；工作区文件哈希是本次同步捕获的实际字节。

符号为词法提取的定位辅助（含内部函数），不等同公开 API 或完整语义分析。完整接口契约见功能节点。

## src/compiler/core/LICENSE

大小 1055 字节；行数 19；SHA-256 `fd7197574a01768847524cdec0c80bdc3b48c22b2057c854adab6b385b3ee69f`。

## src/compiler/core/ORIGIN.json

大小 7421 字节；行数 182；SHA-256 `a8221dfcb93325d7de19a1486752dd28d71fb35c1a5c2f4f4aa6cbb9c3eb5972`。

## src/compiler/core/README.md

大小 3999 字节；行数 70；SHA-256 `05b64c31870016664150c46baa3259048df3c5f8a1c8446ddb08cf1ce26a04c9`。

## src/compiler/core/api/v1.lua

大小 3127 字节；行数 162；SHA-256 `c08e0548ca4b28bb29b557ce2f62e585082236eddd35f187bd00451aa38946f3`。

## src/compiler/core/api/v2.lua

大小 5436 字节；行数 250；SHA-256 `c59b15d4634d465e7f2b7090809c7c9bc11cf0786a68a719ae34dadecd9b72f3`。

`env_from_check_options` L82；`predefine_modules` L193

## src/compiler/core/ast.lua

大小 66542 字节；行数 2238；SHA-256 `b820deac230009684dc882eafe201544635b45d577dbb9f5d3a89bfe8660a7a5`。

`ast` L357；`ast.lang_heuristic` L357；`end_at` L375；`unquote_string_literal` L387；`block_string_value` L400；`block_number_value` L410；`new_node` L417；`fail` L438；`parse_list` L451；`parse_expression_list` L462；`parse_variable_list` L476；`parse_argument_list` L509；`comment_block_to_comment` L577；`comment_block_end_y` L585；`is_long_comment_block` L594；`extract_attached_comments` L599；`flush_unattached_comments` L650；`parse_statements` L665；`node_is_require_call` L723；`new_type` L893；`new_typedecl` L897；`set_declname` L903；`parse_newtype` L915；`block_to_constructor` L1294；`add_string_field` L1315；`add_number_field` L1326；`ast` L1641；`ast.parse_blocks` L1641；`ast` L1664；`ast.parse` L1664；`ast` L1668；`ast.parse_program_block` L1668；`new_generic` L1672；`new_tuple` L1679；`new_nominal` L1686；`store_field_in_record` L1775；`basetype` L1824；`store_comment_for_poly` L1833；`parse_field_list` L1908；`ast` L2199；`ast.parse_type` L2199；`ast` L2203；`ast.parse_type_list` L2203；`ast` L2207；`ast.operator` L2207；`ast` L2211；`ast.node_is_funcall` L2211；`ast` L2215；`ast.node_is_require_call` L2215；`ast` L2230；`ast.node_at` L2230

## src/compiler/core/attributes.lua

大小 270 字节；行数 20；SHA-256 `6501a0dbb9eaca825214313789b137844961af8279ad7189974f6a902e429fcf`。

## src/compiler/core/block.lua

大小 5658 字节；行数 439；SHA-256 `41c4af924ca63dd4fa43194432481f752e87cfa2edca195c66bf64382859b320`。

## src/compiler/core/check/check.lua

大小 3837 字节；行数 156；SHA-256 `cf19f9123c7ce6de53bd56535dc91894699f927daa78cf506677359837b40e92`。

`internal_compiler_check` L39；`store_type_after` L58；`debug_type_after` L72；`patch_visitors` L81；`check` L102；`check.check` L102

## src/compiler/core/check/context.lua

大小 68577 字节；行数 2518；SHA-256 `3cc18916f8df37946164a9a4a5fbac627a1d1316a291946a99bd329f2202333d`。

`Context` L179；`Context:add_error` L179；`Context` L185；`Context:invalid_at` L185；`Context` L189；`Context:add_errors_prefixing` L189；`Context` L193；`Context:add_warning` L193；`get_real_var_from_lower_scope` L199；`Context` L208；`Context:find_var` L208；`Context` L247；`Context:simulate_g` L247；`unwrap_for_find_type` L265；`Context` L275；`Context:find_type` L275；`Context` L316；`Context:assert_resolved_typevars_at` L316；`Context` L334；`Context:infer_at` L334；`Context` L348；`Context:infer_emptytable` L348；`Context` L358；`Context:infer_emptytable_from_unresolved_value` L358；`Context` L370；`Context:check_if_redeclaration` L370；`clear_resolved_typeargs` L411；`Context` L424；`Context:resolve_typevars` L424；`specialize_var` L444；`Context` L470；`Context:add_var` L470；`Context` L509；`Context:add_implied_var` L509；`Context` L514；`Context:fresh_typeargs` L514；`Context` L523；`Context:find_var_type` L523；`unresolved_typeargs_for` L541；`Context` L550；`Context:apply_generic` L550；`Context` L578；`Context:add_self_type` L578；`Context` L582；`Context:widen_in_scope` L582；`Context` L636；`Context:widen_back_var` L636；`Context` L652；`Context:collect_if_widens` L652；`Context` L665；`Context:widen_all` L665；`Context` L675；`Context:begin_scope` L675；`Context` L683；`Context:begin_implied_scope` L683；`Context` L687；`Context:end_scope` L687；`Context` L747；`Context:end_implied_scope` L747；`Context` L751；`Context:begin_scope_transaction` L751；`Context` L757；`Context:rollback_scope_transaction` L757；`Context` L772；`Context:commit_scope_transaction` L772；`find_nominal_type_decl` L796；`check_metatable_contract` L841；`match_typevals` L862；`Context` L907；`Context:resolve_nominal` L907；`Context` L916；`Context:resolve_typealias` L916；`Context` L959；`Context:arg_check` L959；`Context` L994；`Context:to_structural` L994；`Context` L1005；`Context:arraytype_from_list` L1005；`Context` L1025；`Context:arraytype_from_tuple` L1025；`Context` L1033；`Context:type_of_self` L1033；`Context` L1042；`Context:is_a` L1042；`Context` L1047；`Context:same_type` L1047；`Context` L1070；`Context:same_in_all_union_entries` L1070；`Context` L1086；`Context:same_call_mt_in_all_union_entries` L1086；`Context` L1102；`Context:resolve_for_call` L1102；`mark_invalid_typeargs` L1157；`infer_emptytables` L1170；`check_func_type_list` L1200；`is_method_mismatch` L1256；`Context` L1297；`Context:iterate_poly` L1297；`fail_poly_call_arity` L1315；`should_warn_dot` L1376；`Context` L1392；`Context:type_check_function_call` L1392；`Context` L1475；`Context:resolve_self` L1475；`add_interface_fields` L1495；`collect_interfaces` L1510；`Context` L1539；`Context:expand_interfaces` L1539；`Context` L1623；`Context:begin_temporary_record_types` L1623；`Context` L1638；`Context:end_temporary_record_types` L1638；`Context` L1650；`Context:check_metamethod` L1650；`Context` L1693；`Context:match_record_key` L1693；`assigned_anywhere` L1788；`Context` L1822；`Context:widen_all_unions` L1822；`Context` L1836；`Context:add_global` L1836；`Context` L1864；`Context:add_internal_function_variables` L1864；`Context` L1878；`Context:add_function_definition_for_recursion` L1878；`Context` L1886；`Context:end_function_scope` L1886；`Context` L1891；`Context:match_all_record_field_names` L1891；`Context` L1912；`Context:type_check_index` L1912；`Context` L2033；`Context:expand_type` L2033；`Context` L2068；`Context:find_record_to_extend` L2068；`Context` L2113；`Context:get_self_type` L2113；`Context` L2156；`Context:apply_facts` L2156；`Context` L2175；`Context:apply_facts_from` L2175；`Context` L2179；`Context:dismiss_unresolved` L2179；`Context` L2193；`Context:type_check_funcall` L2193；`Context` L2212；`Context:missing_initializer` L2212；`Context` L2224；`Context:infer_negation_of_if_blocks` L2224；`Context` L2235；`Context:determine_declaration_type` L2235；`Context` L2324；`Context:check_assignment` L2324；`aliasing_variable` L2373；`recurse_type_declaration` L2385；`Context` L2430；`Context:get_typedecl` L2430；`Context` L2447；`Context:is_pending_global` L2447；`set_feat` L2454；`Context` L2461；`Context.new` L2461

## src/compiler/core/check/node_checker.lua

大小 163 字节；行数 34；SHA-256 `890848428d4a31d7f6e3fb9ac11180007deb2c08d68f5dcee67ec6c3f901941c`。

## src/compiler/core/check/relations.lua

大小 27092 字节；行数 1006；SHA-256 `cf08bc7e369f78d11d9016363d225a002aa0e9d7da6bedc370028614a2d1f898`。

`compare_true` L44；`compare_map` L62；`compare_or_infer_typevar` L94；`subtype_record` L138；`eqtype_record` L182；`compare_true_inferring_emptytable` L205；`compare_true_inferring_emptytable_if_not_userdata` L211；`is_in_interface_list` L218；`a_is_interface_b` L232；`are_same_unresolved_global_type` L254；`fail_nominals` L263；`nominal_found_type` L279；`has_all_types_of` L335；`exists_supertype_in` L487；`forall_are_subtype_of` L496；`subtype_nominal` L506；`subtype_array` L516；`relations` L947；`relations.compare_types` L947；`relations` L985；`relations.lax_type_priorities` L985；`relations` L991；`relations.lax_subtype_relations` L991

## src/compiler/core/check/require_file.lua

大小 4157 字节；行数 141；SHA-256 `b2741473a4636bfba5783984904336c58dfe64879cd2f954e087964653ca53a3`。

`search_for` L33；`require_file` L66；`require_file.search_module` L66；`a_circular_require` L100；`require_file` L104；`require_file.search_and_load` L104；`require_file` L125；`require_file.require_module` L125

## src/compiler/core/check/special_functions.lua

大小 21626 字节；行数 750；SHA-256 `b4e384956ff27ae8a449ce3e708b1c3be2608c87b133b82b9acb9a74bb5df2f7`。

`special_pcall_xpcall` L35；`pattern_findclassend` L107；`parse_pattern_string` L188；`parse_format_string` L264；`pack_string_skipnum` L301；`parse_pack_string` L306

## src/compiler/core/check/type_checker.lua

大小 214 字节；行数 85；SHA-256 `b37d9b48f46516c05d9235b9bea0e6a506fcc7cb3984003369a0c32f3ce7b6ba`。

## src/compiler/core/check/visitors.lua

大小 83425 字节；行数 2712；SHA-256 `5d4d3a743d5f6932ddcec312ec4f542445b5f44c4cb6ef332fbe88ff674d6003`。

`resolve_typedecl` L341；`end_scope_and_none_type` L352；`type_is_closable` L375；`expr_is_definitely_not_closable` L398；`make_is_node` L401；`convert_is_of_union_to_or_of_is` L413；`flat_tuple` L435；`get_assignment_values` L464；`is_localizing_a_variable` L489；`set_expected_types_to_decltuple` L497；`is_positive_int` L529；`infer_table_literal` L533；`total_check_key` L726；`total_record_check` L735；`total_map_check` L747；`discard_tuple` L764；`assert_is_a` L771；`count_scope_vars` L786；`after_literal` L2398；`ensure_is_method_self` L2444

## src/compiler/core/debug.lua

大小 3566 字节；行数 123；SHA-256 `a8dc14a6c679c41f1222e8f930afc44902a1ea82cb1136ac297700a804a52281`。

`tldebug` L6；`tldebug.write` L6；`tldebug` L16；`tldebug.flush` L16；`loc` L74；`tldebug` L78；`tldebug.indent_push` L78；`tldebug` L99；`tldebug.indent_pop` L99

## src/compiler/core/default/prelude.wd

大小 1492 字节；行数 56；SHA-256 `19ed55065acf34c2da28b43b6a61acb9ebcaec0ed16e50d1d9d8d2a9a0ab8a85`。

`metatable` L17；`Mode` L19

## src/compiler/core/default/stdlib.wd

大小 15210 字节；行数 450；SHA-256 `214353ac25600bec1675ba9d04a14d9633bac2e73a2137391616ef29110554e1`。

`FileStringMode` L13；`FileNumberMode` L17；`FileMode` L21；`coroutine` L25；`Function` L27；`debug` L38；`GetInfoTable` L40；`HookEvent` L58；`HookFunction` L62；`AnyFunction` L64；`io` L100；`OpenMode` L102；`FileType` L108；`FILE` L141；`SeekWhence` L145；`SetVBufMode` L149；`math` L176；`Numeric` L178；`os` L233；`DateTable` L235；`DateMode` L246；`package` L266；`string` L278；`table` L305；`SortFunction` L307；`PackTable` L308；`utf8` L334；`StandardLibrary` L343；`CollectGarbageCommand` L345；`CollectGarbageSetValue` L351；`CollectGarbageIsRunning` L357；`LoadFunction` L361；`LoadMode` L363；`XpcallMsghFunction` L367

## src/compiler/core/environment.lua

大小 6715 字节；行数 310；SHA-256 `d5a4dd2a9c206f3926ee376bb32e9e97c7832f060b2df209dfc1125837b04eb6`。

`environment` L101；`environment.set_require_module_fn` L101；`empty_environment` L105；`declare_globals` L117；`load_precompiled_default_env` L128；`environment` L140；`environment.new` L140；`environment` L154；`environment.for_runtime` L154；`set_special_function` L189；`environment` L194；`environment.construct` L194；`environment` L279；`environment.load_module` L279；`environment` L289；`environment.register` L289；`environment` L295；`environment.register_failed` L295

## src/compiler/core/errors.lua

大小 1747 字节；行数 101；SHA-256 `fc68898d1e6f15208212a07a895b509696cc10b53fdcaab6ac41a3a8cf9916a9`。

`errors` L3；`errors.new` L3；`errors` L45；`errors.at` L45；`errors` L54；`errors.any` L54；`errors` L62；`errors.clear_redundant_errors` L62

## src/compiler/core/facts.lua

大小 10622 字节；行数 510；SHA-256 `ffd1a6f9011959dcc70ecf31d442358c17442db1dbca17d8d4d4630c383ad326`。

`facts` L202；`facts.facts_and` L202；`facts` L209；`facts.facts_or` L209；`facts` L213；`facts.facts_not` L213；`unite_types` L221；`intersect_types` L226；`resolve_if_union` L251；`subtract_types` L259；`invalid_from` L298；`facts` L405；`facts.eval_fact` L405；`FactDatabase` L463；`FactDatabase.new` L463；`FactDatabase` L471；`FactDatabase:set_truthy` L471；`FactDatabase` L475；`FactDatabase:set_is` L475；`FactDatabase` L479；`FactDatabase:set_eq` L479；`FactDatabase` L483；`FactDatabase:set_or` L483；`FactDatabase` L487；`FactDatabase:set_not` L487；`FactDatabase` L491；`FactDatabase:set_and` L491；`FactDatabase` L495；`FactDatabase:set_from` L495；`FactDatabase` L501；`FactDatabase:unset` L501；`FactDatabase` L505；`FactDatabase:get` L505

## src/compiler/core/gen/lua_compat.lua

大小 10765 字节；行数 316；SHA-256 `d05738ac55894abf26c032703f313632c66f87e18b235b6e30163616212da7b9`。

`add_compat_entries` L32；`load_code` L46；`req` L57；`convert_node_to_compat_call` L91；`convert_node_to_compat_mt_call` L103；`shadow_control_var` L123；`adjust_code` L142；`lua_compat` L299；`lua_compat.apply` L299

## src/compiler/core/gen/lua_generator.lua

大小 26132 字节；行数 853；SHA-256 `2b8d284c2ce88790bd7bdb2b84649456f3b640bb9aa162c94c7c5d9b2f52afe7`。

`lua_generator` L94；`lua_generator.generate` L94；`increment_indent` L99；`decrement_indent` L117；`add_string` L130；`add_child` L139；`concat_output` L167；`print_record_def` L176；`emit_exactly` L212；`starts_with_longstring` L227；`drop_initial_indentation` L232；`add_block` L247；`after_function` L274

## src/compiler/core/gen/targets.lua

大小 462 字节；行数 25；SHA-256 `efbaba8fd7b0682b6678e670146f5289edd4d37951cf9253120794d9000afbb9`。

`targets` L3；`targets.detect` L3

## src/compiler/core/init.lua

大小 7111 字节；行数 406；SHA-256 `f8710a786570670245d1ca3b392fc2988785ea8c5b4999e95ad8cb46a3b54818`。

`module_from_result` L159；`Compiler` L184；`Compiler:input` L184；`Compiler` L199；`Compiler:open` L199；`Compiler` L213；`Compiler:require` L213；`Compiler` L224；`Compiler:enable_type_reporting` L224；`Compiler` L229；`Compiler:get_type_report` L229；`Compiler` L237；`Compiler:loaded_files` L237；`Compiler` L245；`Compiler:recall` L245；`Input` L254；`Input:lex` L254；`Input` L268；`Input:parse` L268；`Input` L273；`Input:check` L273；`Input` L287；`Input:gen` L287；`TokenList` L296；`TokenList:get_token_at` L296；`TokenList` L304；`TokenList:parse` L304；`ParseTree` L321；`ParseTree:check` L321；`Module` L350；`Module:gen` L350；`core` L358；`core.compiler` L358；`core` L379；`core.loader` L379；`core` L383；`core.search_module` L383；`core` L393；`core.warning_set` L393；`core` L401；`core.version` L401

## src/compiler/core/input.lua

大小 737 字节；行数 32；SHA-256 `fd32c67b48b61f7668b6ecebc6bf75718509f23c0af194da3aecd7fe9c4a2cba`。

`input` L12；`input.check` L12

## src/compiler/core/lexer.lua

大小 21722 字节；行数 836；SHA-256 `33ed934a9de607d1ae029dec2b1c853a70e1e4e0d6e8284a2dc3e37d5ebb22ef`。

`lex_string_escape` L241；`begin_token` L295；`end_token` L302；`end_token_identifier` L315；`end_token_prev` L329；`end_token_here` L343；`drop_token` L358；`add_syntax_error` L362；`add_comment` L372

## src/compiler/core/loader.lua

大小 2316 字节；行数 71；SHA-256 `ebbf6244e0e85fbb2f7d06f1304c001f153f949689627f0acbbb09df84a3bbe7`。

`env_for` L10；`loader` L41；`loader.load` L41

## src/compiler/core/macro_eval.lua

大小 13403 字节；行数 434；SHA-256 `163237437aa7c5eb84bcb1f7b1aa5ea87ae8eb363d173a1c1fa7f4d73141ac67`。

`children_iter` L14；`children` L50；`clone_value` L54；`reanchor_block_positions` L71；`macro_eval` L91；`macro_eval.new_env` L91；`is_statement_kind` L174；`add_for_shadows` L181；`at` L195；`compile_local_macro` L215；`invoke_macro` L353；`macro_eval` L415；`macro_eval.compile_all_and_expand` L415

## src/compiler/core/macroexps.lua

大小 3324 字节；行数 139；SHA-256 `5c6285031a823a7c026d8664bb7136c338f737f878c85ab56d1428ab26b8a4ba`。

`traverse_macroexp` L21；`macroexps` L63；`macroexps.expand` L63；`macroexps` L112；`macroexps.check_arg_use` L112；`macroexps` L126；`macroexps.apply` L126

## src/compiler/core/metamethods.lua

大小 732 字节；行数 40；SHA-256 `0115d7940bb3debd46d09284241eb3806d365e90a45483bd92f797ac26be17a9`。

## src/compiler/core/package_loader.lua

大小 1993 字节；行数 55；SHA-256 `fefa1a5468240e5eb69de0e934b30e45c518fbbe29cbfa7f0e22aad8026ffb59`。

`tl_package_loader` L11；`package_loader` L49；`package_loader.install_loader` L49

## src/compiler/core/parser.lua

大小 1659 字节；行数 71；SHA-256 `b9286e6e0b126db52a4a79552cec530a7baeb15375decbe92e75f0368bc71222`。

`parser` L48；`parser.parse` L48；`parser` L60；`parser.parse_program` L60

## src/compiler/core/precompiled/default_env.lua

大小 115201 字节；行数 73；SHA-256 `b3d8dd5a30e2fbc5062444dd1f0a5a5e8f8fd4f1f18c8947c458726da95048f7`。

## src/compiler/core/reader.lua

大小 86887 字节；行数 2771；SHA-256 `8d1f9af2f44eb92e2bf4eefd8b86651a8a3efd927979fb8e472cdf18fcee148b`。

`lang_heuristic` L41；`is_macro_quote_token` L59；`unquote` L63；`reader` L83；`reader.node_is_require_call` L83；`reader` L104；`reader.node_is_funcall` L104；`fail` L150；`end_at` L160；`verify_tk` L165；`verify_end` L172；`new_block` L198；`new_type` L211；`make_comment_block` L216；`collect_comment_blocks` L232；`new_generic` L244；`new_typedecl` L251；`new_tuple` L257；`new_nominal` L263；`verify_kind` L272；`skip` L279；`failskip` L294；`read_type_body` L300；`skip_type_body` L322；`read_table_value` L330；`read_table_item` L353；`read_list` L412；`read_bracket_list` L469；`read_table_literal` L476；`read_macro_args_with_sig` L481；`read_item` L484；`try_parse_until` L520；`read_trying_list` L623；`read_anglebracket_list` L654；`read_typearg` L679；`read_return_types` L694；`read_function_type` L714；`read_simple_type_or_nominal` L744；`read_base_type` L805；`read_function_args_rets_body` L931；`read_function_value` L944；`skip_any_function` L950；`read_literal` L1063；`after_valid_prefixexp` L1190；`failstore` L1199；`P` L1205；`read_variable_name` L1505；`read_argument` L1540；`read_argument_type` L1601；`read_identifier` L1671；`read_local_function` L1679；`read_if_block` L1687；`read_if` L1710；`read_while` L1733；`read_fornum` L1743；`read_forin` L1762；`read_for` L1782；`read_repeat` L1790；`read_do` L1800；`read_break` L1809；`read_goto` L1815；`read_label` L1824；`read_return` L1850；`read_macroexp` L1945；`read_where_clause` L1968；`read_array_interface_type` L1998；`extract_userdata_from_interface_list` L2011；`read_newtype` L2202；`read_assignment_expression_list` L2222；`read_variable` L2242；`read_variable_declarations` L2286；`read_type_require` L2316；`read_special_type_declaration` L2334；`read_type_constructor` L2396；`skip_type_declaration` L2432；`read_local_macroexp` L2436；`read_local_macro` L2446；`read_local` L2491；`read_global` L2507；`read_name_piece` L2539；`read_pragma` L2595；`type_needs_local_or_global` L2632；`reader` L2694；`reader.read_program` L2694；`check_macro_arity` L2723；`reader` L2762；`reader.read` L2762

## src/compiler/core/reader_api.lua

大小 228 字节；行数 13；SHA-256 `fbfad425be04d6e2994a5bf64c1ae631ef0e49490c7a0e7173d51243279ea997`。

## src/compiler/core/traversal.lua

大小 13335 字节；行数 542；SHA-256 `6e7b48d0f1962787d82495b527543d47dda857c816939d4e82b8bac994550092`。

`traversal` L29；`traversal.fields_of` L29；`aggregate_type_walker` L86；`record_like_type_walker` L94；`recurse_typeargs` L257；`extra_callback` L265；`traversal` L297；`traversal.traverse_nodes` L297；`walk_children` L307；`walk_vars_exps` L313；`walk_named_function` L324

## src/compiler/core/type_errors.lua

大小 9734 字节；行数 365；SHA-256 `a1fc188a9a962eaeaa9497ce2f54244a023e5dbf44bda4fecafe4cf2f55d8d20`。

`Errors` L45；`Errors.new` L45；`insert_error` L55；`Errors` L67；`Errors:add` L67；`Errors` L86；`Errors:node_context` L86；`Errors` L93；`Errors:string_context` L93；`Errors` L99；`Errors:get_context` L99；`Errors` L107；`Errors:add_in_context` L107；`Errors` L115；`Errors:collect` L115；`Errors` L122；`Errors:add_warning` L122；`Errors` L133；`Errors:invalid_at` L133；`Errors` L138；`Errors:add_unknown` L138；`Errors` L142；`Errors:redeclaration_warning` L142；`var_should_be_ignored_for_warnings` L153；`user_facing_variable_description` L162；`Errors` L170；`Errors:unused_warning` L170；`Errors` L184；`Errors:add_prefixing` L184；`ensure_not_abstract_type` L209；`type_errors` L222；`type_errors.ensure_not_abstract` L222；`check_var_usage` L233；`Errors` L294；`Errors:check_var_usage` L294；`Errors` L322；`Errors:add_unknown_dot` L322；`Errors` L329；`Errors:fail_unresolved_labels` L329；`Errors` L339；`Errors:fail_unresolved_nominals` L339；`Errors` L353；`Errors:check_redeclared_key` L353

## src/compiler/core/type_reporter.lua

大小 11515 字节；行数 549；SHA-256 `915921ce40cd01a2f9eb8a836cf97bddc1c35d39a449c149f8833a3a46cf34d3`。

`mark_array` L187；`type_reporter` L194；`type_reporter.new` L194；`TypeReporter` L227；`TypeReporter:store_function` L227；`TypeReporter` L242；`TypeReporter:get_typenum` L242；`TypeReporter` L346；`TypeReporter:add_field` L346；`TypeReporter` L353；`TypeReporter:set_ref` L353；`TypeReporter` L359；`TypeReporter:get_collector` L359；`TypeReporter` L429；`TypeReporter:store_result` L429；`TypeReporter` L504；`TypeReporter:get_report` L504；`TypeReport` L508；`TypeReport:symbols_in_scope` L508；`find` L514；`le` L515

## src/compiler/core/types.lua

大小 26204 字节；行数 1319；SHA-256 `55628c8d962e06b3bad28ae04cd7852d376c88fb59f28797c5ced25b285892b8`。

`is_numeric_type` L16；`is_unknown` L480；`show_typevar` L485；`show_fields` L491；`show_type_base` L518；`show` L525；`inferred_msg` L683；`new_typeid` L710；`a_type` L715；`a_function` L728；`a_vararg` L733；`raw_type` L743；`shallow_copy_new_type` L753；`edit_type` L766；`type_for_union` L776；`types` L801；`types.is_valid_union` L801；`types` L864；`types.error` L864；`types` L1082；`types.internal_typevar_ctr` L1082；`types` L1111；`types.fresh_typeargs` L1111；`types` L1127；`types.untuple` L1127；`types` L1144；`types.unite` L1144；`types` L1201；`types.resolve_for_special_function` L1201；`types` L1213；`types.drop_constant_value` L1213；`types` L1226；`types.type_at` L1226；`types` L1232；`types.wrap_generic_if_typeargs` L1232；`types` L1244；`types.show_arity` L1244；`types` L1257；`types.typedecl_to_nominal` L1257；`ensure_not_method` L1276；`types` L1293；`types.internal_get_state` L1293；`types` L1297；`types.internal_force_state` L1297

## src/compiler/core/util.lua

大小 1216 字节；行数 48；SHA-256 `483b5b07a0f22794ca4a6b5a11c7b97ab71fa8da10c7f40768f23ec33fd07b83`。

`util` L6；`util.binary_search` L6；`util` L30；`util.shallow_copy_table` L30；`util` L38；`util.sorted_keys` L38

## src/compiler/core/variables.lua

大小 1023 字节；行数 81；SHA-256 `03739d0a35ef82663ea54b8d844510f9f7bec33f1909c441470d117b47803dfa`。

`variables` L15；`variables.has_var_been_used` L15；`close_nested_records` L56；`variables` L71；`variables.close_types` L71

## tools/build_ws_core_stdlib.lua

大小 14019 字节；行数 450；SHA-256 `683c2637b2190987f5058876abe58ef838a26a0e55b0ee5e405cd3a8cab79735`。

`sha256` L52；`rotate` L65；`default_sort` L136；`sortedpairs` L150；`is_dot` L167；`calc_rc` L181；`should_inline_string` L207；`load_top_strings` L213；`get_string` L238；`put_k_v` L261；`print_table_to` L289；`flush_vars_vals` L344
