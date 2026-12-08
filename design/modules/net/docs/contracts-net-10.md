# TCP、UDP 与 reactor：内部C接口

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws_net_op_take_buffer` — 内部原生接口：ws_net_op_take_buffer（implemented）
- `ws_net_close_owner_reason` — 内部原生接口：ws_net_close_owner_reason（implemented）

---

## ws_net_op_take_buffer

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-net-op-take-buffer`。

### 名称

ws_net_op_take_buffer

### 完整签名

WsByteBuf * ws_net_op_take_buffer(WsNetOp *);

### 分类

内部C接口

### 用途

内部原生接口：ws_net_op_take_buffer

### 行为与约束

- 把成功ByteBuf结果引用转交给调用者，最多一次；未取走结果由op_release释放。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/net.h

### 参数

#### operation

##### 名称

operation

##### 类型

WsNetOp *

##### 必填

true

##### 行为与约束

借用WsNetOp *参数；调用线程与所属reactor/owner一致，按完整签名提供。

### 返回值

#### result

##### 名称

result

##### 类型

WsByteBuf *

##### 行为与约束

把成功ByteBuf结果引用转交给调用者，最多一次；未取走结果由op_release释放。

### 失败方式

#### 原生返回状态

##### 错误码/代码

原生返回状态

##### 行为与约束

不调用业务Lua；检查逐项返回约定。ByteBuf同步操作通常1/0；net/reactor同步操作通常0/-1；指针失败NULL。错误写入有界error或WsNetError，调用方按所有权清理。

### 限制与注意

- 仅运行时/内部测试使用，不是WS业务可直接调用的函数；所有权与线程要求不能用类型声明替代。
- 动态库调用须经已校验的WsIoApiV1同名表项；直接函数调用样例用于可选libwsio.a静态C接入。WS宿主通过动态provider适配，不能跨provider释放对象。

### 具体示例

#### 内部C调用

##### 标题

内部C调用

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 在owner线程，先按参数表初始化这些变量；引用必须仍有效。 */
WsByteBuf * result = ws_net_op_take_buffer(operation);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/net.h`；SHA-256 `a8390b78325fdc887b3c7eb9e0cfe8d3670f370b72e09300ef0533978e3dd5a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_net_close_owner_reason

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-net-close-owner-reason`。

### 名称

ws_net_close_owner_reason

### 完整签名

void ws_net_close_owner_reason(WsNet *, uint64_t owner, const char *reason);

### 分类

内部C接口

### 用途

内部原生接口：ws_net_close_owner_reason

### 行为与约束

- 按非零module incarnation关闭socket并settle所属挂起操作，reason作为统一失败原因。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/net.h

### 参数

#### net

##### 名称

net

##### 类型

WsNet *

##### 必填

true

##### 行为与约束

借用WsNet *参数；调用线程与所属reactor/owner一致，按完整签名提供。

#### owner

##### 名称

owner

##### 类型

uint64_t

##### 必填

true

##### 行为与约束

非零module incarnation/原生owner；必须与句柄或buffer归属一致。

#### reason

##### 名称

reason

##### 类型

const char *

##### 必填

true

##### 行为与约束

取消所属owner操作时返回的稳定原因字符串；须保持操作完成前有效。

### 返回值



### 失败方式

#### 原生返回状态

##### 错误码/代码

原生返回状态

##### 行为与约束

不调用业务Lua；检查逐项返回约定。ByteBuf同步操作通常1/0；net/reactor同步操作通常0/-1；指针失败NULL。错误写入有界error或WsNetError，调用方按所有权清理。

### 限制与注意

- 仅运行时/内部测试使用，不是WS业务可直接调用的函数；所有权与线程要求不能用类型声明替代。
- 动态库调用须经已校验的WsIoApiV1同名表项；直接函数调用样例用于可选libwsio.a静态C接入。WS宿主通过动态provider适配，不能跨provider释放对象。

### 具体示例

#### 内部C调用

##### 标题

内部C调用

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 在owner线程，先按参数表初始化这些变量；引用必须仍有效。 */
ws_net_close_owner_reason(net, owner, reason);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/net.h`；SHA-256 `a8390b78325fdc887b3c7eb9e0cfe8d3670f370b72e09300ef0533978e3dd5a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


