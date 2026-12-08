# 框架内部 C 接口：Codec / ByteBuf扩展

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws_payload_encode_ex` — 显式选择进程内ByteBuf扩展编码。（internal）
- `ws_payload_charge` — 计算MQ/max_payload的逻辑计费。（internal）
- `ws_payload_clone` — 复制wire并retain不可变ByteBuf sidecar。（internal）

---

## ws_payload_encode_ex

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-ws-payload-encode-ex`。

### 名称

ws_payload_encode_ex

### 完整签名

int ws_payload_encode_ex(lua_State *L,int first,int count,bool allow_buffers,size_t limit,WsPayload *out,char *error,size_t error_cap);

### 分类

Codec / ByteBuf扩展

### 用途

显式选择进程内ByteBuf扩展编码。

### 行为与约束

- allow_buffers=false与纯数据入口一致；true时ByteBuf转为不可变sidecar pin，table内ByteBuf也允许。失败清理已建pin，out仍由调用方负责clear；不执行业务metamethod。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/message/codec.h

### 参数

#### L

##### 名称

L

##### 类型

lua_State *

##### 必填

true

##### 行为与约束

受保护的当前Lua栈。

#### first

##### 名称

first

##### 类型

int

##### 必填

true

##### 行为与约束

首参数栈索引。

#### count

##### 名称

count

##### 类型

int

##### 必填

true

##### 行为与约束

0..65535个连续参数，保留nil。

#### allow_buffers

##### 名称

allow_buffers

##### 类型

bool

##### 必填

true

##### 行为与约束

仅当前进程MQ使用true，IPC必须false。

#### limit

##### 名称

limit

##### 类型

size_t

##### 必填

true

##### 行为与约束

正数总计费上限，wire+sidecar描述符+可读逻辑bytes。

#### out

##### 名称

out

##### 类型

WsPayload *

##### 必填

true

##### 行为与约束

空/clear输出，成功拥有全部字节和pin。

#### error

##### 名称

error

##### 类型

char *

##### 必填

true

##### 行为与约束

有界错误输出。

#### error_cap

##### 名称

error_cap

##### 类型

size_t

##### 必填

true

##### 行为与约束

错误缓冲区容量，字节。

### 返回值

#### ok

##### 名称

ok

##### 类型

int

##### 行为与约束

1成功/0失败，失败out可安全clear。

### 失败方式

#### BAD_PAYLOAD / allocation failure

##### 错误码/代码

BAD_PAYLOAD / allocation failure

##### 行为与约束

保留纯数据类型/深度/节点/预算检查；原生OOM失败返回0，Lua栈扩容仍须保护边界。

### 限制与注意

- 不是网络wire协议，ByteBuf sidecar不得跨进程/持久化。

### 具体示例

#### 内部C调用

##### 标题

内部C调用

##### 适用语言/范围

c

##### 错误码/代码

```c
WsPayload p={0};char error[256];
int ok=ws_payload_encode_ex(L,1,lua_gettop(L),true,65536,&p,error,sizeof error);
/* 只在本进程内转交/clone；所有路径最后clear。 */
ws_payload_clear(&p);
```

### 源码溯源

- `src/message/codec.h`；SHA-256 `dbec77e8082e48ed4f4b178dbf4d40a304b3dc4c567e18ba8a76cd86604dc1c6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=codec)。


---

## ws_payload_charge

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-ws-payload-charge`。

### 名称

ws_payload_charge

### 完整签名

size_t ws_payload_charge(const WsPayload *payload);

### 分类

Codec / ByteBuf扩展

### 用途

计算MQ/max_payload的逻辑计费。

### 行为与约束

- 返回wire size+pin pointer描述符+所有可读逻辑字节；溢出饱和SIZE_MAX，不分配。与pool实际保留backing字节不同。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/message/codec.h

### 参数

#### payload

##### 名称

payload

##### 类型

const WsPayload *

##### 必填

true

##### 行为与约束

借用完整有效payload。

### 返回值

#### bytes

##### 名称

bytes

##### 类型

size_t

##### 行为与约束

计费字节，溢出SIZE_MAX。

### 失败方式

#### BAD_PAYLOAD / allocation failure

##### 错误码/代码

BAD_PAYLOAD / allocation failure

##### 行为与约束

保留纯数据类型/深度/节点/预算检查；原生OOM失败返回0，Lua栈扩容仍须保护边界。

### 限制与注意

- 不是网络wire协议，ByteBuf sidecar不得跨进程/持久化。

### 具体示例

#### 内部C调用

##### 标题

内部C调用

##### 适用语言/范围

c

##### 错误码/代码

```c
size_t charged=ws_payload_charge(&payload);
if(charged>queue_limit){ /* reject and clear owned payload */ }
```

### 源码溯源

- `src/message/codec.h`；SHA-256 `dbec77e8082e48ed4f4b178dbf4d40a304b3dc4c567e18ba8a76cd86604dc1c6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=codec)。


---

## ws_payload_clone

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-ws-payload-clone`。

### 名称

ws_payload_clone

### 完整签名

int ws_payload_clone(WsPayload *out,const WsPayload *input);

### 分类

Codec / ByteBuf扩展

### 用途

复制wire并retain不可变ByteBuf sidecar。

### 行为与约束

- 不调用Lua；wire和数组独立分配，pin只增加引用。out必须空且不可与input别名；成功独立clear两方，原生分配失败返回0，不能用结构赋值代替。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/message/codec.h

### 参数

#### out

##### 名称

out

##### 类型

WsPayload *

##### 必填

true

##### 行为与约束

空输出，成功拥有独立引用。

#### input

##### 名称

input

##### 类型

const WsPayload *

##### 必填

true

##### 行为与约束

借用完整有效输入，不消耗。

### 返回值

#### ok

##### 名称

ok

##### 类型

int

##### 行为与约束

1成功，0原生分配/大小失败。

### 失败方式

#### BAD_PAYLOAD / allocation failure

##### 错误码/代码

BAD_PAYLOAD / allocation failure

##### 行为与约束

保留纯数据类型/深度/节点/预算检查；原生OOM失败返回0，Lua栈扩容仍须保护边界。

### 限制与注意

- 不是网络wire协议，ByteBuf sidecar不得跨进程/持久化。

### 具体示例

#### 内部C调用

##### 标题

内部C调用

##### 适用语言/范围

c

##### 错误码/代码

```c
WsPayload copy={0};
if(ws_payload_clone(&copy,&input)){ /* deliver copy */ }
ws_payload_clear(&copy);
```

### 源码溯源

- `src/message/codec.h`；SHA-256 `dbec77e8082e48ed4f4b178dbf4d40a304b3dc4c567e18ba8a76cd86604dc1c6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=codec)。


