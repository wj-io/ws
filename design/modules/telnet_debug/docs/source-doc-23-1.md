> 来源 `modules/ws/telnet_debug/README.md`；SHA-256 `2c6f4c1fcaada99eb49daa0370fef967063d04c7fc85ec25e08ffab5eee78668`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。

# ws.telnet_debug

这是按需启动的内置系统管理 module，WS 实现位于本目录。监听、会话、Telnet 解析和命令均使用 WS；`ws.admin` 提供运行时管理和目标 VM 脚本执行。框架只为真实内置来源自动授予管理权限，无需额外设置 `admin_modules`。该配置仍可授权自定义管理实例，业务源码不能仅凭同名取得内置身份。

先 `make` 构建，使用默认参数直接启动，不需要应用配置文件：

```sh
WS=$(make -s print-ws-path)
"$WS" --mod telnet_debug
# 另一终端：telnet 127.0.0.1 32323
```

也可随应用配置一起启动：

```sh
"$WS" --mod telnet_debug examples/demo/runtime.ws
```

`--mod` 可重复，`telnet_debug` 的全名别名为 `ws.telnet_debug`；其他内置 module 以系统 catalog 为准。CLI 使用默认参数与已预载配置段；也可先由应用加载配置，再在启动任务中按需装载：

```ws
local module = require("ws.module")
local conf = require("ws.conf")

local function init()
   local configuration = assert(conf.open("app.ini"))
   local name = module.load("ws.telnet_debug", {args={port=2323}})
   local address = module.call(name, "lua", "status")
   print(address)
end

return {init=init}
```

`init` 绑定端口后启动 accept 子任务并返回，`module.load` 返回时模块已 READY。`dispatch` 只接受 `status`，返回 `host`、实际 `port`、`clients`、`max_clients`、`auth_required` 和输入、输出限制。没有 RPC 执行脚本的入口。

监听成功后通过 `ws.log` 写入日志名 `telnet_debug` 的 INFO 记录，字段为 `message="telnet_debug listening"`、实际绑定的 `host` 和 `port`；配置端口为 0 时记录系统分配的端口，不输出 token。日志遵守现有等级、过滤和输出路由；绑定失败不写成功记录。`--mod telnet_debug --mod ws.telnet_debug` 复用同一单例，不重复执行初始化。显式请求的系统 module 启动失败时，即使应用还有任务，进程也会非零退出。

真实内置来源是当前二进制旁 `../modules/ws/telnet_debug/current` 的完整构建代，未把 WS 源码嵌入二进制。部署时保留其代目录和 `bin/ws`、`lib/libwsio.*` 的相对布局；业务 `module_paths.ws` 不改变这个系统根。`telnet_debug`、`ws.telnet_debug` 是保留名称，不能写进配置 `modules` 冒名定义；内置 module 只支持单例。

无配置启动时，配置基目录为调用 cwd，但不会把整个 cwd 捕获为业务源码根。`log configure` 相对该目录读取配置，兼容 `execfile` 的默认脚本根也是该目录。终端单独捕获自己的真实构建代。

每次 init 先创建全量默认选项，合并首次 `module.load` 保存的 `options.args`，再通过 `conf.load_section("telnet_debug", options)` 覆盖。优先级为 **默认值 < load args < 配置段**。配置来自进程内所有成功的 `conf.load/open/reload`，按缓存的最新成功版本读取；无需每个 VM 各读一份文件。段可新增原本为 nil 的 token 字符串，最终仍执行已有的类型、未知字段、范围及非 loopback token 校验，全部成功后才绑定端口。

仅明确的`CONF_SECTION_NOT_FOUND`缺段被忽略；其他读取、转换或校验失败会使init失败，不把错误当作缺段。裸启动默认端口为`32323`；以下INI显式覆盖为`2323`，YAML则以同名映射`telnet_debug:`提供字段：

```ini
[telnet_debug]
host=127.0.0.1
port=2323
max_clients=4
```

配置只在本次 init 读取一次。运行中重新载入文件不会自动切换监听、token 或额度；已 READY 实例重复 `module.load` 也不会切换。重启保留最初 load args，但用最新缓存段重新覆盖；成功删除该段后再重启会恢复原 args 和默认值。通过 CLI `--mod` 先启动时，需在它之前通过可信启动配置或命令行预载配置段，不能依赖稍后业务的读取来改变已就绪实例。

下表是内置默认值，最终可能被显式 args 或配置段覆盖：

