# 当前 VM HTTP 基础组件：监听与连接

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `http.listen` — 在当前 module VM 创建独立 HTTP listener，并直接调用可 yield 的处理器。（implemented）

---

## http.listen

实现状态：**implemented**；契约来源：`docs/api/data/http.json`，条目 `http-listen`。

### 名称

http.listen

### 完整签名

http.listen(options: Http.Options | nil, handler: function(Http.Request): Http.Response): Http.Server

### 分类

监听与连接

### 用途

在当前 module VM 创建独立 HTTP listener，并直接调用可 yield 的处理器。

### 行为与约束

- 先 require("ws.http")，再在启动任务/消息处理器/managed 子任务内调用 http.listen(options, handler)。require 本身不监听、不 yield；listen 绑定数字 TCP 地址并创建 accept 子任务后返回 VM 本地 Server 对象，不创建具名 module、MQ 或新 VM。同一 VM 可以有多个独立 listener，关闭其中一个不会停止业务 module 或其它 listener。
- handler(request) 在同一 VM 的 managed 连接任务中直接函数调用，可以 yield。它能正常使用所属业务 module 的私有函数/状态和受控 require；不通过序列化复制 request，也不需要为本 VM 回调设置 module.caller 授权。基础组件不提供 CPU 指令预算或强制 callback 期限；handler 必须给下游 RPC、网络等操作设置适当预算。
- 每个连接顺序处理请求，支持 keep-alive 和有界顺序流水。超过 max_clients 的新连接立即关闭；每连接完成 max_requests 后关闭。handler 错误/非法响应返回500并关闭该连接，其它连接与业务 VM 不因此主动停止。
- 默认保持全进程性能统计关闭；clients/requests 是每个 listener 的基本计数。监听成功写日志名 http 的 INFO，message="http listening"，host/port 为实际地址；port=0时可从 server:status() 获取系统分配端口。
- 需要独立 VM、MQ 路由或生命周期 owner 时，可选加载 ws.http_server 薄适配 module；基础组件本身不强制这种部署。

### 实现状态

implemented

### 适用语言/范围

WS

### 实现来源

lualib/http/http.ws

### 参数

#### options

##### 名称

options

##### 类型

Http.Options|nil

##### 必填

false

##### 默认值

{}

##### 行为与约束

当前VM内listener配置；未知字段、错误类型和越界值抛错误。无需routes、owner或MQ配置。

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

#### handler

##### 名称

handler

##### 类型

function(Http.Request): Http.Response

##### 必填

true

##### 行为与约束

同VM直接回调，每连接依序调用，可使用managed yield；返回完整响应表，不能依赖基础HTTP强制取消其CPU或业务操作。

### 返回值

#### server

##### 名称

server

##### 类型

Http.Server

##### 行为与约束

当前VM本地对象，支持status()/close()；不可经MQ传输。每次listen有独立socket、计数和关闭状态。

### 失败方式

#### configuration / NET_* / BACKPRESSURE

##### 错误码/代码

configuration / NET_* / BACKPRESSURE

##### 行为与约束

未知配置、错误类型/范围、监听绑定、原生池或子任务配额失败时抛错误。已创建的监听资源在启动失败时关闭。

### 限制与注意

- 协议由本项目WS源码实现，底层继续使用ws.net的epoll/kqueue协程NIO，不修改Lua内核、不把HTTP协议编译为独立C库。
- 通用HTTP不附带鉴权、Host白名单、CSRF/CORS策略、TLS、DNS或文件路由；高权限管理端必须自行验证网络请求。
- 完整请求body是有界字符串；返回ByteBuf可共享底层块，不承诺TCP内核send完全无复制。

### 具体示例

#### 同VM基础HTTP listener

##### 标题

同VM基础HTTP listener

##### 适用语言/范围

ws

##### 错误码/代码

```ws
local http=require("ws.http")
local type H=require("ws.http")
local server:H.Server
return {init=function()
 server=http.listen({host="127.0.0.1",port=8080},function(request:H.Request):H.Response
   return {headers={["content-type"]="text/plain"},body="hello WS\n"}
 end)
 print(server:status().port)
end}
-- 放入已声明package.wd的业务module，显式构建后由运行配置启动。
```

### 源码溯源

- `lualib/http/http.ws`；SHA-256 `c022b849c4c9cbeb52ad09ede6de68d66c7d599f37b69c47b8dfe6a23636f8ba`；[实现归属](http://127.0.0.1:8770/p/ws/?node=http)。


