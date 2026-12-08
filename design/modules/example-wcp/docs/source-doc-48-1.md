> 来源 `examples/wcp/README.md`；SHA-256 `ccaf454e929f16b1de6a0dd66c2617e874025227eac656c1c4101c5e67ad27bd`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。

# WCP 与 ByteBuf 回显

在仓库根目录执行（需要先完成本机 native 构建）：

```sh
WS=$(make -s print-ws-path)
"$WS" build --project examples/wcp/modules --out build/examples/wcp app/main.ws
"$WS" examples/wcp/runtime.ws
```

成功输出 `WCP_EXAMPLE_OK`。两个会话在同一个 VM 中直接使用 `ws.wcp`，无需额外具名
传输 module。`send` 仅表示本地接纳；接收返回完整只读 ByteBuf，使用后显式 close。
listener close 级联释放服务端会话，当前本地 close 不发远端关闭通知。

默认每条 link 可靠有序、不同 link 独立排序并共享拥塞窗口。显式使用 `latest` / `lossy`
时两端配置相同，消息必须装入一个 datagram。当前不提供数据包加密/认证、自动重连或
完整热更新；具体参数与错误契约见离线 API 手册的 WCP 部分。
