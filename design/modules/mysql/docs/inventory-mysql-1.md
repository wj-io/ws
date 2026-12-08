# mysql 实现文件与符号索引

基线 HEAD `9492372c896a1489b9218b21fe82fbe12fbb291b`；工作区文件哈希是本次同步捕获的实际字节。

符号为词法提取的定位辅助（含内部函数），不等同公开 API 或完整语义分析。完整接口契约见功能节点。

## modules/c/mysql/README.md

大小 2026 字节；行数 74；SHA-256 `1feb920d041ed000c8152dc7c7eb8f9b9bdc5c484ad82906ac8324050e21ac63`。

## modules/c/mysql/module.c

大小 79798 字节；行数 1918；SHA-256 `13a428c18ce1754a707bdc7314b30d46caed4fb5812edf2a9d31999bc9fc729b`。

`ValueKind` L63；`ValueKind` L68；`JobKind` L80；`JobKind` L85；`now_ms` L136；`copy_string` L142；`set_error` L153；`string_option` L157；`integer_option` L171；`boolean_option` L185；`override_string` L198；`override_integer` L210；`override_boolean` L222；`defaults` L233；`free_value` L264；`free_values` L273；`free_definitions` L278；`job_release` L287；`job_new` L317；`job_finish` L337；`job_cancel` L345；`pool_close_conn` L356；`pool_connect` L362；`pool_acquire` L416；`pool_append_idle` L457；`pool_ensure_min` L476；`pool_release` L486；`pool_close_all` L512；`sql_reserve` L524；`sql_append` L543；`sql_puts` L551；`sql_putc` L555；`sql_take` L559；`identifier_valid` L570；`sql_append_identifier` L579；`sql_append_table` L591；`sql_append_number` L600；`sql_append_value` L610；`type_name_equal` L673；`type_parse_uint` L678；`type_skip_space` L693；`valid_column_type` L697；`sql_append_where` L754；`sql_append_assignment` L772；`build_structured_sql` L777；`free_result` L863；`collect_result` L876；`run_statement` L927；`execute_query` L969；`execute_structured` L982；`execute_job` L1001；`worker_main` L1039；`worker_start` L1061；`worker_stop` L1072；`enqueue` L1090；`push_result` L1100；`poll_job` L1144；`table_name_valid` L1201；`copy_bytes_at` L1210；`copy_identifier_at` L1224；`copy_table_at` L1233；`apply_value_type` L1242；`WsNativeValueKind` L1245；`read_value_at` L1305；`read_column_value_record` L1337；`read_value_records` L1373；`read_optional_columns` L1403；`read_query_bounds` L1431；`read_bool_field` L1449；`read_definitions` L1459；`start_job` L1524；`job_discard` L1533；`sql_argument_error` L1539；`submit` L1545；`submit_insert` L1567；`submit_update` L1578；`submit_select` L1591；`WsNativeValueKind` L1597；`submit_create_table` L1613；`WsNativeValueKind` L1619；`query` L1636；`execute` L1637；`insert_rows` L1638；`update_rows` L1639；`select_rows` L1640；`create_table` L1641；`ping` L1642；`stats` L1643；`close_pool` L1644；`read_config_values` L1646；`config_ready` L1672；`config_cancel` L1708；`initialize` L1713；`create` L1743；`destroy` L1778；`get_config` L1787；`configure` L1808；`ws_native_module_v1` L1918
