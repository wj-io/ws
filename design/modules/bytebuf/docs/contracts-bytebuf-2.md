# ByteBuf 与共享池：字节缓冲区

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ByteBuf:write_float` — 以指定字节序追加有限浮点数。（implemented）
- `ByteBuf:copy` — 复制为独立可写缓冲区。（implemented）
- `ByteBuf:to_string` — 复制字节为Lua字符串。（implemented）
- `ByteBuf:slice` — 取得零拷贝只读切片。（implemented）
- `ByteBuf:writer_index` — 查询写索引。（implemented）
- `ByteBuf:close` — 幂等释放本包装的原生引用。（implemented）
- `ByteBuf:set_int` — 按宽度与字节序写入整数。（implemented）

---

## ByteBuf:write_float

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `bytebuf-write-float`。

### 名称

ByteBuf:write_float

### 完整签名

ByteBuf:write_float(value[, width[, endian]]) -> self

### 分类

字节缓冲区

### 用途

以指定字节序追加有限浮点数。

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

#### value

##### 名称

value

##### 类型

number

##### 行为与约束

有限数值；float32溢出、NaN/Inf抛BUF_FLOAT_RANGE。

##### 必填

true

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

#### Lua兼容片段：以指定字节序追加有限浮点数。

##### 标题

Lua兼容片段：以指定字节序追加有限浮点数。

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

## ByteBuf:copy

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `bytebuf-copy`。

### 名称

ByteBuf:copy

### 完整签名

ByteBuf:copy([index[, length]]) -> buffer

### 分类

字节缓冲区

### 用途

复制为独立可写缓冲区。

### 行为与约束

- 不推进来源reader；默认取当前可读区，允许零长度。产生实际字节复制，受预算与Lua分配限制。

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

0-based索引，0..writer_index；不访问未提交容量。

##### 必填

false

##### 默认值

reader_index

#### length

##### 名称

length

##### 类型

integer|nil

##### 行为与约束

字节数，0..writer_index-index；0合法。

##### 必填

false

##### 默认值

writer_index-index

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

#### Lua兼容片段：复制为独立可写缓冲区。

##### 标题

Lua兼容片段：复制为独立可写缓冲区。

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- data为ByteBuf
local result=data:copy()
print(result:readable_bytes());result:close()
```

### 源码溯源

- `src/buffer/lua_api.inc`；SHA-256 `69b26af0c6325c54df74da1c1ebe456221bf011d054c615fb37c7f23806bd137`；[实现归属](http://127.0.0.1:8770/p/ws/?node=bytebuf)。


---

## ByteBuf:to_string

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `bytebuf-to-string`。

### 名称

ByteBuf:to_string

### 完整签名

ByteBuf:to_string([index[, length]]) -> value

### 分类

字节缓冲区

### 用途

复制字节为Lua字符串。

### 行为与约束

- 不推进来源reader；默认取当前可读区，允许零长度。产生实际字节复制，受预算与Lua分配限制。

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

0-based索引，0..writer_index；不访问未提交容量。

##### 必填

false

##### 默认值

reader_index

#### length

##### 名称

length

##### 类型

integer|nil

##### 行为与约束

字节数，0..writer_index-index；0合法。

##### 必填

false

##### 默认值

writer_index-index

### 返回值

#### value

##### 名称

value

##### 类型

string

##### 行为与约束

包含NUL的字节字符串。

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

#### Lua兼容片段：复制字节为Lua字符串。

##### 标题

Lua兼容片段：复制字节为Lua字符串。

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- data为ByteBuf
local result=data:to_string()
print(result)
```

### 源码溯源

- `src/buffer/lua_api.inc`；SHA-256 `69b26af0c6325c54df74da1c1ebe456221bf011d054c615fb37c7f23806bd137`；[实现归属](http://127.0.0.1:8770/p/ws/?node=bytebuf)。


---

## ByteBuf:slice

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `bytebuf-slice`。

### 名称

ByteBuf:slice

### 完整签名

ByteBuf:slice([index[, length]]) -> buffer

### 分类

字节缓冲区

### 用途

取得零拷贝只读切片。

### 行为与约束

- 不推进来源reader；默认取当前可读区，允许零长度。保留整块backing容量预算；来源close不撤销切片，来源后续修改走COW。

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

0-based索引，0..writer_index；不访问未提交容量。

##### 必填

false

##### 默认值

reader_index

#### length

##### 名称

length

##### 类型

integer|nil

##### 行为与约束

字节数，0..writer_index-index；0合法。

##### 必填

false

##### 默认值

writer_index-index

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

#### Lua兼容片段：取得零拷贝只读切片。

##### 标题

Lua兼容片段：取得零拷贝只读切片。

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- data为ByteBuf
local result=data:slice()
print(result:readable_bytes());result:close()
```

### 源码溯源

- `src/buffer/lua_api.inc`；SHA-256 `69b26af0c6325c54df74da1c1ebe456221bf011d054c615fb37c7f23806bd137`；[实现归属](http://127.0.0.1:8770/p/ws/?node=bytebuf)。


---

## ByteBuf:writer_index

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `bytebuf-writer-index`。

### 名称

ByteBuf:writer_index

### 完整签名

ByteBuf:writer_index() -> count

### 分类

字节缓冲区

### 用途

查询写索引。

### 行为与约束

- 只读查询，不接受setter；仅write/clear等原生操作推进。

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

#### Lua兼容片段：查询写索引。

##### 标题

Lua兼容片段：查询写索引。

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- data为ByteBuf
print(data:writer_index())
```

### 源码溯源

- `src/buffer/lua_api.inc`；SHA-256 `69b26af0c6325c54df74da1c1ebe456221bf011d054c615fb37c7f23806bd137`；[实现归属](http://127.0.0.1:8770/p/ws/?node=bytebuf)。


---

## ByteBuf:close

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `bytebuf-close`。

### 名称

ByteBuf:close

### 完整签名

ByteBuf:close()

### 分类

字节缓冲区

### 用途

幂等释放本包装的原生引用。

### 行为与约束

- 无返回值，允许重复调用；__gc和__close使用同一资源释放路径。
- 子视图、MQ/发送pin有自己的引用，关闭本包装不会撤销已接纳快照；之后访问本包装报BUF_CLOSED。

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
- 同VM子任务共享同一个Lua对象时，close会使所有持有该包装的代码看到关闭；需要独立生命周期时先slice/copy。

### 具体示例

#### Lua兼容片段：幂等释放本包装的原生引用。

##### 标题

Lua兼容片段：幂等释放本包装的原生引用。

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- data为ByteBuf
data:close()
data:close()
```

### 源码溯源

- `src/buffer/lua_api.inc`；SHA-256 `69b26af0c6325c54df74da1c1ebe456221bf011d054c615fb37c7f23806bd137`；[实现归属](http://127.0.0.1:8770/p/ws/?node=bytebuf)。


---

## ByteBuf:set_int

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `bytebuf-set-int`。

### 名称

ByteBuf:set_int

### 完整签名

ByteBuf:set_int(index, value[, width[, endian[, signed]]]) -> self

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

#### index

##### 名称

index

##### 类型

integer

##### 行为与约束

0-based绝对索引，整个编码值必须位于已写区。

##### 必填

true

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


