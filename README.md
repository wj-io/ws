# ws

自己的 Lua module 运行环境，使用 C17 与固定的 Lua 5.5.1。每个具名 module 实例拥有独立 VM；同进程实例通过 MQ 调用，通过原生共享数据直接读取公共配置。业务直接部署源码目录，用 `package.lua` 声明归属。

当前是 **M0 语义模型与 M1 首轮可运行实现**。已有原生执行器、加载器、通信、共享数据及验收场景；完整受管理 VM 热更新、NIO 和多 worker 尚待后续阶段。可执行程序的 `--version` 明确输出 `ManagedVM=false`，没有把模型注册成业务 `hot` API。

完整接口查询见 [HTML API 参考手册](docs/api/index.html)：按系统、模块和功能组织，支持离线搜索、状态筛选和样例复制。接口维护要求见 [AGENTS.md](AGENTS.md)。

## 构建与运行

需要 C17/POSIX 工具链、Make、Python 3.10+ 和 `patch`。已在 macOS arm64 / Apple Clang 21 验证。源码与测试归档已放入仓库，构建不访问网络，不使用系统 Lua 或系统 liblua。

```sh
make -j4
build/bin/ws --version
make demo
make test
make sanitize
make test-upstream
make docs
make check-docs
```

默认 `make` 只生成业务运行入口 `build/bin/ws`。Lua 已静态链接进 `ws`，部署时只需这个可执行文件和应用源码、配置，无需另带 `lua`。

`make test` 和 `make test-upstream` 会按需生成内部测试解释器 `build/tools/lua`，供热更新模型与上游测试使用，不属于业务发布文件。

demo 会输出 `DEMO_OK` 和 `ROOM_CONTINUATION_OK`。它创建 config、room#1、room#17、demo 四个独立 VM：旧请求等待时另一个处理器继续执行，配置发布后最新读取看到新版，先前快照保持旧版，精确路由与轮询分别生效。

`make sanitize` 在 `build/sanitize/` 单独重建全部 Lua 源码及框架，以 AddressSanitizer、UndefinedBehaviorSanitizer 和 Lua C API 检查运行同一套测试。`make clean` 只允许删除 `build/` 及其子目录。

执行器读取配置后运行到任务、定时等待与 MQ 耗尽再退出；失败返回非零。`--max-steps N` 限制调度轮次，不能抢占正在执行的 Lua 长循环或阻塞 C 调用。当前还不是接入网络后持续监听的服务进程。

## 当前能力

| 部分 | 已落地行为 |
| --- | --- |
| Lua 基线 | 官方 5.5.1 干净源码、归档/文件哈希锁、四项上游修复、有序补丁、生成构建指纹 |
| module | 每实例独立 Lua state；单例、多例、自动/指定正整数编号；精确名称与组名分开 |
| 加载 | 最近 `package.lua` 完整覆盖/继承；真实路径归属；公共源码；缓存前检查；生产禁止 `*_test.lua` 与 `ws.test`；隐藏原版装载入口 |
| 源码捕获 | 启动时两次扫描整个源码根并比较；运行期间从捕获内容加载；同实例重启复用原捕获字节 |
| 调度与通信 | 单 worker、协作 coroutine、实例 MQ、异步 call/自动 reply、send、sleep、超时、同实例 self-call |
| 组路由 | round_robin、least_traffic、least_load；精确目标不可用时不转投其他实例 |
| 主动消费 | 定义级组 MQ、消费者 credits、暂停/恢复；精确实例 MQ 单独归属，使用本实例 consumer 处理 |
| 共享数据 | 单发布者、原生不可变树、最新读取/固定快照、嵌套只读、版本 CAS、容量与租约回收 |
| 配置文件 | YAML/INI、默认对象绑定、点路径和分段；原子更新对象与 shared、手动重载和定时监控，失败保留旧数据 |
| 日志 | 具名四级日志、自动 module/线程/协程/源码上下文、格式与全局变量、终端/文件输出、按日/小时及大小滚动和归档保留 |
| 生命周期 | 启动、排空停止、停止后重启；单例失败退避重建；共享数据保留，实例世代变化 |
| 业务测试 | `ws test`、`ws.test`、私有 owner 单测、真实 RPC fixture、进程隔离、硬超时、断言/清理与基础泄漏检查 |
| 性能与报告 | `ws bench`、可选离线 HTML/JSON、Lua 指令火焰图、函数耗时散点、运行 trace；报告与采集默认关闭 |
| 在线诊断 | 显式 `--admin-socket` 开启本地控制，`ws monitor` 限时采集，支持 CPU/RSS/collector 内存阈值 |
| 热更新模型 | 独立实验模型验证稳定引用、旧依赖、Cell 身份、多代迁移与实际 GC；见下文限制 |

