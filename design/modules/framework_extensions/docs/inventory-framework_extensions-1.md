# framework_extensions 实现文件与符号索引

基线 HEAD `9492372c896a1489b9218b21fe82fbe12fbb291b`；工作区文件哈希是本次同步捕获的实际字节。

符号为词法提取的定位辅助（含内部函数），不等同公开 API 或完整语义分析。完整接口契约见功能节点。

## src/extension/io_dispatch.c

大小 5402 字节；行数 101；SHA-256 `405c91848d11e1309ac638e597542051db3eb0ef348549738b7bc8e637cbb8a2`。

`io_failure` L22；`validate_wsio` L26；`ws_io_initialize_at` L45；`ws_io_initialize` L56；`ws_io_api` L83；`null_lifecycle` L90

## src/extension/io_dispatch.h

大小 962 字节；行数 17；SHA-256 `979beb3a097d26557ced8a0066fa38292064f1d891f6179a4608c0c9b6501beb`。

## src/extension/loader.c

大小 7533 字节；行数 131；SHA-256 `eded0f544f8e26ed2a535f86c8b0b806c2eaafdafc3a1e9ee905938877ca8cb5`。

`failure` L33；`token` L36；`find_provider` L46；`ws_extension_provider_id` L50；`ws_extension_provider_version` L51；`ws_extension_provider_path` L52；`ws_extension_query` L53；`ws_extension_load` L63

## src/extension/loader.h

大小 2159 字节；行数 34；SHA-256 `fc754d216e98319686d42c8e561724f57af9c845acc48cfd7ae8dc81c3ddfe39`。

## src/extension/ws_extension.h

大小 1940 字节；行数 56；SHA-256 `a0a83bfbedae4e55043bb57baa1bb59d0e3a0bd92705b6f62c252153af747d69`。

## tools/build_framework_extensions.py

大小 12409 字节；行数 236；SHA-256 `53f1321b0b432699e4e18727dfa17fb95904b8af617f3d37750d8e917e75f038`。

`encoded` L22；`read_regular` L26；`binary_identity` L48；`package_files` L85；`existing_files` L141；`publish` L158；`build` L210；`main` L221

## tools/framework_extensions.py

大小 8512 字节；行数 145；SHA-256 `25b9f5b76c591ebb965d0971686084247a2c5c8cb92a66154ea12ecd65913e13`。

`fail` L16；`safe_path` L20；`keys` L26；`strings` L31；`data_files` L39；`discover` L53；`catalog_data` L141
