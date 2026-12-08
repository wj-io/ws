> 来源 `docs/design/ws_wcp_design.md`；SHA-256 `c2c809d992edba35ccb8d4dc94560a3f81eb2448abd246fe318d884748b7cc12`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。

# ws.wcp 移植可行性与实现方案

研究日期：2026-11-06。状态：首版已实现；本文保留研究依据与设计取舍，可调用接口以离线API手册的WCP部分为准。

## 结论与范围

可行。建议把 `../wtools/net/wcp` 的协议与算法移植为 C17 原生核心，放入现有
`clib/wsio` provider；宿主像 `ws.net` 一样提供当前 VM 内的 `require("ws.wcp")`。
使用现有 `ws.bytebuf` 的存储、只读快照、pin、分段组合和预算，不引入 Go runtime，
不要求具名 module、MQ 或管理权限。

这不是 Go 源码直接编译进 WS：协议状态机、队列和生命周期需要重写，Go goroutine、
mutex、channel、UDPConn、ticker、wnetobj 不随协议搬入。保留 Go 实现作为互操作参考。
第一版应明确限定兼容当前 Go wire format；协议加固中不能兼容的变化单独分版本。

## 研究依据与验证边界

- 来源仓库 HEAD：`8607470`。研究时 `go.mod`、`net/wnetobj/wnetobj.go` 有本地修改，未改动这些文件。
- 主要实现：`packet.go`、`handshake.go`、`link.go`、`path_controller.go`、
  `udp_session.go`、`udp_server.go`、`udp_client.go`、`setting.go`、`adapter.go`。
- 已有可靠有序、Control、LatestState、LossyStream 四种策略，分片、累计 ACK、
  选择确认、动态 RTO、快速重传、慢启动/拥塞避免、pacing、保活、重连。
- 当前 `Session.links` 已支持多 link，独立序号/队列，共享 PathController；
  `sortedLinksLocked` 已按 Priority、LinkID 调度。`wait.md` 关于这些能力尚未实现的
  部分已经过时，不能直接作为现状。
- README 写有聚合多个 buffer、业务自带 framing 的描述，但当前 `splitBuf` 和
  `addOrderedPacket` 按一次 SendBuf 分片/重组。WS 应明确采用消息语义并测试此契约。
- 执行 `GOTOOLCHAIN=local GOPROXY=off GOSUMDB=off go test ./net/wcp -count=1`
  在依赖编译阶段失败：当前 wnetobj 声明了 Go 不支持的带类型参数接口方法/方法。
  未取得完整上游回归通过结论。
- 在临时目录独立运行原始 `packet.go`、`setting.go`、`packet_test.go`：两项测试通过。
  新增临时探针得到 payload=1181、header=43、wire=1224，而目标 MTU=1200。
  探针未写入两个项目源码树；该结果只验证编码长度问题。

## 分层与源码位置建议

| 层 | 建议位置 | 职责 |
| --- | --- | --- |
| 无 socket 协议核心 | `clib/wsio/src/wcp/` | wire、Link、Path、Session 状态机；显式 input/step/next_deadline |
| UDP 驱动 | 同目录独立 transport 文件 | 复用 WsNet，握手、地址索引、重连、收发与完成事件 |
| 公开 C 接口 | `clib/wsio/include/wsio/wcp.h` | opaque 句柄、限制、事件、统计、稳定错误码 |
| WS 适配 | `src/wcp/runtime_adapter.inc` | 参数检查、managed Task 等待、userdata、incarnation、错误日志 |

核心不依赖 Lua、Runtime 私有结构或宿主 Task，不调用业务回调；所有协议操作在
所属 worker 线程执行，不沿用 Go 锁模型。纯协议测试使用显式时钟和内存 datagram。

优先复用 Runtime 已有 WsNet/reactor，避免第二套 socket/parser/事件循环。
目前 `runtime_net_poll` 把所有 net completion context 当作 Task 指针，接入前必须
改为带种类标记的安全分派，分别处理业务 net op 与 WCP 内部 op。不能把 WCP context
直接塞进当前入口。保留现有 net 对外接口行为。

一个 UDP socket 只保留一个挂起接收与一个挂起发送；WCP 在其上维护有界的多 session
发送调度队列。不能每个 session 同时 submit_sendto，现有 Socket.write 会冲突。
发送 op 的完成是本机 UDP 提交完成；协议确认是另一个状态。

step 分配每轮包数、字节、session 数预算，并返回最近 ACK/RTO/pacing/握手/保活/
断线 deadline。Runtime 合并它与现有 Task、网络和计时期限，空闲连接保持事件循环。
采用轮转和有界高优先级配额，避免大 session 数的全量扫描及低优先级饥饿。

## ByteBuf 数据流与所有权

发送只接收 ByteBuf 的调用时可读区间，不推进原 reader_index。接纳成功后保存不可变
pin/只读快照；调用者可立即 close 原包装，后续写触发 COW，不能改变待重传数据。
拒绝接纳时不改变原对象和旧发送队列。不要沿用 Go 的“成功后不得再修改 buf”约定。

