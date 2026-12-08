# 可选 HTTP MQ 适配器：业务处理器契约

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `http_server request handler` — 通过固定路由把完整 HTTP 请求交给业务 module 的 lua 协议。（implemented）
- `http_server response` — 返回完整响应表，由 HTTP server 校验 framing 并发送。（implemented）

---

## http_server request handler

实现状态：**implemented**；契约来源：`docs/api/data/http_server.json`，条目 `http-server-request`。

### 名称

http_server request handler

### 完整签名

dispatch(command: string, request: HttpRequest): HttpResponse

### 分类

业务处理器契约

### 用途

通过固定路由把完整 HTTP 请求交给业务 module 的 lua 协议。

### 行为与约束

- HTTP server 完成语法、framing、请求体及 trailer 读取后，才构造请求并通过 module.call_timeout 发送。业务处理器运行于目标 module 自己的 VM/managed 协程，可以调用允许的 yield API；HTTP 连接对应协程在等待返回期间挂起，不阻塞其它连接。
- request 为普通 MQ 数据，字符串与 table 按框架规则复制；headers/trailers、body 不是跨 VM 的共享可写内存，处理器改动不会修改 HTTP server 的原请求。传入 request 不含 socket、stream、VM 指针或任何管理权限。
- path/query 仍是请求目标的原始文本，未做 URL decode、点段折叠、Unicode 归一化或业务 schema 校验。处理器自行解析与验证；不能把未验证 path 直接当文件系统路径。通用 Host 校验只验证语法与 HTTP/1.1 唯一性，不表示已匹配业务域名白名单。
- 网络请求身份与 MQ 身份不同：peer 是 TCP 对端地址，不授予管理权限。敏感处理器应使用 module.caller 的真实发送实例/世代校验授权 HTTP 实例，不能相信任意 MQ 参数中仿造的 peer、headers 或 request_id。

### 实现状态

implemented

### 适用语言/范围

WS

### 实现来源

modules/ws/http_server/main.ws

### 参数

#### command

##### 名称

command

##### 类型

string

##### 必填

true

##### 行为与约束

固定取自 routes[].command，默认 http_request。

#### request.method

##### 名称

request.method

##### 类型

string

##### 必填

true

##### 行为与约束

区分大小写的原始 HTTP token，如 GET/POST/HEAD；不自动转换大写。

#### request.target

##### 名称

request.target

##### 类型

string

##### 必填

true

##### 行为与约束

原始 request-target，普通请求为 /path?query；只对 OPTIONS 接受特殊 *。不接受 absolute-form 或 CONNECT。

#### request.path

##### 名称

request.path

##### 类型

string

##### 必填

true

##### 行为与约束

target 在首个 ? 之前的原始部分；路由只匹配此字段，不做百分号解码。

#### request.query

##### 名称

request.query

##### 类型

string

##### 必填

true

##### 行为与约束

首个 ? 后的原始文本，不含 ?；无查询时为空串，不解析成 key/value。

#### request.version

##### 名称

request.version

##### 类型

string

##### 必填

true

##### 行为与约束

HTTP/1.1 或 HTTP/1.0。

#### request.headers

##### 名称

request.headers

##### 类型

table<string,string>

##### 必填

true

##### 行为与约束

小写字段名映射；值去除首尾 SP/HTAB，普通重复字段用逗号空格合并，Cookie 用分号空格合并。Host/Content-Length/Transfer-Encoding/Expect 重复会在派发前拒绝。

#### request.header_values

##### 名称

request.header_values

##### 类型

table<string,string[]>

##### 必填

true

##### 行为与约束

小写字段名到原始各行已 trim 值的数组，可检查重复 Origin/Authorization 等敏感字段；保留字段值顺序，不含字段名原大小写。

#### request.trailers

##### 名称

request.trailers

##### 类型

table<string,string>

##### 必填

true

##### 行为与约束

chunked 末尾允许的 trailer 字段，小写名，重复用逗号空格合并；普通请求为空表。framing/routing/auth/cookie/content 相关危险 trailer 被拒绝。

#### request.body

##### 名称

request.body

##### 类型

string

##### 必填

true

##### 行为与约束

已按 Content-Length 或 chunked 解码拼成的完整原始 body，最多 max_body_bytes 字节；空 body 为 ""，不自动解压、JSON decode 或表单解析。

#### request.peer

##### 名称

request.peer

##### 类型

WsNetAddress

##### 必填

true

##### 行为与约束

TCP 对端地址表，含数字 IP host 和源端口 port；不是 X-Forwarded-For，也不自动信任代理头。

#### request.request_id

##### 名称

request.request_id

##### 类型

integer

##### 必填

true

##### 行为与约束

本 HTTP 实例每接收一个完整合法请求递增的序号，从 1 开始；跨连接共享，实例重启重新开始，不是全局 ID、认证令牌或去重凭证。

### 返回值

#### response

##### 名称

response

##### 类型

table

##### 行为与约束

包含 status/headers/body 的完整响应表，详见 http_server response；业务副作用是否完成取决于处理器自己的协议，HTTP 仅等待返回。

### 失败方式

#### 404

##### 错误码/代码

404

##### 行为与约束

请求合法但没有匹配路由；不调用业务处理器。

#### 502 / 503 / 504

##### 错误码/代码

502 / 503 / 504

##### 行为与约束

目标调用失败/背压/等待超时；超时后业务操作仍可能完成，不自动重试，也不据超时返回值宣布回滚。

### 限制与注意

- 请求完整缓冲后才派发，不提供 streaming request。headers 不解析认证、Cookie 或 CORS；授权由应用负责。

