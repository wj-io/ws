# 可选 HTTP MQ 适配器：协议范围与失败语义

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `http_server HTTP/1.1 protocol` — 提供严格 framing、有界 chunked 解码及明确的协议能力范围。（implemented）

---

## http_server HTTP/1.1 protocol

实现状态：**implemented**；契约来源：`docs/api/data/http_server.json`，条目 `http-server-protocol`。

### 名称

http_server HTTP/1.1 protocol

### 完整签名

TCP HTTP/1.1 / HTTP/1.0 → bounded request → MQ handler → Content-Length response

### 分类

协议范围与失败语义

### 用途

提供严格 framing、有界 chunked 解码及明确的协议能力范围。

### 行为与约束

- 只接受 HTTP/1.1 和 HTTP/1.0 请求；普通 request-target 必须为 origin-form，OPTIONS 可解析 *（没有 / 路由匹配时返回 404）。HTTP/1.1 要求一个语法有效的 Host，重复 Host/Content-Length/Transfer-Encoding/Expect 一律拒绝，即使值相同。CRLF 必须完整，禁止裸 LF、obs-fold、冒号前空白以及非法控制字节。
- 请求体支持 Content-Length 或唯一 chunked Transfer-Encoding，二者同时存在拒绝。Content-Length 先按十进制文本与上限比较，避免数值转换溢出；chunked 检查 chunk-size、扩展、终止 CRLF、累计 body、元数据和 trailers 预算。不支持其它 transfer coding 或自动内容解压。
- 合法 Expect: 100-continue 且请求确有 body 时先写 100 Continue，再读取请求体；header/framing 已拒绝的请求不会得到成功 continue。HTTP/1.1 默认 keep-alive，HTTP/1.0 默认 close，后者显式 Connection: keep-alive 可复用；Connection: close 优先。
- handler 超时后连接关闭，操作可能仍在目标 module 完成。协议、body 或 trailer 错误返回有界错误响应后关闭；响应发送失败可能只表现为连接关闭。无 TLS、HTTP/2、CONNECT 隧道、WebSocket/Upgrade、流式请求/响应、代理 absolute-form 或自动重试。

### 实现状态

implemented

### 适用语言/范围

HTTP

### 实现来源

lualib/http/http.ws

### 参数



### 返回值

#### success response

##### 名称

success response

##### 类型

HTTP/1.1

##### 行为与约束

由业务响应契约生成，按 keep-alive/max_requests 决定连接复用。

### 失败方式

#### 400 Bad Request

##### 错误码/代码

400 Bad Request

##### 行为与约束

错误请求行/Host/header、重复 framing 字段、TE+CL、非法 chunk/trailer、提前 EOF 或不完整 framing。

#### 408 Request Timeout

##### 错误码/代码

408 Request Timeout

##### 行为与约束

已开始的请求 header/body 总期限到达；尚无请求输入的 idle 超时直接关闭。

#### 413 Content Too Large

##### 错误码/代码

413 Content Too Large

##### 行为与约束

解码 body 或累计 chunk 元数据超出对应上限。

#### 417 Expectation Failed

##### 错误码/代码

417 Expectation Failed

##### 行为与约束

Expect 不是 HTTP/1.1 的唯一 100-continue。

#### 431 Request Header Fields Too Large

##### 错误码/代码

431 Request Header Fields Too Large

##### 行为与约束

请求行/header/trailer/chunk 行长度或 header/trailer 总量/条数超额。

#### 501 Not Implemented

##### 错误码/代码

501 Not Implemented

##### 行为与约束

不支持的 transfer coding、CONNECT 或协议 upgrade。

#### 505 HTTP Version Not Supported

##### 错误码/代码

505 HTTP Version Not Supported

##### 行为与约束

语法可识别但不是 HTTP/1.1/HTTP/1.0 的版本。

#### 404 / 502 / 503 / 504

##### 错误码/代码

404 / 502 / 503 / 504

##### 行为与约束

无路由、handler 调用/响应失败、目标背压或调用超时；见路由和响应契约。

### 限制与注意

- 该 module 不保证所有 RFC 扩展能力；上述能力以已实现范围为准，不将通用 TCP listener 描述为完整反向代理或生产 TLS 网关。

### 具体示例

#### 对已启动的本机路由发送普通请求

##### 标题

对已启动的本机路由发送普通请求

##### 适用语言/范围

sh

##### 错误码/代码

```sh
curl --silent --show-error http://127.0.0.1:8080/
# 实际监听端口可从 http_server INFO 日志或 status 获得。
```

### 源码溯源

- `lualib/http/http.ws`；SHA-256 `c022b849c4c9cbeb52ad09ede6de68d66c7d599f37b69c47b8dfe6a23636f8ba`；[实现归属](http://127.0.0.1:8770/p/ws/?node=http)。


