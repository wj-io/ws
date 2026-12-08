# vendor 实现文件与符号索引

基线 HEAD `9492372c896a1489b9218b21fe82fbe12fbb291b`；工作区文件哈希是本次同步捕获的实际字节。

符号为词法提取的定位辅助（含内部函数），不等同公开 API 或完整语义分析。完整接口契约见功能节点。

## patches/lua/local-series.json

大小 595 字节；行数 12；SHA-256 `3e343335612ab47759f05c2baa91d57fb99beea5514904dfdf32870908581c90`。

## patches/lua/local/0001-fstring-oom.patch

大小 1138 字节；行数 35；SHA-256 `df167201bfb03dec390f3b61b222b804bbd4d11f416277b35f8e0215dee42238`。

## tools/prepare_lua.py

大小 7846 字节；行数 163；SHA-256 `dd218ebb71f3736996c84be01096581badd5435283fd5141203870fc2b0281d8`。

`digest` L18；`tree_hashes` L22；`verify` L28；`main` L79

## tools/prepare_yaml.py

大小 3775 字节；行数 91；SHA-256 `dee5242a8459046b3ce16d144caae6d5ac2a54cb25d94d54abe9dc76d20e74f3`。

`digest` L23；`verify` L27；`main` L45

## tools/run_upstream_tests.py

大小 1471 字节；行数 31；SHA-256 `e295ab7fdbd89c4a936d19c084b44a42755fe4953723df06d3fd1ba602bc431d`。

## vendor/archives/lua-5.5.1-tests.tar.gz

大小 150553 字节；行数 二进制；SHA-256 `da07b543872dc0bb2ff12aabd0c248578d78df3eb6b67efdc537a46d455c7f31`。

## vendor/archives/lua-5.5.1.tar.gz

大小 398643 字节；行数 二进制；SHA-256 `1c4b4068d67061f2a2231ad2b5422e77acea1487ea9890f6320af614f4373dce`。

## vendor/libyaml/0.2.5/Changes

大小 10875 字节；行数 372；SHA-256 `9b81db468ba6d1bf360a561e325260801b8c00dcc78708ef2fb72fd04a3138d5`。

## vendor/libyaml/0.2.5/License

大小 1101 字节；行数 20；SHA-256 `c40112449f254b9753045925248313e9270efa36d226b22d82d4cc6c43c57f29`。

## vendor/libyaml/0.2.5/ReadMe.md

大小 1076 字节；行数 46；SHA-256 `2599eb83c4a5c2ae6f939344bc893ffd45b6761fd593e0f7630c850e23957a83`。

## vendor/libyaml/0.2.5/include/config.h.in

大小 2033 字节；行数 79；SHA-256 `9b5c2ebd22cd05365f0d1af44c859f022c70e80dd3607d09e87546e01a162a85`。

## vendor/libyaml/0.2.5/include/yaml.h

大小 54439 字节；行数 1985；SHA-256 `de39c9fc2b2c8584775e6d0dc0f13c8e778ceba47d419cff9d85465ca35d6954`。

## vendor/libyaml/0.2.5/src/api.c

大小 36609 字节；行数 1393；SHA-256 `71f9263a2c77237762c8fa5e7c3d2bdd35723ecf1e2898222c7a603a5bf3f2db`。

`yaml_string_read_handler` L248；`yaml_file_read_handler` L274；`yaml_string_write_handler` L419；`yaml_file_write_handler` L445；`yaml_check_utf8` L625

## vendor/libyaml/0.2.5/src/dumper.c

大小 10067 字节；行数 394；SHA-256 `56fe41a1db73e1b9342b9381856e1fade8ea339a0b723bef90e7e1e8638bc441`。

`yaml_emitter_delete_document_and_anchors` L166；`yaml_emitter_anchor_node` L206；`yaml_emitter_generate_anchor` L247；`yaml_emitter_dump_node` L263；`yaml_emitter_dump_alias` L300；`yaml_emitter_dump_scalar` L315；`yaml_emitter_dump_sequence` L338；`yaml_emitter_dump_mapping` L368

## vendor/libyaml/0.2.5/src/emitter.c

大小 66955 字节；行数 2358；SHA-256 `fbec4f702153929ad1421636ab0f5ecded140f0f37014d5ab3c65dfecd7e0743`。

`yaml_emitter_set_emitter_error` L267；`yaml_emitter_need_more_events` L308；`yaml_emitter_append_tag_directive` L363；`yaml_emitter_increase_indent` L402；`yaml_emitter_state_machine` L423；`yaml_emitter_emit_stream_start` L494；`yaml_emitter_emit_document_start` L551；`yaml_emitter_emit_document_content` L690；`yaml_emitter_emit_document_end` L704；`yaml_emitter_emit_flow_sequence_item` L745；`yaml_emitter_emit_flow_mapping_key` L794；`yaml_emitter_emit_flow_mapping_value` L857；`yaml_emitter_emit_block_sequence_item` L882；`yaml_emitter_emit_block_mapping_key` L916；`yaml_emitter_emit_block_mapping_value` L961；`yaml_emitter_emit_node` L986；`yaml_emitter_emit_alias` L1021；`yaml_emitter_emit_scalar` L1037；`yaml_emitter_emit_sequence_start` L1060；`yaml_emitter_emit_mapping_start` L1084；`yaml_emitter_check_empty_document` L1108；`yaml_emitter_check_empty_sequence` L1118；`yaml_emitter_check_empty_mapping` L1132；`yaml_emitter_check_simple_key` L1146；`yaml_emitter_select_scalar_style` L1197；`yaml_emitter_process_anchor` L1259；`yaml_emitter_process_tag` L1277；`yaml_emitter_process_scalar` L1312；`yaml_emitter_analyze_version_directive` L1351；`yaml_emitter_analyze_tag_directive` L1370；`yaml_emitter_analyze_anchor` L1421；`yaml_emitter_analyze_tag` L1457；`yaml_emitter_analyze_scalar` L1500；`yaml_emitter_analyze_event` L1700；`yaml_emitter_write_bom` L1775；`yaml_emitter_write_indent` L1787；`yaml_emitter_write_indicator` L1807；`yaml_emitter_write_anchor` L1832；`yaml_emitter_write_tag_handle` L1849；`yaml_emitter_write_tag_content` L1870；`yaml_emitter_write_plain_scalar` L1918；`yaml_emitter_write_single_quoted_scalar` L1984；`yaml_emitter_write_double_quoted_scalar` L2050；`yaml_emitter_write_block_scalar_hints` L2206；`yaml_emitter_write_literal_scalar` L2264；`yaml_emitter_write_folded_scalar` L2303

