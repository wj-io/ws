> 来源 `examples/network/README.md`；SHA-256 `ba74b311d7280db40059021bafa82e59e7fab5922b367154501001d74d324f41`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。

# TCP / UDP 与跨 module ByteBuf

本例使用动态本地端口，运行有限次数后退出。TCP 服务读取一个两字节帧，用 `bytebuf.compose` 组合只读片段，经 MQ 交给另一个 VM；关闭发送方包装后再取回快照并回显。客户端同时验证半关闭后的 EOF。UDP 服务回显一条空报文，展示“空报文成功”与 TCP EOF 的区别。

在仓库根目录运行：

```sh
WS=$(make -s print-ws-path)
"$WS" build --project examples/network/modules --out build/examples/network
"$WS" examples/network/runtime.ws
```

成功输出 `NETWORK_EXAMPLE_OK` 及实际后端（macOS `kqueue`、Linux `epoll`）。所有网络副作用位于 `init`/框架子任务；业务不持有原生 fd、不直接加载生成 Lua。数字 IP 不执行 DNS。

ByteBuf 的 `slice`、`compose`、网络接收和 MQ 导入对象只读；要修改先 `copy()`。可写来源存在共享快照时，后续写会 COW。`close()` 释放当前包装；已经接纳的 MQ/网络发送持有独立引用。零拷贝不表示无限内存：小切片也可能保留整块 backing，MQ/网络写另按逻辑字节计费。

更多超时、背压、停止、源 VM 重启、泄漏与 OOM 验证见 [test_net.py](../../tests/test_net.py) 和原生/故障注入测试；本例不提供 DNS、TLS 或协议 pipeline。
