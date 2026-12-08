# 可选 HTTP MQ 适配器：启动与路由配置

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws.http_server` — 可选：在独立VM内包装ws.http并经固定MQ路由派发请求。（implemented）

---

## ws.http_server

实现状态：**implemented**；契约来源：`docs/api/data/http_server.json`，条目 `http-server-load`。

### 名称

ws.http_server

### 完整签名

module.load("ws.http_server", {instance_mode="multiple", args=options}): string

### 分类

启动与路由配置

### 用途

可选：在独立VM内包装ws.http并经固定MQ路由派发请求。

### 行为与约束

- 这是可选部署方式。一般业务直接require("ws.http")并在本VM listen(handler)；只有需要MQ/VM隔离时，在managed任务module.load("ws.http_server")。适配器内部仅配置路由/RPC预算/owner，监听与协议全部复用ws.http。module.load等待READY，返回精确具名实例。
- 这是通用 HTTP 传输组件，不是 ws.admin 入口。真实内置代码从固定系统 catalog 来源加载，业务同名文件不能获得系统身份；HTTP server 自身没有管理角色。路由在启动时一次性校验并固定，不提供 RPC 修改路由、代发任意命令或伪造 HTTP 请求的入口；唯一 RPC 是 status。
- 每个已完整接收的请求按 method/path 匹配 routes，选择 path 最长的一项，等长时保留配置中先出现者；prefix 匹配目录段边界，/api 不会匹配 /apix，末尾为 / 的前缀按原样匹配。method 区分大小写，* 匹配全部；HEAD 不会自动复用 GET 路由，需配置 HEAD 或 *。
- 无匹配路由返回 404。选中路由后调用 module.call_timeout(request_timeout_ms, target, "lua", command, request)，由处理器返回完整响应。RPC TIMEOUT 返回 504，已开始的处理器仍可能完成副作用，不取消、回滚或自动重试；背压返回 503，其它目标调用错误返回 502。
- 每个连接顺序处理请求，支持 keep-alive 和有界顺序流水，不并行派发同一连接的后续请求。超过 max_clients 的新连接立即关闭；每连接完成 max_requests 后关闭。统计开关维持默认关闭，clients/requests 是本 HTTP 实例的基本计数，不开启全进程性能统计。
- 监听成功后通过 ws.log 的日志名 http_server 写 INFO，message="http_server listening"，host/port 为实际绑定地址，port=0 时记录系统分配的端口。日志遵守现有等级、屏蔽和输出配置；绑定失败不写成功日志。停止实例通过 module.stop，框架关闭其监听器/连接并撤销所属等待，停止接纳不表示所有已转交业务副作用已撤销。
- module.load("http_server",options)是该真实系统catalog项的短别名，先归一为ws.http_server再执行同一可信来源/固定multiple模式检查，返回ws.http_server#id；别名/全名共享定义与编号空间，无id仍每次新建实例。基础ws.http仍通过require使用，不是可load短别名。

### 实现状态

implemented

### 适用语言/范围

WS

### 实现来源

modules/ws/http_server/main.ws

### 参数

#### options

##### 名称

options

##### 类型

table|nil

##### 必填

false

##### 默认值

{}

##### 行为与约束

传给 module.load 的 args。未知配置字段、错误类型或越界值使初始化失败；配置与路由仅在启动时生效。

#### options.host

##### 名称

options.host

##### 类型

string|nil

##### 必填

false

##### 默认值

127.0.0.1

##### 行为与约束

1..255 字节的数字 IPv4/IPv6 地址，实际有效性由 ws.net 校验；不执行 DNS。通用 server 不附带鉴权或 Host 白名单。

#### options.port

##### 名称

options.port

##### 类型

integer|nil

##### 必填

false

##### 默认值

8080

##### 行为与约束

TCP 监听端口，0..65535；0 由操作系统分配，通过 status 查询实际端口。

#### options.backlog

##### 名称

options.backlog

##### 类型

integer|nil

##### 必填

false

##### 默认值

128

##### 行为与约束

传给 TCP listener 的待接受连接队列上限，1..4096，操作系统可进一步约束。

#### options.routes

##### 名称

options.routes

##### 类型

table[]|nil

##### 必填

false

##### 默认值

[]

##### 行为与约束

稠密数组，0..128 项；空数组所有合法 HTTP 请求返回 404。路由不可在运行中修改。

#### options.routes[].method

##### 名称

options.routes[].method

##### 类型

string|nil

##### 必填

false

##### 默认值

*

##### 行为与约束

合法 HTTP token 或 *；按原始 method 大小写匹配，* 匹配任意 method。

#### options.routes[].path

##### 名称

options.routes[].path

##### 类型

string

##### 必填

true

##### 行为与约束

1..8192 字节，必须以 / 开头，不含空白/控制字节、?、#。匹配原始 path，不执行百分号解码、路径规范化或查询参数解析。

#### options.routes[].prefix

##### 名称

options.routes[].prefix

##### 类型

boolean|nil

##### 必填

false

##### 默认值

false

##### 行为与约束

false 为精确 path；true 接受相同 path 或符合目录段边界的前缀路径。/ 配合 true 可覆盖所有普通绝对路径。

#### options.routes[].target

##### 名称

options.routes[].target

##### 类型

string

##### 必填

true

##### 行为与约束

1..255 字节的目标 module 导航名称，直接沿用 module.call_timeout 的实例/组选择规则；显式 #id 可定位特定实例。该字段只来自启动配置，不取自客户端请求。

#### options.routes[].command

##### 名称

options.routes[].command

##### 类型

string|nil

##### 必填

false

##### 默认值

http_request

##### 行为与约束

1..255 字节，交给目标 lua 协议 dispatch 的固定命令名。外部 HTTP 客户端不能自行指定 MQ 命令。

#### options.owner

##### 名称

options.owner

##### 类型

table|nil

##### 必填

false

##### 默认值

nil

##### 行为与约束

可选生命周期跟随对象 {name,incarnation}，不授权管理能力。init 绑定前后必须确认 owner 仍为同世代 STARTING/READY；绑定前以最多1000ms总预算、单次最多100ms的status RPC检查其他READY适配器，仅停止属于同名旧owner世代且适配器自身世代未变化的监听，为owner重启后的同端口重载释放资源。不同owner、同owner同世代或无owner的监听不停止；无法确认交接时明确初始化失败。另保留约每1000ms一次的managed子任务轮询，无后继时目标失效也会关闭监听并停止自身。省略时独立运行，直到显式stop/进程退出。

#### options.owner.name

##### 名称

options.owner.name

##### 类型

string

##### 必填

true

##### 行为与约束

仅设置 owner 时必需，1..255 字节的精确实例名。

#### options.owner.incarnation

##### 名称

options.owner.incarnation

##### 类型

integer

##### 必填

true

##### 行为与约束

仅设置 owner 时必需，正整数；与 module.status(name).incarnation 绑定。owner重启后，新init应传入新世代，新适配器在绑定前清理同名旧owner世代的监听，不继承旧连接或HTTP状态。

#### options.max_clients

##### 名称

options.max_clients

##### 类型

integer|nil

##### 必填

false

##### 默认值

32

##### 行为与约束

并行连接上限，1..64；满额时关闭新连接，不排无限用户态队列。

#### options.max_header_bytes

##### 名称

options.max_header_bytes

##### 类型

integer|nil

##### 必填

false

##### 默认值

32768

##### 行为与约束

1024..65536 字节；限制请求行+头块（含 CRLF）及完整响应头块（含服务端生成的 framing 字段）。

#### options.max_headers

##### 名称

options.max_headers

##### 类型

integer|nil

##### 必填

false

##### 默认值

100

##### 行为与约束

1..512；请求 header field 行数及处理器提供的响应 header 条数上限，不含请求行与服务端自行生成的响应 framing 字段。

#### options.max_line_bytes

##### 名称

options.max_line_bytes

##### 类型

integer|nil

##### 必填

false

##### 默认值

8192

##### 行为与约束

64..32768 字节；单条请求行、header/trailer 或 chunk-size/extension 行长度上限，不含该行 CRLF，仍受各总额度限制。

#### options.max_body_bytes

##### 名称

options.max_body_bytes

##### 类型

integer|nil

##### 必填

false

##### 默认值

1048576

##### 行为与约束

0..1048576 字节；解码后的完整请求体上限，Content-Length 和 chunked 均适用。0 只接受空 body。

#### options.max_response_bytes

##### 名称

options.max_response_bytes

##### 类型

integer|nil

##### 必填

false

##### 默认值

1048576

##### 行为与约束

0..1048576 字节；处理器完整 body 的字符串字节数或 ByteBuf readable_bytes 上限。即使 HEAD/204/205/304 最终不写 body，仍验证传入 body 的类型和长度。

#### options.max_trailer_bytes

##### 名称

options.max_trailer_bytes

##### 类型

integer|nil

##### 必填

false

##### 默认值

8192

##### 行为与约束

0..32768 字节；chunked trailer 非空行累计长度，含各行 CRLF，不含最终空行。

#### options.max_trailers

##### 名称

options.max_trailers

##### 类型

integer|nil

##### 必填

false

##### 默认值

32

##### 行为与约束

0..128；chunked trailer field 行数上限。

#### options.max_chunk_metadata_bytes

##### 名称

options.max_chunk_metadata_bytes

##### 类型

integer|nil

##### 必填

false

##### 默认值

65536

##### 行为与约束

1024..1048576 字节；所有 chunk-size/extension 行累计长度，含各行 CRLF，避免大量极小 chunk 无限消耗元数据预算。body 和 trailer 分别使用独立额度。

#### options.idle_timeout_ms

##### 名称

options.idle_timeout_ms

##### 类型

integer|nil

##### 必填

false

##### 默认值

30000

##### 行为与约束

1..3600000 毫秒；没有已缓冲请求字节时等待下一次输入的上限。空闲超时直接关闭，未开始的新请求不返回 408。

#### options.header_timeout_ms

##### 名称

options.header_timeout_ms

##### 类型

integer|nil

##### 必填

false

##### 默认值

10000

##### 行为与约束

1..3600000 毫秒；开始读已到达请求后的整个请求行/头块总期限，分片输入不重置该期限。

#### options.body_timeout_ms

##### 名称

options.body_timeout_ms

##### 类型

integer|nil

##### 必填

false

##### 默认值

30000

##### 行为与约束

1..3600000 毫秒；整个请求体（含 chunk 元数据/trailers）的总读取期限。

#### options.request_timeout_ms

##### 名称

options.request_timeout_ms

##### 类型

integer|nil

##### 必填

false

##### 默认值

5000

##### 行为与约束

1..3600000 毫秒；单次路由 module.call_timeout 的等待期限，不是整个 HTTP 连接期限，也不取消已开始的处理器。

#### options.write_timeout_ms

##### 名称

options.write_timeout_ms

##### 类型

integer|nil

##### 必填

false

##### 默认值

5000

##### 行为与约束

1..60000 毫秒；响应头和 body 合用的总写入期限；100 Continue 使用独立一次写入期限。写失败可能已经发送前缀，不自动重发。

#### options.max_requests

##### 名称

options.max_requests

##### 类型

integer|nil

##### 必填

false

##### 默认值

100

##### 行为与约束

1..10000；每个连接最多处理的请求次数，达到上限的响应带 Connection: close。

### 返回值

#### instance_name

##### 名称

instance_name

##### 类型

string

##### 行为与约束

module.load 返回实际 READY 的精确 HTTP 实例名；多例自动/指定编号和失败行为沿用 ws.module。

### 失败方式

#### configuration / module.load error

##### 错误码/代码

configuration / module.load error

##### 行为与约束

未知字段、非稠密routes、配置/路由/owner类型或范围错误、端口绑定失败、任务/内存/网络额度失败使init/load失败。HTTP_OWNER_STALE表示owner已失效；HTTP_OWNER_HANDOFF_TIMEOUT/FAILED/CHANGED表示有界交接超时、查询失败或候选世代改变，均明确初始化失败，不返回假READY。已精确停止的旧世代监听不会因后续失败而自动恢复；沿用框架错误边界。

#### MODULE_STOPPING / CLOSED / NET_*

##### 错误码/代码

MODULE_STOPPING / CLOSED / NET_*

##### 行为与约束

实例停止或网络失败会关闭相关 listener/session；已有 socket 写入不承诺无部分字节。

### 限制与注意

- 数字地址、TCP、内存/队列/任务配额仍由 ws.net/ws.module 限制。请求 body 与普通 table 经 MQ 复制；响应 ByteBuf 可以共享底层块，详见响应契约。
- 通用 HTTP server 不实现用户鉴权、CSRF/CORS 策略、Host 白名单、TLS、DNS 或文件系统路由；高权限处理器必须自行验证权限和真实 RPC 调用者。

### 具体示例

#### WS 业务 module：将 HTTP 路由给本实例处理

##### 标题

WS 业务 module：将 HTTP 路由给本实例处理

##### 适用语言/范围

ws

##### 错误码/代码

```ws
local module = require("ws.module")
return {
 init=function()
   local server = module.load("ws.http_server", {instance_mode="multiple", args={
     host="127.0.0.1", port=8080,
     routes={{method="*", path="/", prefix=true, target=module.self(), command="http_request"}}
   }})
   print(module.call(server, "lua", "status"))
 end,
 dispatch=function(command: string, request: any): table
   assert(command == "http_request")
   return {status=200, headers={["content-type"]="text/plain; charset=utf-8"}, body="hello WS\n"}
 end
}
-- 放入已声明 package.wd 的业务 module，显式 ws build 后由运行配置启动。
```

### 源码溯源

- `modules/ws/http_server/main.ws`；SHA-256 `31e27681281dc57eacca82572a5d1c9f1b051099e5c395ef27bdd1d709004c41`；[实现归属](http://127.0.0.1:8770/p/ws/?node=http_server)。


