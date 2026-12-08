# 当前 VM HTTP 基础组件：业务处理器契约

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `http handler request` — 通过固定路由把完整 HTTP 请求交给业务 module 的 lua 协议。（implemented）
- `http handler response` — 返回完整响应表，由 HTTP server 校验 framing 并发送。（implemented）

---

## http handler request

实现状态：**implemented**；契约来源：`docs/api/data/http.json`，条目 `http-request`。

### 名称

http handler request

### 完整签名

handler(request: Http.Request): Http.Response

### 分类

业务处理器契约

### 用途

通过固定路由把完整 HTTP 请求交给业务 module 的 lua 协议。

### 行为与约束

- 协议完成header/framing、body和trailer读取后，将请求作为普通本VM table 直接传给handler；不含socket/VM指针，不触发MQ复制。每个连接独立managed任务，handler可yield；同一连接按响应顺序处理流水请求。
- path/query保持原始文本，不做URL decode、点段折叠、Unicode归一化或业务schema校验。不能将未验证path直接作为文件路径；Host语法校验不代表业务域名授权。
- peer是TCP对端，不自动信任X-Forwarded-For，不授予权限。基础handler本身运行在调用方VM；需要MQ路由时由可选ws.http_server适配器按独立契约复制请求。

### 实现状态

implemented

### 适用语言/范围

WS

### 实现来源

lualib/http/http.ws

### 参数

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

Http.Response

##### 行为与约束

同VM完整响应表，支持string、ByteBuf或空body；用途与所有权见http response。

### 失败方式

#### 500

##### 错误码/代码

500

##### 行为与约束

handler抛错误或返回非法响应，当前连接返回有界错误后关闭；不回滚handler已有副作用。

### 限制与注意

- 请求完整缓冲后才派发，不提供 streaming request。headers 不解析认证、Cookie 或 CORS；授权由应用负责。

### 具体示例

#### WS类型化回调

##### 标题

WS类型化回调

##### 适用语言/范围

ws

##### 错误码/代码

```ws
local type H=require("ws.http")
local function handle(request:H.Request):H.Response
 return {status=200,body=request.method.." "..request.path}
end
-- 在启动任务中传给http.listen(options,handle)。
```

### 源码溯源

- `lualib/http/http.ws`；SHA-256 `c022b849c4c9cbeb52ad09ede6de68d66c7d599f37b69c47b8dfe6a23636f8ba`；[实现归属](http://127.0.0.1:8770/p/ws/?node=http)。


---

## http handler response

实现状态：**implemented**；契约来源：`docs/api/data/http.json`，条目 `http-response`。

### 名称

http handler response

### 完整签名

{status?: integer, headers?: {string:string}, body?: string | WsByteBuf, close_body?: boolean}

### 分类

业务处理器契约

### 用途

返回完整响应表，由 HTTP server 校验 framing 并发送。

### 行为与约束

- handler直接返回普通本VM响应table。默认close_body=false借用应用的ByteBuf，HTTP创建自身只读slice，发送后关闭slice，应用原对象仍打开且reader index不变，后续写入遵守COW。close_body=true显式转交body wrapper所有权，成功、写失败或响应校验失败都会关闭该wrapper；共享相同块的其它wrapper仍独立归应用所有。string不需要资源释放。
- handler 不控制 Content-Length/Transfer-Encoding/Connection/Upgrade/Trailer，服务端统一生成安全 framing。响应 header 字段名必须为 token，值不得含 CR/LF、NUL 或其它被禁止控制字节；大小写折叠后重复的字段同样拒绝。当前 headers 为单值映射，因此不提供多个独立 Set-Cookie 行。
- 响应使用 HTTP/1.1。普通 body 长度用于 Content-Length；HEAD 写对应 body 长度但不写 body。204/304 不写 body，也不生成 Content-Length；205 写 Content-Length: 0，不写 body。仍需传入类型/长度合法的响应表，不因无 body 状态而绕过校验。
- 响应头和完整 body 在 write_timeout_ms 共享总期限内写出。网络写入可能已经发出前缀，失败后只关闭连接，不自动重发或恢复流；响应完整发送表示服务器完成本次 write，不保证客户端业务已消费。无 chunked/流式响应、协议 upgrade、WebSocket 或 HTTP/2。

### 实现状态

implemented

### 适用语言/范围

WS

### 实现来源

lualib/http/http.ws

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

#### response.close_body

##### 名称

response.close_body

##### 类型

boolean|nil

##### 必填

false

##### 默认值

false

##### 行为与约束

仅对ByteBuf有效。false借用并保留应用源对象；true把此wrapper交给HTTP并在成功/失败后close。可选MQ适配器自动true，以释放接收端快照。

### 返回值

#### HTTP response

##### 名称

HTTP response

##### 类型

HTTP/1.1 bytes

##### 行为与约束

完整响应头与允许发送的body；库负责自有slice和显式转交wrapper生命周期。

### 失败方式

#### 500

##### 错误码/代码

500

##### 行为与约束

响应类型、status/body/header/framing或额度校验失败，在业务响应写出前返回invalid handler response并关闭连接；close_body=true的body仍释放。

#### connection closed

##### 错误码/代码

connection closed

##### 行为与约束

写超时/网络失败可能直接关闭连接；已写出前缀时不保证仍能发送第二个错误响应。

### 限制与注意

- 所谓 ByteBuf 零拷贝指 MQ/用户态共享底层块，不承诺操作系统 TCP send 路径完全无内核复制；共享块、pin 和 provider 所有权继续遵守 ws.bytebuf/ws.net。
- HTTP与调用方VM的原生池、内存/任务配额共同限制资源；基础组件没有MQ/max_payload限制。可选MQ适配器额外受双方max_payload与队列额度约束。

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

- `lualib/http/http.ws`；SHA-256 `c022b849c4c9cbeb52ad09ede6de68d66c7d599f37b69c47b8dfe6a23636f8ba`；[实现归属](http://127.0.0.1:8770/p/ws/?node=http)。


