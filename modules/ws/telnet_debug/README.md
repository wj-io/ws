# ws.telnet_debug

这是按需启动的内置系统管理 module，WS 实现位于本目录。监听、会话、Telnet 解析和命令均使用 WS；`ws.admin` 提供运行时管理和目标 VM 脚本执行。框架只为真实内置来源自动授予管理权限，无需额外设置 `admin_modules`。该配置仍可授权自定义管理实例，业务源码不能仅凭同名取得内置身份。

先 `make` 构建，使用默认参数直接启动，不需要应用配置文件：

```sh
WS=$(make -s print-ws-path)
"$WS" --mod telnet_debug
# 另一终端：telnet 127.0.0.1 2323
```

也可随应用配置一起启动：

```sh
"$WS" --mod telnet_debug examples/demo/runtime.ws
```

`--mod` 可重复，首版系统 catalog 仅有 `telnet_debug`，别名为 `ws.telnet_debug`。CLI 使用该 module 的默认参数；需修改监听地址、端口或口令时，在应用启动任务中按需装载：

```ws
local module = require("ws.module")

local function init()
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

启动参数由首次 `module.load` 的 `options.args` 提供。CLI 加载后，重复 `module.load` 沿用同一实例，不修改已经生效的参数：

| 字段 | 默认值 | 范围与含义 |
|---|---|---|
| `host` | `127.0.0.1` | 数字 IPv4/IPv6，使用 `ws.net` 绑定，不进行 DNS 查询 |
| `port` | `2323` | 0..65535；0 让系统分配端口，可通过 RPC status 查询 |
| `token` | 无 | 配置时为 1..4096 字节；非 loopback 监听至少 16 字节 |
| `max_clients` | `4` | 1..64，满额时立即关闭新连接 |
| `idle_timeout_ms` | `300000` | 1..3600000，等待读取的空闲超时，毫秒 |
| `write_timeout_ms` | `5000` | 1..60000，每个最多 4096 字节写入的超时，毫秒 |
| `max_line_bytes` | `8192` | 1..65536，超过后关闭会话 |
| `max_output_bytes` | `65536` | 1024..1048576，单次命令输出编码后的字节上限，包含截断标记 |

统计默认关闭。`stats on` 显式启用；`stats off` 关闭；`stats status` 查询。关闭时 `memory`、`cpu` 提示启用操作，list/status 的附加指标显示 `n/a`。CPU 由前后快照计算，不重置全局计数；统计世代或目标实例世代改变时不计算错误百分比。这里的 CPU 是 WS 任务执行时间，一个核心为 100%，不代表系统内核、空闲等待或全部进程 CPU。

| 命令 | 行为 |
|---|---|
| `help`、`quit` | 查询帮助、关闭当前会话 |
| `auth TOKEN` | token 字符串精确比较；连续三次失败关闭连接 |
| `list [DEFINITION]` | 列出全部实例或指定定义下实例 |
| `status INSTANCE` | 查询精确实例的基础状态和启用后的指标 |
| `memory [INSTANCE]` | Lua 堆、ByteBuf 保守计费和网络资源 |
| `cpu [INTERVAL_MS]` | 默认 1000 ms，1..10000；挂起当前会话任务后比较快照 |
| `stats on\|off\|status` | 显式控制附加统计 |
| `log status\|config\|reload\|file_status\|flush\|reset` | 复用原生日志管理协议 |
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

协议采用有限 NVT 行模式，兼容普通 TCP 行客户端：支持分片 CRLF、裸 LF、独立 CR-NUL、IAC-IAC、BS/DEL、Ctrl-U、IAC EC/EL，Ctrl-C/IP 放弃当前输入，Ctrl-D 关闭。CR-NUL 不提交命令。未知 DO/WILL 分别回复 WONT/DONT；不启用远程回显，不实现完整 ANSI、历史或选项子协商。子协商只跳过，最多 1024 原始字节。输出规范化 CRLF/CR-NUL、转义 IAC，ESC 等控制字符以可见文本显示。规则依据 [RFC 854](https://www.rfc-editor.org/rfc/rfc854) 和 [RFC 855](https://www.rfc-editor.org/rfc/rfc855)。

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
