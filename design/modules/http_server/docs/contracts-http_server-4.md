# 可选 HTTP MQ 适配器：状态与生命周期

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `http_server status` — 查询实际监听端口、基本计数和当前关键限额。（implemented）

---

## http_server status

实现状态：**implemented**；契约来源：`docs/api/data/http_server.json`，条目 `http-server-status`。

### 名称

http_server status

### 完整签名

module.call(instance_name, "lua", "status"): table

### 分类

状态与生命周期

### 用途

查询实际监听端口、基本计数和当前关键限额。

### 行为与约束

- HTTP server 唯一公开 RPC；直接通过 ws.module.call 访问精确 HTTP 实例。调用会 yield 等待 MQ 返回，状态为查询时的一份 table 快照，普通数据按 MQ 复制；不激活 CPU/内存采集。
- status 不允许更新 routes、注入 request 或代理任意 MQ 调用。停止/重启继续使用 ws.module.stop/restart 的现有生命周期，不提供独立 stop RPC。restart 只按框架规则作用于已停止/失败实例，不等同于保留状态的热更新。

### 实现状态

implemented

### 适用语言/范围

WS

### 实现来源

modules/ws/http_server/main.ws

### 参数

#### instance_name

##### 名称

instance_name

##### 类型

string

##### 必填

true

##### 行为与约束

module.load 返回的精确 HTTP 实例名，含多例编号。

#### protocol

##### 名称

protocol

##### 类型

string

##### 必填

true

##### 行为与约束

固定为 "lua"，表示通过 module.call 的 lua 协议调用适配器；其它值不会被当作 HTTP 命令。

#### command

##### 名称

command

##### 类型

string

##### 必填

true

##### 行为与约束

固定 status；其它命令抛 unknown HTTP command。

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

当前被接受且尚未关闭的连接数，0..max_clients。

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

#### status.route_count

##### 名称

status.route_count

##### 类型

integer

##### 行为与约束

固定路由项数，0..128。

#### status.owner

##### 名称

status.owner

##### 类型

table|nil

##### 行为与约束

可选生命周期 owner {name,incarnation} 的配置快照；未设置时 nil，不是管理授权。

#### status.closed

##### 名称

status.closed

##### 类型

boolean

##### 行为与约束

底层ws.http listener是否已关闭；其余生命周期仍使用module.status。

### 失败方式

#### module.call error

##### 错误码/代码

module.call error

##### 行为与约束

实例不存在/非可调用状态、队列背压、调用预算等沿用 ws.module.call；status 本身不接收客户端网络输入。

#### unknown HTTP command

##### 错误码/代码

unknown HTTP command

##### 行为与约束

向 HTTP server 发送非 status 的 RPC，拒绝且不代为执行其它命令。

### 限制与注意

- module.stop 只返回停止接纳语义；需要确认已完全停止时继续查询框架 module.status，不以 listener 关闭或某次 HTTP 断线冒充整个业务排空完成。

### 具体示例

#### WS 启动任务内查询动态端口并停止

##### 标题

WS 启动任务内查询动态端口并停止

##### 适用语言/范围

ws

##### 错误码/代码

```ws
local module=require("ws.module")
return {init=function()
 local name=module.load("ws.http_server",{instance_mode="multiple",args={port=0}})
 print(module.call(name,"lua","status"))
 module.stop(name)
end}
```

### 源码溯源

- `modules/ws/http_server/main.ws`；SHA-256 `31e27681281dc57eacca82572a5d1c9f1b051099e5c395ef27bdd1d709004c41`；[实现归属](http://127.0.0.1:8770/p/ws/?node=http_server)。


