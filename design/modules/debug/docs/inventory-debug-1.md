# debug 实现文件与符号索引

基线 HEAD `9492372c896a1489b9218b21fe82fbe12fbb291b`；工作区文件哈希是本次同步捕获的实际字节。

符号为词法提取的定位辅助（含内部函数），不等同公开 API 或完整语义分析。完整接口契约见功能节点。

## src/diagnostics/debug_tools.inc

大小 10238 字节；行数 215；SHA-256 `84a9e9a6fe05cfd5eb708ec34b71b4abc7084ed28f5d4ad045de7bc55b8cba45`。

`ws_runtime_debug_storage_live_for_testing` L8；`debug_registry` L13；`debug_log_protected` L30；`debug_failure` L50；`debug_publish` L63；`debug_register` L114；`debug_unregister` L115；`debug_snapshot_release` L122；`debug_snapshot_gc` L130；`debug_vm_closed` L134；`debug_list` L140；`debug_call` L171；`debug_result` L172；`debug_protected` L179；`debug_task_entry` L186；`push_debug_api` L203

## src/diagnostics/debug_tools.lua

大小 4124 字节；行数 83；SHA-256 `704a7a9cae5a76dafb2c6092a334d7c01559c957316a1089f8e5d542b92ea55e`。

`object` L2；`text` L6；`name` L11；`array` L16；`keys` L23；`validate` L26；`invoke` L64