原生共享树只保存普通数据，不含任何 VM 的 table、字符串对象、闭包或指针。各 VM 的句柄不会全量复制数据；字符串转成普通 Lua string 时仍有本地存储成本。树按发布整份构建，字段索引采用排序键二分查找。被快照持有的旧版本继续计入预算，最后引用实际释放后才返还容量。

## 应用目录与配置

完整示例见 [examples/demo/runtime.lua](examples/demo/runtime.lua)。`source_root` 相对配置文件目录解释，`entry_script` 相对源码根解释；业务不需要执行编译或打包命令。

```text
app/
  runtime.lua
  modules/
    config/package.lua     return { module = "config" }
    config/main.lua
    room/package.lua       return { module = "room" }
    room/main.lua
    common/package.lua     return { public = true }
    common/math.lua
```

```lua
-- app/runtime.lua：受信任的启动配置，与业务 VM 分开执行
return {
    source_root = "modules",
    call_timeout_ms = 5000,
    max_instances = 256,
    modules = {
        config = {
            instance_mode = "singleton",
            entry_script = "config/main.lua",
            auto_restart = true,
            restart = { min_delay_ms = 20, max_delay_ms = 1000, max_attempts = 5 },
        },
        room = {
            instance_mode = "multiple",
            entry_script = "room/main.lua",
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

`package.lua` 是受限字面量声明，不执行 Lua 代码。首轮解析支持字符串 module 或 `public=true` 二选一、普通单/双引号及行注释；转义字符串和长注释尚未支持。子目录声明完整覆盖父声明，无归属拒绝加载。公共代码不能继承调用方身份来导入其私有文件。

## 业务 API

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
module.restart("room#17")                 -- 仅在停止/失败后重建
module.fail("reason")                     -- 按单例监督策略处理
module.stats()                            -- 消息/RPC数量、实例数和未释放 Call 数
```

RPC 参数/结果采用受限数据编码，保留中间及末尾 nil、整数/浮点和二进制字符串。跨 VM 拒绝函数、协程、userdata、元表及循环；同 VM 的普通函数调用不经过编码，spawn_child 也保留本地对象身份。等待操作只能在框架任务中执行，并在投递前检查当前是否允许 yield。普通用户 coroutine 可用于局部计算；框架任务的 coroutine 不允许业务直接 resume/close。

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

`ws.conf` 同时支持 YAML 和 INI，按扩展名自动选择：`.yaml/.yml` 不区分大小写，其余文件名使用 INI。YAML 适合嵌套对象和数组，INI 适合简单键值。两者都是纯数据，不执行 Lua；相对路径以 `runtime.lua` 所在目录为准。配置每次 reload 都从当前磁盘读取，可以发现编辑器原子替换后的文件。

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

其他 module 在任务中用 `shared.open("app_config"):get("server","port")` 直接读最新值，不通过 `module.call`，也不复制整棵配置。旧 SharedSnapshot/SharedView 保持原版本。命名分段在共享数据中使用调用时传入的分段名作为键。可运行示例见 [examples/config/runtime.lua](examples/config/runtime.lua)。

`cfg:reload()` 返回 `changed,version`，失败返回 `nil,error`。只有完整读盘、解析、类型转换及 shared CAS 发布成功后，才同步提交所有绑定对象、本地快照与共享版本；失败保留上一份成功配置。对象的根与可复用嵌套 table 保持身份。每次重载从首次 `conf.load` 开始时的默认值构造结果，因此删除文件中的字段会恢复原默认值；重新调用 `conf.load` 则使用对象当前值作为新的默认值。字节未变不产生新版本，`cfg:reload(true)` 可强制重新解析环境并发布。

