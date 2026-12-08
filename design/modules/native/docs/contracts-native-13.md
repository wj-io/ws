# 框架内部 C 接口：Codec / 传值

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws_payload_decode` — 在目标 VM 栈上重建编码参数序列。（internal）
- `ws_payload_encode` — 把 Lua 栈中的参数序列编码成原生纯数据缓冲。（internal）

---

## ws_payload_decode

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-payload-decode`。

### 名称

ws_payload_decode

### 完整签名

int ws_payload_decode(lua_State *L, const WsPayload *payload)

### 分类

Codec / 传值

### 用途

在目标 VM 栈上重建编码参数序列。

### 行为与约束

- 向栈压入 count 个值，并返回实际压入数量。table 是目标 VM 的新普通表；字节字符串、整数/浮点以及 nil 位置按编码还原。
- 该调用会分配 Lua 值并可能抛错。payload 始终由调用方持有，错误跳转也不会自动释放它；应在外层保护调用返回后清理。
- 存在sidecar时，目标VM必须已ws_bytebuf_bind有效owner；ByteBuf通过只读view导入，不复制storage。payload保持拥有pin，即使解码OOM也由调用者clear；已构造包装由Lua GC/close释放。

### 实现状态

internal

### 适用语言/范围

C

### 参数

#### L

##### 名称

L

##### 类型

lua_State *

##### 必填

true

##### 行为与约束

由当前 owner 线程访问的 Lua state/线程。涉及 Lua 分配或抛错的调用必须处于 lua_pcall、lua_resume 等受保护边界内。

#### payload

##### 名称

payload

##### 类型

const WsPayload *

##### 必填

true

##### 行为与约束

由可信同构建 encoder 产生且仍存活的完整缓冲/size/count；此函数不是通用不可信二进制验证器。

### 返回值

#### count

##### 名称

count

##### 类型

int

##### 行为与约束

成功压入并返回的参数数量；Lua 栈净增该数量。

### 失败方式

#### BAD_PAYLOAD

##### 错误码/代码

BAD_PAYLOAD

##### 行为与约束

输入截断、标记无效、深度非法、未终止或存在额外字节等。

#### Lua error / LUA_ERRMEM

##### 错误码/代码

Lua error / LUA_ERRMEM

##### 行为与约束

Lua API 可能因内存不足等原因抛出；宿主须设置保护调用边界，不能让异常跳过外语栈或 native 所有权清理。

### 限制与注意

- 不要在 decode 尚未完成时释放 payload。
- 零参数也有效；只保留 data 而丢失 count 无法正确恢复 nil 个数。

### 具体示例

#### 以 lua_pcall 保证 native 缓冲清理

##### 标题

以 lua_pcall 保证 native 缓冲清理

##### 适用语言/范围

c

##### 错误码/代码

```c
static int decode(lua_State *L) {
    const WsPayload *payload = lua_touserdata(L, 1);
    return ws_payload_decode(L, payload);
}
lua_pushcfunction(L, decode);
lua_pushlightuserdata(L, &payload);
int status = lua_pcall(L, 1, LUA_MULTRET, 0);
ws_payload_clear(&payload); /* also runs after protected decode failure */
if (status != LUA_OK) { /* error value remains at stack top */ }
```

### 实现来源

src/message/codec.c

### 源码溯源

- `src/message/codec.c`；SHA-256 `c5bd9da83bef26ba8bd9f7b55c13ca9e7b40eae88b12bd5fea15876f6cb1c7fc`；[实现归属](http://127.0.0.1:8770/p/ws/?node=codec)。


---

## ws_payload_encode

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-payload-encode`。

### 名称

ws_payload_encode

### 完整签名

int ws_payload_encode(lua_State *L, int first, int count, size_t limit, WsPayload *out, char *error, size_t error_cap)

### 分类

Codec / 传值

### 用途

把 Lua 栈中的参数序列编码成原生纯数据缓冲。

### 行为与约束

- 允许 nil、boolean、integer、有限 float、字节字符串及无元表无环 table；table 键为 string/integer。拒绝函数、thread、userdata、元表、循环及非有限数。重复子表按值展开，不保留别名。
- count 上限 65535，嵌套表深度上限 48，值/键节点检查上限 100000。编码不执行 metamethod、不构造 Lua 业务对象；lua_checkstack 可能扩展 Lua 栈。
- 这是严格纯数据入口，始终拒绝ByteBuf；进程内业务MQ显式使用ws_payload_encode_ex(...,true,...)。

### 实现状态

internal

### 适用语言/范围

C

### 参数

#### L

##### 名称

L

##### 类型

lua_State *

##### 必填

true

##### 行为与约束

由当前 owner 线程访问的 Lua state/线程。涉及 Lua 分配或抛错的调用必须处于 lua_pcall、lua_resume 等受保护边界内。

#### first

##### 名称

first

##### 类型

int

##### 必填

true

##### 行为与约束

第一个待编码参数的有效 Lua 栈索引，可为相对索引；随后 count 个连续值必须存在。

#### count

##### 名称

count

##### 类型

int

##### 必填

true

##### 行为与约束

参数数量，0..65535；包含 nil 参数。

#### limit

##### 名称

limit

##### 类型

size_t

##### 必填

true

##### 行为与约束

正数编码后 size 上限（字节），不等于整个 Lua 对象图或 native capacity 的严格总内存上限。

#### out

##### 名称

out

##### 类型

WsPayload *

##### 必填

true

##### 行为与约束

空/已 clear 的输出结构；函数开始会清零它，不能覆盖尚拥有 data 的旧结构。

#### error

##### 名称

error

##### 类型

char *

##### 必填

true

##### 行为与约束

失败诊断缓冲。

#### error_cap

##### 名称

error_cap

##### 类型

size_t

##### 必填

true

##### 行为与约束

诊断缓冲容量。

### 返回值

#### ok

##### 名称

ok

##### 类型

int

##### 行为与约束

1 成功，out 拥有编码结果；0 失败并写 BAD_PAYLOAD 诊断，失败输出清空或保持零结构。

### 失败方式

#### BAD_PAYLOAD

##### 错误码/代码

BAD_PAYLOAD

##### 行为与约束

类型/键/深度/节点/参数数/大小/栈/原生内存不符合要求。

### 限制与注意

- 无环不等于业务 schema 已验证；数据意义由协议双方约定。
- 编码可在不同 Lua state 间传值，但当前数值布局/字节序与构建相关，勿当作未经定义的公网 codec。

### 具体示例

#### 编码参数并保证释放

##### 标题

编码参数并保证释放

##### 适用语言/范围

c

##### 错误码/代码

```c
/* inside a Lua C function, arguments already occupy the stack */
WsPayload payload = {0};
char error[256];
if (!ws_payload_encode(L, 1, lua_gettop(L), 65536, &payload, error, sizeof error))
    return luaL_error(L, "%s", error);
/* deliver or copy payload, then: */
ws_payload_clear(&payload);
return 0;
```

### 实现来源

src/message/codec.c

### 源码溯源

- `src/message/codec.c`；SHA-256 `c5bd9da83bef26ba8bd9f7b55c13ca9e7b40eae88b12bd5fea15876f6cb1c7fc`；[实现归属](http://127.0.0.1:8770/p/ws/?node=codec)。