## vendor/libyaml/0.2.5/src/loader.c

大小 14091 字节；行数 544；SHA-256 `68424f0b29e16434e7f2c0838b26dd4b68e04b567ad40f4f4c1bc61cd8e93479`。

`yaml_parser_set_composer_error` L138；`yaml_parser_set_composer_error_context` L153；`yaml_parser_delete_aliases` L171；`yaml_parser_load_document` L184；`yaml_parser_load_nodes` L216；`yaml_parser_register_anchor` L263；`yaml_parser_load_node_add` L298；`yaml_parser_load_alias` L350；`yaml_parser_load_scalar` L374；`yaml_parser_load_sequence` L414；`yaml_parser_load_sequence_end` L461；`yaml_parser_load_mapping` L482；`yaml_parser_load_mapping_end` L529

## vendor/libyaml/0.2.5/src/parser.c

大小 45039 字节；行数 1375；SHA-256 `b418ed8d6ef7e86dbd0e59c8dc7a00c8e48200b0252dd41e25d00d4616c7b2dc`。

`yaml_parser_set_parser_error` L195；`yaml_parser_set_parser_error_context` L206；`yaml_parser_state_machine` L225；`yaml_parser_parse_stream_start` L312；`yaml_parser_parse_document_start` L341；`yaml_parser_parse_document_content` L439；`yaml_parser_parse_document_end` L469；`yaml_parser_parse_node` L528；`yaml_parser_parse_block_sequence_entry` L725；`yaml_parser_parse_indentless_sequence_entry` L783；`yaml_parser_parse_block_mapping_key` L833；`yaml_parser_parse_block_mapping_value` L898；`yaml_parser_parse_flow_sequence_entry` L948；`yaml_parser_parse_flow_sequence_entry_mapping_key` L1009；`yaml_parser_parse_flow_sequence_entry_mapping_value` L1039；`yaml_parser_parse_flow_sequence_entry_mapping_end` L1070；`yaml_parser_parse_flow_mapping_key` L1099；`yaml_parser_parse_flow_mapping_value` L1169；`yaml_parser_process_empty_scalar` L1205；`yaml_parser_process_directives` L1228；`yaml_parser_append_tag_directive` L1341

## vendor/libyaml/0.2.5/src/reader.c

大小 16680 字节；行数 469；SHA-256 `c428a44b177391557bdf49177c1dc0216edf2a2bbe0e24ca2ef2725ef7f01e9d`。

`yaml_parser_set_reader_error` L25；`yaml_parser_determine_encoding` L50；`yaml_parser_update_raw_buffer` L93

## vendor/libyaml/0.2.5/src/scanner.c

大小 99234 字节；行数 3598；SHA-256 `bc3b30ceec0c696925e9703845874d7fafefb42bfbd3006dc4a02fc6d646f2d1`。

`yaml_parser_set_scanner_error` L782；`yaml_parser_fetch_next_token` L860；`yaml_parser_stale_simple_keys` L1056；`yaml_parser_save_simple_key` L1097；`yaml_parser_remove_simple_key` L1134；`yaml_parser_increase_flow_level` L1161；`yaml_parser_decrease_flow_level` L1187；`yaml_parser_roll_indent` L1205；`yaml_parser_unroll_indent` L1258；`yaml_parser_fetch_stream_start` L1291；`yaml_parser_fetch_stream_end` L1329；`yaml_parser_fetch_directive` L1367；`yaml_parser_fetch_document_indicator` L1403；`yaml_parser_fetch_flow_collection_start` L1448；`yaml_parser_fetch_flow_collection_end` L1491；`yaml_parser_fetch_flow_entry` L1534；`yaml_parser_fetch_block_entry` L1569；`yaml_parser_fetch_key` L1630；`yaml_parser_fetch_value` L1683；`yaml_parser_fetch_anchor` L1765；`yaml_parser_fetch_tag` L1795；`yaml_parser_fetch_block_scalar` L1826；`yaml_parser_fetch_flow_scalar` L1857；`yaml_parser_fetch_plain_scalar` L1888；`yaml_parser_scan_to_next_token` L1919；`yaml_parser_scan_directive` L1995；`yaml_parser_scan_directive_name` L2111；`yaml_parser_scan_version_directive_value` L2162；`yaml_parser_scan_version_directive_number` L2209；`yaml_parser_scan_tag_directive_value` L2256；`yaml_parser_scan_anchor` L2320；`yaml_parser_scan_tag` L2386；`yaml_parser_scan_tag_handle` L2503；`yaml_parser_scan_tag_uri` L2570；`yaml_parser_scan_uri_escapes` L2671；`yaml_parser_scan_block_scalar` L2740；`yaml_parser_scan_block_scalar_breaks` L2962；`yaml_parser_scan_flow_scalar` L3024；`yaml_parser_scan_plain_scalar` L3397

## vendor/libyaml/0.2.5/src/writer.c

大小 4044 字节；行数 141；SHA-256 `44a75c870a0b7039e37b457850b31748a69ce3bf1bf39950e7b855acef472de2`。

`yaml_emitter_set_writer_error` L18

## vendor/libyaml/0.2.5/src/yaml_private.h

大小 30504 字节；行数 684；SHA-256 `8dffe95c784665eba4ee88169456ebd41137a6d80ad13d536df6ad10d7a4d459`。

## vendor/libyaml/0.2.5/tests/run-parser-test-suite.c

大小 5803 字节；行数 189；SHA-256 `4a64588531ac30a837fda5f307436ee4b59ef7623099f540e7746e56466d6428`。

`main` L9；`print_escaped` L162；`usage` L186

## vendor/libyaml/0.2.5/tests/run-parser.c

大小 1174 字节；行数 63；SHA-256 `5bfd46ef7b4ed0e4237f5d8f20661659a3f6b38a1de9bb1d314c196ef47cb294`。

`main` L11

## vendor/libyaml/README.md

大小 841 字节；行数 16；SHA-256 `5db5d5f9af6e046214537aae8d271e8dc1a3bb3d8a121c7ec024dedd2ab5a467`。

## vendor/libyaml/upstream-depth-51843fe.patch

大小 8230 字节；行数 228；SHA-256 `73ecb7b3e4a2421092c798728f40408d89b2f87cf1bdc049e6cfcd4fb5027c21`。

