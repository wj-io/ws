# network

本例使用动态本地端口，运行有限次数后退出。TCP 服务读取一个两字节帧，用 `bytebuf.compose` 组合只读片段，经 MQ 交给另一个 VM；关闭发送方包装后再取回快照并回显。客户端同时验证半关闭后的 EOF。UDP 服务回显一条空报文，展示“空报文成功”与 TCP EOF 的区别。

## 文件与入口

- `examples/network/README.md`
- `examples/network/modules/client/main.ws`
- `examples/network/modules/client/package.wd`
- `examples/network/modules/relay/main.ws`
- `examples/network/modules/relay/package.wd`
- `examples/network/modules/tcp/main.ws`
- `examples/network/modules/tcp/package.wd`
- `examples/network/modules/udp/main.ws`
- `examples/network/modules/udp/package.wd`
- `examples/network/runtime.ws`

构建/执行验证由 tools/build_examples.py、tests/test_examples.py 及所属能力回归维护；完整必要步骤见 README。