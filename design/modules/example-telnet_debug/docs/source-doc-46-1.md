> 来源 `examples/telnet_debug/README.md`；SHA-256 `ae7be86a486a9afb4952cdd6a87f1f97195ef47d5816701c475d8f4827f8dbd7`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。

# Telnet 管理终端

```sh
WS=$(make -s print-ws-path)
make examples
"$WS" examples/telnet_debug/runtime.ws
telnet 127.0.0.1 2323
```

也可直接给已有应用加上系统终端，或只启动终端：

```sh
"$WS" --mod telnet_debug examples/demo/runtime.ws
"$WS" --mod telnet_debug
# 这两种启动没有端口覆盖时：telnet 127.0.0.1 32323
```

`telnet_debug` 与 `ws.telnet_debug` 指向同一个随 WS 发布的系统模块。裸启动
默认监听`127.0.0.1:32323`；本例的应用也可在启动任务中显式
`module.load("ws.telnet_debug", {args={port=2323}})`。本例实际先调用
`conf.open("telnet.ini")` 发布配置段，再以 `port=0` 加载终端；INI 中
`[telnet_debug]` 的 `port=2323` 优先，最终仍监听 2323。系统内置实现不需要
用户重复填写 `admin_modules`，业务模块不能凭同名或加载参数获得该权限。
监听成功后输出日志名为 `telnet_debug` 的 INFO 日志，消息为
`telnet_debug listening`，`host`、`port` 字段给出实际监听地址；使用 `port=0`
时显示系统分配的端口。日志仍遵循 `ws.log` 的等级、开关和输出配置。

终端中的示例命令：

```text
help
list
status app
stats status
stats on
memory app
cpu 500
stats off
log level warn
log status
exec app -- local m=require("ws.module"); print(m.self()); return 6*7
exec app -- global console_count:integer=41; print(console_count)
exec app
local m=require("ws.module")
m.sleep(5)
print("target VM="..m.self())
.end
load ws.counter
stop ws.counter
restart ws.counter
quit
```

统计默认关闭。`stats on` 才开始 CPU 计时，并允许按需查询附加内存指标；
`stats off` 关闭这些工作。Lua 堆、ByteBuf 配额和 MQ 计费分别显示，不能
将它们相加当作实例的物理内存。CPU 是任务执行片段占一个核心的区间比例。

启动选项优先级为“默认值 < 首次 `module.load` 的 args < 最新成功发布的
`telnet_debug` 配置段”。INI 和 YAML 均可；同进程其他 module 的成功
`conf.load` / `conf.open` 也能提供此段，无需通过 `module.call` 查询配置。
缺段保留参数和默认值，字段类型、范围、未知选项等错误会在绑定前拒绝。

修改 `telnet.ini` 后，在终端中先刷新缓存：

```text
exec app -- local m=require("ws.module"); print(m.call("app","lua","reload_conf"))
restart ws.telnet_debug
```

重载配置不会立即改变正在运行的监听、token 或额度；READY 实例的重复 load
同样不切换配置。重启才读取最新缓存段，原始 load args 保留；重启会断开当前
会话，按新配置和监听日志重新连接。若删除该段，再重载和重启则回到原参数与
默认值。`--mod` 先于业务启动时，应通过可信配置预载，而不是依赖随后业务的
读取来改变已就绪终端。

`exec app` 还可进入多行模式，输入 `.end` 执行，`.abort` 放弃输入。脚本
在指定实例 VM 的独立任务中执行，使用该实例的全局状态与 `require` 权限；
不会自动获得已有函数的局部变量。脚本有执行和输出预算，修改过的业务状态
及已发生的副作用不会因执行失败而回滚。

直接执行不需要准备脚本文件或配置脚本目录。`scripts/check_app.ws` 保留为可选
文件执行示例：需要时在可信启动配置中加上 `admin_script_root="scripts"`，再输入
`execfile app check_app.ws`；该目录配置只影响文件读取。

默认监听本机；外部地址必须显式设置
至少 16 字节的 token。Telnet 是明文协议，远程使用已有安全隧道。

`runtime_auto.ws` 先加载 `telnet_auto.yaml`，其中端口为 0，供自动 smoke 检查使用。完整配置、命令
与限制见 [扩展说明](../../modules/ws/telnet_debug/README.md) 和
[API 文档](../../docs/api/index.html)。
