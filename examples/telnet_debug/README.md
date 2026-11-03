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
```

`telnet_debug` 与 `ws.telnet_debug` 指向同一个随 WS 发布的系统模块。裸启动
默认监听 `127.0.0.1:2323`；本例的应用也可在启动任务中显式
`module.load("ws.telnet_debug", {args={port=2323}})`。系统内置实现不需要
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

`exec app` 还可进入多行模式，输入 `.end` 执行，`.abort` 放弃输入。脚本
在指定实例 VM 的独立任务中执行，使用该实例的全局状态与 `require` 权限；
不会自动获得已有函数的局部变量。脚本有执行和输出预算，修改过的业务状态
及已发生的副作用不会因执行失败而回滚。

直接执行不需要准备脚本文件或配置脚本目录。`scripts/check_app.ws` 保留为可选
文件执行示例：需要时在可信启动配置中加上 `admin_script_root="scripts"`，再输入
`execfile app check_app.ws`；该目录配置只影响文件读取。

默认监听本机；外部地址必须显式设置
至少 16 字节的 token。Telnet 是明文协议，远程使用已有安全隧道。

`runtime_auto.ws` 使用系统分配端口，供自动 smoke 检查使用。完整配置、命令
与限制见 [扩展说明](../../modules/ws/telnet_debug/README.md) 和
[API 文档](../../docs/api/index.html)。
