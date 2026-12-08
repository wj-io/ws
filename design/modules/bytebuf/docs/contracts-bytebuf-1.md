# ByteBuf 与共享池：字节缓冲区

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ByteBuf:write_int` — 按宽度与字节序写入整数。（implemented）
- `bytebuf.alloc` — 分配可增长的可写ByteBuf。（implemented）
- `ByteBuf:write` — 在writer位置追加字符串。（implemented）
- `bytebuf.from` — 复制字符串到可写ByteBuf。（implemented）
- `bytebuf.compose` — 零拷贝组合多个可读区。（implemented）
- `ByteBuf:readable_bytes` — 查询可读字节数。（implemented）
- `ByteBuf:reader_index` — 查询或调整独立读索引。（implemented）
- `ByteBuf:read_slice` — 读取零拷贝只读切片并推进reader。（implemented）
- `ByteBuf:read_float` — 以指定字节序读取有限浮点数。（implemented）
- `ByteBuf:get_int` — 按宽度与字节序读取整数。（implemented）
- `bytebuf.trim` — 释放pool当前空闲缓存块。（implemented）
- `bytebuf.stats` — 查询pool和当前module的原生内存统计。（implemented）
- `ByteBuf:capacity` — 查询逻辑容量。（implemented）
- `ByteBuf:clear` — 重置可写对象读写索引。（implemented）
- `ByteBuf:read_int` — 按宽度与字节序读取整数。（implemented）

---

## ByteBuf:write_int

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `bytebuf-write-int`。

### 名称

ByteBuf:write_int

### 完整签名

ByteBuf:write_int(value[, width[, endian[, signed]]]) -> self

### 分类

字节缓冲区

### 用途

按宽度与字节序写入整数。

### 行为与约束

- write_int追加并推进writer；read_int读取并推进reader；get_int/set_int在绝对位置访问且不移动索引。
- 有符号使用二进制补码；值不能被Lua integer表达或不在所选范围时BUF_INTEGER_RANGE。失败不推进索引。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/buffer/lua_api.inc

### 参数

#### value

##### 名称

value

##### 类型

integer

##### 行为与约束

必须为Lua integer且在width/signed表示范围内；否则BUF_INTEGER_RANGE。

##### 必填

true

#### width

##### 名称

width

##### 类型

integer

##### 行为与约束

整数编码字节宽度，仅1、2、4、8。

##### 必填

false

##### 默认值

4

#### endian

##### 名称

endian

##### 类型

string|nil

##### 行为与约束

字节序："be" 大端（网络字节序）或 "le" 小端；省略时使用默认值列的 be。

##### 必填

false

##### 默认值

be

#### signed

##### 名称

signed

##### 类型

boolean|nil

##### 行为与约束

是否有符号；必须boolean；无符号8字节仍受Lua整数最大值约束。

##### 必填

false

##### 默认值

true

### 返回值

#### self

##### 名称

self

##### 类型

ByteBuf

##### 行为与约束

成功返回本对象，支持链式调用。

### 失败方式

#### BUF_ARGUMENT / BUF_BOUNDS

##### 错误码/代码

BUF_ARGUMENT / BUF_BOUNDS

##### 行为与约束

类型、范围、索引或可读区错误；抛Lua错误，失败不推进reader。

#### BUF_CLOSED / BUF_OWNER_CLOSED

##### 错误码/代码

BUF_CLOSED / BUF_OWNER_CLOSED

##### 行为与约束

对象已关闭或所属module已退出。

#### BUF_READ_ONLY

##### 错误码/代码

BUF_READ_ONLY

##### 行为与约束

slice/compose/MQ/网络快照禁止write/set/clear；reader可独立推进。

#### BUF_CAPACITY / BUF_OWNER_BUDGET / BUF_PROCESS_BUDGET

##### 错误码/代码

BUF_CAPACITY / BUF_OWNER_BUDGET / BUF_PROCESS_BUDGET

##### 行为与约束

缓冲区、module或进程预算达到上限；pcall可捕获，旧对象和已接纳快照保持有效。

#### BUF_VIEW_LIMIT / BUF_COMPONENT_LIMIT

##### 错误码/代码

BUF_VIEW_LIMIT / BUF_COMPONENT_LIMIT

##### 行为与约束

视图或组合片段数量达到上限。

### 限制与注意

- 不yield；userdata属于当前VM，跨module仅经MQ创建只读原生快照。

### 具体示例

#### Lua兼容片段：按宽度与字节序写入整数。

##### 标题

Lua兼容片段：按宽度与字节序写入整数。

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- data为ByteBuf；此例在可写对象中准备并读取整数
data:write_int(42,4,"be",true)
assert(data:get_int(0,4,"be",true)==42)
assert(data:read_int(4,"be",true)==42)
```

### 源码溯源