| 字段 | 默认值 | 范围与含义 |
|---|---|---|
| `host` | `127.0.0.1` | 数字 IPv4/IPv6，使用 `ws.net` 绑定，不进行 DNS 查询 |
| `port` | `32323` | 0..65535；0 让系统分配端口，可通过 RPC status 查询 |
| `token` | 无 | 配置时为 1..4096 字节；非 loopback 监听至少 16 字节 |
| `max_clients` | `4` | 1..64，满额时立即关闭新连接 |
| `idle_timeout_ms` | `300000` | 1..3600000，等待读取的空闲超时，毫秒 |
| `write_timeout_ms` | `5000` | 1..60000，每个最多 4096 字节写入的超时，毫秒 |
| `max_line_bytes` | `8192` | 1..65536，超过后关闭会话 |
| `max_output_bytes` | `65536` | 1024..1048576，单次命令输出编码后的字节上限，包含截断标记 |

统计默认关闭。`stats on` 显式启用；`stats off` 关闭；`stats status` 查询。关闭时 `memory`、`cpu` 提示启用操作，list/status 的附加指标显示 `n/a`。CPU 由前后快照计算，不重置全局计数；统计世代或目标实例世代改变时不计算错误百分比。这里的 CPU 是 WS 任务执行时间，一个核心为 100%，不代表系统内核、空闲等待或全部进程 CPU。

输入 `help` 查看每个命令的简明用途和语法，输入 `help COMMAND` 查看该命令的参数、子命令、默认值、前提、结果语义和示例。例如：

```text
ws> help
ws> help log
ws> help exec
ws> help restart
ws> help help
```

帮助名称与实际命令一样区分大小写，使用小写；未知名称明确返回 `unknown help topic`，多余参数提示 `help [COMMAND]`。未认证时只列出并开放 `help`、`auth`、`quit` 的帮助；其他已知管理主题提示 `AUTH_REQUIRED`，不改变认证状态。查询帮助不会执行目标命令、开启统计或输出真实 token，仍遵守终端 `max_output_bytes` 编码预算。`help exec` / `help execfile` 同时显示当前会话的输入、输出额度，其他默认值与实际宿主 API 保持一致。

| 命令 | 行为 |
|---|---|
| `help [COMMAND]` | 总览全部可用命令，或查看指定命令的详细说明；`help log` 包含全部已实现日志子命令 |
| `quit` | 关闭当前会话，不停止框架进程或业务 module |
| `auth TOKEN` | token 字符串精确比较；连续三次失败关闭连接 |
| `list [DEFINITION]` | 列出全部实例或指定定义下实例 |
| `status INSTANCE` | 查询精确实例的基础状态和启用后的指标 |
| `memory [INSTANCE]` | Lua 堆、ByteBuf 保守计费和网络资源 |
| `cpu [INTERVAL_MS]` | 默认 1000 ms，1..10000；挂起当前会话任务后比较快照 |
| `stats on\|off\|status` | 显式控制附加统计 |
| `log status\|config\|reload\|config_status\|flush\|reset` | 复用原生日志管理协议 |
| `log configure FILE.yaml\|FILE.yml\|FILE.ini` | 通过 `ws.conf` 只读解析最多 64 KiB 的配置数据，克隆后关闭句柄，再提交日志完整配置验证 |
| `log level LEVEL [NAME]` | 设置总等级，或指定日志名等级 |
| `log enable on\|off [NAME]` | 设置总开关，或指定日志名开关 |
| `log mute MS [NAME]`、`log unmute ID`、`log mutes` | 临时屏蔽、解除和查询规则 |
| `load NAME [ID]` | 按目录装载具名框架 module；指定 ID 使用 multiple 模式并等待 READY |
| `start NAME`、`stop INSTANCE`、`restart INSTANCE` | 接纳对应生命周期请求；不冒称已经排空或完成重启 |
| `exec INSTANCE -- SOURCE` | 在指定业务 VM 执行同一行的 WS 源码，分隔符后的源码不重新分词 |
| `exec INSTANCE` | 收集多行源码，`.end` 执行、`.abort` 放弃，总量最多 64 KiB |
| `execfile INSTANCE RELPATH` | 可选兼容命令，由宿主在 `admin_script_root`（默认配置目录，无配置时为调用 cwd）内读取原始 WS 文件，再在目标 VM 执行 |

普通参数支持单、双引号及反斜杠转义，不进行 shell、变量或命令展开。未认证时只允许 `auth`、`help`、`quit`；不回显、不记录 token 或命令文本。Telnet 是明文协议；默认只监听 loopback，远程连接应使用受信通道。

省略日志名时设置总开关或总等级；要单独设置默认日志，使用引号空串，例如 `log level warn ""`。带空格日志名同样使用引号。