## vendor/libyaml/upstream.lock

大小 1992 字节；行数 31；SHA-256 `3cd7e560d6a32c678cc212e50cfebe3c4b3a3a43b2d9e9fd03db33dde442d20d`。

## vendor/libyaml/yaml-0.2.5.tar.gz

大小 609454 字节；行数 二进制；SHA-256 `c642ae9b75fee120b2d96c712538bd2cf283228d2337df2cf2988e3c02678ef4`。

## vendor/lua-tests/5.5.1/all.lua

大小 7047 字节；行数 289；SHA-256 `f1b8b8075a71e7abc40260f6b9112e8d2a1057772f26374df4bc800d10296309`。

`F` L91；`round` L92；`report` L144

## vendor/lua-tests/5.5.1/api.lua

大小 40029 字节；行数 1416；SHA-256 `1601abc0d700cba2240c123afd513c2bb638e378b7cf11470edbbac8291efce0`。

`tcheck` L12；`checkerr` L18；`foo` L166；`O` L269；`B` L331；`count` L333；`to` L364；`check3` L536；`checkerrnopro` L547；`F` L604；`printlocks` L855；`f` L1053；`newresource` L1191；`check` L1239；`foo` L1330；`gsub` L1353

## vendor/lua-tests/5.5.1/attrib.lua

大小 14029 字节；行数 547；SHA-256 `dd2eb13be29628ac0268cddfafdc6a816edcba6552ae15e8637afc6a79742e52`。

`D` L87；`DC` L93；`createfiles` L97；`removefiles` L108；`import` L250；`xuxu` L321；`f` L365；`f` L425；`foo` L451；`foo` L461；`foo` L509；`foo` L520；`foo` L532

## vendor/lua-tests/5.5.1/big.lua

大小 2148 字节；行数 82；SHA-256 `6396916f2f7c857cf1e1bfa70e5de58bbdbcf44984357c2c4d1578d33eee12e6`。

## vendor/lua-tests/5.5.1/bitwise.lua

大小 10141 字节；行数 363；SHA-256 `ea36f2c261483e85a65dffe41b0674fb92869a6372ac744ed7fea8304e6a8a19`。

`bit` L107；`bit.bnot` L107；`bit` L117；`bit.band` L117；`bit` L128；`bit.bor` L128；`bit` L139；`bit.bxor` L139；`bit` L150；`bit.btest` L150；`bit` L154；`bit.lshift` L154；`bit` L158；`bit.rshift` L158；`bit` L162；`bit.arshift` L162；`bit` L171；`bit.lrotate` L171；`bit` L178；`bit.rrotate` L178；`checkfield` L182；`bit` L190；`bit.extract` L190；`bit` L195；`bit.replace` L195

## vendor/lua-tests/5.5.1/bwcoercion.lua

大小 1792 字节；行数 78；SHA-256 `e74cea2bb42125daca7f5536df31bb2684b74ffcbeb3b1198e31cc257aa659f6`。

`toint` L10；`trymt` L22；`checkargs` L34

## vendor/lua-tests/5.5.1/calls.lua

大小 14874 字节；行数 603；SHA-256 `e0331ba5557c09ba844c11a54810ca7cc01998638316d5192e252a2ab0a2d407`。

`f` L21；`fact` L30；`a` L43；`a:x` L43；`a` L44；`a.y` L44；`a` L55；`a:add` L55；`a` L60；`a.b.c.f1` L60；`a` L62；`a.b.c:f2` L62；`f` L69；`err_on_n` L92；`dummy` L100；`deep` L120；`a` L124；`a:deep` L124；`foo` L128；`foo1` L129；`foo2` L137；`foo` L145；`foo1` L146；`loop` L163；`foo` L175；`u` L209；`a` L249；`g` L268；`f` L270；`unlpack` L282；`equaltab` L289；`f` L298；`ret2` L300；`read1` L329；`cannotload` L337；`get` L377；`h` L421；`t` L497；`t:_012345678901234567890123456789012345678901234567890123456789` L497

## vendor/lua-tests/5.5.1/closure.lua

大小 5784 字节；行数 279；SHA-256 `d03b641a7a7c4cb395762321200532f786e1554395e8499838e702b56d21880a`。

`aux` L10；`f` L17；`f` L63；`f` L118；`f` L152；`t` L229；`c` L230；`v` L231

## vendor/lua-tests/5.5.1/code.lua

大小 14715 字节；行数 504；SHA-256 `b63335ff980dd318f1cc4aa81bbd54952afc7ac3688c7d9042ea4c45e9993663`。

`f` L32；`checkKlist` L39；`foo` L46；`check` L91；`checkR` L104；`checkequal` L112；`checkK` L274；`checkI` L279；`checkF` L285；`f1` L443；`checkints` L487

## vendor/lua-tests/5.5.1/constructs.lua

大小 9946 字节；行数 406；SHA-256 `fd4eeece596bf53ee3a8ed015960dd34f34abcc9991a332e3c4b83a374cb5514`。

`checkload` L7；`check` L120；`f` L131；`f` L168；`f` L204；`g` L211；`f` L222；`g` L231；`g` L234；`foo` L251；`g` L272；`h` L276；`F` L304；`createcases` L361

## vendor/lua-tests/5.5.1/coroutine.lua

大小 34752 字节；行数 1263；SHA-256 `d38f7fa8570abb09154d9bf0d8cea34fee08953f0880f3e9c5a641a826c6dfc9`。

`eqtab` L23；`foo` L34；`foo` L74；`pf` L87；`gen` L100；`filter` L105；`foo` L131；`func2close` L143；`foo` L239；`h` L253；`foo` L258；`new` L296；`f` L369；`g` L372；`f` L385；`dotrace` L407；`foo` L420；`goo` L426；`all` L444；`f` L465；`co_func` L483；`fact` L598；`test` L631；`foo` L652；`val` L857；`new` L897；`run` L907；`run` L996；`test` L1005；`apico` L1060

## vendor/lua-tests/5.5.1/cstack.lua

大小 5391 字节；行数 197；SHA-256 `52ad964a0cf6161c58161d9dd0fcbec81bec949fb7ebd4ea1201c5c978df899c`。

`checkerror` L13；`loop` L22；`f` L36；`foo` L49；`stack` L72；`body` L116；`foo` L135；`err` L155；`f` L167

## vendor/lua-tests/5.5.1/db.lua

