# 缓冲池、owner 与原生接口

ByteBuf 与共享池的功能主题。逐项契约保留在所属模块文档，本节点用于按职责导航。

## 功能与契约

- [bytebuf 配置](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-3#module-documents)：设置ByteBuf原生内存池资源预算。（implemented）
  `return { bytebuf = { process_bytes=268435456, owner_bytes=67108864, cache_bytes=16777216, max_buffer_bytes=16777216, max_segments=64, max_views=8192 } }`
- [ws_buf_limits_default](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-4#module-documents)：内部原生接口：ws_buf_limits_default（implemented）
  `void ws_buf_limits_default(WsBufLimits *limits);`
- [ws_buf_limits_validate](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-4#module-documents)：内部原生接口：ws_buf_limits_validate（implemented）
  `int ws_buf_limits_validate(const WsBufLimits *limits,char *error,size_t capacity);`
- [ws_buf_pool_create](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-4#module-documents)：内部原生接口：ws_buf_pool_create（implemented）
  `WsBufPool * ws_buf_pool_create(const WsBufLimits *limits,WsBufAllocator allocator,void *context,char *error,size_t capacity);`
- [ws_buf_pool_retain](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-4#module-documents)：内部原生接口：ws_buf_pool_retain（implemented）
  `void ws_buf_pool_retain(WsBufPool *pool);`
- [ws_buf_pool_release](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-4#module-documents)：内部原生接口：ws_buf_pool_release（implemented）
  `void ws_buf_pool_release(WsBufPool *pool);`
- [ws_buf_pool_trim](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-4#module-documents)：内部原生接口：ws_buf_pool_trim（implemented）
  `void ws_buf_pool_trim(WsBufPool *pool);`
- [ws_buf_pool_stats](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-4#module-documents)：内部原生接口：ws_buf_pool_stats（implemented）
  `void ws_buf_pool_stats(WsBufPool *pool,WsBufOwner *owner,WsBufStats *stats);`
- [ws_buf_owner_create](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-4#module-documents)：内部原生接口：ws_buf_owner_create（implemented）
  `WsBufOwner * ws_buf_owner_create(WsBufPool *pool,char *error,size_t capacity);`
- [ws_buf_owner_retain](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-4#module-documents)：内部原生接口：ws_buf_owner_retain（implemented）
  `void ws_buf_owner_retain(WsBufOwner *owner);`
- [ws_buf_owner_close](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-5#module-documents)：内部原生接口：ws_buf_owner_close（implemented）
  `void ws_buf_owner_close(WsBufOwner *owner);`
- [ws_buf_owner_release](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-4#module-documents)：内部原生接口：ws_buf_owner_release（implemented）
  `void ws_buf_owner_release(WsBufOwner *owner);`
- [ws_buf_owner_limits](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-4#module-documents)：内部原生接口：ws_buf_owner_limits（implemented）
  `void ws_buf_owner_limits(WsBufOwner *owner,WsBufLimits *limits);`
- [ws_buf_new](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-4#module-documents)：内部原生接口：ws_buf_new（implemented）
  `int ws_buf_new(WsBufOwner *owner,size_t initial,size_t maximum,WsByteBuf **out,char *error,size_t capacity);`
- [ws_buf_retain](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-4#module-documents)：内部原生接口：ws_buf_retain（implemented）
  `void ws_buf_retain(WsByteBuf *buffer);`
- [ws_buf_release](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-4#module-documents)：内部原生接口：ws_buf_release（implemented）
  `void ws_buf_release(WsByteBuf *buffer);`
- [ws_buf_capacity](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-4#module-documents)：内部原生接口：ws_buf_capacity（implemented）
  `size_t ws_buf_capacity(const WsByteBuf *buffer);`
- [ws_buf_max_capacity](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-4#module-documents)：内部原生接口：ws_buf_max_capacity（implemented）
  `size_t ws_buf_max_capacity(const WsByteBuf *buffer);`
- [ws_buf_reader_index](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-5#module-documents)：内部原生接口：ws_buf_reader_index（implemented）
  `size_t ws_buf_reader_index(const WsByteBuf *buffer);`
- [ws_buf_writer_index](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-4#module-documents)：内部原生接口：ws_buf_writer_index（implemented）
  `size_t ws_buf_writer_index(const WsByteBuf *buffer);`
- [ws_buf_readable_bytes](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-4#module-documents)：内部原生接口：ws_buf_readable_bytes（implemented）
  `size_t ws_buf_readable_bytes(const WsByteBuf *buffer);`
- [ws_buf_reader_set](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-5#module-documents)：内部原生接口：ws_buf_reader_set（implemented）
  `int ws_buf_reader_set(WsByteBuf *buffer,size_t index,char *error,size_t capacity);`
- [ws_buf_clear](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-5#module-documents)：内部原生接口：ws_buf_clear（implemented）
  `int ws_buf_clear(WsByteBuf *buffer,char *error,size_t capacity);`
- [ws_buf_write](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-5#module-documents)：内部原生接口：ws_buf_write（implemented）
  `int ws_buf_write(WsByteBuf *buffer,const void *bytes,size_t size,char *error,size_t capacity);`
- [ws_buf_set](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-5#module-documents)：内部原生接口：ws_buf_set（implemented）
  `int ws_buf_set(WsByteBuf *buffer,size_t index,const void *bytes,size_t size,char *error,size_t capacity);`
- [ws_buf_get](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-5#module-documents)：内部原生接口：ws_buf_get（implemented）
  `int ws_buf_get(WsByteBuf *buffer,size_t index,void *bytes,size_t size,char *error,size_t capacity);`
- [ws_buf_slice](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-5#module-documents)：内部原生接口：ws_buf_slice（implemented）
  `int ws_buf_slice(WsByteBuf *buffer,size_t index,size_t size,WsByteBuf **out,char *error,size_t capacity);`
- [ws_buf_compose](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-5#module-documents)：内部原生接口：ws_buf_compose（implemented）
  `int ws_buf_compose(WsBufOwner *owner,WsByteBuf *const *buffers,size_t count,WsByteBuf **out,char *error,size_t capacity);`
- [ws_buf_copy](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-5#module-documents)：内部原生接口：ws_buf_copy（implemented）
  `int ws_buf_copy(WsByteBuf *buffer,size_t index,size_t size,WsByteBuf **out,char *error,size_t capacity);`
- [ws_buf_reserve](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-5#module-documents)：内部原生接口：ws_buf_reserve（implemented）
  `int ws_buf_reserve(WsByteBuf *buffer,size_t size,void **bytes,char *error,size_t capacity);`
- [ws_buf_commit](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-6#module-documents)：内部原生接口：ws_buf_commit（implemented）
  `int ws_buf_commit(WsByteBuf *buffer,size_t size,char *error,size_t capacity);`
- [ws_buf_freeze](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-6#module-documents)：内部原生接口：ws_buf_freeze（implemented）
  `int ws_buf_freeze(WsByteBuf *buffer,char *error,size_t capacity);`
- [ws_buf_read_pin](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-6#module-documents)：内部原生接口：ws_buf_read_pin（implemented）
  `int ws_buf_read_pin(WsByteBuf *buffer,size_t index,size_t size,WsBufPin **out,char *error,size_t capacity);`
- [ws_buf_pin_retain](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-6#module-documents)：内部原生接口：ws_buf_pin_retain（implemented）
  `void ws_buf_pin_retain(WsBufPin *pin);`
- [ws_buf_pin_release](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-5#module-documents)：内部原生接口：ws_buf_pin_release（implemented）
  `void ws_buf_pin_release(WsBufPin *pin);`
- [ws_buf_pin_size](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-6#module-documents)：内部原生接口：ws_buf_pin_size（implemented）
  `size_t ws_buf_pin_size(const WsBufPin *pin);`
- [ws_buf_pin_retained_bytes](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-5#module-documents)：内部原生接口：ws_buf_pin_retained_bytes（implemented）
  `size_t ws_buf_pin_retained_bytes(const WsBufPin *pin);`
- [ws_buf_pin_iov](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-6#module-documents)：内部原生接口：ws_buf_pin_iov（implemented）
  `size_t ws_buf_pin_iov(const WsBufPin *pin,size_t offset,struct iovec *vectors,size_t capacity,size_t *bytes);`
- [ws_buf_from_pin](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-6#module-documents)：内部原生接口：ws_buf_from_pin（implemented）
  `int ws_buf_from_pin(WsBufOwner *owner,const WsBufPin *pin,WsByteBuf **out,char *error,size_t capacity);`
- [ws_bytebuf_bind](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-6#module-documents)：内部原生接口：ws_bytebuf_bind（internal）
  `void ws_bytebuf_bind(lua_State *L,WsBufOwner *owner);`
- [ws_bytebuf_owner](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-5#module-documents)：内部原生接口：ws_bytebuf_owner（internal）
  `WsBufOwner * ws_bytebuf_owner(lua_State *L);`
- [ws_bytebuf_open](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-6#module-documents)：内部原生接口：ws_bytebuf_open（internal）
  `int ws_bytebuf_open(lua_State *L);`
- [ws_bytebuf_test](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-6#module-documents)：内部原生接口：ws_bytebuf_test（internal）
  `WsByteBuf * ws_bytebuf_test(lua_State *L,int index);`
- [ws_bytebuf_push](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-6#module-documents)：内部原生接口：ws_bytebuf_push（internal）
  `void ws_bytebuf_push(lua_State *L,WsByteBuf *buffer);`
- [ws_bytebuf_push_pin](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-5#module-documents)：内部原生接口：ws_bytebuf_push_pin（internal）
  `void ws_bytebuf_push_pin(lua_State *L,WsBufOwner *owner,const WsBufPin *pin);`
- [原生bytebuf类型](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-6#module-documents)：内部句柄、限制与统计数据结构。（implemented）
  `typedef struct WsBufPool WsBufPool;`

## 完整文档

- [ByteBuf 与共享池：启动配置（文档 3）](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-3#module-documents)
- [ByteBuf 与共享池：内部C接口（文档 4）](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-4#module-documents)
- [ByteBuf 与共享池：内部C接口（文档 5）](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-5#module-documents)
- [ByteBuf 与共享池：内部C接口（文档 6）](http://127.0.0.1:8770/p/ws/?node=bytebuf&document=contracts-bytebuf-6#module-documents)