> 来源 `docs/design/ws_native_module_design.md`；SHA-256 `51a138f9f76c1ba82d02b5552751547f1d3d53d4a6b903a3a11b62f8c23ba800`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。

# C / WS 目录 module 与原生 SDK

WS module 可以由 WS 源码或 C 动态库实现，运行和调用边界相同：实例拥有独立 VM、初始化任务、MQ、精确字符串地址和监督生命周期，跨实例仅通过 `module.call/send`。原生代码并不成为其他 VM 可直接引用的公共函数库。

## 装载与目录

框架源码位于 `modules/c/<base>/module.c` 和 `modules/ws/<base>/main.ws`。显式构建输出到 `BUILD/modules/c/<base>/module.dylib`（Linux `.so`）及 `BUILD/modules/ws/<base>/current`。WS 包声明 owner 为完整逻辑名，例如 `ws.counter`；原生 descriptor.name 为 `c.counter`。

业务 `module.load("c.counter", options)` 或 `module.load("ws.counter", options)` 按需建立定义/实例，等待 init 完成后返回精确实例名。新定义默认单例；已有定义未指定 instance_mode 时沿用首次模式，多例无 id 则创建新实例。显式模式冲突拒绝。重复单例或指定已存在编号不会重复初始化。options.args 为 table，缺省 `{}`；auto_restart 只支持单例，timeout_ms 缺省 call_timeout_ms。加载等待可 yield，不允许 prepare、普通 coroutine、micro benchmark 或 predicate 偷启模块。

目录根来自可信配置 `module_paths={c=...,ws=...}`；缺省相对于实际 ws 二进制的 `../modules/{c,ws}`，不搜索 CWD、PATH 或 package.cpath。可信显式定义也可以用 `native_library`，与 entry_script 恰好选一项。WS 加载只使用已构建代；普通 `ws check/build` 不编译 C、不 dlopen、不运行导出工具。

初始化相互依赖必须检测环，不能靠默认超时掩盖死锁。超时仅结束该调用者的 READY 等待，不承诺回滚已被其他调用者共享的实例。stop/fail/restart 使用原有实例与 incarnation 规则，不把同名新 VM 误认为旧调用仍有效。

## 无 Lua ABI 依赖的 C SDK

公开头文件为 `src/native/ws_native.h`。动态库只导出 `ws_native_module_v1`，返回 ABI 版本、结构大小、名字/版本、record/method schema 和 create/init/destroy。插件不包含 Lua 头、不链接 Lua、不调用宿主全局符号；全部操作经版本化 `WsNativeHostV1` 函数表及 opaque `WsNativeCall`。macOS `.dylib` 与 Linux `.so` 均可严格链接，无 `undefined dynamic_lookup` 或第二份 liblua。

descriptor 是只读契约；宿主验证并保存其快照。可变状态必须由每次 create 独立分配，不放在进程静态全局。create 同步，不能 WS 调用；部分分配在失败前写入 `*instance` 供 destroy 回收，stateless 可以返回 NULL。init 在框架任务中取得一个启动 table，可以经 host.invoke 等待。destroy 在 Task 和 VM 终结器关闭后调用一次，不 yield、无 call 句柄，不使用栈 API。

host 的栈索引为 1-based 或负相对索引；不是 ByteBuf 的 0-based 字节索引。get_string 返回借用字节及长度，不保证无 NUL；使用期间必须让来源值保持存活，移出栈、跨 yield 或保留前必须复制。ref/push_ref/unref 只属于当前 VM，VM 关闭自动撤销；引用编号、call 和 Lua/VM 对象不能跨线程或实例保存。set_top 仅截断可见栈。

## 异步调用与资源所有权

C handler 可以 `return host->invoke(call,"ws.module","sleep",...)`，或调用本 VM 对象方法的 invoke_method。参数取栈顶 nargs；原始参数栈被丢弃。continuation 只收到结果，或 status=WS_NATIVE_ERROR 的一个错误值；返回数量语义与 handler 相同。k=NULL 表示直接转发结果，此时 context=0、cancel=NULL。

