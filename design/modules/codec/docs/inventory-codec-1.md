# codec 实现文件与符号索引

基线 HEAD `9492372c896a1489b9218b21fe82fbe12fbb291b`；工作区文件哈希是本次同步捕获的实际字节。

符号为词法提取的定位辅助（含内部函数），不等同公开 API 或完整语义分析。完整接口契约见功能节点。

## src/message/codec.c

大小 10781 字节；行数 307；SHA-256 `c5bd9da83bef26ba8bd9f7b55c13ca9e7b40eae88b12bd5fea15876f6cb1c7fc`。

`fail` L20；`append` L24；`tag` L48；`encode_value` L51；`ws_payload_encode` L140；`ws_payload_encode_ex` L144；`take` L174；`decode_value` L180；`ws_payload_decode` L246；`ws_payload_clear` L258；`ws_payload_charge` L267；`ws_payload_clone` L277

## src/message/codec.h

大小 1609 字节；行数 39；SHA-256 `dbec77e8082e48ed4f4b178dbf4d40a304b3dc4c567e18ba8a76cd86604dc1c6`。