`cfg:status()` 查看状态，`cfg:unwatch()` 停止监控，`cfg:close()` 关闭本地句柄；传入对象及已发布 shared 保留最后成功值。默认每秒轮询一次，一个文件使用一个 module 子任务，不创建 OS 线程。监控仍受 `--max-steps` 预算约束；停止监控或 module 排空时，等待任务在最多 100ms 的分段唤醒后退出，实际读盘仍按完整轮询间隔执行。

`conf.parse`/`conf.open` 保留显式 `defaults`、`types`、`required`、`validate` 等高级选项；`parse` 默认 INI，可传 `{format="yaml"}`，`open` 按扩展名选择，也可显式指定格式。INI 未提供目标类型时保持原有字符串解析行为，YAML 按标量类型解析。完整参数、变量展开、YAML 子集与错误行为见 [配置 API](docs/api/index.html#system-conf)。

## 日志

`ws.log` 在各 VM 共用一份宿主配置，默认以 info 等级写入 stderr。日志名是逻辑分类，空字符串或 nil 使用默认名 default；文件路径另行配置。设置与写入请放在 init、dispatch 等任务中，源码加载/prepare 阶段禁止调用。

可直接运行 [examples/logging/runtime.lua](examples/logging/runtime.lua)：在仓库根目录执行 `build/bin/ws examples/logging/runtime.lua`，终端可见默认日志，审计日志写入 `build/logging-example.log`。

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
    -- 启动 ws 前创建 logs/；不指定独立目标的名字继续使用默认 stderr。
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

## 测试与来源

`ws test` 让业务测试直接运行在真实框架中，不需要另装 Lua。默认每条 case 一个进程，unit 测试以被测 module 的身份访问私有源码，integration 测试通过真实 RPC 与 fixture 协作。示例见 [examples/testing](examples/testing/ws.test.lua)，完整参数见 [测试 API](docs/api/index.html#system-testing)。

生产运行 `ws CONFIG.lua` 时，启动配置、module 入口或 `require` 目标的文件名以 `_test.lua` 结尾就会在执行前被拒绝，报告 `TEST_SOURCE_FORBIDDEN`。配置 state 中正常的 `require`、`loadfile`、`dofile` 文件加载入口也执行同样检查。检查区分大小写，同时检查请求路径和解析后的真实文件名；软链接与业务源码已有缓存不能绕过。生产 `require "ws.test"` 固定报 `TEST_MODE_REQUIRED`，配置 state 中也在查询 `package.loaded`/`package.preload` 前拒绝，业务目录中的同名文件不能替代它。`ws test`、`ws bench` 使用独立测试加载器，允许加载这些测试源码和 `ws.test`。

可运行的正反样例见 [examples/test_loading](examples/test_loading/README.md)，使用 `python3 examples/test_loading/run.py` 一次验证生产拦截与测试模式例外。

源码根中保留测试文件不会使普通应用启动失败；源码捕获仍会读取它们，但生产加载器不编译或执行它们。建议测试文件统一命名为 `*_test.lua`；其他名称（例如 `tests.lua`）不受此后缀规则保护，这项限制也不识别普通 `.lua` 文件中是否含有测试逻辑。

启动配置仍是受信任 Lua，保留 `io`、`load` 等控制能力。上述规则约束正常文件加载入口，不构成操作系统沙箱，也不追踪经 `io` 读取后交给 `load(reader)` 的源码来源。

**报告默认不生成。** `ws test`、`ws bench` 只输出终端结果；显式添加 `--report-dir DIR` 才写入 `DIR/index.html`、`DIR/summary.json` 及按需的 case/profile 产物，不额外创建 run-id 子目录。隔离使用的临时配置目录在运行结束后回收。

```sh
build/bin/ws test --config examples/testing/ws.test.lua
build/bin/ws test --config examples/testing/ws.test.lua --list
build/bin/ws test --config examples/testing/ws.test.lua --filter '*::计算金额'

# 显式生成离线报告
build/bin/ws test --config examples/testing/ws.test.lua --report-dir build/test-report

# 基准：每个独立 repetition 内预热、重复测量，默认不写文件
build/bin/ws bench --config examples/testing/ws.test.lua
build/bin/ws bench --config examples/testing/ws.test.lua --report-dir build/bench-report

# 诊断轮与正常性能基线分开；选择一种采集模式
build/bin/ws test --config examples/testing/ws.test.lua --profile lua-samples --report-dir build/flame-report
build/bin/ws test --config examples/testing/ws.test.lua --profile calls --report-dir build/calls-report
```

Lua 火焰图使用指令样本，不能当作完整 CPU 栈采样；函数耗时曲线来自详细调用事件，可切换逐次调用及 1 秒窗口 mean/P50/P95。elapsed、on-worker 和可用的 thread CPU 分开显示，尾调用替换/不完整调用不混入完整调用曲线。采集/导出有固定容量，超限标记 PARTIAL；需要完整结果时加 `--require-complete-profile`。P99 要求每窗口至少 1000 个完整调用，当前导出上限 256 条达不到该门槛，因此不画该曲线，不用少量样本制造尾延迟结论。完整分配/GC 分析和原生 CPU 栈采样仍待扩展。

测试清单支持 `seed`（默认 1，范围 0..2147483647），启动每个测试 VM 时初始化 `math.randomseed`，报告记录环境、场景和数据摘要。无 profiler 的基准结果可用 `ws report` 做保守对比；至少需要各 3 次独立 repetition，缺元数据、数据不同或噪声过大时返回证据不足，不当作通过。

```sh
# 先显式保存两组相同场景/环境的数据；此处只选择 micro 场景
build/bin/ws bench --config examples/testing/ws.test.lua --filter 'app/*::bench::*' --report-dir build/bench-baseline
# 修改被测业务代码后，保持输入、运行环境和参数一致
build/bin/ws bench --config examples/testing/ws.test.lua --filter 'app/*::bench::*' --report-dir build/bench-current

# 默认只读并输出终端比较，不生成新文件
build/bin/ws report build/bench-current --baseline build/bench-baseline
# 显式生成比较报告；双门槛目前只支持 micro ns/op
build/bin/ws report build/bench-current --baseline build/bench-baseline \
  --max-regression-percent 5 --min-regression-ns 100 --report-dir build/bench-compare
```

未配置双门槛只说明结果可比较，不宣称性能达标；确认回归返回 1，格式/基础设施错误返回 2，环境或样本不足返回 3。比较 ws/Lua 实现升级时显式使用 `--compare-variable runtime`；默认 `code` 要求相同 ws 二进制与 ABI。RPC 吞吐可展示比较，但不能套用 ns/op 门禁。

生产 runtime 与测试 executor、普通 loader 与 mock loader 分别编译，普通业务执行不创建测试宿主、CaseContext 或测试 guard，生产 require 路径没有 override 查询。未启用 admin socket 时不安装在线控制 hook；通用诊断空检查仍存在，不宣称所有诊断代码零开销。需要在线采集时显式启用本地控制：

```sh
# 终端一：正常业务运行，显式启用本地 Unix socket
build/bin/ws --admin-socket /tmp/ws-app.sock examples/monitoring/runtime.lua

# 终端二：默认只显示终端采集结果
build/bin/ws monitor --socket /tmp/ws-app.sock --duration-ms 1000
# 按单次观测时长筛慢函数，未指定 profile 时自动选择 calls
build/bin/ws monitor --socket /tmp/ws-app.sock --slow-ms 10 --duration-ms 1000
# 显式保存报告，阈值只停止采集，不终止业务
build/bin/ws monitor --socket /tmp/ws-app.sock --profile calls --duration-ms 1000 \
  --max-cpu-percent 90 --max-rss-mb 512 --max-profile-mb 16 --report-dir build/online-profile
```

admin socket 为 0600，拒绝覆盖已有路径。启用后增加 COUNT 安全点和控制轮询开销；长 Lua 循环能在安全点处理请求，任意不可返回的 C 调用或原生阻塞期间无法响应采集启动/停止。慢函数输出将完整调用最大时长与尚未完成的观测窗口分开，累计多次调用不等于单次慢调用。CPU 阈值以进程总 CPU、单核满载 100% 计；RSS 是进程当前驻留内存；collector 内存上限与控制 Lua/响应缓冲分别计算。RSS/profile 内存告警停采时先释放 collector，再返回带 `snapshot_omitted_for_memory=true` 的小 PARTIAL 结果，优先减少服务内存占用。详细范围见 [诊断 API](docs/api/index.html#system-diagnostics)。

后续完整目标和当前落地边界见 [ws 测试框架设计](ws_test_framework_design.md)、[ws 性能工具设计](ws_performance_tools_design.md)。

- [tests/test_runtime.py](tests/test_runtime.py)：独立进程黑盒验收，覆盖通信、队列、加载边界、共享数据、监督与错误路径。
- [tests/test_shared.c](tests/test_shared.c)：跨 VM、并发 publish/acquire、快照回收、预算、世代和 Lua 分配失败注入。
- [tests/test_log.py](tests/test_log.py)、[tests/test_log.c](tests/test_log.c)：日志筛选、上下文、输出路由、文件滚动与保留、I/O 失败、并发完整行和 Lua 分配失败清理。
- [tests/test_loader.c](tests/test_loader.c)：目录继承、来源鉴权、缓存、软链接、声明解析和重启源码固定。
- [tests/test_testing.py](tests/test_testing.py)：真实 owner 测试、mock 权限、sticky 断言、fixture、watchdog、后台错误/泄漏、可选报告与 benchmark。
- [tests/test_hot_model.lua](tests/test_hot_model.lua)：热更新语义模型。手工 FunctionID/依赖/Cell 是实验输入；不表示业务源码已能热更。
- [vendor/lua/upstream.lock](vendor/lua/upstream.lock)：官方源码/测试归档 SHA-256 与逐文件清单。
- [patches/lua/series.json](patches/lua/series.json)：四项上游修复的顺序、来源提交与补丁哈希；官方 [5.5.1 bug 记录](https://www.lua.org/bugs.html#5.5.1)。

`tools/prepare_lua.py` 从干净 vendor 重建生成树，核验源码、测试和补丁；构建清单与独立版本字段在 `build/build-info.json`。业务装载和共享数据只使用 Lua 公开 C API；当前没有受管理对象/调用帧/GC 扩展补丁。

官方 public suite 在一次性副本中以 `_soft=true; _port=true` 运行，不改 vendor。尚未运行官方 internal/C 测试；macOS 缺少 `/dev/full`，仅该设备的 flush 测试块被显式报告跳过，其余适用 public tests 执行。上游测试不是我们的完整热更新验收替代品。

## 当前边界与接下来的工程

M1 的源码捕获是每实例整根两次扫描，限制 64 MiB 总源码、4 MiB 单文件、16384 项和 64 层；尚无跨实例内容缓存。运行期 require 可选择封存集合中的源码；自动静态依赖分析、运行时身份 sidecar 和细粒度多版本绑定待 M2/M3。原生共享配置仍是一份当前数据，不受源码捕获策略影响。

当前单 worker、内存 MQ、lua 一种协议，尚无 socket/NIO、跨进程路由、持久队列、显式取消/ReplyToken、周期 timer 和完整维护 CLI。路由采用等权重、固定流量衰减窗口及可计量队列/任务压力，未实现业务权重和所有可调指标。停止是排空；实例名保留，尚无 remove/编号回收入口。重启预算目前按实例累计次数，滑动时间窗口和监督拓扑仍待实现。

共享统计已有版本、原生字节和 lease 数量；逐 Task/对象的完整持有链诊断、跨进程共享、多发布者和增量结构共享待扩展。当前测试覆盖共享接口的 Lua OOM 清理，不能据此承诺任意宿主初始化 OOM 都已完成故障注入验证。

下一阶段按 [内核设计 M2–M4](lua_runtime_architecture.md#16-实施顺序与退出条件) 实现受管理函数、自动身份、真实 Cell/EnvironmentView/FrameBinding、源码批次 prepare/commit、引用迁移及回收观测。实验模型继续作为行为回归，不能用导出表替换或 VM 重启宣称完整热更新已经实现。