大小 26598 字节；行数 1066；SHA-256 `82ed710f0aa5ab23eb86fc0ad73705e6d8f8b0cd9c8a3d1b4da31623c3e40f10`。

`dostring` L7；`test` L19；`f` L21；`dostring` L63；`f` L100；`g` L120；`foo` L135；`checkactivelines` L215；`foo` L264；`foo` L275；`foo` L282；`f` L311；`f` L349；`foo` L368；`g` L382；`f` L414；`g` L421；`f` L441；`collectlocals` L456；`a` L473；`a:f` L473；`foo` L500；`aux` L506；`eqseq` L523；`hook` L536；`foo` L559；`foo1` L561；`getupvalues` L571；`foo1` L585；`foo2` L586；`f` L622；`g` L635；`g1` L637；`h` L639；`foo` L669；`checktraceback` L745；`f` L755；`f` L831；`g` L853；`f` L857；`f` L876；`f` L907；`countlines` L933；`deep` L937；`checkdeep` L945；`foo` L1017

## vendor/lua-tests/5.5.1/errors.lua

大小 22344 字节；行数 782；SHA-256 `57bb9cc9e622b16646f5aec072e4f9295a2401b886e98ad4af21f4bd5b19f53d`。

`checkerr` L12；`doit` L17；`checkmessage` L25；`checksyntax` L32；`checksyntax` L72；`createobj` L122；`main` L372；`f` L391；`checksize` L408；`lineerror` L423；`g` L468；`f` L469；`stxlineerror` L518；`auxy` L547；`YY` L548；`checkstackmessage` L553；`g` L569；`f` L594；`loop` L604；`err` L624；`f` L652；`testrep` L713；`gencode` L715

## vendor/lua-tests/5.5.1/events.lua

大小 13048 字节；行数 523；SHA-256 `90449c1607a12a7c1841123a68237e0d23b7d6e109b8c445937fcd99306897c9`。

`f` L39；`f` L55；`f` L109；`f` L122；`checkcap` L143；`Op` L226；`test` L228；`rawSet` L261；`Set` L267

## vendor/lua-tests/5.5.1/files.lua

大小 27804 字节；行数 1004；SHA-256 `fe0469dd776f79ae0ffb8a09a011c379b290539d2cb6bc4afc0f22c597792b86`。

`testerr` L15；`checkerr` L21；`ismsg` L369；`gettoclose` L432；`foo` L453；`testloadfile` L548；`checkDateTable` L847

## vendor/lua-tests/5.5.1/gc.lua

大小 19650 字节；行数 752；SHA-256 `e1768dd5a40921af0e5d24b1d61c9fd4727c45716e28bf167246a45e38735a99`。

`nop` L19；`gcinfo` L22；`dosteps` L54；`GC1` L84；`GC2` L103；`GC` L122；`a` L146；`a:test` L146；`foo` L167；`newproxy` L404；`fn` L506；`f` L531；`foo` L563；`initobj` L716；`loop` L721

## vendor/lua-tests/5.5.1/gengc.lua

大小 6070 字节；行数 196；SHA-256 `5a7a6e525752c97221fbabc4ea4374692e59b3167f6f836d10ceffef16574e03`。

`foo` L43；`gcf` L64

## vendor/lua-tests/5.5.1/goto.lua

大小 10668 字节；行数 477；SHA-256 `2e5168bba512878d4874398ba43d411741db0a68400a49818ec7b52ba62dc7cf`。

`errmsg` L11；`foo` L107；`foo` L167；`testG` L231；`newobj` L268；`checkerr` L297；`foo` L326；`foo` L348；`foo` L353；`foo` L358

## vendor/lua-tests/5.5.1/heavy.lua

大小 4491 字节；行数 175；SHA-256 `fe806b885b962d67a1856d65c2d5cc0d0c2aa7c105b8321ced41498bdb1e2f8d`。

`teststring` L5；`loadrep` L32；`f` L37；`controlstruct` L50；`manylines` L66；`hugeid` L74；`toomanyinst` L84；`loadrepfunc` L90；`aux` L94；`toomanyconst` L110；`toomanystr` L129；`toomanyidx` L147

## vendor/lua-tests/5.5.1/libs/lib1.c

大小 835 字节；行数 44；SHA-256 `9c33618ee10c5415a1ba3472dda923c10d3e3a1fcff82da596ab0d0502c0e13a`。

`id` L4；`lib1_export` L16；`onefunction` L22；`anotherfunc` L30；`luaopen_lib1_sub` L38

## vendor/lua-tests/5.5.1/libs/lib11.c

大小 164 字节；行数 10；SHA-256 `dde226889405638e8c71da9c1d156c473f179dbab99fc5cd3ea38609756d6545`。

`luaopen_lib11` L6

## vendor/lua-tests/5.5.1/libs/lib2.c

大小 385 字节；行数 23；SHA-256 `4066f55ac4944015d2c3139ccbc51e7aef897ff81bb694223a568880debc925b`。

`id` L4；`luaopen_lib2` L15

## vendor/lua-tests/5.5.1/libs/lib21.c

大小 129 字节；行数 10；SHA-256 `29f15be9dda895dbd70f4bd6ce489cf704c23a7305ddec6550e72858c2708f24`。

`luaopen_lib21` L6

## vendor/lua-tests/5.5.1/libs/lib22.c

大小 1810 字节；行数 76；SHA-256 `841412145e4d6150e2323a95f78c1833595a8e0e315daf21777ae42351ea3e02`。

`id` L8；`t_freestr` L21；`newstr` L28；`initstr` L51；`luaopen_lib2` L67

## vendor/lua-tests/5.5.1/libs/makefile

大小 781 字节；行数 27；SHA-256 `dd2d944547e929033d8a8117719575dba135299d706cc9813e5304f9904b28c2`。

## vendor/lua-tests/5.5.1/literals.lua

大小 11669 字节；行数 345；SHA-256 `ab77f2eb07f794cbb1d704000752fee994a10b6d865c5281f0050fdc149b5af3`。

`dostring` L9；`lexstring` L35；`lexerror` L82；`getadd` L216；`foo` L221；`foo1` L222；`foo2` L223；`gen` L284；`malformednum` L335

## vendor/lua-tests/5.5.1/locals.lua

大小 31244 字节；行数 1246；SHA-256 `56b5126c40f48bb1a701f041af28cd72a3a7d50b3db9b05da5659f2485f740c1`。