- `src/buffer/lua_api.inc`；SHA-256 `69b26af0c6325c54df74da1c1ebe456221bf011d054c615fb37c7f23806bd137`；[实现归属](http://127.0.0.1:8770/p/ws/?node=bytebuf)。


---

## bytebuf.alloc

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `bytebuf-alloc`。

### 名称

bytebuf.alloc

### 完整签名

bytebuf.alloc([initial[, maximum]]) -> buffer

### 分类

字节缓冲区

### 用途

分配可增长的可写ByteBuf。

### 行为与约束

- 初始reader/writer均0，capacity为initial，不把容量当作已写入数据。
- maximum不超过bytebuf.max_buffer_bytes；底层池可能按size class分配更大块并按实际容量计费。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/buffer/lua_api.inc

### 参数

#### initial

##### 名称

initial

##### 类型

integer|nil

##### 行为与约束

初始逻辑容量，0..maximum，单位字节。

##### 必填

false

##### 默认值

256

#### maximum

##### 名称

maximum

##### 类型

integer|nil

##### 行为与约束

最大逻辑容量，initial..启动配置max_buffer_bytes。

##### 必填

false

##### 默认值

启动配置bytebuf.max_buffer_bytes

### 返回值

#### buffer

##### 名称

buffer

##### 类型

ByteBuf

##### 行为与约束

新对象，调用者负责close；失败抛错误。

### 失败方式

#### BUF_ARGUMENT / BUF_BOUNDS

##### 错误码/代码

BUF_ARGUMENT / BUF_BOUNDS

##### 行为与约束

类型、范围、索引或可读区错误；抛Lua错误，失败不推进reader。

#### BUF_CLOSED / BUF_OWNER_CLOSED

##### 错误码/代码

BUF_CLOSED / BUF_OWNER_CLOSED

##### 行为与约束

对象已关闭或所属module已退出。

#### BUF_READ_ONLY

##### 错误码/代码

BUF_READ_ONLY

##### 行为与约束

slice/compose/MQ/网络快照禁止write/set/clear；reader可独立推进。

#### BUF_CAPACITY / BUF_OWNER_BUDGET / BUF_PROCESS_BUDGET

##### 错误码/代码

BUF_CAPACITY / BUF_OWNER_BUDGET / BUF_PROCESS_BUDGET

##### 行为与约束

缓冲区、module或进程预算达到上限；pcall可捕获，旧对象和已接纳快照保持有效。

#### BUF_VIEW_LIMIT / BUF_COMPONENT_LIMIT

##### 错误码/代码

BUF_VIEW_LIMIT / BUF_COMPONENT_LIMIT

##### 行为与约束

视图或组合片段数量达到上限。

### 限制与注意

- 不yield；userdata属于当前VM，跨module仅经MQ创建只读原生快照。

### 具体示例

#### Lua兼容片段：分配可增长的可写ByteBuf。

##### 标题

Lua兼容片段：分配可增长的可写ByteBuf。

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local b=require "ws.bytebuf"
return {init=function() local data=b.alloc(256,4096);data:write("hello");data:close() end}
```

### 源码溯源

- `src/buffer/lua_api.inc`；SHA-256 `69b26af0c6325c54df74da1c1ebe456221bf011d054c615fb37c7f23806bd137`；[实现归属](http://127.0.0.1:8770/p/ws/?node=bytebuf)。


---

## ByteBuf:write

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `bytebuf-write`。

### 名称

ByteBuf:write

### 完整签名

ByteBuf:write(value) -> self

### 分类

字节缓冲区

### 用途

在writer位置追加字符串。

### 行为与约束

- 复制字符串字节，成功推进writer；需要时有界扩容，存在快照时先COW。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/buffer/lua_api.inc

### 参数

#### value

##### 名称

value

##### 类型

string

##### 行为与约束

要复制的字节；可为空，支持NUL。

##### 必填

true

### 返回值

#### self

##### 名称

self

##### 类型

ByteBuf

##### 行为与约束

成功返回本对象，支持链式调用。

### 失败方式

#### BUF_ARGUMENT / BUF_BOUNDS

##### 错误码/代码

BUF_ARGUMENT / BUF_BOUNDS

##### 行为与约束

类型、范围、索引或可读区错误；抛Lua错误，失败不推进reader。

#### BUF_CLOSED / BUF_OWNER_CLOSED

##### 错误码/代码

BUF_CLOSED / BUF_OWNER_CLOSED

##### 行为与约束

对象已关闭或所属module已退出。

#### BUF_READ_ONLY

##### 错误码/代码

BUF_READ_ONLY

##### 行为与约束

slice/compose/MQ/网络快照禁止write/set/clear；reader可独立推进。

#### BUF_CAPACITY / BUF_OWNER_BUDGET / BUF_PROCESS_BUDGET

##### 错误码/代码

BUF_CAPACITY / BUF_OWNER_BUDGET / BUF_PROCESS_BUDGET

##### 行为与约束

缓冲区、module或进程预算达到上限；pcall可捕获，旧对象和已接纳快照保持有效。

#### BUF_VIEW_LIMIT / BUF_COMPONENT_LIMIT

##### 错误码/代码

BUF_VIEW_LIMIT / BUF_COMPONENT_LIMIT

##### 行为与约束

视图或组合片段数量达到上限。

### 限制与注意

- 不yield；userdata属于当前VM，跨module仅经MQ创建只读原生快照。

### 具体示例

#### Lua兼容片段：在writer位置追加字符串。

##### 标题

Lua兼容片段：在writer位置追加字符串。

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- data为可写ByteBuf
data:write("header"):write("body")
```

### 源码溯源

- `src/buffer/lua_api.inc`；SHA-256 `69b26af0c6325c54df74da1c1ebe456221bf011d054c615fb37c7f23806bd137`；[实现归属](http://127.0.0.1:8770/p/ws/?node=bytebuf)。


---

## bytebuf.from

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `bytebuf-from`。

### 名称

bytebuf.from

### 完整签名

bytebuf.from(value) -> buffer

### 分类

字节缓冲区

### 用途

复制字符串到可写ByteBuf。

### 行为与约束

- 保留字符串内NUL及任意二进制字节；复制一次原始负载，不保留Lua字符串指针。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/buffer/lua_api.inc

### 参数

#### value

##### 名称

value

##### 类型

string

##### 行为与约束

初始字节内容，长度受单buffer/module/process预算约束。

##### 必填

true

### 返回值

#### buffer

##### 名称

buffer

##### 类型

ByteBuf

##### 行为与约束

新对象，调用者负责close；失败抛错误。

### 失败方式

#### BUF_ARGUMENT / BUF_BOUNDS

##### 错误码/代码

BUF_ARGUMENT / BUF_BOUNDS

##### 行为与约束

类型、范围、索引或可读区错误；抛Lua错误，失败不推进reader。

#### BUF_CLOSED / BUF_OWNER_CLOSED

##### 错误码/代码

BUF_CLOSED / BUF_OWNER_CLOSED

##### 行为与约束

对象已关闭或所属module已退出。

#### BUF_READ_ONLY

##### 错误码/代码

BUF_READ_ONLY

##### 行为与约束

slice/compose/MQ/网络快照禁止write/set/clear；reader可独立推进。

#### BUF_CAPACITY / BUF_OWNER_BUDGET / BUF_PROCESS_BUDGET

##### 错误码/代码

BUF_CAPACITY / BUF_OWNER_BUDGET / BUF_PROCESS_BUDGET

##### 行为与约束

缓冲区、module或进程预算达到上限；pcall可捕获，旧对象和已接纳快照保持有效。

#### BUF_VIEW_LIMIT / BUF_COMPONENT_LIMIT

##### 错误码/代码

BUF_VIEW_LIMIT / BUF_COMPONENT_LIMIT

##### 行为与约束

视图或组合片段数量达到上限。

### 限制与注意

- 不yield；userdata属于当前VM，跨module仅经MQ创建只读原生快照。

### 具体示例

#### Lua兼容片段：复制字符串到可写ByteBuf。

##### 标题

Lua兼容片段：复制字符串到可写ByteBuf。

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local b=require "ws.bytebuf"
return {init=function() local data=b.from("a\0b");assert(data:readable_bytes()==3);data:close() end}
```

### 源码溯源

- `src/buffer/lua_api.inc`；SHA-256 `69b26af0c6325c54df74da1c1ebe456221bf011d054c615fb37c7f23806bd137`；[实现归属](http://127.0.0.1:8770/p/ws/?node=bytebuf)。


---

## bytebuf.compose

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `bytebuf-compose`。

### 名称

bytebuf.compose

### 完整签名

bytebuf.compose(buffers) -> buffer

### 分类

字节缓冲区

### 用途

零拷贝组合多个可读区。

### 行为与约束

- buffers必须为无metatable稠密数组；取每个来源的reader..writer快照，不consume来源。
- 返回只读、扁平片段视图；来源修改采用COW。空数组/空片段合法；片段/总长度/预算均有界。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/buffer/lua_api.inc

### 参数

#### buffers

##### 名称

buffers

##### 类型

ByteBuf[]

##### 行为与约束

同一原生pool的打开对象列表；顺序即输出顺序。

##### 必填

true

### 返回值

#### buffer

##### 名称

buffer

##### 类型

ByteBuf

##### 行为与约束

新对象，调用者负责close；失败抛错误。

### 失败方式

#### BUF_ARGUMENT / BUF_BOUNDS

##### 错误码/代码

BUF_ARGUMENT / BUF_BOUNDS

##### 行为与约束

类型、范围、索引或可读区错误；抛Lua错误，失败不推进reader。

#### BUF_CLOSED / BUF_OWNER_CLOSED

##### 错误码/代码

BUF_CLOSED / BUF_OWNER_CLOSED

##### 行为与约束

对象已关闭或所属module已退出。

#### BUF_READ_ONLY

##### 错误码/代码

BUF_READ_ONLY

##### 行为与约束

slice/compose/MQ/网络快照禁止write/set/clear；reader可独立推进。

#### BUF_CAPACITY / BUF_OWNER_BUDGET / BUF_PROCESS_BUDGET

##### 错误码/代码

BUF_CAPACITY / BUF_OWNER_BUDGET / BUF_PROCESS_BUDGET

##### 行为与约束

缓冲区、module或进程预算达到上限；pcall可捕获，旧对象和已接纳快照保持有效。

#### BUF_VIEW_LIMIT / BUF_COMPONENT_LIMIT

##### 错误码/代码

BUF_VIEW_LIMIT / BUF_COMPONENT_LIMIT

##### 行为与约束

视图或组合片段数量达到上限。

### 限制与注意

- 不yield；userdata属于当前VM，跨module仅经MQ创建只读原生快照。

### 具体示例

#### Lua兼容片段：零拷贝组合多个可读区。

##### 标题

Lua兼容片段：零拷贝组合多个可读区。

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local b=require "ws.bytebuf"
return {init=function()
 local a=b.from("head");local c=b.from("body");local joined=b.compose({a,c})
 a:close();c:close();assert(joined:to_string()=="headbody");joined:close()
end}
```

### 源码溯源

- `src/buffer/lua_api.inc`；SHA-256 `69b26af0c6325c54df74da1c1ebe456221bf011d054c615fb37c7f23806bd137`；[实现归属](http://127.0.0.1:8770/p/ws/?node=bytebuf)。


---

## ByteBuf:readable_bytes

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `bytebuf-readable-bytes`。

### 名称

ByteBuf:readable_bytes

### 完整签名

ByteBuf:readable_bytes() -> count

### 分类

字节缓冲区

### 用途

查询可读字节数。

### 行为与约束

- 始终等于writer_index-reader_index。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/buffer/lua_api.inc

### 参数



### 返回值

#### count

##### 名称

count

##### 类型

integer

##### 行为与约束

非负字节数或0-based索引。

### 失败方式

#### BUF_ARGUMENT / BUF_BOUNDS

##### 错误码/代码

BUF_ARGUMENT / BUF_BOUNDS

##### 行为与约束

类型、范围、索引或可读区错误；抛Lua错误，失败不推进reader。

#### BUF_CLOSED / BUF_OWNER_CLOSED

##### 错误码/代码

BUF_CLOSED / BUF_OWNER_CLOSED

##### 行为与约束

对象已关闭或所属module已退出。

#### BUF_READ_ONLY

##### 错误码/代码

BUF_READ_ONLY

##### 行为与约束

slice/compose/MQ/网络快照禁止write/set/clear；reader可独立推进。

#### BUF_CAPACITY / BUF_OWNER_BUDGET / BUF_PROCESS_BUDGET

##### 错误码/代码

BUF_CAPACITY / BUF_OWNER_BUDGET / BUF_PROCESS_BUDGET

##### 行为与约束

缓冲区、module或进程预算达到上限；pcall可捕获，旧对象和已接纳快照保持有效。

#### BUF_VIEW_LIMIT / BUF_COMPONENT_LIMIT

##### 错误码/代码

BUF_VIEW_LIMIT / BUF_COMPONENT_LIMIT

##### 行为与约束

视图或组合片段数量达到上限。

### 限制与注意

- 不yield；userdata属于当前VM，跨module仅经MQ创建只读原生快照。

### 具体示例

#### Lua兼容片段：查询可读字节数。

##### 标题

Lua兼容片段：查询可读字节数。

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- data为ByteBuf
print(data:readable_bytes())
```

### 源码溯源

- `src/buffer/lua_api.inc`；SHA-256 `69b26af0c6325c54df74da1c1ebe456221bf011d054c615fb37c7f23806bd137`；[实现归属](http://127.0.0.1:8770/p/ws/?node=bytebuf)。


---

## ByteBuf:reader_index

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `bytebuf-reader-index`。

### 名称

ByteBuf:reader_index

### 完整签名

ByteBuf:reader_index([index]) -> integer|self

### 分类

字节缓冲区

### 用途

查询或调整独立读索引。

### 行为与约束

- 省略参数返回0-based读索引；传index仅改变本包装的reader，不修改共享字节。只读快照也允许调整reader。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/buffer/lua_api.inc

### 参数

#### index

##### 名称

index

##### 类型

integer|nil

##### 行为与约束

0..writer_index，单位字节。

##### 必填

false

##### 默认值

查询，不修改

### 返回值

#### value

##### 名称

value

##### 类型

integer|ByteBuf

##### 行为与约束

无参数返回整数；有参数返回self。SDK保守表示二者union。

### 失败方式

#### BUF_ARGUMENT / BUF_BOUNDS

##### 错误码/代码

BUF_ARGUMENT / BUF_BOUNDS

##### 行为与约束

类型、范围、索引或可读区错误；抛Lua错误，失败不推进reader。

#### BUF_CLOSED / BUF_OWNER_CLOSED

##### 错误码/代码

BUF_CLOSED / BUF_OWNER_CLOSED

##### 行为与约束

对象已关闭或所属module已退出。

#### BUF_READ_ONLY

##### 错误码/代码

BUF_READ_ONLY

##### 行为与约束

slice/compose/MQ/网络快照禁止write/set/clear；reader可独立推进。

#### BUF_CAPACITY / BUF_OWNER_BUDGET / BUF_PROCESS_BUDGET

##### 错误码/代码

BUF_CAPACITY / BUF_OWNER_BUDGET / BUF_PROCESS_BUDGET

##### 行为与约束

缓冲区、module或进程预算达到上限；pcall可捕获，旧对象和已接纳快照保持有效。

#### BUF_VIEW_LIMIT / BUF_COMPONENT_LIMIT

##### 错误码/代码

BUF_VIEW_LIMIT / BUF_COMPONENT_LIMIT

##### 行为与约束

视图或组合片段数量达到上限。

### 限制与注意

- 不yield；userdata属于当前VM，跨module仅经MQ创建只读原生快照。

### 具体示例

#### Lua兼容片段：查询或调整独立读索引。

##### 标题

Lua兼容片段：查询或调整独立读索引。

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- data为ByteBuf
print(data:reader_index())
data:reader_index(0)
```

### 源码溯源

- `src/buffer/lua_api.inc`；SHA-256 `69b26af0c6325c54df74da1c1ebe456221bf011d054c615fb37c7f23806bd137`；[实现归属](http://127.0.0.1:8770/p/ws/?node=bytebuf)。


---

## ByteBuf:read_slice

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `bytebuf-read-slice`。

### 名称

ByteBuf:read_slice

### 完整签名

ByteBuf:read_slice(length) -> buffer

### 分类

字节缓冲区

### 用途

读取零拷贝只读切片并推进reader。

### 行为与约束

- 与slice(reader,length)相同，但成功后推进来源reader；失败不改变索引。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/buffer/lua_api.inc

### 参数

#### length

##### 名称

length

##### 类型

integer

##### 行为与约束

0..readable_bytes；单位字节。

##### 必填

true

### 返回值

#### buffer

##### 名称

buffer

##### 类型

ByteBuf

##### 行为与约束

新对象，调用者负责close；失败抛错误。

### 失败方式

#### BUF_ARGUMENT / BUF_BOUNDS

##### 错误码/代码

BUF_ARGUMENT / BUF_BOUNDS

##### 行为与约束

类型、范围、索引或可读区错误；抛Lua错误，失败不推进reader。

#### BUF_CLOSED / BUF_OWNER_CLOSED

##### 错误码/代码

BUF_CLOSED / BUF_OWNER_CLOSED

##### 行为与约束

对象已关闭或所属module已退出。

#### BUF_READ_ONLY

##### 错误码/代码

BUF_READ_ONLY

##### 行为与约束

slice/compose/MQ/网络快照禁止write/set/clear；reader可独立推进。

#### BUF_CAPACITY / BUF_OWNER_BUDGET / BUF_PROCESS_BUDGET

##### 错误码/代码

BUF_CAPACITY / BUF_OWNER_BUDGET / BUF_PROCESS_BUDGET

##### 行为与约束

缓冲区、module或进程预算达到上限；pcall可捕获，旧对象和已接纳快照保持有效。

#### BUF_VIEW_LIMIT / BUF_COMPONENT_LIMIT

##### 错误码/代码

BUF_VIEW_LIMIT / BUF_COMPONENT_LIMIT

##### 行为与约束

视图或组合片段数量达到上限。

### 限制与注意

- 不yield；userdata属于当前VM，跨module仅经MQ创建只读原生快照。

### 具体示例

#### Lua兼容片段：读取零拷贝只读切片并推进reader。

##### 标题

Lua兼容片段：读取零拷贝只读切片并推进reader。

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- data至少有4个可读字节
local field=data:read_slice(4)
print(field:to_string());field:close()
```

### 源码溯源

- `src/buffer/lua_api.inc`；SHA-256 `69b26af0c6325c54df74da1c1ebe456221bf011d054c615fb37c7f23806bd137`；[实现归属](http://127.0.0.1:8770/p/ws/?node=bytebuf)。


---

## ByteBuf:read_float

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `bytebuf-read-float`。

### 名称

ByteBuf:read_float

### 完整签名

ByteBuf:read_float([width[, endian]]) -> value

### 分类

字节缓冲区

### 用途

以指定字节序读取有限浮点数。

### 行为与约束

- 4字节为IEEE binary32，8字节为binary64；write推进writer，read成功才推进reader。
- 首版仅支持有限值；读取NaN/Inf或写入超出选定宽度的值抛BUF_FLOAT_RANGE。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/buffer/lua_api.inc

### 参数

#### width

##### 名称

width

##### 类型

integer|nil

##### 行为与约束

浮点字节宽度，仅4或8。

##### 必填

false

##### 默认值

8

#### endian

##### 名称

endian

##### 类型

string|nil

##### 行为与约束

字节序："be" 大端（网络字节序）或 "le" 小端；省略时使用默认值列的 be。

##### 必填

false

##### 默认值

be

### 返回值

#### value

##### 名称

value

##### 类型

number

##### 行为与约束

解码后的有限浮点数。

### 失败方式

#### BUF_ARGUMENT / BUF_BOUNDS

##### 错误码/代码

BUF_ARGUMENT / BUF_BOUNDS

##### 行为与约束

类型、范围、索引或可读区错误；抛Lua错误，失败不推进reader。

#### BUF_CLOSED / BUF_OWNER_CLOSED

##### 错误码/代码

BUF_CLOSED / BUF_OWNER_CLOSED

##### 行为与约束

对象已关闭或所属module已退出。

#### BUF_READ_ONLY

##### 错误码/代码

BUF_READ_ONLY

##### 行为与约束

slice/compose/MQ/网络快照禁止write/set/clear；reader可独立推进。

#### BUF_CAPACITY / BUF_OWNER_BUDGET / BUF_PROCESS_BUDGET

##### 错误码/代码

BUF_CAPACITY / BUF_OWNER_BUDGET / BUF_PROCESS_BUDGET

##### 行为与约束

缓冲区、module或进程预算达到上限；pcall可捕获，旧对象和已接纳快照保持有效。

#### BUF_VIEW_LIMIT / BUF_COMPONENT_LIMIT

##### 错误码/代码

BUF_VIEW_LIMIT / BUF_COMPONENT_LIMIT

##### 行为与约束

视图或组合片段数量达到上限。

### 限制与注意

- 不yield；userdata属于当前VM，跨module仅经MQ创建只读原生快照。

### 具体示例

#### Lua兼容片段：以指定字节序读取有限浮点数。

##### 标题

Lua兼容片段：以指定字节序读取有限浮点数。

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- data为可写ByteBuf
data:write_float(1.5,8,"be")
assert(data:read_float(8,"be")==1.5)
```

### 源码溯源

- `src/buffer/lua_api.inc`；SHA-256 `69b26af0c6325c54df74da1c1ebe456221bf011d054c615fb37c7f23806bd137`；[实现归属](http://127.0.0.1:8770/p/ws/?node=bytebuf)。


---

## ByteBuf:get_int

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `bytebuf-get-int`。

### 名称

ByteBuf:get_int

### 完整签名

ByteBuf:get_int(index[, width[, endian[, signed]]]) -> value

### 分类

字节缓冲区

### 用途

按宽度与字节序读取整数。

### 行为与约束

- write_int追加并推进writer；read_int读取并推进reader；get_int/set_int在绝对位置访问且不移动索引。
- 有符号使用二进制补码；值不能被Lua integer表达或不在所选范围时BUF_INTEGER_RANGE。失败不推进索引。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/buffer/lua_api.inc

### 参数

#### index

##### 名称

index

##### 类型

integer

##### 行为与约束

0-based绝对索引，整个编码值必须位于已写区。

##### 必填

true

#### width

##### 名称

width

##### 类型

integer

##### 行为与约束

整数编码字节宽度，仅1、2、4、8。

##### 必填

false

##### 默认值

4

#### endian

##### 名称

endian

##### 类型

string|nil

##### 行为与约束

字节序："be" 大端（网络字节序）或 "le" 小端；省略时使用默认值列的 be。

##### 必填

false

##### 默认值

be

#### signed

##### 名称

signed

##### 类型

boolean|nil

##### 行为与约束

是否有符号；必须boolean；无符号8字节仍受Lua整数最大值约束。

##### 必填

false

##### 默认值

true

### 返回值

#### value

##### 名称

value

##### 类型

integer

##### 行为与约束

解码后的Lua整数；无符号8字节只支持0..Lua整数最大值。

### 失败方式

#### BUF_ARGUMENT / BUF_BOUNDS

##### 错误码/代码

BUF_ARGUMENT / BUF_BOUNDS

##### 行为与约束

类型、范围、索引或可读区错误；抛Lua错误，失败不推进reader。

#### BUF_CLOSED / BUF_OWNER_CLOSED

##### 错误码/代码

BUF_CLOSED / BUF_OWNER_CLOSED

##### 行为与约束

对象已关闭或所属module已退出。

#### BUF_READ_ONLY

##### 错误码/代码

BUF_READ_ONLY

##### 行为与约束

slice/compose/MQ/网络快照禁止write/set/clear；reader可独立推进。

#### BUF_CAPACITY / BUF_OWNER_BUDGET / BUF_PROCESS_BUDGET

##### 错误码/代码

BUF_CAPACITY / BUF_OWNER_BUDGET / BUF_PROCESS_BUDGET

##### 行为与约束

缓冲区、module或进程预算达到上限；pcall可捕获，旧对象和已接纳快照保持有效。

#### BUF_VIEW_LIMIT / BUF_COMPONENT_LIMIT

##### 错误码/代码

BUF_VIEW_LIMIT / BUF_COMPONENT_LIMIT

##### 行为与约束

视图或组合片段数量达到上限。

### 限制与注意

- 不yield；userdata属于当前VM，跨module仅经MQ创建只读原生快照。

### 具体示例

#### Lua兼容片段：按宽度与字节序读取整数。

##### 标题

Lua兼容片段：按宽度与字节序读取整数。

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- data为ByteBuf；此例在可写对象中准备并读取整数
data:write_int(42,4,"be",true)
assert(data:get_int(0,4,"be",true)==42)
assert(data:read_int(4,"be",true)==42)
```

### 源码溯源

- `src/buffer/lua_api.inc`；SHA-256 `69b26af0c6325c54df74da1c1ebe456221bf011d054c615fb37c7f23806bd137`；[实现归属](http://127.0.0.1:8770/p/ws/?node=bytebuf)。


---

## bytebuf.trim

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `bytebuf-trim`。

### 名称

bytebuf.trim

### 完整签名

bytebuf.trim()

### 分类

字节缓冲区

### 用途

释放pool当前空闲缓存块。

### 行为与约束

- 不移动或撤销活view/pin，不执行Lua GC；存在快照时相关backing仍保留。
- 不yield，不承诺RSS立即下降，也不重置累计计数器。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/buffer/lua_api.inc

### 参数



### 返回值



### 失败方式

#### BUF_ARGUMENT / BUF_BOUNDS

##### 错误码/代码

BUF_ARGUMENT / BUF_BOUNDS

##### 行为与约束

类型、范围、索引或可读区错误；抛Lua错误，失败不推进reader。

#### BUF_CLOSED / BUF_OWNER_CLOSED

##### 错误码/代码

BUF_CLOSED / BUF_OWNER_CLOSED

##### 行为与约束

对象已关闭或所属module已退出。

#### BUF_READ_ONLY

##### 错误码/代码

BUF_READ_ONLY

##### 行为与约束

slice/compose/MQ/网络快照禁止write/set/clear；reader可独立推进。

#### BUF_CAPACITY / BUF_OWNER_BUDGET / BUF_PROCESS_BUDGET

##### 错误码/代码

BUF_CAPACITY / BUF_OWNER_BUDGET / BUF_PROCESS_BUDGET

##### 行为与约束

缓冲区、module或进程预算达到上限；pcall可捕获，旧对象和已接纳快照保持有效。

#### BUF_VIEW_LIMIT / BUF_COMPONENT_LIMIT

##### 错误码/代码

BUF_VIEW_LIMIT / BUF_COMPONENT_LIMIT

##### 行为与约束

视图或组合片段数量达到上限。

### 限制与注意

- 不yield；userdata属于当前VM，跨module仅经MQ创建只读原生快照。

### 具体示例

#### Lua兼容片段：释放pool当前空闲缓存块。

##### 标题

Lua兼容片段：释放pool当前空闲缓存块。

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local b=require "ws.bytebuf"
return {init=function() b.trim();print(b.stats().cached_bytes) end}
```

### 源码溯源

- `src/buffer/lua_api.inc`；SHA-256 `69b26af0c6325c54df74da1c1ebe456221bf011d054c615fb37c7f23806bd137`；[实现归属](http://127.0.0.1:8770/p/ws/?node=bytebuf)。


---

## bytebuf.stats

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `bytebuf-stats`。

### 名称

bytebuf.stats

### 完整签名

bytebuf.stats() -> statistics

### 分类

字节缓冲区

### 用途

查询pool和当前module的原生内存统计。

### 行为与约束

- 返回时点快照；除owner_bytes/owner_views外均为进程内该pool全局统计。
- slice可能只读1字节却保留整个backing；MQ逻辑长度与此保守计费不是同一预算。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/buffer/lua_api.inc

### 参数



### 返回值

#### statistics

##### 名称

statistics

##### 类型

ByteBufStats

##### 行为与约束

独立统计table。

#### statistics.resident_bytes

##### 名称

statistics.resident_bytes

##### 类型

integer

##### 行为与约束

pool实际驻留原生字节，包含缓存及描述符。

#### statistics.cached_bytes

##### 名称

statistics.cached_bytes

##### 类型

integer

##### 行为与约束

可由trim释放的空闲block字节。

#### statistics.owners

##### 名称

statistics.owners

##### 类型

integer

##### 行为与约束

仍保留的owner数量，含被旧快照保留的已关闭owner。

#### statistics.views

##### 名称

statistics.views

##### 类型

integer

##### 行为与约束

全pool存活ByteBuf原生view数量。

#### statistics.pins

##### 名称

statistics.pins

##### 类型

integer

##### 行为与约束

全pool存活不可变pin数量，含MQ与发送。

#### statistics.blocks

##### 名称

statistics.blocks

##### 类型

integer

##### 行为与约束

全pool活跃backing块数，不含空闲池缓存。

#### statistics.owner_bytes

##### 名称

statistics.owner_bytes

##### 类型

integer

##### 行为与约束

当前module保守计费，含描述符和每view/pin所保留的完整backing容量。

#### statistics.owner_views

##### 名称

statistics.owner_views

##### 类型

integer

##### 行为与约束

当前module存活view数。

#### statistics.allocations

##### 名称

statistics.allocations

##### 类型

integer

##### 行为与约束

累计原生分配次数。

#### statistics.reuses

##### 名称

statistics.reuses

##### 类型

integer

##### 行为与约束

累计缓存block复用次数。

#### statistics.copied_bytes

##### 名称

statistics.copied_bytes

##### 类型

integer

##### 行为与约束

累计实际复制字节。

#### statistics.cow_copied_bytes

##### 名称

statistics.cow_copied_bytes

##### 类型

integer

##### 行为与约束

累计COW复制字节。

#### statistics.zero_copy_views

##### 名称

statistics.zero_copy_views

##### 类型

integer

##### 行为与约束

累计零拷贝view创建次数。

#### statistics.owner_pins

##### 名称

statistics.owner_pins

##### 类型

integer

##### 行为与约束

当前module归属的存活不可变pin数，含该module源快照。

### 失败方式

#### BUF_ARGUMENT / BUF_BOUNDS

##### 错误码/代码

BUF_ARGUMENT / BUF_BOUNDS

##### 行为与约束

类型、范围、索引或可读区错误；抛Lua错误，失败不推进reader。

#### BUF_CLOSED / BUF_OWNER_CLOSED

##### 错误码/代码

BUF_CLOSED / BUF_OWNER_CLOSED

##### 行为与约束

对象已关闭或所属module已退出。

#### BUF_READ_ONLY

##### 错误码/代码

BUF_READ_ONLY

##### 行为与约束

slice/compose/MQ/网络快照禁止write/set/clear；reader可独立推进。

#### BUF_CAPACITY / BUF_OWNER_BUDGET / BUF_PROCESS_BUDGET

##### 错误码/代码

BUF_CAPACITY / BUF_OWNER_BUDGET / BUF_PROCESS_BUDGET

##### 行为与约束

缓冲区、module或进程预算达到上限；pcall可捕获，旧对象和已接纳快照保持有效。

#### BUF_VIEW_LIMIT / BUF_COMPONENT_LIMIT

##### 错误码/代码

BUF_VIEW_LIMIT / BUF_COMPONENT_LIMIT

##### 行为与约束

视图或组合片段数量达到上限。

### 限制与注意

- 不yield；userdata属于当前VM，跨module仅经MQ创建只读原生快照。

### 具体示例

#### Lua兼容片段：查询pool和当前module的原生内存统计。

##### 标题

Lua兼容片段：查询pool和当前module的原生内存统计。

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local b=require "ws.bytebuf"
return {init=function() local s=b.stats();print(s.views,s.pins,s.owner_bytes,s.cached_bytes) end}
```

### 源码溯源

- `src/buffer/lua_api.inc`；SHA-256 `69b26af0c6325c54df74da1c1ebe456221bf011d054c615fb37c7f23806bd137`；[实现归属](http://127.0.0.1:8770/p/ws/?node=bytebuf)。


---

## ByteBuf:capacity

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `bytebuf-capacity`。

### 名称

ByteBuf:capacity

### 完整签名

ByteBuf:capacity() -> count

### 分类

字节缓冲区

### 用途

查询逻辑容量。

### 行为与约束

- 与已写字节数不同；池的实际backing分配可能更大。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/buffer/lua_api.inc

### 参数



### 返回值

#### count

##### 名称

count

##### 类型

integer

##### 行为与约束

非负字节数或0-based索引。

### 失败方式

#### BUF_ARGUMENT / BUF_BOUNDS

##### 错误码/代码

BUF_ARGUMENT / BUF_BOUNDS

##### 行为与约束

类型、范围、索引或可读区错误；抛Lua错误，失败不推进reader。

#### BUF_CLOSED / BUF_OWNER_CLOSED

##### 错误码/代码

BUF_CLOSED / BUF_OWNER_CLOSED

##### 行为与约束

对象已关闭或所属module已退出。

#### BUF_READ_ONLY

##### 错误码/代码

BUF_READ_ONLY

##### 行为与约束

slice/compose/MQ/网络快照禁止write/set/clear；reader可独立推进。

#### BUF_CAPACITY / BUF_OWNER_BUDGET / BUF_PROCESS_BUDGET

##### 错误码/代码

BUF_CAPACITY / BUF_OWNER_BUDGET / BUF_PROCESS_BUDGET

##### 行为与约束

缓冲区、module或进程预算达到上限；pcall可捕获，旧对象和已接纳快照保持有效。

#### BUF_VIEW_LIMIT / BUF_COMPONENT_LIMIT

##### 错误码/代码

BUF_VIEW_LIMIT / BUF_COMPONENT_LIMIT

##### 行为与约束

视图或组合片段数量达到上限。

### 限制与注意

- 不yield；userdata属于当前VM，跨module仅经MQ创建只读原生快照。

### 具体示例

#### Lua兼容片段：查询逻辑容量。

##### 标题

Lua兼容片段：查询逻辑容量。

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- data为ByteBuf
print(data:capacity())
```

### 源码溯源

- `src/buffer/lua_api.inc`；SHA-256 `69b26af0c6325c54df74da1c1ebe456221bf011d054c615fb37c7f23806bd137`；[实现归属](http://127.0.0.1:8770/p/ws/?node=bytebuf)。


---

## ByteBuf:clear

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `bytebuf-clear`。

### 名称

ByteBuf:clear

### 完整签名

ByteBuf:clear() -> self

### 分类

字节缓冲区

### 用途

重置可写对象读写索引。

### 行为与约束

- 将reader/writer置0，保留容量，不承诺擦除历史字节。只读对象禁止clear；既有快照不改变。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/buffer/lua_api.inc

### 参数



### 返回值

#### self

##### 名称

self

##### 类型

ByteBuf

##### 行为与约束

成功返回本对象，支持链式调用。

### 失败方式

#### BUF_ARGUMENT / BUF_BOUNDS

##### 错误码/代码

BUF_ARGUMENT / BUF_BOUNDS

##### 行为与约束

类型、范围、索引或可读区错误；抛Lua错误，失败不推进reader。

#### BUF_CLOSED / BUF_OWNER_CLOSED

##### 错误码/代码

BUF_CLOSED / BUF_OWNER_CLOSED

##### 行为与约束

对象已关闭或所属module已退出。

#### BUF_READ_ONLY

##### 错误码/代码

BUF_READ_ONLY

##### 行为与约束

slice/compose/MQ/网络快照禁止write/set/clear；reader可独立推进。

#### BUF_CAPACITY / BUF_OWNER_BUDGET / BUF_PROCESS_BUDGET

##### 错误码/代码

BUF_CAPACITY / BUF_OWNER_BUDGET / BUF_PROCESS_BUDGET

##### 行为与约束

缓冲区、module或进程预算达到上限；pcall可捕获，旧对象和已接纳快照保持有效。

#### BUF_VIEW_LIMIT / BUF_COMPONENT_LIMIT

##### 错误码/代码

BUF_VIEW_LIMIT / BUF_COMPONENT_LIMIT

##### 行为与约束

视图或组合片段数量达到上限。

### 限制与注意

- 不yield；userdata属于当前VM，跨module仅经MQ创建只读原生快照。

### 具体示例

#### Lua兼容片段：重置可写对象读写索引。

##### 标题

Lua兼容片段：重置可写对象读写索引。

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- data为可写ByteBuf
data:clear():write("next")
```

### 源码溯源

- `src/buffer/lua_api.inc`；SHA-256 `69b26af0c6325c54df74da1c1ebe456221bf011d054c615fb37c7f23806bd137`；[实现归属](http://127.0.0.1:8770/p/ws/?node=bytebuf)。


---

## ByteBuf:read_int

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `bytebuf-read-int`。

### 名称

ByteBuf:read_int

### 完整签名

ByteBuf:read_int([width[, endian[, signed]]]) -> value

### 分类

字节缓冲区

### 用途

按宽度与字节序读取整数。

### 行为与约束

- write_int追加并推进writer；read_int读取并推进reader；get_int/set_int在绝对位置访问且不移动索引。
- 有符号使用二进制补码；值不能被Lua integer表达或不在所选范围时BUF_INTEGER_RANGE。失败不推进索引。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/buffer/lua_api.inc

### 参数

#### width

##### 名称

width

##### 类型

integer

##### 行为与约束

整数编码字节宽度，仅1、2、4、8。

##### 必填

false

##### 默认值

4

#### endian

##### 名称

endian

##### 类型

string|nil

##### 行为与约束

字节序："be" 大端（网络字节序）或 "le" 小端；省略时使用默认值列的 be。

##### 必填

false

##### 默认值

be

#### signed

##### 名称

signed

##### 类型

boolean|nil

##### 行为与约束

是否有符号；必须boolean；无符号8字节仍受Lua整数最大值约束。

##### 必填

false

##### 默认值

true

### 返回值

#### value

##### 名称

value

##### 类型

integer

##### 行为与约束

解码后的Lua整数；无符号8字节只支持0..Lua整数最大值。

### 失败方式

#### BUF_ARGUMENT / BUF_BOUNDS

##### 错误码/代码

BUF_ARGUMENT / BUF_BOUNDS

##### 行为与约束

类型、范围、索引或可读区错误；抛Lua错误，失败不推进reader。

#### BUF_CLOSED / BUF_OWNER_CLOSED

##### 错误码/代码

BUF_CLOSED / BUF_OWNER_CLOSED

##### 行为与约束

对象已关闭或所属module已退出。

#### BUF_READ_ONLY

##### 错误码/代码

BUF_READ_ONLY

##### 行为与约束

slice/compose/MQ/网络快照禁止write/set/clear；reader可独立推进。

#### BUF_CAPACITY / BUF_OWNER_BUDGET / BUF_PROCESS_BUDGET

##### 错误码/代码

BUF_CAPACITY / BUF_OWNER_BUDGET / BUF_PROCESS_BUDGET

##### 行为与约束

缓冲区、module或进程预算达到上限；pcall可捕获，旧对象和已接纳快照保持有效。

#### BUF_VIEW_LIMIT / BUF_COMPONENT_LIMIT

##### 错误码/代码

BUF_VIEW_LIMIT / BUF_COMPONENT_LIMIT

##### 行为与约束

视图或组合片段数量达到上限。

### 限制与注意

- 不yield；userdata属于当前VM，跨module仅经MQ创建只读原生快照。

### 具体示例

#### Lua兼容片段：按宽度与字节序读取整数。

##### 标题

Lua兼容片段：按宽度与字节序读取整数。

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- data为ByteBuf；此例在可写对象中准备并读取整数
data:write_int(42,4,"be",true)
assert(data:get_int(0,4,"be",true)==42)
assert(data:read_int(4,"be",true)==42)
```

### 源码溯源

- `src/buffer/lua_api.inc`；SHA-256 `69b26af0c6325c54df74da1c1ebe456221bf011d054c615fb37c7f23806bd137`；[实现归属](http://127.0.0.1:8770/p/ws/?node=bytebuf)。


