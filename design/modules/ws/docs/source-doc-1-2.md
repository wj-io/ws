> 来源 `README.md`；SHA-256 `36d2259c284c3ed7b00ba7989f1d116f967c5ff51c4610a37e2d37bee3ba3a6b`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。

完整例子见 [examples/network](examples/network/README.md)，资源与生命周期方案见 [NIO 设计](docs/design/ws_nio_design.md)，参数和默认值见 [API 手册](docs/api/index.html)。本地已验证 macOS kqueue；Linux epoll 由新增的双平台 CI 覆盖，当前工作环境尚未执行 Linux 测试。

## 应用目录与配置

完整示例见 [examples/demo/runtime.ws](examples/demo/runtime.ws)。`source_root` 相对配置文件目录解释；普通服务直接从WS源码根自动准备内部缓存，不要求预构建。`entry_script` 使用原 `.ws` 身份，通过真实 map 定位生成实现。`ws check/build` 可用于提前验证，运行不依赖其输出。

```text
app/
  runtime.ws
  modules/
    config/package.wd     return { module = "config" }
    config/main.ws
    room/package.wd       return { module = "room" }
    room/main.ws
    common/package.wd     return { public = true }
    common/math.ws
```

```ws
-- app/runtime.ws：可信控制面配置，与业务VM分开编译/执行
return {
    source_root = "modules",
    call_timeout_ms = 5000,
    max_instances = 256,
    modules = {
        config = {
            instance_mode = "singleton",
            entry_script = "config/main.ws",
            auto_restart = true,
            restart = { min_delay_ms = 20, max_delay_ms = 1000, max_attempts = 5 },
        },
        room = {
            instance_mode = "multiple",
            entry_script = "room/main.ws",
            routing = { mode = "push", strategy = "round_robin" },
            mq_capacity = 128,
            mq_bytes = 1024 * 1024,
            max_payload_bytes = 64 * 1024,
            max_active = 64,
            max_sessions = 128,
        },
    },
    shared = {
        global_config = { publisher = "config", max_bytes = 16 * 1024 * 1024 },
    },
    start = { {name = "config"}, {name = "room", id = 17}, {name = "room"} },
}
```

业务入口返回普通导出表。`init(args)` 可省略；有它时，返回后实例才进入 READY。`dispatch(command, ...)` 处理 lua 协议消息。只执行启动任务的 module 可省略 dispatch。自定义导出名使用 `startup_export`、`dispatch_export`。

首轮定义名限制为不超过 80 字节的 ASCII 字母、数字、下划线、点和短横线；`#` 留作实例编号分隔符。路由名必须是字符串，不接受内嵌 NUL 或数字自动转名。

`package.wd` 是受限字面量声明，不执行 Lua 代码。首轮解析支持字符串 module 或 `public=true` 二选一、普通单/双引号及行注释；转义字符串和长注释尚未支持。子目录声明完整覆盖父声明，无归属拒绝加载。公共代码不能继承调用方身份来导入其私有文件。

## 业务 API速查（Lua兼容片段）

以下零散片段保留Lua兼容写法，未逐条独立严格WS类型检查；它们不是可直接执行的完整入口。副作用调用放在init/消息处理任务中；可构建运行的WS版本见[全部示例](examples/README.md)。

```lua
local module = require "ws.module"
module.self()                             -- 如 room#17
module.call("room#17", "lua", "query", id) -- 挂起并等待自动回复；失败抛 Lua 错误
module.call_timeout(100, "room", "lua", "query", id)
module.send("room", "lua", "notify", data) -- 接纳成功 true；拒绝 nil, error
module.sleep(10)                          -- 单调时钟，毫秒
module.spawn_child(function(...) end, ...) -- 本 VM 的函数、参数引用和 nil 位置保持
module.start("config")
module.spawn("room", { id = 19, args = {} })
module.status("room#17")
module.list("room")
module.stop("room#17")                    -- 排空；后续可查询 CLOSED
module.restart("room#17")                 -- 接纳异步重启；保留编号/原参数，随后查询 pending 与状态
module.fail("reason")                     -- 按单例监督策略处理
module.stats()                            -- 消息/RPC数量、实例数和未释放 Call 数
```

