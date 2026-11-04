# HTTP 基础组件

本例直接在业务 `app` 的 VM 中使用 `ws.http`，不创建额外 HTTP module。
HTTP 解析、连接和等待由组件管理，`handle` 是同 VM 的普通回调，可以直接调用
业务函数、访问 upvalue，也可以在受管理协程中 `module.sleep` 或等待 I/O。

```sh
WS=$(make -s print-ws-path)
make
python3 tools/build_examples.py --only http_server
"$WS" examples/http_server/runtime.ws
```

默认监听 `127.0.0.1:8080`。另一个终端中执行：

```sh
curl --silent --show-error http://127.0.0.1:8080/
curl --silent --show-error http://127.0.0.1:8080/status
curl --silent --show-error http://127.0.0.1:8080/wait
curl --silent --show-error --data-binary 'hello WS' http://127.0.0.1:8080/echo
curl --head http://127.0.0.1:8080/status
```

`/status` 返回 `app` 的实例名、本 VM 中的请求计数和 HTTP request ID。
`/wait` 挂起当前连接的协程 50ms，期间其它连接仍可执行；`/echo` 原样返回
POST body，不把网络输入执行成代码，也不隐式解析 JSON。

`http.listen(options, handler)` 返回 `H.Server`；类型从
`local type H=require("ws.http")` 引用。`server:status()` 查询实际端口和连接
状态；`server:close()` 关闭该组件的 listener 和连接，可重复调用。
本例的业务 MQ 提供 `http_status` 和 `close_http` 命令，普通 HTTP 处理过程无需 MQ。
停止 `app` 时，其 VM 拥有的网络资源也由框架关闭。

请求和响应仍有 header/body、连接数及读写期限限制。回调应为自己发起的下游
RPC/I/O 设置期限；HTTP 组件不承诺强制抢占任意业务回调或回滚其副作用。
默认只监听本机，不提供 TLS、认证或 WebSocket。

端口可在 `runtime.ws` 的 `startup_args.port` 中修改，设为 `0` 可分配空闲端口；
启动日志会给出实际监听地址。用 Ctrl+C 停止示例。API 完整范围见
[API 文档](../../docs/api/index.html)。
