# 当前 VM HTTP 基础组件：状态与生命周期

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `http.Server:status` — 同步查询当前listener的地址、计数、限额与关闭状态。（implemented）
- `http.Server:close` — 幂等关闭一个listener及其全部连接socket，不停止所在module。（implemented）

---

## http.Server:status

实现状态：**implemented**；契约来源：`docs/api/data/http.json`，条目 `http-status`。

### 名称

http.Server:status

### 完整签名

server:status(): Http.Status

### 分类

状态与生命周期

### 用途

同步查询当前listener的地址、计数、限额与关闭状态。

### 行为与约束

- 当前VM直接方法调用，不yield，不跨MQ，不开启性能统计。返回独立状态table，修改它不改变listener。
- clients计数活跃连接任务；close后在其它业务操作中yield的handler可能尚未返回，所以closed=true时clients仍可能大于0。requests是本listener完整合法请求数，重建listener重新计数。

### 实现状态

implemented

### 适用语言/范围

WS

### 实现来源

lualib/http/http.ws

### 参数

#### server

##### 名称

server

##### 类型

Http.Server

##### 必填

true

##### 行为与约束

本VM中由http.listen返回的对象。

### 返回值

#### status.host

##### 名称

status.host

##### 类型

string

##### 行为与约束

配置的监听数字 IP。

#### status.port

##### 名称

status.port

##### 类型

integer

##### 行为与约束

实际绑定端口，1..65535；配置为 0 时返回 OS 分配值。

#### status.clients

##### 名称

status.clients

##### 类型

integer

##### 行为与约束

尚未结束的连接任务数；上限max_clients，close后可能等待handler自行结束。

#### status.requests

##### 名称

status.requests

##### 类型

integer

##### 行为与约束

本实例已完整读入的合法 HTTP 请求累计数，包括最终 404/handler 失败请求；重启归零，不代表成功响应数。

#### status.max_clients

##### 名称

status.max_clients

##### 类型

integer

##### 行为与约束

配置的并行连接上限。

#### status.max_requests

##### 名称

status.max_requests

##### 类型

integer

##### 行为与约束

配置的每连接请求次数上限。

#### status.max_header_bytes

##### 名称

status.max_header_bytes

##### 类型

integer

##### 行为与约束

配置的请求/响应头块字节上限。

#### status.max_body_bytes

##### 名称

status.max_body_bytes

##### 类型

integer

##### 行为与约束

配置的完整请求体字节上限。

#### status.max_response_bytes

##### 名称

status.max_response_bytes

##### 类型

integer

##### 行为与约束

配置的完整响应 body 字节上限。

#### status.closed

##### 名称

status.closed

##### 类型

boolean

##### 行为与约束

listener是否已关闭；关闭不等于所有已开始handler副作用已排空。

### 失败方式



### 限制与注意

- Server对象及其函数不能跨VM/MQ序列化。

### 具体示例

#### 查询并关闭一个listener

##### 标题

查询并关闭一个listener

##### 适用语言/范围

ws

##### 错误码/代码

```ws
local info=server:status()
print(info.port,info.clients,info.closed)
server:close() -- 只关闭此server，不停止业务module。
```

### 源码溯源

- `lualib/http/http.ws`；SHA-256 `c022b849c4c9cbeb52ad09ede6de68d66c7d599f37b69c47b8dfe6a23636f8ba`；[实现归属](http://127.0.0.1:8770/p/ws/?node=http)。


---

## http.Server:close

实现状态：**implemented**；契约来源：`docs/api/data/http.json`，条目 `http-close`。

### 名称

http.Server:close

### 完整签名

server:close(): boolean

### 分类

状态与生命周期

### 用途

幂等关闭一个listener及其全部连接socket，不停止所在module。

### 行为与约束

- 同步关闭本server的listener和已接受stream，不yield；阻塞在accept/read/write的managed任务被唤醒并退出，另一个listener不受影响。
- 不能强制取消handler在RPC、sleep或其它业务操作上的等待；它们可能稍后返回并继续副作用。close不表示业务事务回滚或handler全部排空；需要由应用设计自己的取消/排空协议。VM关闭仍由ws.net所有权自动释放原生socket。

### 实现状态

implemented

### 适用语言/范围

WS

### 实现来源

lualib/http/http.ws

### 参数

#### server

##### 名称

server

##### 类型

Http.Server

##### 必填

true

##### 行为与约束

本VM中由http.listen返回的对象。

### 返回值

#### closed

##### 名称

closed

##### 类型

boolean

##### 行为与约束

第一次关闭返回true，已经关闭返回false。

### 失败方式



### 限制与注意

- Server对象及其函数不能跨VM/MQ序列化。

### 具体示例

#### 查询并关闭一个listener

##### 标题

查询并关闭一个listener

##### 适用语言/范围

ws

##### 错误码/代码

```ws
local info=server:status()
print(info.port,info.clients,info.closed)
server:close() -- 只关闭此server，不停止业务module。
```

### 源码溯源

- `lualib/http/http.ws`；SHA-256 `c022b849c4c9cbeb52ad09ede6de68d66c7d599f37b69c47b8dfe6a23636f8ba`；[实现归属](http://127.0.0.1:8770/p/ws/?node=http)。


