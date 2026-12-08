> 来源 `docs/design/ws_nio_design.md`；SHA-256 `aa98be8d90edff9aa1915d359249c98a3789668d4a0c62db33bdc89e50960c45`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。

# WS NIO 与 ByteBuf

本轮目标是为 WS 服务运行时提供 TCP/UDP server/client，以及能经 MQ 在 module 间零拷贝传递的 ByteBuf。业务仍使用 `ws.net`、`ws.bytebuf`；socket 属于创建它的 module VM，网络等待由框架协程调度。本文描述本轮实现边界；具体签名、参数范围、默认值与错误码以生成的 [API 文档](../api/index.html) 为准。

## 运行模型

每个运行时调度线程拥有自己的 reactor。macOS 使用 kqueue，Linux 使用 epoll，首版采用 level-triggered readiness。reactor 处理就绪状态，不直接运行 Lua 回调；它只完成挂起操作、使所属 Task 变为 READY，随后由现有调度器恢复协程。因此无需用户 callback、线程锁或另一个 Lua 执行线程。

`accept`、`connect`、`read`、`write`、`recvfrom`、`send`、`sendto` 必须在框架管理的 Task 中调用，能够立即完成的情况也遵守这个前提。加载/prepare 阶段不能打开 socket 或产生网络副作用；`require` 可以出现在文件顶部。测试 predicate 和 micro benchmark 不允许执行可等待网络操作。

一次操作只有一个完成结果。就绪、超时、显式 close、module 停止或失败可能同时发生，必须先撤销 watcher/等待身份，再恢复协程。等待记录绑定 module incarnation 和对象世代，不能仅凭操作系统 fd 数值识别连接；旧事件不能影响重启后新 VM 或复用相同 fd 的新连接。一个 socket 同方向只允许一个挂起操作，冲突返回 `NET_BUSY`。

调度器的存活条件包括活动 socket 和挂起网络操作，不能在没有 timer/MQ 时误退出。reactor 等待时间取最近 timer/RPC/restart/网络期限，仍定期服务 monitor 和 debugger。网络超时与框架逻辑时钟保持一致；调试暂停期间不执行网络业务协程。每轮处理的事件、accept、读写量有界，避免高流量连接饿死 timer 和其他 module。

## TCP 与 UDP 语义

TCP 提供监听、接受连接、主动连接、读取一段数据、完整写入和单向关闭写端。TCP 是字节流，单次 `read` 不对应单次 `write`；协议分帧由应用处理。`read` 返回 ByteBuf；对端有序关闭读到 EOF 时返回 `nil, "EOF"`，不会用空 ByteBuf 混淆 EOF。写超时或关闭可能已经发送部分数据，错误返回明确携带 partial 字节数；应用不能盲目重试全部原数据。

UDP 保留报文边界，`recvfrom` 同时返回来源地址和截断标记；长度为零的 UDP 报文仍是成功读取，返回可读长度为 0 的 ByteBuf。发送是一条报文，失败不承诺重发。已连接 UDP 的 `send` 使用固定 peer，未连接对象通过 `sendto` 指定目标。

地址仅接受数字 IPv4/IPv6，返回结构包含 host、port、family；首版不提供 DNS、TLS、HTTP、管线/编解码器框架、自动重连或跨 module socket 转交。监听/绑定端口允许 0，实际端口通过对象地址接口取得；测试以此避免固定端口冲突。

参数类型、范围或对象误用属于编程错误，抛 Lua 错误；连接拒绝、超时、EOF、背压、关闭等运行结果采用 `nil, code`。ByteBuf 的索引、读写与关闭语义不受 socket 状态影响。公开 API 不暴露原生 fd。

## ByteBuf 与跨 VM 消息