一次消息持有快照与分片 offset/length，避免给每片创建大量完整存储计费的 view。
重传继续引用同一份 payload，重新生成携带最新 ACK 的小包头。通过小头 ByteBuf +
payload slice 组成发送视图，现有 WsNet pin_iov/sendmsg 已支持散布发送。
临时 view/pin 和 net op 各自明确 retain/release；失败、取消和 OOM 不能泄漏。

接收用 WsNet 返回的只读 ByteBuf，解析小头后 slice payload；乱序缓存、assembly 和
业务待收队列接力持有引用。单片直接交付只读 view；多片优先 compose。
默认 max_segments=64，硬上限256，compose 超限时必须有预算内合并复制路径，
不能宣称任意大消息全程零复制。超过消息/重组预算时拒绝或按明确策略关闭会话。

计费同时覆盖逻辑字节、实际保留 storage、view/pin 数及协议元数据。小切片可能保留
整块接收存储；必要时复制小 payload 释放大块。重组中已移出乱序缓存的片段仍计入
接收预算，业务未取走消息也计入预算并影响接收窗口。

## 对外接口草案

以下只是设计签名，不是当前已导出的接口；最终需补齐逐字段类型、默认值和错误契约。

```text
wcp.listen(host, port[, options]) -> listener|nil, error
wcp.connect(host, port[, options[, timeout_ms]]) -> session|nil, error
listener:accept([timeout_ms]) -> session|nil, error
session:send(buffer[, link_id]) -> true|nil, error
session:recv([timeout_ms]) -> buffer|nil, error, link_id|nil
session:reconnect([timeout_ms]) -> true|nil, error
listener/session:local_address() -> address|nil, error
session:peer_address() -> address|nil, error
listener/session:stats() -> statistics
listener/session:close() -> true
```

- listen 不 yield；connect 等待握手、accept、recv、reconnect 可以 yield，只能用于
  本 VM 的 managed Task。prepare 禁副作用，遵守 test wait guard。
- send 不 yield，只表示消息进入有界本地协议队列，不表示到达、ACK 或业务执行成功。
  如需等待确认，应另设精确定义的 receipt 接口，不能把 UDP send 完成当消息送达。
- recv 返回完整消息及 link_id，保持每 link 顺序；不同 link 不提供全局顺序。
  同一 session 只允许一个挂起 recv，第二个返回 WCP_BUSY。
- recv 的等待超时不关闭 session；connect 超时撤销本地候选并清理，但不能保证对端
  没有产生临时握手状态。已接纳 send 不随调用 Task 结束或 recv 超时撤销。
- listener 关闭默认关闭其所有 session 并唤醒等待者；session close 幂等、非阻塞，
  远端通知仅 best effort，不承诺 flush 完成。GC 只作兜底。
- userdata 属于精确 module incarnation，不可经 MQ 传递；消息 ByteBuf 可走现有
  MQ 快照规则。module stop/restart/OOM 必须原生回收全部 WCP 资源，不依赖 Lua finalizer。
- options 提供显式 link 配置白名单及上限、消息/队列/会话预算、握手/空闲期限、MTU、
  pacing 与策略参数。未知字段和非法类型/范围拒绝，IP 地址规则先与 ws.net 一致。

## 移植前必须处理的问题

1. **变长编码与 MTU**：沿用自定义 putInt/putLong，不替换为 protobuf varint 或
   ByteBuf 的定宽 read_int。long 是两个有符号 int32 分量。当前19字节头预留不足；
   按各字段最大编码长度保守计算或在分片前动态预算，实际编码后再次检查 MTU。
   C 实现避免 INT32_MIN 取负、移位溢出等未定义行为，并以 Go 字节向量锁定兼容范围。
2. **严格解码**：当前 getInt 未充分检查溢出，rwnd/frg 直接转 uint16，payload 长度
   只检查剩余字节，不拒尾随内容。应检查字段范围、编码长度、命令/flag、SN/ACK
   合法区间与 datagram 截断；兼容性差异列成矩阵，不默默改变合法 wire。
3. **分片与丢弃**：Frg 只有总片数，没有 message_id/片索引。当前对已开始 assembly
   中间丢片有处理，但丢失首片时无法可靠辨认消息起点；不可声明完整可丢消息交付保证。
   兼容第一版建议 LatestState/LossyStream 限制为单 datagram 消息；可靠多片正常支持。
   如需可丢大消息，设计有显式版本协商的消息标识/片号协议，旧对端不能透明使用。
4. **可靠策略不能静默弃包**：当前 MaxRetransmit/TTL 丢弃已分配 SN 的可靠包可能让
   对端永久等待缺口。可靠模式耗尽重试/期限应报告最终失败并关闭或显式重置，
   不能继续宣称可靠有序。LatestState 应先完成新消息检查/预留再替换旧队列；
   当前先 dropQueued 再 split/check，发送失败也可能丢掉旧数据。
