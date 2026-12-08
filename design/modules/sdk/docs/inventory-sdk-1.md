# sdk 实现文件与符号索引

基线 HEAD `9492372c896a1489b9218b21fe82fbe12fbb291b`；工作区文件哈希是本次同步捕获的实际字节。

符号为词法提取的定位辅助（含内部函数），不等同公开 API 或完整语义分析。完整接口契约见功能节点。

## .luarc.json

大小 204 字节；行数 7；SHA-256 `039cbbb0894ce770deac4975fe0c3fe3b91d542c398c160d9ba0bc28c2a797c8`。

## language/sdk/README.md

大小 5448 字节；行数 37；SHA-256 `9f2bd4c8bc04c31210f83c27c41e2e563a61fe802330b1fe01889443412b9e63`。

## stubs/README.md

大小 2094 字节；行数 30；SHA-256 `4ad86198175a1d93003098ee45684b1c2436fe411bcaeeeeffbd7ae28a41a3df`。

## tools/build_lua_stubs.py

大小 12297 字节；行数 207；SHA-256 `17b3e967f20fbbc44bb68e9eb4aa59106573595cf81da3b56e9aab72a99d194a`。

`require` L23；`load_inputs` L28；`doc_line` L35；`type_check` L39；`exported_names` L51；`registry` L54；`render` L89；`main` L171

## tools/build_ws_language_sdk.py

大小 30102 字节；行数 551；SHA-256 `08723c19a19efae55c1fcc432dc4ed5b4a8459d8a940f3bcef6e6ab97b3622e2`。

`require` L60；`split_top` L65；`translate_type` L80；`parameter_optional` L120；`function_type` L130；`comment` L155；`documentation` L159；`_masked_declaration` L178；`declaration_members` L208；`render` L281；`index_entry` L438；`write_if_changed` L448；`safe_sdk_path` L466；`_output_file` L472；`publish` L482；`main` L533

## tools/lua_api_types.json

大小 79896 字节；行数 3621；SHA-256 `007f12b2825e7190695bda5dc7f594e0d13944be8c318641140fb3b5b501b404`。