ByteBuf 包装原生 storage，具有独立读写索引。构造字符串只复制一次；slice/read_slice 和 compose 共享原生片段；只读视图不能经写方法修改。可写源在有共享快照时修改采用 copy-on-write，保留已经发送的数据版本。对象保留的原生内存按 storage 实际占用计预算，MQ 与 max_payload 另外按可见数据的逻辑长度计费，不能用多个共享视图绕过队列容量。

`module.send`、`module.call` 和返回值编码识别 ByteBuf，payload 仅记录有界 sidecar pin；接受方获得本 VM 的只读 ByteBuf 包装。跨 module 不复制负载字节，不共享 Lua userdata、Lua table 指针、socket 或 Lua GC 所有权。普通 table 仍按现有 codec 规则处理，其他 userdata 继续拒绝。源对象 close、源 VM 退出/重启不会使已经接纳的快照失效。

队列拒绝、编码失败、未接收 RPC 超时、解码 OOM、handler 失败、队列丢弃、module/runtime 关闭均必须释放 sidecar pin。消息中的多个包装只释放自己的引用。`module.spawn` 的启动参数会被实例保留以供 restart 重放，其中 ByteBuf pin 随启动参数存活，单次 stop 不回收该副本。native storage、slice/compose、MQ pin 和等待发送的 pin 都计入统计；对象 close 与 GC 幂等。网络写必须保留自己的快照，不能在 yield 后读取已经失效的裸 Lua string/ByteBuf 指针。

原生池保留空闲块以减少反复 malloc，但池上限、全局活跃内存和单缓冲区上限必须明确并执行。`trim` 回收空闲池，不撤销活对象或在途消息。`stats` 区分活跃内存、池缓存、对象/快照与在途引用，便于定位保留原因；并不承诺调用 close 后进程 RSS 立即下降。

## 生命周期与异常边界

module stop 先停止新监听/新网络操作，取消或唤醒现有等待，再按明确策略完成 drain。无限 accept/read 不能阻止 QUIESCING 进入 CLOSED。失败、auto restart、启动失败和 runtime shutdown 均先注销 reactor 事件和等待记录，再关闭 Task/coroutine 和 VM，最后销毁 reactor/内存池；VM finalizer 期间的 close 仍必须安全。

userdata 先以空指针初始化并绑定 `__gc`/`__close`，再获取 fd/storage/pin。任何可能 Lua 分配的返回构造都受保护：业务 `pcall` 即使捕获 OOM 并继续运行，也不能留下无主 fd、临时 ByteBuf 或挂起记录。取消与资源释放本身不得依赖成功分配 Lua 内存。与 shared snapshot 一样，执行期间需要独立 guard，防止 Lua GC/终结器关闭父包装引发原生悬空指针。

## 验证

原生单元测试覆盖索引边界、整数/浮点编解码、只读视图、COW、compose、池预算与所有权转移。真实运行测试覆盖 TCP echo/分片/部分写/EOF/超时、UDP echo/空报文/截断、close-while-wait、stop/restart 和多 module MQ ByteBuf 快照。内存故障注入同时检查 Lua 和 native 分配；必须核对 fd、pending operation、storage 和 MQ pin 回到基线，而不是只检查 Lua GC 统计。

测试执行器复用生产 reactor；case ownership 和 fixture 基线覆盖 socket/listener/挂起操作/ByteBuf，不把 fixture 长连接误判为 case 泄漏，也不漏报已无 Task 但仍开放的监听器。测试父进程继续保留独立 wall-clock watchdog，防止 readiness 洪泛或实现错误让自身超时失效。

macOS kqueue 与 Linux epoll 均需实际执行测试。当前本机仅发现尚未运行的 Podman VM；Apple clang 缺少 Linux sysroot，不能用 macOS 构建通过代替 Linux 验证。本轮不自动启动 VM、连接外部服务器或拉取镜像。[双平台 CI](../../.github/workflows/native.yml) 在 macOS/Linux 执行原生、网络、编译器与 WS 示例测试；新增工作流尚未在本地 Linux 环境验证。