`f` L14；`f` L17；`f` L20；`f` L49；`getenv` L75；`additems` L131；`foo` L163；`checkro` L190；`foo` L208；`foo` L213；`foo` L218；`stack` L234；`func2close` L236；`foo` L275；`foo` L310；`a` L355；`foo` L374；`bar` L379；`foo` L399；`tail` L404；`foo1` L406；`test` L423；`f` L426；`foo` L439；`foo` L474；`foo` L517；`foo` L538；`foo` L549；`foo` L556；`foo` L563；`foo` L583；`foo` L600；`checktable` L622；`overflow` L635；`errorh` L641；`loop` L676；`foo` L691；`enter` L713；`test` L719；`test` L730；`hook` L796；`hook` L831；`foo` L835；`check` L912；`foo` L932；`foo` L944；`foo` L950；`foo` L957；`foo` L971；`foo` L1185；`open` L1205

## vendor/lua-tests/5.5.1/ltests/ltests.c

大小 59576 字节；行数 2247；SHA-256 `62a7015b036d366addd131e4f046f38557d66b8f48aae120e8aad992f3d90199`。

`setnameval` L53；`pushobject` L59；`badexit` L65；`tpanic` L75；`warnf` L95；`freeblock` L196；`debug_realloc` L211；`testobjref1` L297；`printobj` L314；`lua_printobj` L324；`lua_printvalue` L329；`testobjref` L368；`checkobjref` L381；`checkvalref` L395；`checktable` L400；`checkudata` L423；`checkproto` L432；`checkCclosure` L449；`checkLclosure` L457；`lua_checkpc` L472；`check_stack` L483；`checkrefs` L505；`checkobject` L557；`checkgraylist` L580；`checkgrays` L609；`incifingray` L626；`checklist` L643；`lua_checkmemory` L671；`buildop` L722；`luaI_printcode` L763；`luaI_printinst` L773；`listcode` L780；`printcode` L799；`listk` L815；`listabslineinfo` L830；`listlocals` L848；`lua_printstack` L865；`lua_printallstack` L878；`get_limits` L900；`get_sizes` L911；`mem_query` L922；`alloc_count` L949；`alloc_failnext` L958；`settrick` L965；`gc_color` L974；`gc_age` L990；`gc_printobj` L1006；`gc_state` L1025；`luai_tracegctest` L1051；`tracegc` L1067；`hash_query` L1078；`stacklevel` L1098；`resetCI` L1109；`reallocstack` L1121；`table_query` L1130；`gc_query` L1172；`test_codeparam` L1186；`test_applyparam` L1193；`string_query` L1201；`getreftable` L1223；`tref` L1231；`getref` L1243；`unref` L1252；`upvalue` L1262；`newuserdata` L1279；`pushuserdata` L1288；`udataval` L1295；`doonnewstack` L1301；`s2d` L1313；`d2s` L1319；`num2int` L1326；`makeseed` L1332；`newstate` L1338；`getstate` L1352；`loadlib` L1359；`closestate` L1373；`doremote` L1379；`log2_aux` L1404；`panicback` L1416；`checkpanic` L1427；`externKstr` L1456；`externstr` L1469；`skip` L1500；`getnum_aux` L1510；`getstring_aux` L1545；`getindex_aux` L1565；`regcodes` L1588；`runC` L1617；`testC` L2023；`Cfunc` L2042；`Cfunck` L2047；`makeCfunc` L2056；`Chook` L2075；`sethookaux` L2092；`sethook` L2111；`coresume` L2129；`nonblock` L2154；`checkfinalmem` L2225；`luaB_opentests` L2231

## vendor/lua-tests/5.5.1/ltests/ltests.h

大小 3616 字节；行数 167；SHA-256 `6d2e3db39c58bdadc3a0aaf3ded12873e0b56ad898ce11a872717da72efb4829`。

## vendor/lua-tests/5.5.1/main.lua

大小 16146 字节；行数 600；SHA-256 `844d13f96bdbf03a554b8b466fdf21aeac2bcddb907ad2b971814c994898d457`。

`getoutput` L38；`checkprogout` L46；`checkout` L55；`RUN` L62；`NoRun` L69；`convert` L217；`f` L440；`kill` L553；`runback` L559

## vendor/lua-tests/5.5.1/math.lua

大小 33144 字节；行数 1145；SHA-256 `24b1e2a94ab2e5f70d1fca0820e0c2746deca27d7e1a6152499b033de1b463b1`。

`isNaN` L42；`checkerror` L62；`eq` L72；`eqT` L84；`checkcompt` L306；`f2i` L318；`incd` L364；`f` L458；`anan` L643；`testnear` L845；`aux` L981；`aux` L1013

## vendor/lua-tests/5.5.1/memerr.lua

大小 7512 字节；行数 309；SHA-256 `02cc2a754e688bdfcbf507e009d899c4d367f27ced45094b68fdf208a6912491`。

`checkerr` L3；`deep` L46；`testbytes` L53；`testalloc` L78；`testamem` L98；`pack` L129；`sel` L135；`expand` L159；`foo` L195；`close` L255；`foo` L279

## vendor/lua-tests/5.5.1/nextvar.lua

大小 22750 字节；行数 957；SHA-256 `a49a917beb9e5c000d60baed697cefcdcb4ca985bba27b71d587cff8776b5029`。

`checkerror` L7；`printTable` L16；`countentries` L28；`check` L34；`mp2` L152；`forcerehash` L236；`foo` L309；`find` L365；`find1` L375；`checknext` L432；`table` L455；`table.maxn` L455；`test` L545；`test` L609；`checkfloat` L750；`checkint` L760；`checkfor` L804；`f` L869；`foo` L896；`foo1` L901

## vendor/lua-tests/5.5.1/pm.lua

大小 14163 字节；行数 452；SHA-256 `f1413157b8dc0979f9cda8b2551cc9a953a719e5b14d2b84f375462e56355dc5`。

`checkerror` L10；`f` L15；`PU` L60；`f1` L108；`range` L124；`strset` L134；`setglobal` L203；`f` L208；`dostring` L212；`isbalanced` L230；`rev` L275；`malform` L390

## vendor/lua-tests/5.5.1/sort.lua

大小 9625 字节；行数 354；SHA-256 `283f72b600acda62016689c92a694f2b91c1fc49dbcba377a9a5ed78b2784dc3`。

`checkerror` L8；`eqT` L138；`checkmove` L209；`check` L245；`f` L246；`check` L253；`perm` L267；`timesort` L293

## vendor/lua-tests/5.5.1/strings.lua

