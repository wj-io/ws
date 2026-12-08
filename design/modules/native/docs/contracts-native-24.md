# 框架内部 C 接口：ByteBuf C核心

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws_buf_pin_copy` — 复制immutable pin的指定范围到调用者缓冲区，不推进来源reader或发送游标；仅成功后累计copied_bytes。不分配、无Lua或所有权转移。（implemented）
- `ws_buf_owner` — 获取ByteBuf的借用owner身份；不增加引用、不分配、不调用Lua。（implemented）
- `ws_buf_owner_pool` — 获取owner的借用池身份，用于宿主池统计和共享池校验；不增加引用、不分配。（implemented）

---

## ws_buf_pin_copy

实现状态：**implemented**；契约来源：`docs/api/data/native.json`，条目 `c-ws-buf-pin-copy`。

### 名称

ws_buf_pin_copy

### 完整签名

int ws_buf_pin_copy(const WsBufPin *pin, size_t offset, void *destination, size_t size, char *error, size_t capacity)

### 分类

ByteBuf C核心

### 用途

复制immutable pin的指定范围到调用者缓冲区，不推进来源reader或发送游标；仅成功后累计copied_bytes。不分配、无Lua或所有权转移。

### 行为与约束

- 复制immutable pin的指定范围到调用者缓冲区，不推进来源reader或发送游标；仅成功后累计copied_bytes。不分配、无Lua或所有权转移。
- 动态库调用者先校验并取得WsIoApiV1，通过表中的同名函数调用；直接符号只用于可选静态核心。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/src/bytebuf.c

### 参数

#### pin

##### 名称

pin

##### 类型

const WsBufPin *

##### 必填

true

##### 行为与约束

调用者保留引用的不可变pin。

#### offset

##### 名称

offset

##### 类型

size_t

##### 必填

true

##### 行为与约束

0-based起始字节，必须在pin范围内。

#### destination

##### 名称

destination

##### 类型

void *

##### 必填

true

##### 行为与约束

至少size字节的可写存储；size=0允许NULL。

#### size

##### 名称

size

##### 类型

size_t

##### 必填

true

##### 行为与约束

复制字节数，offset+size不得超过pin大小。

#### error

##### 名称

error

##### 类型

char *

##### 必填

true

##### 行为与约束

失败错误缓冲区；capacity=0允许NULL。

#### capacity

##### 名称

capacity

##### 类型

size_t

##### 必填

true

##### 行为与约束

error容量，含终止NUL，单位字节。

### 返回值

#### result

##### 名称

result

##### 类型

int

##### 行为与约束

成功返回1，失败返回0并写错误文本；范围错误时不写目标。

### 失败方式

#### BUF_BOUNDS

##### 错误码/代码

BUF_BOUNDS

##### 行为与约束

pin无效、范围溢出或目标无效；返回0。

### 限制与注意

- 借用指针仅在源对象及所属provider存活期间有效；不得跨provider释放或混用。
- 不可变pin可跨线程保留/释放；ByteBuf视图仍由owner线程操作。
- 动态库调用须经已校验的WsIoApiV1同名表项；直接ws_buf/ws_net/ws_reactor符号仅供可选静态核心链接。对象必须交由创建它们的provider释放，provider驻留至所有引用/回调结束。

### 具体示例

#### 已取得并校验api后的C调用

##### 标题

已取得并校验api后的C调用

##### 适用语言/范围

c

##### 错误码/代码

```c
char bytes[8], error[256];
if (!api->ws_buf_pin_copy(pin, 0, bytes, sizeof bytes, error, sizeof error)) { /* handle error */ }
```

### 源码溯源

- `clib/wsio/src/bytebuf.c`；SHA-256 `92ec391a9c6607a283b51d2963ea2cf218f8db90c9b1296c6522d1621e89b7ce`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_buf_owner

实现状态：**implemented**；契约来源：`docs/api/data/native.json`，条目 `c-ws-buf-owner`。

### 名称

ws_buf_owner

### 完整签名

WsBufOwner *ws_buf_owner(const WsByteBuf *buffer)

### 分类

ByteBuf C核心

### 用途

获取ByteBuf的借用owner身份；不增加引用、不分配、不调用Lua。

### 行为与约束

- 获取ByteBuf的借用owner身份；不增加引用、不分配、不调用Lua。
- 动态库调用者先校验并取得WsIoApiV1，通过表中的同名函数调用；直接符号只用于可选静态核心。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/src/bytebuf.c

### 参数

#### buffer

##### 名称

buffer

##### 类型

const WsByteBuf *

##### 必填

true

##### 行为与约束

调用者持有引用的buffer；NULL允许。

### 返回值

#### result

##### 名称

result

##### 类型

WsBufOwner *

##### 行为与约束

有效buffer返回借用owner；NULL输入返回NULL。

### 失败方式



### 限制与注意

- 借用指针仅在源对象及所属provider存活期间有效；不得跨provider释放或混用。
- 不可变pin可跨线程保留/释放；ByteBuf视图仍由owner线程操作。
- 动态库调用须经已校验的WsIoApiV1同名表项；直接ws_buf/ws_net/ws_reactor符号仅供可选静态核心链接。对象必须交由创建它们的provider释放，provider驻留至所有引用/回调结束。

### 具体示例

#### 已取得并校验api后的C调用

##### 标题

已取得并校验api后的C调用

##### 适用语言/范围

c

##### 错误码/代码

```c
WsBufOwner *owner = api->ws_buf_owner(buffer);
```

### 源码溯源

- `clib/wsio/src/bytebuf.c`；SHA-256 `92ec391a9c6607a283b51d2963ea2cf218f8db90c9b1296c6522d1621e89b7ce`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_buf_owner_pool

实现状态：**implemented**；契约来源：`docs/api/data/native.json`，条目 `c-ws-buf-owner-pool`。

### 名称

ws_buf_owner_pool

### 完整签名

WsBufPool *ws_buf_owner_pool(const WsBufOwner *owner)

### 分类

ByteBuf C核心

### 用途

获取owner的借用池身份，用于宿主池统计和共享池校验；不增加引用、不分配。

### 行为与约束

- 获取owner的借用池身份，用于宿主池统计和共享池校验；不增加引用、不分配。
- 动态库调用者先校验并取得WsIoApiV1，通过表中的同名函数调用；直接符号只用于可选静态核心。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/src/bytebuf.c

### 参数

#### owner

##### 名称

owner

##### 类型

const WsBufOwner *

##### 必填

true

##### 行为与约束

调用者持有引用的owner；NULL允许。

### 返回值

#### result

##### 名称

result

##### 类型

WsBufPool *

##### 行为与约束

有效owner返回借用pool；NULL输入返回NULL。

### 失败方式



### 限制与注意

- 借用指针仅在源对象及所属provider存活期间有效；不得跨provider释放或混用。
- 不可变pin可跨线程保留/释放；ByteBuf视图仍由owner线程操作。
- 动态库调用须经已校验的WsIoApiV1同名表项；直接ws_buf/ws_net/ws_reactor符号仅供可选静态核心链接。对象必须交由创建它们的provider释放，provider驻留至所有引用/回调结束。

### 具体示例

#### 已取得并校验api后的C调用

##### 标题

已取得并校验api后的C调用

##### 适用语言/范围

c

##### 错误码/代码

```c
WsBufPool *pool = api->ws_buf_owner_pool(owner);
```

### 源码溯源

- `clib/wsio/src/bytebuf.c`；SHA-256 `92ec391a9c6607a283b51d2963ea2cf218f8db90c9b1296c6522d1621e89b7ce`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


