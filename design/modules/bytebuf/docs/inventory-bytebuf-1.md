# bytebuf 实现文件与符号索引

基线 HEAD `9492372c896a1489b9218b21fe82fbe12fbb291b`；工作区文件哈希是本次同步捕获的实际字节。

符号为词法提取的定位辅助（含内部函数），不等同公开 API 或完整语义分析。完整接口契约见功能节点。

## src/buffer/bytebuf.c

大小 358 字节；行数 12；SHA-256 `6faf17c5257ca2131f672ad2aa4eedc5ac4cd2b42c552ad6feb08f75f4438d5d`。

## src/buffer/bytebuf.h

大小 758 字节；行数 19；SHA-256 `d4c5fed51d92e06d792d9490a902246650bb2045c45e9fe365c5d2206ca1c443`。

## src/buffer/lua_api.inc

大小 18831 字节；行数 520；SHA-256 `69b26af0c6325c54df74da1c1ebe456221bf011d054c615fb37c7f23806bd137`。

`set_mt` L14；`buffer_close` L18；`owner_gc` L25；`pin_gc` L32；`check_buffer` L39；`ws_bytebuf_test` L45；`ws_bytebuf_owner` L49；`check_owner` L56；`new_handle` L62；`new_pin_guard` L68；`ws_bytebuf_push` L74；`ws_bytebuf_push_pin` L81；`size_arg` L89；`success_self` L99；`buffer_alloc` L103；`buffer_from` L115；`buffer_compose` L130；`buffer_write` L163；`reader_index` L174；`writer_index` L186；`readable_bytes` L193；`buffer_capacity` L197；`buffer_clear` L201；`optional_range` L207；`buffer_slice` L214；`buffer_read_slice` L225；`buffer_copy` L237；`buffer_to_string` L248；`endian_arg` L268；`integer_options` L279；`encode_integer` L289；`decode_integer` L308；`write_integer` L322；`set_integer` L333；`get_integer` L344；`read_integer` L355；`float_options` L371；`write_float` L378；`read_float` L409；`buffer_stats` L440；`buffer_trim` L465；`metatables` L482；`ws_bytebuf_bind` L506；`ws_bytebuf_open` L515
