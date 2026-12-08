# lualib 实现文件与符号索引

基线 HEAD `9492372c896a1489b9218b21fe82fbe12fbb291b`；工作区文件哈希是本次同步捕获的实际字节。

符号为词法提取的定位辅助（含内部函数），不等同公开 API 或完整语义分析。完整接口契约见功能节点。

## lualib/README.md

大小 3848 字节；行数 99；SHA-256 `e0cc5b226de0d72e45afb3a692d9f5e5898ccf272c115c08a934568d3121d491`。

## lualib/example/compat.lua

大小 158 字节；行数 6；SHA-256 `004895e7d509b361db2146716409f6fb3ae9f5376e9e1aedebeff5a9e1d2b8d3`。

`M` L3；`M.label` L3

## lualib/example/compat.wd

大小 217 字节；行数 6；SHA-256 `fc0ef9cf6c30ecc93ab7793e148f9451942fe79a7463e8009009fd27675c4375`。

`Compat` L2

## lualib/example/library.json

大小 498 字节；行数 27；SHA-256 `d324c4e9409104d449683324e305214ae3048dc1ff47d4db74dd9db0ee9a59b4`。

## lualib/example/native.c

大小 1008 字节；行数 31；SHA-256 `64f3849e405fbe0f8774898dcb3f670962bc943ef977ce66d2e53adbbb65e6c8`。

`add` L6；`next_value` L14；`luaopen_example_native` L22

## lualib/example/native.wd

大小 360 字节；行数 8；SHA-256 `71e521a9eeffbd382ce6cd935b7710fd6d3e757d23d3664e527908cb30e19d6a`。

`Native` L2

## lualib/example/text.wd

大小 217 字节；行数 6；SHA-256 `20eaf529f447a3139aa863d7aafe6809f50b6ee919d8b6facb8c51070bb6cfec`。

`Text` L2

## lualib/example/text.ws

大小 187 字节；行数 7；SHA-256 `05ca8328390014dbd142eccbf6ed610b67ac550e37f14809e2ee398671ce264c`。

`greet` L2

## src/lualib/library.c

大小 6171 字节；行数 173；SHA-256 `2f8ed434eded3e908f5229b9002c5867a6885ec69dca499dab300ce8a26b9933`。

`ws_lualib_find` L17；`ws_lualib_contains` L26；`ws_lualib_source_lookup` L31；`valid_profile` L45；`push_cache` L53；`factory` L75；`ws_lualib_require` L96；`ws_lualib_is_caller` L147；`ws_lualib_loader_require` L168

## src/lualib/library.h

大小 2187 字节；行数 48；SHA-256 `ba5582b73fdd4103ce491740158c81d64453eb13a9f8040456c2a88757bc7d60`。

`WsLuaLibraryProfile` L10

## tools/build_lualib.py

大小 17362 字节；行数 309；SHA-256 `09ccc38371b295127b9349c3e53bd6c0cfda86812ef97e05b4a2c8441149efb2`。

`atomic` L16；`publish_transaction` L31；`lua_data` L77；`fingerprint` L92；`c_string` L96；`c_bytes` L101；`dependencies` L106；`run` L140；`build` L144；`main` L295

## tools/compile_lualib.lua

大小 2881 字节；行数 53；SHA-256 `71aaf8c15335821fe95ff047d527f8b07c5529f8f59eafeba395381eb59ac0c4`。

`save` L13

## tools/ws_lualib.py

大小 11223 字节；行数 183；SHA-256 `528f08dbb17ce0324634cd2f9da15104030ba0c335f05eee3de09bc69dd851f0`。

`_fail` L17；`_keys` L21；`_strings` L26；`_path` L32；`_flags` L50；`discover` L60；`catalog_data` L177