RPC 参数/结果采用受限数据编码，保留中间及末尾 nil、整数/浮点和二进制字符串。跨 VM 仅允许 ByteBuf 作为 userdata 例外，经原生快照共享；拒绝函数、协程、其他 userdata、元表及循环；同 VM 的普通函数调用不经过编码，spawn_child 也保留本地对象身份。等待操作只能在框架任务中执行，并在投递前检查当前是否允许 yield。普通用户 coroutine 可用于局部计算；框架任务的 coroutine 不允许业务直接 resume/close。

pull 模式把 `routing.mode` 设为 `pull`，在启动任务中登记：

```lua
module.consume {
    protocol = "lua",
    max_inflight = 4,
    handler = function(command, ...) return handle(command, ...) end,
}
module.pause_consumer()
module.resume_consumer()
```

组请求未领取时不绑定实例，领取后不自动重投。组 MQ 容量同时计入待领和已领任务，已领任务结束后才返还额度。精确 # 请求留在对应实例 MQ，仍受该消费者的暂停/credit 约束；本地与组队列轮换获得处理机会。timeout 结束等待，不撤销已执行的业务效果，也不重放已领请求。

共享数据在普通任务中使用，加载业务源码期间读写会拒绝：

```lua
local shared = require "ws.shared"
-- 只有配置指定的实际发布者能取得 WriterHandle
local writer = shared.writer("global_config")
writer:publish({limits = {online = 10000}}, writer:version())

-- 其他 VM 直接读；没有 RPC/消息
local config = shared.open("global_config")
local value, version = config:get("limits", "online")
do
    local snapshot <close> = config:snapshot()
    local limits = snapshot:root().limits
    assert(limits.online == snapshot:get("limits", "online"))
end -- 显式关闭会使该快照的所有子视图/迭代器失效
```

缓存 SharedHandle 仍读最新值；缓存子视图保持取出时的版本。父快照仅被 GC 时，仍存活的子视图继续保活旧版。发布者崩溃保留最后值，新实例取得新写世代。数据更新不跟随代码版本回退，不提供代码与全局数据的联合事务。

## 配置文件与 shared 发布

`ws.conf` 同时支持 YAML 和 INI，按扩展名自动选择：`.yaml/.yml` 不区分大小写，其余文件名使用 INI。YAML 适合嵌套对象和数组，INI 适合简单键值。两者都是纯数据，不执行 Lua；相对路径以可信`runtime.ws`（兼容`runtime.lua`）所在目录为准。配置每次 reload 都从当前磁盘读取，可以发现编辑器原子替换后的文件。

优先用 `conf.load(filename, obj, section1, sectionobj1, ...)`：对象先写默认值，文件只覆盖已配置字段，之后直接访问对象。下面两个文件表达相同覆盖：

```yaml
# app.yaml
server:
  port: 8081
  region: local
names: [alpha, beta]
```

```ini
# app.ini
[CONF]
server.port=8081
server.region=local
names=alpha,beta
```

```lua
local conf = require "ws.conf"
local obj = {server={port=8080, region="default"}, names={"fallback"}, timeout=30}
return {init=function()
    local ok, err = conf.load("app.yaml", obj)
    assert(ok, err)
    assert(obj.server.port == 8081) -- number，按默认类型转换。
    assert(obj.timeout == 30)     -- 未配置，保留默认值。
end}
```

例如默认 `obj.a.b.c = 12`，INI 可直接写 `a.b.c=13`（不必加 `[CONF]`），加载后直接读取 `obj.a.b.c == 13`。额外分段使用 `conf.load("app.ini", obj, "DATABASE", database)` 绑定到另一个已有默认值的对象。映射递归覆盖、数组整体替换；加载失败时所有传入对象保持原值。根与分段对象必须是映射，目标树无元表、无环且没有重复子表引用，只包含有限的纯数据。

需要 shared 发布或自动重载时，接收可选第三返回值并保存句柄：

