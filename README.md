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
| 加载 | 最近 `package.lua` 完整覆盖/继承；真实路径归属；公共源码；缓存前检查；隐藏原版装载入口 |
| 源码捕获 | 启动时两次扫描整个源码根并比较；运行期间从捕获内容加载；同实例重启复用原捕获字节 |
| 调度与通信 | 单 worker、协作 coroutine、实例 MQ、异步 call/自动 reply、send、sleep、超时、同实例 self-call |
| 组路由 | round_robin、least_traffic、least_load；精确目标不可用时不转投其他实例 |
| 主动消费 | 定义级组 MQ、消费者 credits、暂停/恢复；精确实例 MQ 单独归属，使用本实例 consumer 处理 |
| 共享数据 | 单发布者、原生不可变树、最新读取/固定快照、嵌套只读、版本 CAS、容量与租约回收 |
| 日志 | 具名四级日志、自动 module/线程/协程/源码上下文、格式与全局变量、终端/文件输出、按日/小时及大小滚动和归档保留 |
| 生命周期 | 启动、排空停止、停止后重启；单例失败退避重建；共享数据保留，实例世代变化 |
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
local module = require "runtime.module"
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
local shared = require "runtime.shared"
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

## 日志

`runtime.log` 在各 VM 共用一份宿主配置，默认以 info 等级写入 stderr。日志名是逻辑分类，空字符串或 nil 使用默认名 default；文件路径另行配置。设置与写入请放在 init、dispatch 等任务中，源码加载/prepare 阶段禁止调用。

可直接运行 [examples/logging/runtime.lua](examples/logging/runtime.lua)：在仓库根目录执行 `build/bin/ws examples/logging/runtime.lua`，终端可见默认日志，审计日志写入 `build/logging-example.log`。

```lua
local log = require "runtime.log"
return { init = function()
    _G.app = {region = "cn-east"}
    log.set_level("debug")
    log.set_name_level("audit", "info")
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

文件追加写入，大小条件与本地日历日/小时条件任一满足时在下一条写入前滚动；`max_bytes=0`、`interval="none"` 分别关闭对应条件。归档为 `.1`（最新）至 `.N`，`max_files` 不含当前文件，0 表示不保留归档。单条过大日志可完整写入空文件；渲染后的日志仍有 16 KiB 单行上限和可见截断标记。替换目标前会检查新配置，失败保留旧目标。

当前同步写入并逐条 fflush，不 yield，不执行 fsync，也没有异步写盘线程。写入成功返回 true、被过滤返回 false、I/O 失败返回 nil,error；配置参数错误抛 Lua 错误。多个进程不要共同管理同一日志文件。完整格式占位符、输出选项和失败行为见 [日志 API](docs/api/index.html#system-log)。

## 测试与来源

- [tests/test_runtime.py](tests/test_runtime.py)：独立进程黑盒验收，覆盖通信、队列、加载边界、共享数据、监督与错误路径。
- [tests/test_shared.c](tests/test_shared.c)：跨 VM、并发 publish/acquire、快照回收、预算、世代和 Lua 分配失败注入。
- [tests/test_log.py](tests/test_log.py)、[tests/test_log.c](tests/test_log.c)：日志筛选、上下文、输出路由、文件滚动与保留、I/O 失败、并发完整行和 Lua 分配失败清理。
- [tests/test_loader.c](tests/test_loader.c)：目录继承、来源鉴权、缓存、软链接、声明解析和重启源码固定。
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