5. **接收与 ACK 边界**：接收预算覆盖 assembly/已交付队列；校验 SN 位于有界窗口，
   防止任意远 SN 占满缓存。当前 packetAcked 在 nextSN=0 时不处理选择 ACK，
   位图仅使用 d<63；边界需互操作测试，不能盲目把窗口扩成大型 SACK 窗口。
6. **配置与保活现状**：AckDelay/AckEveryPackets 目前只归一化，未实际参与 ACK
   调度；无输出时 flush 会发保活 ACK，可能每10ms发送一次。WS 应分别实现显式
   ACK 与空闲保活 deadline，而非照搬 ticker 行为。
7. **握手、重连与资源**：当前每次 CONNECT 都新建 session，缺少全局会话/半开
   上限和握手去重。增加有界 pending/accept 队列、过期清理、请求限流及重传幂等。
   重连保留当前 token+窗口摘要匹配规则，地址切换必须原子；失败不能悄悄新建会话
   或重放旧消息。64位 token 在 C 内部保存，不转浮点数、不记录日志。
8. **安全边界**：现有协议无加密/消息认证，数据包不携带重连 token；随机 ID 和
   重连 token 不等于数据鉴权。第一版不声称安全传输。认证/加密 datagram layer
   需单独设计，丢包/限速模拟层优先作为原生测试注入，不引入任意 Lua 热路径回调。

## ABI、工具链和诊断接入

向 WsIoApiV1/api.def 末尾新增 WCP 表项；以 struct_size 校验新增区域，保持已有结构
与表项布局。新公开结构加入 layout 校验与函数指针验证，provider 实现版本独立维护。
同一 provider 使用同一 ByteBuf pool，不另建或跨 provider 释放对象。

同步 `clib/wsio/extension.json` 的 exports/features/headers/API 数据、
`tools/framework_extensions.py` 的 HOST_BINDINGS、宿主真实 require 工厂、
编译器/SDK catalog 和发布指纹。单独加入 .wd 或 metadata 不算运行能力。
新增 API 数据、Lua 类型映射、离线手册与生成器导出覆盖；由生成器生成 SDK/stubs，
WS 产品版本仍只取根 VERSION。

负责操作的宿主边界写 ws.wcp ERROR，字段采用 operation/phase/code、精确实例/
incarnation、受控目标及有界摘要；不记录 token、payload、原始业务对象。
同步拒绝与异步最终失败都覆盖，解析攻击/高频失败有界汇总，避免逐包刷日志。
重复/乱序包、协议重传和约定的 recv 轮询超时是正常控制流。日志失败使用已有宿主
有界 stderr 兜底，不能递归或改变原协议结果。

## 实现顺序与验收

1. 固定 Go 协议向量、兼容矩阵与默认参数；先解决参考测试依赖编译障碍，保留来源追踪。
2. C wire/Link/Path 核心：确定时钟、丢包/乱序/重复注入、分片、ACK、RTO/pacing。
3. UDP/session 与 Runtime：安全完成事件分派、共享 socket 发送队列、deadline、
   有界握手/重连、取消、所有者关闭；再接 WS userdata 与等待接口。
4. 双向 Go↔WS 互操作、生产 WS 示例、声明/文档/VSIX 和发布包统一验证。

重点用例：MTU在大SN/ACK mask下仍成立；空消息及二进制数据；首/中/末片丢失；
nextSN=0 与 SACK 边界；队列失败不丢旧状态；多link独立顺序/共享拥塞窗口/公平性；
发后修改或关闭原 ByteBuf；compose 超段数和大块切片计费；接收慢消费者；重复握手/
伪造输入/资源耗尽；重连窗口不匹配、地址变更和响应丢失；stop/restart、Task取消、
接纳后发送失败、永久OOM、GC/VM关闭资源回收；日志本身失败。

新增独立核心与 WS 集成测试入口，完成后运行 `make framework-extensions
test-framework-extensions test-wsio`、受影响的网络/运行时回归及新 WCP 测试；
依次生成 `make stubs language-sdk docs`，检查 `make check-stubs check-docs
test-compiler`，并验证 VSIX/catalog/版本一致性。两系统原生用例分别真实执行。
首版实现使用纯C核心和共享WsNet完成事件分派，事件按原生op指针身份认领；其余完成继续原Task路径，不解释陌生context。协议采用有界10ms tick，ACK/保活在tick内分别检查期限。大消息切片若导致存储放大，发送datagram采用有界复制；接收compose超段数也复制，最终返回只读快照。

当前已验证独立C核心、丢包/重复/乱序、VM等待/关闭/stop、只读接收、Go双向分片互操作；在临时目录导出wtools HEAD后，其原始WCP测试通过，未修改用户的wtools工作区。原工作区的wnetobj泛型编辑仍阻止直接运行该处测试。

可丢策略限单包，不实现reset flags、自动重连、任意Lua datagram layer或送达receipt；close仅释放本地资源，远端依靠空闲超时。默认构建缓存含旧wslua路径，验证使用新BUILD=build/wcp-macos-arm64；未清理旧缓存。当前验证主机为macOS arm64，未据此宣称Linux已执行。