```lua
local conf = require "ws.conf"
local obj = {server={port=8080}, enabled=true}
local cfg
return {init=function()
    local ok, err
    ok, err, cfg = conf.load("app.yaml", obj)
    assert(ok, err)
    local version, publish_err = cfg:publish("app_config")
    assert(version, publish_err)
    local task, watch_err = cfg:watch({interval_ms=500})
    assert(task, watch_err)
end}
-- runtime.lua 中需登记当前实例 config 为发布者：
-- shared={app_config={publisher="config",max_bytes=16777216}}
```

其他 module 在任务中用 `shared.open("app_config"):get("server","port")` 直接读最新值，不通过 `module.call`，也不复制整棵配置。旧 SharedSnapshot/SharedView 保持原版本。命名分段在共享数据中使用调用时传入的分段名作为键。可运行示例见 [examples/config/runtime.ws](examples/config/runtime.ws)。

`cfg:reload()` 返回 `changed,version`，失败返回 `nil,error`。只有完整读盘、解析、类型转换、全局缓存准备及 shared CAS 发布成功后，才同步提交所有绑定对象、本地快照、全局分段与共享版本；这些检查失败保留上一份成功配置。对象的根与可复用嵌套 table 保持身份。每次重载从首次 `conf.load` 开始时的默认值构造结果，因此删除文件中的字段会恢复原默认值；重新调用 `conf.load` 则使用对象当前值作为新的默认值。字节未变不产生新版本，`cfg:reload(true)` 可强制重新解析环境并发布。外层管理脚本仍可能在整笔提交后被执行预算中断，不能根据脚本报错推断配置未更新。

所有业务 `conf.load/open` 和成功提交的 `reload` 都将文件分段保留在进程缓存中。其他 module 可用自己的默认值直接读取，无需 MQ 或再次读文件：

```ws
local conf = require("ws.conf")
return {init=function()
    local options: {string:any} = {port=2323, max_clients=4}
    local ok, err, version = conf.load_section("telnet_debug", options)
    assert(ok, err)
    print(options.port, version)
end}
```

段名不区分大小写；同名段选择最近成功接受的整个段，缺省字段沿用读取者默认值。源文件的新版本删除段后回退到其他文件保留的段；关闭句柄或停止发布 module 不删除缓存。读取结果是当前 VM 的快照，重新调用才读取新配置。`conf.parse` 不发布缓存。

`runtime.ws` 的 `conf_files={"app.ini","local.yaml"}` 或可重复的 `--conf FILE` 可在任何 module 启动前预载。先读取 `conf_files`，再按 CLI 顺序读取；相对路径以运行配置目录为准，无配置文件时使用 cwd：

```sh
WS=$(make -s print-ws-path)
"$WS" --conf app.ini --mod telnet_debug
```

Telnet 每次启动/重启按 **默认值 < 原 load args < 全局 telnet_debug 段** 合并并校验。重载配置不会切换当前监听和 token，下一次重启才应用；`help` 列出用途与语法，`help COMMAND` 查看详细参数和示例。

`cfg:status()` 查看状态，`cfg:unwatch()` 停止监控，`cfg:close()` 关闭本地句柄；传入对象及已发布 shared 保留最后成功值。默认每秒轮询一次，一个文件使用一个 module 子任务，不创建 OS 线程。显式设置 `--max-steps` 时，监控也受该预算约束；停止监控或 module 排空时，等待任务在最多 100ms 的分段唤醒后退出，实际读盘仍按完整轮询间隔执行。