大小 19405 字节；行数 二进制；SHA-256 `29ae5d36a220f6afcb865e094806fa70c9a05effc35bb83ace0e0bf647097fa6`。

## vendor/lua-tests/5.5.1/tpack.lua

大小 10641 字节；行数 323；SHA-256 `43984831af8269b9f9c1be90d39880863b395e835bf094e5dc5be2025674a246`。

`checkerror` L38

## vendor/lua-tests/5.5.1/tracegc.lua

大小 855 字节；行数 45；SHA-256 `b064a642e2d5d22c2101ec4fe0a5d805ba633ca5b69470d20ec48b4ee5ca360b`。

`mt` L22；`mt.__gc` L22；`M` L28；`M.start` L28；`M` L36；`M.stop` L36

## vendor/lua-tests/5.5.1/utf8.lua

大小 8273 字节；行数 292；SHA-256 `ba41997fb956fcd4a48d07c31c0b9e404cb88f0e2ea99ddf4a5cdcf48eb09696`。

`checkerror` L11；`len` L17；`checksyntax` L27；`check` L42；`checklen` L109；`errorcodes` L127；`invalid` L203

## vendor/lua-tests/5.5.1/vararg.lua

大小 6216 字节；行数 260；SHA-256 `46405b18946c40a9c092cc63216df9a3944562ce222acfd5e63ae78f19f356be`。

`f` L5；`c12` L14；`vararg` L22；`t` L51；`t:f` L51；`f` L58；`g` L64；`oneless` L81；`f` L83；`aux` L105；`aux` L121；`checkerr` L125；`f` L165；`f` L180；`g` L181；`foo` L188；`foo` L204；`aux` L214；`aux` L219；`aux` L225；`notab` L235；`foo` L252

## vendor/lua-tests/5.5.1/verybig.lua

大小 3724 字节；行数 152；SHA-256 `2b6d30c69cbe6974068881108eae297bdedd275b429be8ec614bf5f8ee89707e`。

`foo` L7；`b` L83；`b:xxx` L83；`f` L95；`xxxx` L102；`sig` L116

## vendor/lua/5.5.1/Makefile

大小 3150 字节；行数 106；SHA-256 `79417725c2088078582428bf2b96749b60710b76943e9382816c583d5cde6775`。

## vendor/lua/5.5.1/README

大小 151 字节；行数 6；SHA-256 `7805901a81d7b26021652c3b81cb2793bcea88f940b13ea66f901fb8be544fba`。

## vendor/lua/5.5.1/doc/OSIApproved.png

大小 10427 字节；行数 二进制；SHA-256 `dedd5ae56398fb0829e768b944656cd3ce6d2f5d55e5a282eca7602b8d5488b6`。

## vendor/lua/5.5.1/doc/contents.html

大小 34838 字节；行数 715；SHA-256 `9ccf55c9ce178e1f3fd1cab276b484aebd0c027d8ca7952624a704d12cd0e1d5`。

## vendor/lua/5.5.1/doc/index.css

大小 240 字节；行数 21；SHA-256 `b6ef324ca66e9ffdafa9e5b5a1478a548aa20f3a23f264eb1bed6d21c1c7d039`。

## vendor/lua/5.5.1/doc/logo.png

大小 9893 字节；行数 二进制；SHA-256 `de4ca280a5561940ace4b1a72dc5bc1d96ac154e59c7ae32d98ddcde010baeaa`。

## vendor/lua/5.5.1/doc/lua.1

大小 3100 字节；行数 155；SHA-256 `070de30bbac451a0d93ba1d2754d4bc192268b643051fbf33b018d3dedcc58fd`。

## vendor/lua/5.5.1/doc/lua.css

大小 2247 字节；行数 162；SHA-256 `73e7e5fa61afec5f04f5e43ad5c8348620abc41b8e4671631300b5defe3f2826`。

## vendor/lua/5.5.1/doc/luac.1

大小 3071 字节；行数 118；SHA-256 `ac60e6992db478539dff611beed7ad01f52622c897657a9152165470039b0494`。

## vendor/lua/5.5.1/doc/manual.css

大小 292 字节；行数 25；SHA-256 `e31c59b690844c22af987625fd54c9c8f13d1ce9dc2f0f0250315d1df760369e`。

## vendor/lua/5.5.1/doc/manual.html

大小 381419 字节；行数 12552；SHA-256 `90768c77d97223a7052c44f65fea3590d515e8a111753bd0a54fa96fd0e9245d`。

## vendor/lua/5.5.1/doc/readme.html

大小 10776 字节；行数 334；SHA-256 `f6cb9082089df5bc843e7cf6cf55fac1a100b4d8a46c5272b6cac8f69856cdd6`。

## vendor/lua/5.5.1/src/Makefile

大小 7843 字节；行数 232；SHA-256 `62b711161aad85046ee6e7d8860e0f38023f56c46a06cbc13871859ae7a25876`。

## vendor/lua/5.5.1/src/lapi.c

大小 36925 字节；行数 1479；SHA-256 `d744084bfec5049f6eaa509f4f353886a8c4fa8c8ef875d9f5bd3783caa46e09`。

