# ByteBuf 与共享池

当前 VM 对象、原生 owner/pool、COW、slice/compose、只读快照、pin 及预算。

系统：字节缓冲区系统；公开名称：ws.bytebuf。

原生有界ByteBuf与只读零拷贝快照；支持跨module MQ，源修改采用COW。索引为0-based，与Lua table的1-based不同。 原生核心独立维护于clib/wsio；动态C宿主通过版本化WsIoApiV1调用，WS继续使用本页的ws.*接口。

## 实现范围

implemented：62 项；internal：6 项。完整逐项契约见本模块所附功能文档。

功能状态按当前 API 数据保留；implemented 表示该入口已存在，仍需阅读其限制（例如热更新端点可以明确返回不支持），不表示全部架构目标已落地。

## 功能目录

- [bytebuf.alloc](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-1#module-documents) — 分配可增长的可写ByteBuf。（implemented）
- [bytebuf.from](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-1#module-documents) — 复制字符串到可写ByteBuf。（implemented）
- [bytebuf.compose](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-1#module-documents) — 零拷贝组合多个可读区。（implemented）
- [ByteBuf:write](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-1#module-documents) — 在writer位置追加字符串。（implemented）
- [ByteBuf:write_int](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-1#module-documents) — 按宽度与字节序写入整数。（implemented）
- [ByteBuf:read_int](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-1#module-documents) — 按宽度与字节序读取整数。（implemented）
- [ByteBuf:get_int](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-1#module-documents) — 按宽度与字节序读取整数。（implemented）
- [ByteBuf:set_int](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-2#module-documents) — 按宽度与字节序写入整数。（implemented）
- [ByteBuf:write_float](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-2#module-documents) — 以指定字节序追加有限浮点数。（implemented）
- [ByteBuf:read_float](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-1#module-documents) — 以指定字节序读取有限浮点数。（implemented）
- [ByteBuf:reader_index](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-1#module-documents) — 查询或调整独立读索引。（implemented）
- [ByteBuf:writer_index](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-2#module-documents) — 查询写索引。（implemented）
- [ByteBuf:readable_bytes](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-1#module-documents) — 查询可读字节数。（implemented）
- [ByteBuf:capacity](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-1#module-documents) — 查询逻辑容量。（implemented）
- [ByteBuf:slice](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-2#module-documents) — 取得零拷贝只读切片。（implemented）
- [ByteBuf:copy](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-2#module-documents) — 复制为独立可写缓冲区。（implemented）
- [ByteBuf:to_string](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-2#module-documents) — 复制字节为Lua字符串。（implemented）
- [ByteBuf:read_slice](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-1#module-documents) — 读取零拷贝只读切片并推进reader。（implemented）
- [ByteBuf:clear](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-1#module-documents) — 重置可写对象读写索引。（implemented）
- [ByteBuf:close](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-2#module-documents) — 幂等释放本包装的原生引用。（implemented）
- [bytebuf.stats](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-1#module-documents) — 查询pool和当前module的原生内存统计。（implemented）
- [bytebuf.trim](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-1#module-documents) — 释放pool当前空闲缓存块。（implemented）
- [bytebuf 配置](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-3#module-documents) — 设置ByteBuf原生内存池资源预算。（implemented）
- [ws_buf_limits_default](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-4#module-documents) — 内部原生接口：ws_buf_limits_default（implemented）
- [ws_buf_limits_validate](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-4#module-documents) — 内部原生接口：ws_buf_limits_validate（implemented）
- [ws_buf_pool_create](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-4#module-documents) — 内部原生接口：ws_buf_pool_create（implemented）
- [ws_buf_pool_retain](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-4#module-documents) — 内部原生接口：ws_buf_pool_retain（implemented）
- [ws_buf_pool_release](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-4#module-documents) — 内部原生接口：ws_buf_pool_release（implemented）
- [ws_buf_pool_trim](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-4#module-documents) — 内部原生接口：ws_buf_pool_trim（implemented）
- [ws_buf_pool_stats](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-4#module-documents) — 内部原生接口：ws_buf_pool_stats（implemented）
- [ws_buf_owner_create](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-4#module-documents) — 内部原生接口：ws_buf_owner_create（implemented）
- [ws_buf_owner_retain](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-4#module-documents) — 内部原生接口：ws_buf_owner_retain（implemented）
- [ws_buf_owner_close](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-5#module-documents) — 内部原生接口：ws_buf_owner_close（implemented）
- [ws_buf_owner_release](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-4#module-documents) — 内部原生接口：ws_buf_owner_release（implemented）
- [ws_buf_owner_limits](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-4#module-documents) — 内部原生接口：ws_buf_owner_limits（implemented）
- [ws_buf_new](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-4#module-documents) — 内部原生接口：ws_buf_new（implemented）
- [ws_buf_retain](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-4#module-documents) — 内部原生接口：ws_buf_retain（implemented）
- [ws_buf_release](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-4#module-documents) — 内部原生接口：ws_buf_release（implemented）
- [ws_buf_capacity](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-4#module-documents) — 内部原生接口：ws_buf_capacity（implemented）
- [ws_buf_max_capacity](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-4#module-documents) — 内部原生接口：ws_buf_max_capacity（implemented）
- [ws_buf_reader_index](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-5#module-documents) — 内部原生接口：ws_buf_reader_index（implemented）
- [ws_buf_writer_index](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-4#module-documents) — 内部原生接口：ws_buf_writer_index（implemented）
- [ws_buf_readable_bytes](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-4#module-documents) — 内部原生接口：ws_buf_readable_bytes（implemented）
- [ws_buf_reader_set](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-5#module-documents) — 内部原生接口：ws_buf_reader_set（implemented）
- [ws_buf_clear](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-5#module-documents) — 内部原生接口：ws_buf_clear（implemented）
- [ws_buf_write](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-5#module-documents) — 内部原生接口：ws_buf_write（implemented）
- [ws_buf_set](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-5#module-documents) — 内部原生接口：ws_buf_set（implemented）
- [ws_buf_get](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-5#module-documents) — 内部原生接口：ws_buf_get（implemented）
- [ws_buf_slice](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-5#module-documents) — 内部原生接口：ws_buf_slice（implemented）
- [ws_buf_compose](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-5#module-documents) — 内部原生接口：ws_buf_compose（implemented）
- [ws_buf_copy](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-5#module-documents) — 内部原生接口：ws_buf_copy（implemented）
- [ws_buf_reserve](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-5#module-documents) — 内部原生接口：ws_buf_reserve（implemented）
- [ws_buf_commit](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-6#module-documents) — 内部原生接口：ws_buf_commit（implemented）
- [ws_buf_freeze](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-6#module-documents) — 内部原生接口：ws_buf_freeze（implemented）
- [ws_buf_read_pin](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-6#module-documents) — 内部原生接口：ws_buf_read_pin（implemented）
- [ws_buf_pin_retain](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-6#module-documents) — 内部原生接口：ws_buf_pin_retain（implemented）
- [ws_buf_pin_release](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-5#module-documents) — 内部原生接口：ws_buf_pin_release（implemented）
- [ws_buf_pin_size](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-6#module-documents) — 内部原生接口：ws_buf_pin_size（implemented）
- [ws_buf_pin_retained_bytes](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-5#module-documents) — 内部原生接口：ws_buf_pin_retained_bytes（implemented）
- [ws_buf_pin_iov](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-6#module-documents) — 内部原生接口：ws_buf_pin_iov（implemented）
- [ws_buf_from_pin](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-6#module-documents) — 内部原生接口：ws_buf_from_pin（implemented）
- [ws_bytebuf_bind](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-6#module-documents) — 内部原生接口：ws_bytebuf_bind（internal）
- [ws_bytebuf_owner](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-5#module-documents) — 内部原生接口：ws_bytebuf_owner（internal）
- [ws_bytebuf_open](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-6#module-documents) — 内部原生接口：ws_bytebuf_open（internal）
- [ws_bytebuf_test](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-6#module-documents) — 内部原生接口：ws_bytebuf_test（internal）
- [ws_bytebuf_push](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-6#module-documents) — 内部原生接口：ws_bytebuf_push（internal）
- [ws_bytebuf_push_pin](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-5#module-documents) — 内部原生接口：ws_bytebuf_push_pin（internal）
- [原生bytebuf类型](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-6#module-documents) — 内部句柄、限制与统计数据结构。（implemented）

## 组件与功能导航

- [缓冲区操作与共享视图](http://127.0.0.1:8770/p/ws/?node=topic-bytebuf-values#module-design)：缓冲区操作与共享视图，包含 22 项已记录接口/功能；实现状态与限制见完整契约。
- [缓冲池、owner 与原生接口](http://127.0.0.1:8770/p/ws/?node=topic-bytebuf-native#module-design)：缓冲池、owner 与原生接口，包含 46 项已记录接口/功能；实现状态与限制见完整契约。