`log configure` 不执行 WS/Lua 配置代码。文件遵循 `ws.conf.open` 的路径规则：相对运行配置文件所在目录，也可使用绝对路径；不受 `admin_script_root` 定位。返回的配置快照独立于已关闭的读取句柄，关闭句柄不会删除已提交的日志配置。格式、输出目标、滚动及渲染限制均可写入配置文件；YAML 保留数字和布尔类型，INI 的字符串与分段规则仍遵循 `ws.conf`。读取、解析或日志验证失败不提交半成品。

协议采用有限 NVT 命令行模式，兼容普通 TCP 行客户端：CR、LF、CRLF 和 CR-NUL 均提交命令；CR 立即提交，紧随其后的 LF/NUL 即使跨 TCP 分片也会被吞掉，不重复执行。支持 IAC-IAC、BS/DEL、Ctrl-U、IAC EC/EL，Ctrl-C/IP 放弃当前输入，Ctrl-D 关闭。协商 ECHO/SGA 后由服务端回显并支持字符输入与上下键历史；其余未知 DO/WILL 分别回复 WONT/DONT，不实现完整 ANSI 编辑或选项子协商。子协商只跳过，最多 1024 原始字节。输出规范化 CRLF/CR-NUL、转义 IAC，ESC 等控制字符以可见文本显示。规则依据 [RFC 854](https://www.rfc-editor.org/rfc/rfc854) 和 [RFC 855](https://www.rfc-editor.org/rfc/rfc855)。

每个会话使用一个框架子任务，顺序读、执行和写；不无限排队输出，ByteBuf 用完即关闭。慢客户端写失败或超时后关闭。停止、故障或重启 module 时宿主关闭其全部 socket，等待中的 accept/read/write 随之退出；不会循环重试已经关闭的监听器。框架的 `max_active` 必须给监听子任务、会话和管理 RPC 留出额度。

执行脚本使用宿主的默认超时、指令和临时内存预算；`max_output_bytes` 同时传给宿主。成功展示返回值的字符串表示，不能通过它传回任意对象。脚本在目标 VM 的受控环境执行，不自动访问业务函数的 lexical local/upvalue，也不恢复 `load`、`io`、`os` 或任意原生动态加载。预算不是阻塞原生 C 函数的操作系统抢占保证。客户端断线和执行任务取消的具体语义以 `ws.admin` 文档为准。

优先直接输入脚本，不需要配置 `admin_script_root` 或上传脚本文件：

```text
ws> exec room#7 -- local m=require("ws.module"); print(m.self()); return 6*7
ws> exec room#7
...> local m=require("ws.module")
...> print(m.self())
...> return 6*7
...> .end
```

`execfile` 保留给需要已有文件的用法；直接执行与文件执行均在指定目标 VM 中进行，不会把终端的管理权限转交给目标。

完整 API 参数及错误约定见离线入口 `docs/api/index.html`。公开参数类型为 SDK 的 `WsTelnetDebugOptions`；本目录 `types.wd` 仅供该 module 内部编译，不作为可值导入的类库发布。

## 运行中信号开启

更新后的服务默认接收 SIGUSR1；在初始 cwd 的 `debug.conf` 中通过 `[debug] module=telnet_debug` 或 `module=http_debug` 选择本模块，并在对应 `[telnet_debug]` / `[http_debug]` 配置段设置参数。文件缺失时选择 Telnet；READY 实例重复触发不重新初始化，关闭后可再触发。`--debug-signal USR2` 改选信号，`--no-signal-debug` 完全关闭。配置接受遵循全局缓存规则，后续错误不撤销已接受段；信号到达不表示加载完成。入口关闭/旧版本进程收到用户信号可能退出。完整配置、失败与调度边界见 [信号调试 API](../../docs/api/index.html#signal-debug-startup)。

业务模块通过 `ws.debug.register` 注册工具，使用 `tools [INSTANCE]` 查询，
`tool INSTANCE TOOL COMMAND [--key VALUE] [--confirm]` 执行。与Web共用同一份业务回调。
上下键切换当前连接历史，支持恢复输入草稿；最多100条/64KiB，不保存auth或exec源码，
`history clear` 清空，断开释放。支持Telnet ECHO/SGA协商；客户端需支持字符模式才能即时操作方向键。
完整示例见 `examples/debug_tools/README.md`。

`start NAME [INSTANCE]` 只查已登记的定义（启动配置modules或此前module.load），不搜索源码。
多例可用 `start worker worker-east` 指定全局唯一名称；省略时自动编号，停止/失败记录也保留名称。
单例仍使用定义名；精确命名的实例可直接status/stop/restart。示例见 `examples/named_instances/README.md`。