`index2value` L58；`index2stack` L93；`lua_checkstack` L109；`lua_xmove` L126；`lua_atpanic` L142；`lua_version` L152；`lua_absindex` L167；`lua_gettop` L174；`lua_settop` L179；`lua_closeslot` L206；`reverse` L224；`lua_rotate` L238；`lua_copy` L253；`lua_pushvalue` L268；`lua_type` L282；`lua_typename` L288；`lua_iscfunction` L295；`lua_isinteger` L301；`lua_isnumber` L307；`lua_isstring` L314；`lua_isuserdata` L320；`lua_rawequal` L326；`lua_arith` L333；`lua_compare` L349；`lua_numbertocstring` L369；`lua_stringtonumber` L381；`lua_tonumberx` L389；`lua_tointegerx` L399；`lua_toboolean` L409；`lua_tolstring` L415；`lua_rawlen` L437；`lua_tocfunction` L455；`touserdata` L464；`lua_touserdata` L473；`lua_tothread` L479；`lua_topointer` L492；`lua_pushnil` L514；`lua_pushnumber` L522；`lua_pushinteger` L530；`lua_pushlstring` L543；`lua_pushexternalstring` L555；`lua_pushstring` L570；`lua_pushvfstring` L587；`lua_pushfstring` L598；`lua_pushcclosure` L609；`lua_pushboolean` L636；`lua_pushlightuserdata` L647；`lua_pushthread` L655；`auxgetstr` L670；`getGlobalTable` L691；`lua_getglobal` L699；`lua_gettable` L707；`lua_getfield` L721；`lua_geti` L727；`finishrawget` L744；`gettable` L753；`lua_rawget` L760；`lua_rawgeti` L772；`lua_rawgetp` L782；`lua_createtable` L792；`lua_getmetatable` L805；`lua_getiuservalue` L832；`auxsetstr` L859；`lua_setglobal` L878；`lua_settable` L886；`lua_setfield` L902；`lua_seti` L908；`aux_rawset` L927；`lua_rawset` L940；`lua_rawsetp` L945；`lua_rawseti` L952；`lua_setmetatable` L964；`lua_setiuservalue` L1004；`lua_callk` L1037；`f_call` L1069；`lua_pcallk` L1076；`lua_load` L1120；`lua_dump` L1149；`lua_status` L1163；`lua_gc` L1171；`lua_error` L1258；`lua_next` L1273；`lua_toclose` L1289；`lua_concat` L1300；`lua_len` L1315；`lua_getallocf` L1325；`lua_setallocf` L1335；`lua_setwarnf` L1343；`lua_warning` L1351；`lua_newuserdatauv` L1359；`aux_upvalue` L1373；`lua_getupvalue` L1400；`lua_setupvalue` L1414；`getupvalref` L1433；`lua_upvalueid` L1447；`lua_upvaluejoin` L1469

## vendor/lua/5.5.1/src/lapi.h

大小 1635 字节；行数 65；SHA-256 `f3780df32449b84c4b8c4e2f8ac780d45b50c190b4965c329842d5f216ad4dcb`。

## vendor/lua/5.5.1/src/lauxlib.c

大小 36295 字节；行数 1215；SHA-256 `12479bc0ada905452185278dc681d72eb865e1fc247a0143227c210bc3f9dd78`。

`findfield` L47；`pushglobalfuncname` L74；`pushfuncname` L96；`lastlevel` L112；`luaL_traceback` L127；`luaL_argerror` L171；`luaL_typeerror` L197；`tag_error` L211；`luaL_where` L220；`luaL_error` L238；`luaL_fileresult` L249；`luaL_execresult` L291；`luaL_newmetatable` L317；`luaL_setmetatable` L330；`luaL_testudata` L336；`luaL_checkudata` L351；`luaL_checkoption` L366；`luaL_checkstack` L386；`luaL_checktype` L396；`luaL_checkany` L402；`luaL_checklstring` L408；`luaL_optlstring` L415；`luaL_checknumber` L426；`luaL_optnumber` L435；`interror` L440；`luaL_checkinteger` L448；`luaL_optinteger` L458；`resizebox` L484；`boxgc` L503；`getBoxMT` L519；`newbox` L530；`newbuffsize` L559；`prepbuffsize` L577；`luaL_prepbuffsize` L605；`luaL_addlstring` L610；`luaL_addstring` L619；`luaL_pushresult` L624；`luaL_pushresultsize` L648；`luaL_addvalue` L663；`luaL_buffinit` L674；`luaL_buffinitsize` L683；`luaL_ref` L702；`luaL_unref` L729；`getF` L756；`errfile` L774；`skipBOM` L792；`skipcomment` L808；`luaL_loadfilex` L821；`getS` L870；`luaL_loadbufferx` L880；`luaL_loadstring` L889；`luaL_getmetafield` L897；`luaL_callmeta` L913；`luaL_len` L923；`luaL_tolstring` L935；`luaL_setfuncs` L978；`luaL_getsubtable` L999；`luaL_requiref` L1019；`luaL_addgsub` L1039；`luaL_gsub` L1052；`luaL_alloc` L1062；`panic` L1077；`checkcontrol` L1102；`warnfoff` L1115；`warnfcont` L1124；`warnfon` L1136；`luai_makeseed` L1168；`luaL_makeseed` L1187；`luaL_checkversion_` L1207

## vendor/lua/5.5.1/src/lauxlib.h

大小 8644 字节；行数 271；SHA-256 `007608c5e2abd231a9f61dc6cf4080ff6d4b54c845aa87b08162b5c778960443`。

## vendor/lua/5.5.1/src/lbaselib.c

大小 15443 字节；行数 552；SHA-256 `c86efd0ab819c08a4d253d2071ba6ef58bd63d0d1a8b8b383c3bc6b661167028`。

`luaB_print` L25；`luaB_warn` L46；`b_str2int` L61；`luaB_tonumber` L83；`luaB_error` L116；`luaB_getmetatable` L128；`luaB_setmetatable` L139；`luaB_rawequal` L151；`luaB_rawlen` L159；`luaB_rawget` L168；`luaB_rawset` L176；`pushmode` L186；`luaB_collectgarbage` L201；`luaB_type` L260；`luaB_next` L268；`pairscont` L280；`luaB_pairs` L285；`ipairsaux` L304；`luaB_ipairs` L316；`load_aux` L325；`getMode` L342；`luaB_loadfile` L352；`generic_reader` L371；`luaB_load` L390；`dofilecont` L412；`luaB_dofile` L418；`luaB_assert` L428；`luaB_select` L441；`finishpcall` L464；`luaB_pcall` L475；`luaB_xpcall` L490；`luaB_tostring` L502；`luaopen_base` L540

## vendor/lua/5.5.1/src/lcode.c

大小 57163 字节；行数 1970；SHA-256 `9ad73605143555e094f00bd87b0dadb3002c440e7ed743bdd09637e73466cbb6`。