### 具体示例

#### 兼容 Lua 处理器片段：显式解析请求 JSON

##### 标题

兼容 Lua 处理器片段：显式解析请求 JSON

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local json=require("json")
return {dispatch=function(command, request)
 assert(command=="http_request")
 local ok, value=pcall(json.decode, request.body)
 if not ok then return {status=400,body="invalid JSON\n"} end
 -- value 仍需业务 schema 和权限校验；此例只原样编码返回。
 return {headers={["content-type"]="application/json; charset=utf-8"},body=json.encode(value)}
end}
```

### 源码溯源

- `modules/ws/http_server/main.ws`；SHA-256 `31e27681281dc57eacca82572a5d1c9f1b051099e5c395ef27bdd1d709004c41`；[实现归属](http://127.0.0.1:8770/p/ws/?node=http_server)。


---

## http_server response

实现状态：**implemented**；契约来源：`docs/api/data/http_server.json`，条目 `http-server-response`。

### 名称

http_server response

### 完整签名

{status?: integer, headers?: table<string,string>, body?: string | WsByteBuf | nil}（适配器自动转交接收view）

### 分类

业务处理器契约

### 用途

返回完整响应表，由 HTTP server 校验 framing 并发送。

### 行为与约束

- 处理器通过普通 MQ 返回表。字符串响应按 MQ 规则复制；ByteBuf 响应采用现有跨 module 共享底层块的只读快照，HTTP server 持有并发送其接收端 view，发送完成或失败后 close 该接收 view，不 close 处理器原对象。原对象后续修改遵守 ByteBuf 快照/COW 规则；业务仍须释放自己持有的对象。
- handler 不控制 Content-Length/Transfer-Encoding/Connection/Upgrade/Trailer，服务端统一生成安全 framing。响应 header 字段名必须为 token，值不得含 CR/LF、NUL 或其它被禁止控制字节；大小写折叠后重复的字段同样拒绝。当前 headers 为单值映射，因此不提供多个独立 Set-Cookie 行。
- 响应使用 HTTP/1.1。普通 body 长度用于 Content-Length；HEAD 写对应 body 长度但不写 body。204/304 不写 body，也不生成 Content-Length；205 写 Content-Length: 0，不写 body。仍需传入类型/长度合法的响应表，不因无 body 状态而绕过校验。
- 响应头和完整 body 在 write_timeout_ms 共享总期限内写出。网络写入可能已经发出前缀，失败后只关闭连接，不自动重发或恢复流；响应完整发送表示服务器完成本次 write，不保证客户端业务已消费。无 chunked/流式响应、协议 upgrade、WebSocket 或 HTTP/2。

### 实现状态

implemented

### 适用语言/范围

WS

### 实现来源

modules/ws/http_server/main.ws

### 参数

#### response.status

##### 名称

response.status

##### 类型

integer|nil

##### 必填

false

##### 默认值

200

##### 行为与约束

200..599；不允许 handler 返回 1xx。100 Continue 仅由 server 按请求协议自动发送。

#### response.headers

##### 名称

response.headers

##### 类型

table<string,string>|nil

##### 必填

false

##### 默认值

{}

##### 行为与约束

自定义单值 header 映射，条数不超过 max_headers，完整生成响应头字节不超过 max_header_bytes；禁止 framing 字段与大小写重复字段。Content-Type 没有隐式默认，由业务显式设置。

#### response.body

##### 名称

response.body

##### 类型

string|WsByteBuf|nil

##### 必填

false

##### 默认值

nil（长度 0）

##### 行为与约束

完整响应体；string 使用字节长度，ByteBuf 只发送 readable 区域，不推进应用原对象的 reader index。长度不超过 max_response_bytes。不接受任意 table、函数或 userdata。

### 返回值

#### HTTP response

##### 名称

HTTP response

##### 类型

HTTP/1.1 bytes

##### 行为与约束

经校验的响应头与允许发送的 body；框架负责 socket、接收 ByteBuf view 的生命周期。此契约不新增可直接调用的 WS 发送函数。

### 失败方式

#### 500 / 502

##### 错误码/代码

500 / 502

##### 行为与约束

目标不返回table由适配器502；无效status/header/body或超额由ws.http返回500，均关闭连接。

#### connection closed

##### 错误码/代码

connection closed

##### 行为与约束

写超时/网络失败可能直接关闭连接；已写出前缀时不保证仍能发送第二个错误响应。

### 限制与注意

- 所谓 ByteBuf 零拷贝指 MQ/用户态共享底层块，不承诺操作系统 TCP send 路径完全无内核复制；共享块、pin 和 provider 所有权继续遵守 ws.bytebuf/ws.net。
- 完整 body/headers 仍受 HTTP server 与目标 module 的 MQ、max_payload、内存及任务额度限制；调大 HTTP 上限不会自动放宽任意业务 module 的宿主配额。

### 具体示例

#### WS：在业务处理器中返回文本响应

##### 标题

WS：在业务处理器中返回文本响应

##### 适用语言/范围

ws

##### 错误码/代码

```ws
local function response(): table
 return {status=200,headers={["content-type"]="text/plain; charset=utf-8"},body="ready\n"}
end
-- 由路由目标的 dispatch 返回 response()；不在加载阶段执行网络副作用。
```

### 源码溯源

- `modules/ws/http_server/main.ws`；SHA-256 `31e27681281dc57eacca82572a5d1c9f1b051099e5c395ef27bdd1d709004c41`；[实现归属](http://127.0.0.1:8770/p/ws/?node=http_server)。