`conf.parse`/`conf.open` 保留显式 `defaults`、`types`、`required`、`validate` 等高级选项；`parse` 默认 INI，可传 `{format="yaml"}`，`open` 按扩展名选择，也可显式指定格式。INI 未提供目标类型时保持原有字符串解析行为，YAML 按标量类型解析。完整参数、变量展开、YAML 子集与错误行为见 [配置 API](docs/api/index.html#system-conf)。

## 日志

`ws.log` 在各 VM 共用一份宿主配置，默认以 info 等级写入 stderr。日志名是逻辑分类，空字符串或 nil 使用默认名 default；文件路径另行配置。设置与写入请放在 init、dispatch 等任务中，源码加载/prepare 阶段禁止调用。

可直接运行 [examples/logging/runtime.ws](examples/logging/runtime.ws)：在仓库根目录执行 `build/<platform>/bin/ws examples/logging/runtime.ws`，终端可见默认日志，审计日志写入 `build/logging-example.log`。

```lua
local log = require "ws.log"
return { init = function()
    _G.app = {region = "cn-east"}
    log.set_level("debug")
    log.set_name_level("audit", "info")
    log.set_limits({max_depth = 3, max_table_items = 64, max_string_bytes = 1024})
    log.set_format("{sys.time} [{sys.level}] [{sys.name}] {sys.moduleid} "
        .. "thread={sys.thread} co={sys.coroutine} {sys.file}:{sys.line} "
        .. "region={global.app.region} {fields}")
    -- 缺失的 logs/ 目录会自动创建；不指定独立目标的名字继续使用默认 stderr。
    log.set_output("audit", {
        type = "file", filename = "logs/audit.log",
        max_bytes = 10 * 1024 * 1024, interval = "day", max_files = 7,
    })
    local ok, err = log.info("audit", "action", "login", "user", {id = 42})
    assert(ok ~= nil, err)
end }
```

等级为 debug、info、warn、error，总等级和日志名等级都须通过才渲染对象。表和全局变量使用原始读取，不执行元方法。Lua 仍会先求值函数实参，昂贵对象构建可先用 `log.is_enabled(name, level)` 判断。moduleid 是 `room#17` 这样的实例名，系统还提供 VM 世代、进程号以及最近 Lua 调用的文件和行号。

默认展开 3 层 table（根 table 计第 1 层），每表最多 64 个键值对、每个业务字符串最多 1024 输入字节。一次写入的字段及全部 global 占位符共用 256 个值节点预算；整条物理记录（含换行）默认上限 16 KiB。达到上限会停止继续遍历或渲染并显示对应标记，避免巨型对象占用过多 CPU 和输出空间。

`log.set_limits` 可部分更新这些规则：深度 0..16、每表项数 1..1024、字符串字节 16..65536、总节点 1..4096、整行字节 128..65536。深度 0 隐藏全部 table 内容，其他规则不提供无限制模式。参数错误时整次更新不生效；`log.set_limits(nil)` 恢复全部默认值，`log.get_limits()` 返回当前配置的独立 table 快照。配置跨 VM 共用，每条日志取得格式和限制的一致快照。

文件追加写入，大小条件与本地日历日/小时条件任一满足时在下一条写入前滚动；`max_bytes=0`、`interval="none"` 分别关闭对应条件。归档为 `.1`（最新）至 `.N`，`max_files` 不含当前文件，0 表示不保留归档。单条超过滚动阈值的日志可完整写入空文件，但仍受上述渲染限制约束。替换目标前会检查新配置，失败保留旧目标。`log.set_output("audit", nil)` 清除独立目标并恢复默认回退输出，`log.set_output(nil, nil)` 将默认目标重置为 stderr。

当前同步输出：终端直接 write，文件逐条写入并 fflush；不 yield，不执行 fsync，也没有异步写盘线程。写入成功返回 true、被过滤返回 false、I/O 失败返回 nil,error；配置参数错误抛 Lua 错误。终端管道关闭时返回 LOG_IO，不因本次日志写入的 SIGPIPE 终止 ws，也不改变进程全局信号处理器。`log.flush` 对终端为空操作，不刷新宿主 print/C stdio 缓冲。多个进程不要共同管理同一日志文件。完整格式占位符、输出选项和失败行为见 [日志 API](docs/api/index.html#system-log)。

## 日志控制与配置重载

[日志控制样例](examples/log_controls/README.md) 演示 YAML/INI、洪泛摘要、临时屏蔽和运行开关。洪泛保护默认关闭，按需启用；位置按日志名、源码文件、行号和等级划分，过滤在对象展开之前完成。

```lua
local log = require "ws.log"
-- 在 init/dispatch 等任务中调用
log.configure {rate_limit={enabled=true,rate=100,burst=200,summary_interval_ms=10000}}
local mute_id = log.mute({name="network",level="warn"},30000)
log.set_name_enabled("audit",true)
log.set_level("debug")
log.unmute(mute_id)
log.reset() -- 清除运行时覆盖，恢复 [log] 基线；临时屏蔽单独管理
```

启动配置通过 `conf_files={"settings.yaml"}` 或 CLI `--conf settings.yaml` 统一预载。YAML 使用 `log:` 映射，INI 使用 `[log]`。顺序为统一配置预载 → 日志读取 `[log]` → 其他运行时内容与 module 初始化；段缺失用内置默认，非法日志配置在业务执行前终止启动。日志不单独读盘或监听文件，已移除 `logging`、`--log-config` 和 `--log-watch-ms`。管理后台的重载基线只重新读取已接受缓存，需要先通过 `ws.conf` 提交新的文件代。

日志运行时控制使用业务 `ws.log` API 或 Web/Telnet 管理后台；配置文件由 `ws.conf` 统一接受，日志只在启动或显式重载时读取已接受的 `[log]`，无需管理 socket。

全部日志写文件可在 `[log]` 中设置 `output={type="file",filename="logs/service/service.log",interval="day",max_bytes=104857600,max_files=100,max_age_days=14}`。缺失目录自动创建，按本地日期及大小分卷，按数量/年龄清理数字归档；配置文件的 YAML/INI 完整示例见日志 API 页首。 要同时输出到终端，再独立设置 `console={enabled=true,stream="stderr"}`；默认关闭附加终端，关闭它不会改变文件路由。



## 编辑器识别与多进程WS调试

仓库的 `.luarc.json` 引用 [stubs/](stubs/README.md)，为 `ws.module/log/conf/shared/test` 提供补全和参数说明；EmmyLua 可把此目录作为外部库。声明由 API 文档数据生成，不加入生产加载路径。新增 API 后执行 `make docs stubs`，检查使用 `make check-docs check-stubs`。

[统一VSCode插件说明](extensions/ws-language/README.md) 和 [可运行调试样例](examples/debugging/README.md) 给出安装步骤。先执行 `make examples vscode-extension`，在 VSCode 从本地 VSIX 安装插件，然后执行 **WS: Start Debug Listener**。将输出面板中的 socket 路径用于多个终端：

```sh
WS=$(make -s print-ws-path)
"$WS" --debug-connect SOCKET --debug-wait examples/debugging/runtime.ws
"$WS" --debug-connect SOCKET --debug-wait examples/debugging/runtime.ws
```

各 PID 为独立会话，暂停一个不影响其他进程。当前单 worker 在断点时暂停该进程全部业务任务，并冻结 RPC/sleep/restart 的逻辑计时；管理请求仍可响应。支持无条件行断点、暂停/继续、单步、调用栈、局部变量/upvalue/全局变量和捕获源码。变量只读，未提供任意表达式执行；条件断点、日志断点及变量修改尚未支持。调试与性能采集互斥。分离外部attach会恢复业务且不杀进程；统一插件launch会话拥有其子进程，停止时先SIGTERM再按期限SIGKILL。未启用调试时不安装 LINE hook。

## 异常诊断

Lua 初始化、任务执行和协程关闭的错误位于保护边界。未处理任务错误输出 module、incarnation、task 和可用源码栈；被调用方处理器错误仍可由 `pcall(module.call,...)` 捕获。GC finalizer 和新增 close 错误会被报告，普通业务 `warn` 不会误判为 finalizer 失败。故障测试逐个拒绝 Lua 增长分配，核验无 panic 且 Lua 内存回收。

SIGSEGV、原生内存破坏等无法安全继续的错误，CLI尽力写入最小 `WS_FATAL` 诊断后保留原信号终止行为，由外部 supervisor 重启。不会把进程损坏当成可恢复 Lua 错误；SIGKILL 和系统 OOM killer 没有进程内拦截能力。已有 sanitizer/宿主信号 handler 保留。

## 测试与来源

`ws test` 让业务测试直接运行在真实框架中，不需要另装 Lua。默认每条 case 一个进程，unit 测试以被测 module 的身份访问私有源码，integration 测试通过真实 RPC 与 fixture 协作。示例见 [examples/testing](examples/testing/ws.tests.ws)，完整参数见 [测试 API](docs/api/index.html#system-testing)。

测试统一命名 `*.test.ws`，通过 `ws test --project DIR` 自动发现并构建到源码根 `.ws-test/current`。`--module NAME` 和 `--path PATH` 可重复；前者按 `package.wd` 的 module 名选择，后者按文件或目录选择，同时提供时取交集。没有配置也能跑 unit 测试，不启动生产 entry/init；integration 通过可选 `ws.tests.ws` 配置补充 runtime 和 fixture。

保留 `test.suite/case` API。普通 table 导出的测试助手可以被其他测试 `require "helper.test"` 引用，自动发现会跳过其空用例列表；module 私有边界继续有效。普通源码即使在测试构建中也不能引用测试文件或 `ws.test`。WS 编译与回退加载器在生产中拒绝 `*.test.ws`、`*.test.lua`，同时保留旧 `*_test.ws`、`*_test.lua` 禁令；配置标准加载入口及缓存/preload同样执行限制。业务 VM 的原生 Lua 加载及缓存不受这些检查约束。

默认没有测试时显示 `[no tests]` 并成功；显式 `--filter` 没有匹配仍返回2。可运行的正反样例见 [examples/test_loading](examples/test_loading/README.md)。

`*.gen.ws` 只由显式 `ws gen --project DIR` 发现执行，普通 build/run/test 不触发。生成器使用独立严格工具环境、文件I/O与进程预算，先检查全部选中工具，再按 module 和路径排序执行；失败停止后续工具，已写文件不承诺回滚。参见 [生成器样例](examples/generation/README.md)。

```sh
WS=$(make -s print-ws-path)
"$WS" test --project examples/testing/modules --module app
"$WS" gen --project examples/generation/modules --list --json
"$WS" gen --project examples/generation/modules
```

**报告默认不生成。** `ws test`、`ws bench` 只输出终端结果；显式添加 `--report-dir DIR` 才写入 `DIR/index.html`、`DIR/summary.json` 及按需的 case/profile 产物，不额外创建 run-id 子目录。隔离使用的临时配置目录在运行结束后回收。

```sh
WS=$(make -s print-ws-path)
"$WS" test --project examples/testing/modules --config examples/testing/ws.tests.ws
"$WS" test --project examples/testing/modules --config examples/testing/ws.tests.ws --list
"$WS" test --project examples/testing/modules --config examples/testing/ws.tests.ws --filter '*::计算金额'

# 显式生成离线报告
"$WS" test --project examples/testing/modules --config examples/testing/ws.tests.ws --report-dir build/test-report

# 基准：每个独立 repetition 内预热、重复测量，默认不写文件
"$WS" bench --project examples/testing/modules --config examples/testing/ws.tests.ws
"$WS" bench --project examples/testing/modules --config examples/testing/ws.tests.ws --report-dir build/bench-report

# 诊断轮与正常性能基线分开；选择一种采集模式
"$WS" test --project examples/testing/modules --config examples/testing/ws.tests.ws --profile lua-samples --report-dir build/flame-report
"$WS" test --project examples/testing/modules --config examples/testing/ws.tests.ws --profile calls --report-dir build/calls-report
```

Lua 火焰图使用指令样本，不能当作完整 CPU 栈采样；函数耗时曲线来自详细调用事件，可切换逐次调用及 1 秒窗口 mean/P50/P95。elapsed、on-worker 和可用的 thread CPU 分开显示，尾调用替换/不完整调用不混入完整调用曲线。采集/导出有固定容量，超限标记 PARTIAL；需要完整结果时加 `--require-complete-profile`。P99 要求每窗口至少 1000 个完整调用，当前导出上限 256 条达不到该门槛，因此不画该曲线，不用少量样本制造尾延迟结论。完整分配/GC 分析和原生 CPU 栈采样仍待扩展。

测试清单支持 `seed`（默认 1，范围 0..2147483647），启动每个测试 VM 时初始化 `math.randomseed`，报告记录环境、场景和数据摘要。无 profiler 的基准结果可用 `ws report` 做保守对比；至少需要各 3 次独立 repetition，缺元数据、数据不同或噪声过大时返回证据不足，不当作通过。

```sh
WS=$(make -s print-ws-path)
# 先显式保存两组相同场景/环境的数据；此处只选择 micro 场景
"$WS" bench --project examples/testing/modules --config examples/testing/ws.tests.ws --filter 'app/*::bench::*' --report-dir build/bench-baseline
# 修改被测业务代码后，保持输入、运行环境和参数一致
"$WS" bench --project examples/testing/modules --config examples/testing/ws.tests.ws --filter 'app/*::bench::*' --report-dir build/bench-current

# 默认只读并输出终端比较，不生成新文件
"$WS" report build/bench-current --baseline build/bench-baseline
# 显式生成比较报告；双门槛目前只支持 micro ns/op
"$WS" report build/bench-current --baseline build/bench-baseline \
  --max-regression-percent 5 --min-regression-ns 100 --report-dir build/bench-compare
```

未配置双门槛只说明结果可比较，不宣称性能达标；确认回归返回 1，格式/基础设施错误返回 2，环境或样本不足返回 3。比较 ws/Lua 实现升级时显式使用 `--compare-variable runtime`；默认 `code` 要求相同 ws 二进制与 ABI。RPC 吞吐可展示比较，但不能套用 ns/op 门禁。

生产 runtime 与测试 executor、普通 loader 与 mock loader 分别编译，普通业务执行不创建测试宿主、CaseContext 或测试 guard，生产 require 路径没有 override 查询。未启用 admin socket 或调试时不安装在线控制 hook；通用诊断空检查仍存在，不宣称所有诊断代码零开销。需要在线采集时显式启用本地控制：

```sh
WS=$(make -s print-ws-path)
# 终端一：正常业务运行，显式启用本地 Unix socket
"$WS" --admin-socket /tmp/ws-app.sock examples/monitoring/runtime.ws

# 终端二：默认只显示终端采集结果
"$WS" monitor --socket /tmp/ws-app.sock --duration-ms 1000
# 按单次观测时长筛慢函数，未指定 profile 时自动选择 calls
"$WS" monitor --socket /tmp/ws-app.sock --slow-ms 10 --duration-ms 1000
# 显式保存报告，阈值只停止采集，不终止业务
"$WS" monitor --socket /tmp/ws-app.sock --profile calls --duration-ms 1000 \
  --max-cpu-percent 90 --max-rss-mb 512 --max-profile-mb 16 --report-dir build/online-profile
```

admin socket 为 0600，拒绝覆盖已有路径。启用后增加 COUNT 安全点和控制轮询开销；长 Lua 循环能在安全点处理请求，任意不可返回的 C 调用或原生阻塞期间无法响应采集启动/停止。慢函数输出将完整调用最大时长与尚未完成的观测窗口分开，累计多次调用不等于单次慢调用。CPU 阈值以进程总 CPU、单核满载 100% 计；RSS 是进程当前驻留内存；collector 内存上限与控制 Lua/响应缓冲分别计算。RSS/profile 内存告警停采时先释放 collector，再返回带 `snapshot_omitted_for_memory=true` 的小 PARTIAL 结果，优先减少服务内存占用。详细范围见 [诊断 API](docs/api/index.html#system-diagnostics)。

后续完整目标和当前落地边界见 [ws 测试框架设计](ws_test_framework_design.md)、[ws 性能工具设计](ws_performance_tools_design.md)。

- [tests/test_runtime.py](tests/test_runtime.py)：独立进程黑盒验收，覆盖通信、队列、加载边界、共享数据、监督与错误路径。
- [tests/test_shared.c](tests/test_shared.c)：跨 VM、并发 publish/acquire、快照回收、预算、世代和 Lua 分配失败注入。
- [tests/test_log.py](tests/test_log.py)、[tests/test_log.c](tests/test_log.c)：日志筛选、上下文、输出路由、文件滚动与保留、I/O 失败、并发完整行和 Lua 分配失败清理。
- [tests/test_loader.c](tests/test_loader.c)：目录继承、来源鉴权、缓存、软链接、声明解析和底层捕获重用。
- [tests/test_testing.py](tests/test_testing.py)：真实 owner 测试、mock 权限、sticky 断言、fixture、watchdog、后台错误/泄漏、可选报告与 benchmark。
- [tests/test_hot_model.lua](tests/test_hot_model.lua)：热更新语义模型。手工 FunctionID/依赖/Cell 是实验输入；不表示业务源码已能热更。
- [vendor/lua/upstream.lock](vendor/lua/upstream.lock)：官方源码/测试归档 SHA-256 与逐文件清单。
- [patches/lua/series.json](patches/lua/series.json)：四项上游修复的顺序、来源提交与补丁哈希；官方 [5.5.1 bug 记录](https://www.lua.org/bugs.html#5.5.1)。
- [patches/lua/local-series.json](patches/lua/local-series.json)：WS 本地修复单独锁定；当前修复永久/瞬时 OOM 下格式化错误对象与错误码，回归见 [tests/test_lua_oom.c](tests/test_lua_oom.c)。构建不修改官方 vendor，也未声称该补丁已获上游采纳。

`tools/prepare_lua.py` 从干净 vendor 重建生成树，核验源码、测试和补丁；构建清单与独立版本字段在 `build/build-info.json`。业务装载和共享数据只使用 Lua 公开 C API；当前没有受管理对象/调用帧/GC 扩展补丁。

官方 public suite 在一次性副本中以 `_soft=true; _port=true` 运行，不改 vendor。尚未运行官方 internal/C 测试；macOS 缺少 `/dev/full`，仅该设备的 flush 测试块被显式报告跳过，其余适用 public tests 执行。上游测试不是我们的完整热更新验收替代品。

## 当前边界与接下来的工程

loader的源码捕获仍按实例隔离，限制64MiB总源码、4MiB单文件、16384项和64层；普通WS模块的编译代码缓存可跨实例/进程复用，业务VM状态不共享。运行期 require 可选择封存集合中的源码；自动静态依赖分析、运行时身份 sidecar 和细粒度多版本绑定待 M2/M3。原生共享配置仍是一份当前数据，不受源码捕获策略影响。

当前单 worker、内存 MQ、lua 一种协议，已提供同进程 TCP/UDP NIO，尚无 DNS/TLS、跨进程路由、持久队列、显式取消/ReplyToken、周期 timer 和完整维护 CLI。路由采用等权重、固定流量衰减窗口及可计量队列/任务压力，未实现业务权重和所有可调指标。停止是排空；实例名保留，尚无 remove/编号回收入口。重启预算目前按实例累计次数，滑动时间窗口和监督拓扑仍待实现。

共享统计已有版本、原生字节和 lease 数量；逐 Task/对象的完整持有链诊断、跨进程共享、多发布者和增量结构共享待扩展。当前测试覆盖共享/配置/日志接口和生产运行时 Lua 初始化与任务边界的 OOM 清理；宿主原生 malloc 的全部失败位置仍未穷举。

下一阶段按 [内核设计 M2–M4](lua_runtime_architecture.md#16-实施顺序与退出条件) 实现受管理函数、自动身份、真实 Cell/EnvironmentView/FrameBinding、源码批次 prepare/commit、引用迁移及回收观测。实验模型继续作为行为回归，不能用导出表替换或 VM 重启宣称完整热更新已经实现。

WS编译器核心位于 [src/compiler/core](src/compiler/core)，使用私有 `ws.compiler.core.*` 命名空间。它从Teal提交 `28b9e8148adf3aaec029c753c96034adcfd86c6b` 正式fork，保留MIT许可证和逐文件原始来源记录；当前Lua核心源码由本项目直接维护，不需要安装Teal或保留`vendor/teal`。来源版本与当前核心版本分别记录，迁移不会因此宣称为从零实现或改变既有类型语义。构建身份包含当前核心源码，未来修改核心会生成不同的编译器/产物身份。