`luaK_semerror` L43；`tonumeral` L57；`const2val` L75；`luaK_exp2const` L85；`previousinstruction` L117；`luaK_nil` L132；`getjump` L155；`fixjump` L168；`luaK_concat` L182；`luaK_jump` L200；`luaK_ret` L208；`condjump` L224；`luaK_getlabel` L234；`getjumpcontrol` L245；`patchtestreg` L261；`removevalues` L279；`patchlistaux` L290；`luaK_patchlist` L308；`luaK_patchtohere` L314；`savelineinfo` L331；`removelastlineinfo` L355；`removelastinstruction` L374；`luaK_code` L384；`luaK_codeABCk` L399；`luaK_codevABCk` L407；`luaK_codeABx` L418；`codeAsBx` L428；`codesJ` L439；`codeextraarg` L450；`luaK_codek` L461；`luaK_checkstack` L476；`luaK_reserveregs` L488；`freereg` L499；`freeregs` L510；`freeexp` L525；`freeexps` L535；`addk` L545；`k2proto` L565；`stringK` L589；`luaK_intK` L599；`luaK_numberK` L617；`boolF` L645；`boolT` L655；`nilK` L665；`fitsC` L679；`fitsBx` L687；`luaK_int` L692；`luaK_float` L700；`luaK_codecheckglobal` L715；`const2exp` L728；`luaK_setreturns` L757；`str2K` L774；`luaK_setoneret` L792；`luaK_vapar2local` L808；`luaK_dischargevars` L819；`discharge2reg` L882；`discharge2anyreg` L937；`code_loadbool` L945；`need_value` L955；`exp2reg` L971；`luaK_exp2nextreg` L999；`luaK_exp2anyreg` L1011；`luaK_exp2anyregup` L1033；`luaK_exp2val` L1043；`luaK_exp2K` L1055；`exp2RK` L1085；`codeABRK` L1095；`luaK_storevar` L1105；`negatecondition` L1146；`jumponcond` L1160；`luaK_goiftrue` L1178；`luaK_goiffalse` L1205；`codenot` L1231；`isKstr` L1265；`isKint` L1273；`isCint` L1282；`isSCint` L1291；`isSCnumber` L1300；`luaK_self` L1321；`fillidxk` L1345；`luaK_indexed` L1357；`validop` L1400；`constfolding` L1419；`binopr2op` L1443；`unopr2op` L1454；`binopr2TM` L1463；`codeunexpval` L1474；`finishbinexpval` L1489；`codebinexpval` L1507；`codebini` L1522；`codebinK` L1534；`finishbinexpneg` L1546；`swapexps` L1565；`codebinNoK` L1573；`codearith` L1585；`codecommutative` L1599；`codebitwise` L1617；`codeorder` L1635；`codeeq` L1667；`luaK_prefix` L1698；`luaK_infix` L1719；`codeconcat` L1768；`luaK_posfix` L1788；`luaK_fixline` L1869；`luaK_settablesize` L1875；`luaK_setlist` L1893；`finaltarget` L1912；`luaK_finish` L1930

## vendor/lua/5.5.1/src/lcode.h

大小 3901 字节；行数 105；SHA-256 `c5804ed0ce52cd2034cda9fcca256cc56333ec9954023b233da5a0ea533ce2e6`。

## vendor/lua/5.5.1/src/lcorolib.c

大小 5270 字节；行数 225；SHA-256 `14ab32084fafe825b6dca8c2d69fbbfd68e6a5c442acf4b18cc78f9dc15a820a`。

`getco` L22；`auxresume` L33；`luaB_coresume` L57；`luaB_auxwrap` L74；`luaB_cocreate` L96；`luaB_cowrap` L106；`luaB_yield` L113；`auxstatus` L128；`luaB_costatus` L150；`getoptco` L157；`luaB_yieldable` L162；`luaB_corunning` L169；`luaB_close` L176；`luaopen_coroutine` L221

## vendor/lua/5.5.1/src/lctype.c

大小 2461 字节；行数 64；SHA-256 `2b8e4894b6cff2afc111c1c996de4b78b4db2cf0c83d485d396806baa9e5b28b`。

## vendor/lua/5.5.1/src/lctype.h

大小 2115 字节；行数 101；SHA-256 `c800311872ecba642f6d013b290eda83ba6cd8df8061e25cdca1dd4adcbed8b5`。

## vendor/lua/5.5.1/src/ldblib.c

大小 13217 字节；行数 477；SHA-256 `af19f54caa086a202d017a46233d7ee20c3709ae1a30548ac0ebcff5ef3023a9`。

`checkstack` L36；`db_getregistry` L42；`db_getmetatable` L48；`db_setmetatable` L57；`db_getuservalue` L66；`db_setuservalue` L78；`getthread` L95；`settabss` L112；`settabsi` L117；`settabsb` L122；`treatstackoption` L135；`db_getinfo` L150；`db_getlocal` L206；`db_setlocal` L237；`auxupvalue` L261；`db_getupvalue` L273；`db_setupvalue` L278；`checkupval` L288；`db_upvalueid` L301；`db_upvaluejoin` L311；`hookf` L326；`makemask` L345；`unmakemask` L358；`db_sethook` L368；`db_gethook` L398；`db_debug` L423；`db_traceback` L438；`luaopen_debug` L473

## vendor/lua/5.5.1/src/ldebug.c

大小 30026 字节；行数 979；SHA-256 `a15af90335bee18c4c4b04195bf20c7f2481b8b3af88f7ade4d92be3f3584b74`。

`currentpc` L43；`getbaseline` L62；`luaG_getfuncline` L85；`getcurrentline` L100；`settraps` L116；`lua_sethook` L133；`lua_gethook` L147；`lua_gethookmask` L152；`lua_gethookcount` L157；`lua_getstack` L162；`upvalname` L179；`findvararg` L186；`luaG_findlocal` L198；`lua_getlocal` L222；`lua_setlocal` L244；`funcinfo` L259；`nextline` L284；`collectvalidlines` L292；`getfuncname` L323；`auxgetinfo` L331；`lua_getinfo` L395；`filterpc` L433；`findsetreg` L443；`kname` L492；`basicgetobjname` L505；`rname` L539；`isEnv` L550；`getobjname` L569；`funcnamefromcode` L615；`funcnamefromcall` L659；`instack` L685；`getupvalname` L701；`formatvarinfo` L715；`varinfo` L727；`typeerror` L746；`luaG_typeerror` L757；`luaG_callerror` L767；`luaG_forerror` L776；`luaG_concaterror` L782；`luaG_opinterror` L788；`luaG_tointerror` L799；`luaG_ordererror` L807；`luaG_errnnil` L817；`luaG_addinfo` L826；`luaG_errormsg` L840；`luaG_runerror` L857；`changedline` L881；`luaG_tracecall` L910；`luaG_traceexec` L936

## vendor/lua/5.5.1/src/ldebug.h

大小 2283 字节；行数 65；SHA-256 `29e0a057ea98a7921d30d32b12ff82b4988848ee5a1163e8e3dd702583b5d2d2`。

## vendor/lua/5.5.1/src/ldo.c

大小 40717 字节；行数 1192；SHA-256 `6dd1265ccbc686073580a49de19e7fb5af80133d5decee104fc012dbfaaab3b8`。