成功提交后，context 由 continuation 或 cancel 二者之一接管。若任务在恢复前被遗弃，cancel 只执行原生资源清理，不调用任何栈 API。由于准备参数的 host 调用也可能 OOM，分配的 C 资源应先归实例状态所有；不能分配到普通局部变量后指望尚未登记的 cancel 自动运行。示例 counter 用实例拥有的 Wait 链表覆盖此窗口，在正常 continuation/cancel 中解除，destroy 也能回收异常留下的项。

原生等待记录还由 Module 的 C 链表持有，任务结束时结算取消。Lua 可能在 OOM 下跳过 `__gc`，因此 VM 完全关闭后、destroy 实例状态前还会无分配地清理残留记录；不把资源回收仅交给 Lua finalizer。

host 调用只发生在所属 worker，不能从插件自建线程直接进入 WS。C 不可使用阻塞 IO/无限计算假装异步；复用受控 ws.net 等待 API。handler 错误由任务边界处理；SIGSEGV、内存破坏等仍是进程级致命错误，由外部重启恢复。

## 契约与生成代理

方法参数/返回 schema 支持 boolean、integer、number、string、ByteBuf、any、nil、具名 record、T[]、{string:T}、后缀 ?。record schema 可以递归；实际值不能循环，受深度/节点预算。record 拒绝未知字段、数组必须稠密、string-map 限字符串键，number 必须有限。any 不等于任意 userdata：仍须符合 MQ codec 值边界。

显式 `ws native export LIB --out DIR` 加载可信库读取 descriptor，生成 `interface.wd`、`client.ws`、public `package.wd`、`schema.json`。它可能执行库构造器；编译检查只读取已导出的源码/声明，不自动做这一步。新目录整批发布；原目录全字节一致可幂等，否则拒绝保留，不静默覆盖。

`client.connect(target)` 通过 MQ 调用保留命令 `__ws_native_contract`，比对由名字、版本和规范化 schema 生成的确定性契约标识。标识用于兼容检查，不是加密签名或认证。随后 `client.add(3)` 等普通 dot 方法在本 VM 内执行生成代理，再经 module.call 调用目标；生成代理检查实际返回值，宿主也验证原生参数/结果。`.wd` 仍没有 binding/可执行代码，也不允许跨目录私有 require。

ByteBuf 复用现有进程内 MQ sidecar：C 可通过 push_value 原样返回，接收方获得只读 snapshot，原来源 COW/close/重启不撤销已接纳字节。socket、其他 userdata、函数及原生地址不因原生 module 身份获得 MQ 传递权限。

## 构建与验证

`tools/build_framework_modules.py --binary WS --build BUILD` 只做显式构建，不递归 make、不联网。C 编译缓存以源文件、SDK、编译器和 flags 的内容指纹校验；动态库 hash 与导出器二进制 hash 决定导出缓存目录，模板变化使用新的空目录。正常构建只读比较 checked-in 示例四份契约，陈旧时失败；首次空目录初始化需要显式 `--initialize-contracts`。

示例 `examples/native_module` 同时加载 C/WS counter，演示 READY 等待、typed proxy、异步 sleep/跨 module call、ByteBuf 快照与显式 stop。测试覆盖单/多例、模式固定、并发 load、超时、依赖环、schema 参数拒绝、ABI 错误、部分 create 回收、stop/restart/fail、私有 require、导出幂等与陈旧文件保护。库在所有 VM、原生回调和终结器结束前保持加载；首版没有动态卸载或 C 代码热替换。

## 永久 OOM 与内核修复

原生生命周期故障注入独立复现了 Lua 5.5.1 的格式化 OOM 错误：`lua_pushvfstring` 返回 NULL 时未按契约压入错误对象，`luaL_error` 随后拼接缺失值可能触发断言，瞬时 OOM 也可能误报普通运行错误。修复存放于 `patches/lua/local/`，由独立 `local-series.json` 记录哈希和本地来源，经 prepare 工具应用到生成树，官方 vendor 与四项上游修复保持原样。该本地发现未对外报告，也不声称得到上游采纳。

`tests/test_lua_oom.c` 独立于 WS/native module 验证短/长格式串、永久/瞬时分配失败、NULL 返回与单个错误栈值、正确 ERRMEM。原生 module 的全分配点测试另覆盖装载、MQ、异步 continuation、ByteBuf 与关闭回收。`ws --version` 分开输出上游/本地补丁身份和 SDK v1 HostABI。
