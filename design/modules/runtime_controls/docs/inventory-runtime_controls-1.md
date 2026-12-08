# runtime_controls 实现文件与符号索引

基线 HEAD `9492372c896a1489b9218b21fe82fbe12fbb291b`；工作区文件哈希是本次同步捕获的实际字节。

符号为词法提取的定位辅助（含内部函数），不等同公开 API 或完整语义分析。完整接口契约见功能节点。

## src/diagnostics/debug_signal.c

大小 4008 字节；行数 101；SHA-256 `246e4296bd1f0da125de1bf92c788d9d03b15989703133c8378d73fbd26f7d45`。

`notify` L24；`ws_debug_signal_create` L31；`ws_debug_signal_take` L73；`ws_debug_signal_destroy` L78

## src/diagnostics/debug_signal.h

大小 955 字节；行数 17；SHA-256 `bddf6cd5422f2821cfebf124211eb070339e23f6f2c976ddf40715076a5dd8a6`。

## src/diagnostics/fault.c

大小 5821 字节；行数 141；SHA-256 `d061aea0b39d0e033a0ff40de526dac9ccd6b123d855239510bd031d471544b7`。

`literal` L21；`unsigned_number` L25；`signal_name` L33；`fatal_signal` L44；`ws_fault_install` L67；`ws_fault_write` L96；`ws_fault_lua_panic` L121；`ws_fault_lua_error` L128

## src/diagnostics/fault.h

大小 973 字节；行数 24；SHA-256 `e9df79114a7f69a7eb9408448d623e92fb4f8a3f7b8c574ce9f6bf6131605a5d`。

## src/diagnostics/signal_debug.inc

大小 10463 字节；行数 203；SHA-256 `fd356076cb134b9dfdfc2566ca56cd8e4c0db742c78e77366af4d548542023b4`。

`signal_debug_log` L19；`signal_debug_error` L38；`signal_debug_allocate` L58；`signal_debug_budget` L68；`signal_debug_validate` L76；`signal_debug_activate` L93；`signal_debug_code` L165；`signal_debug_poll` L176
