# 缓冲区操作与共享视图

ByteBuf 与共享池的功能主题。逐项契约保留在所属模块文档，本节点用于按职责导航。

## 功能与契约

- [bytebuf.alloc](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-1#module-documents)：分配可增长的可写ByteBuf。（implemented）
  `bytebuf.alloc([initial[, maximum]]) -> buffer`
- [bytebuf.from](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-1#module-documents)：复制字符串到可写ByteBuf。（implemented）
  `bytebuf.from(value) -> buffer`
- [bytebuf.compose](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-1#module-documents)：零拷贝组合多个可读区。（implemented）
  `bytebuf.compose(buffers) -> buffer`
- [ByteBuf:write](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-1#module-documents)：在writer位置追加字符串。（implemented）
  `ByteBuf:write(value) -> self`
- [ByteBuf:write_int](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-1#module-documents)：按宽度与字节序写入整数。（implemented）
  `ByteBuf:write_int(value[, width[, endian[, signed]]]) -> self`
- [ByteBuf:read_int](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-1#module-documents)：按宽度与字节序读取整数。（implemented）
  `ByteBuf:read_int([width[, endian[, signed]]]) -> value`
- [ByteBuf:get_int](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-1#module-documents)：按宽度与字节序读取整数。（implemented）
  `ByteBuf:get_int(index[, width[, endian[, signed]]]) -> value`
- [ByteBuf:set_int](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-2#module-documents)：按宽度与字节序写入整数。（implemented）
  `ByteBuf:set_int(index, value[, width[, endian[, signed]]]) -> self`
- [ByteBuf:write_float](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-2#module-documents)：以指定字节序追加有限浮点数。（implemented）
  `ByteBuf:write_float(value[, width[, endian]]) -> self`
- [ByteBuf:read_float](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-1#module-documents)：以指定字节序读取有限浮点数。（implemented）
  `ByteBuf:read_float([width[, endian]]) -> value`
- [ByteBuf:reader_index](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-1#module-documents)：查询或调整独立读索引。（implemented）
  `ByteBuf:reader_index([index]) -> integer|self`
- [ByteBuf:writer_index](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-2#module-documents)：查询写索引。（implemented）
  `ByteBuf:writer_index() -> count`
- [ByteBuf:readable_bytes](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-1#module-documents)：查询可读字节数。（implemented）
  `ByteBuf:readable_bytes() -> count`
- [ByteBuf:capacity](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-1#module-documents)：查询逻辑容量。（implemented）
  `ByteBuf:capacity() -> count`
- [ByteBuf:slice](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-2#module-documents)：取得零拷贝只读切片。（implemented）
  `ByteBuf:slice([index[, length]]) -> buffer`
- [ByteBuf:copy](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-2#module-documents)：复制为独立可写缓冲区。（implemented）
  `ByteBuf:copy([index[, length]]) -> buffer`
- [ByteBuf:to_string](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-2#module-documents)：复制字节为Lua字符串。（implemented）
  `ByteBuf:to_string([index[, length]]) -> value`
- [ByteBuf:read_slice](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-1#module-documents)：读取零拷贝只读切片并推进reader。（implemented）
  `ByteBuf:read_slice(length) -> buffer`
- [ByteBuf:clear](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-1#module-documents)：重置可写对象读写索引。（implemented）
  `ByteBuf:clear() -> self`
- [ByteBuf:close](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-2#module-documents)：幂等释放本包装的原生引用。（implemented）
  `ByteBuf:close()`
- [bytebuf.stats](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-1#module-documents)：查询pool和当前module的原生内存统计。（implemented）
  `bytebuf.stats() -> statistics`
- [bytebuf.trim](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-1#module-documents)：释放pool当前空闲缓存块。（implemented）
  `bytebuf.trim()`

## 完整文档

- [ByteBuf 与共享池：字节缓冲区](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-1#module-documents)
- [ByteBuf 与共享池：字节缓冲区（文档 2）](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-2#module-documents)