> 来源 `docs/design/ws_test_framework_design.md`；SHA-256 `7b6542c6832803a2c6eb0ca8ad230725eb8108bb11b0d153f41a186c65152097`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。

# ws 业务测试框架设计

状态：首轮实现已落地。当前可调用接口以 [HTML API](docs/api/index.html#system-testing) 为准；本文保留完整设计目标，尚未交付的部分见下表。基准测试、火焰图、函数耗时曲线和报告扩展见 [性能工具设计](ws_performance_tools_design.md)。

| 当前状态 | 范围 |
| --- | --- |
| 已实现 | `ws test/ws.test`、清单准备/发现/筛选、每 case 进程、真实 owner VM 与 fixture/RPC、hooks/断言/defer、mock_import/write_file、父 watchdog、后台错误和基础任务/MQ/shared lease 泄漏检查 |
| 已实现 | 显式 `--report-dir DIR` 的离线 HTML/JSON，benchmark 和可选 profiler；`ws report` 的保守基线对比/显式 micro 双阈值门禁；**不传报告参数不生成报告文件** |
| 继续扩展 | 更完整的资源原因链/创建链、通用 task cancellation、并行、JUnit、虚拟时间、覆盖率、根外测试源码、高级统计/更多指标的性能门禁 |

测试 executor 以编译开关单独实例化同一 runtime 核心，普通生产 runtime 不包含 CaseContext/测试 guard。mock loader 也独立编译，生产 require 路径没有 override registry/lookup。原文中的完整因果字段、报告字段与资源图是后续目标，不能把基础 observer 当成已经实现全部持有链诊断。

当前 WS 测试统一命名 `*.test.ws`，`ws test/bench --project DIR` 自动发现并隔离构建；`--module NAME`、`--path PATH` 可重复筛选。保留 suite/case API，helper-only table 导出允许互引并在收集时跳过。普通源码在任何模式下都不能导入测试或 `ws.test`；测试互引仍遵守 module 私有边界。

无配置的 unit 测试自动建立宿主并跳过业务 entry/init；需要 fixture 时使用可选 `ws.tests.ws`。自动发现模式的 files 只补充同路径 fixture，不要求逐文件枚举；兼容显式清单方式保留。默认终端汇总，文件报告仍显式启用。无用例默认成功，显式 filter 无匹配失败。

生产继续拒绝 `.test.ws/.test.lua` 以及旧 `_test.ws/_test.lua`，配置 require/loadfile/dofile 与缓存/preload 同样执行边界。生成工具 `.gen.ws` 不属于测试发现范围，普通测试和构建不会运行它们。下面保留 Lua 兼容模式的装配与生命周期设计；完整当前 WS 样例见 [examples/testing](../../examples/testing)。

## 1. 决策与目标

增加 `ws test` 内置运行模式和 `ws.test` Lua 库，复用业务使用的 Lua VM、目录归属、受控 require、调度器、MQ 和原生 `ws.*`。开发者直接编写 Lua 测试，不再为每个测试手写 Python 启动包装。

默认每条 case 使用独立的 `ws` 子进程。需要测试某个 module 的私有代码时，测试代码在该 module 的 VM 中执行；需要验证 module 协作时，启动真实 module 和可替换的 fixture module。

纯函数也可使用同一测试入口，避免测试与业务的 Lua 版本、数值表示和 require 行为不一致。没有框架依赖的普通 Lua 库仍可自行使用独立 Lua 测试，但不作为 ws 业务测试的必备开发流程。

首版交付目标：开发者能够用一个命令完成发现、筛选、运行、失败定位和 CI 结果输出，并能可靠发现超时、后台错误及未清理的测试任务。

## 2. 当前工程已经具备什么

| 当前实现 | 对测试框架的意义 |
| --- | --- |
| `ws` 静态链接 Lua，按配置启动独立 module VM | 测试无需安装另一套 Lua，也无需模拟整个运行环境 |
| `api_task` 校验当前 coroutine 的 `Task *` 和运行状态 | 测试函数必须进入框架 managed task；普通 `lua_pcall` 或 `coroutine.create` 不够 |
| loader 按真实来源、最近 `package.wd` 和 VM owner 鉴权 | 测试不能通过另一个 module 随意 require 被测 module 的私有实现 |
| `spawn_child`、RPC、sleep、共享数据和配置监控 | 可直接验证异步业务，但需要明确任务归属和清理 |
| C 测试、Python 黑盒测试、热更实验模型测试 | 已有框架回归保留；新增的是业务开发入口 |
| `--max-steps` 限制调度轮次 | 不能当作测试硬超时，CPU 死循环不会返回调度器 |

当前 `tests/test_runtime.py`、`tests/test_conf*.py` 已经证明“临时配置 + 真实 ws 进程”可行。新框架把这套样板内置，并增加稳定的用例协议和 Lua 断言。

## 3. 两种业务测试模式

| 模式 | 测试所在 VM | 是否运行被测业务入口/init | 用途 |
| --- | --- | --- | --- |
| `unit` | 被测 module owner 的测试宿主 VM | 否；由用例显式 require 被测脚本 | 私有函数库、规则、数据转换、使用真实 shared/conf/log 的局部逻辑 |
| `integration` | 专用测试 driver VM | 是；显式选择的 fixture module 均走真实生命周期 | RPC、MQ、实例选择、shared 发布、配置重载和 module 生命周期 |

两种模式都使用真实调度器。`unit` 的 owner 身份只是使私有导入符合现有规则，不意味着该 VM 已经启动了生产服务的 dispatch；验证完整 dispatch 应使用 `integration`。

integration 可以只启动一个被测 module 加几个替身，因此也覆盖通常所说的组件测试。首版不再增加第三套运行模型。

现有 C/Python 测试继续验证底层、错误注入、进程崩溃和原生内存。`ws.hot_model` 仍是内部解释器中的实验模型，不能因此宣称真实 VM 热更已经可测或已经实现。

## 4. 目录和配置

首版只从现有 `source_root` 内装载测试源码，避免为了测试放宽私有导入权限或立即实现多源码根。

```text
app/
  runtime.lua
  ws.test.lua
  testdata/
    app.yaml
  modules/                     # runtime.lua 的 source_root
    order/
      package.wd              # return {module="order"}
      main.lua
      pricing.lua
      repository.lua
      tests/
        pricing_test.lua       # 继承 order 的归属
    db/
      package.wd              # return {module="db"}
      main.lua
      tests/
        fake_main.lua          # 真实 db VM 的测试替代入口
    config/
      package.wd              # return {module="config"}
      main.lua
    __ws_test_driver/
      package.wd              # return {module="__ws_test_driver"}
      tests/
        flow_test.lua
```

`__ws_test_driver` 仅由测试运行模式注入为 driver 定义，不写入生产 `start`。若项目已经使用这个名字，测试计划校验直接报冲突，不能覆盖现有定义。

拟议的 `ws.test.lua`：

```lua
return {
    runtime = "runtime.lua",
    defaults = {
        collect_timeout_ms = 5000,
        boot_timeout_ms = 5000,
        timeout_ms = 5000,
        cleanup_timeout_ms = 1000,
    },
    files = {
        {file = "order/tests/pricing_test.lua", mode = "unit"},
        {
            file = "__ws_test_driver/tests/flow_test.lua",
            mode = "integration",
            start = {{name="config"}, {name="db"}, {name="order"}},
            replace = {
                db = {entry_script="db/tests/fake_main.lua"},
            },
            files = {{from="testdata/app.yaml", to="app.yaml"}},
        },
    },
}
```

规则：

- `runtime` 和 `files.from` 相对测试清单目录；测试 `file`、替代 `entry_script` 相对运行配置的 `source_root`；`files.to` 相对 case 临时配置目录。
- 复用运行配置的 module 定义和 shared 声明，但默认不执行其生产 `start`。每组测试显式选择 fixture，防止顺带启动整个应用。
- `unit` 的 owner 从测试文件生效的 `package.wd` 推导，必须对应一个已定义 module；不允许清单伪造另一 owner 来绕过 loader。多例 owner 默认使用测试实例 `#1`，后续可增加显式测试实例编号。
- unit 测试宿主保留其精确实例名：单例为 owner 名，多例为 `owner#1`。`start` 再次指定这个实例，或 `replace` 覆盖该 owner 定义，都报测试计划冲突；不能悄悄复用生产实例或让替代入口覆盖测试宿主。
- `integration` 文件必须归属于测试 driver；它不能直接 import 被测 module 私有源码，使用真实 `module.call` 交互。
- fixture 替换只修改测试计划中的入口，保留 module 名、实例模式、MQ、shared publisher 身份和路由语义；替代源码仍需声明正确归属。
- 测试清单的 `start` 按列表顺序逐个创建实例，并等待当前实例 READY 后再启动下一项；启动依赖必须前置，例如 config → db → order。该顺序是测试装配行为；当前生产配置的 start 仅批量创建 VM、排入 init，并不提供同样的 READY 顺序保证。业务生产启动顺序仍需单独验证。
- 所有替代定义在创建任何实例前确定。不能在 `before_each` 才替换一个已经运行、已缓存依赖的服务。
- 自动发现以最近 package.wd 确定 owner，配置 files 可为同路径测试提供 fixture 覆盖；兼容模式仍接受显式列表。
- WS 测试必须使用 `*.test.ws`；Lua 兼容测试使用 `*.test.lua`，执行器仍执行目录归属与来源鉴权。

测试清单是受信任的本地开发配置。它应只构造配置数据；测试模式不是能隔离任意原生扩展和任意操作系统访问的安全沙箱。清单和 `runtime.lua` 本身都是需要执行的 Lua 文件，因此它们也必须在受父进程 watchdog 保护的准备子进程中执行，不能先在父进程装载再开始计时。

## 5. Lua 编写方式

### 5.1 单元测试

`order/tests/pricing_test.lua`：

```lua
local test = require "ws.test"

return test.suite {
    name = "订单价格",
    before_each = function(t)
        t:mock_import("repository", {
            find = function(id) return {id=id, price=12} end,
        })
        t.subject = require "pricing"
    end,
    cases = {
        test.case("根据商品计算金额", function(t)
            t:eq(t.subject.price(7), 12)
        end),
        test.case("拒绝非法数量", function(t)
            t:raises(function() t.subject.total(7, -1) end, "invalid quantity")
        end),
    },
}
```

此处 `pricing` 和 `repository` 是业务示例，不是框架内置模块。每条 case 都重新创建该 suite 的 VM、状态和 fixture，`t` 也是每条 case 独立的上下文。

suite 顶层用于声明用例和取得原生 API 引用，不执行测试体、不发消息、不启动 watcher。业务脚本的 require 尽量放到 `before_each` 或 case 中，使 mock 能在首次导入前安装。

首版不提供 `before_all/after_all`：默认进程隔离下它们容易被误解为只执行一次并共享内存。需要公共准备逻辑时提取普通 helper，在 `before_each` 中调用。

### 5.2 原生 API 和异步测试

case、`before_each`、`after_each`、defer 均作为受管理任务中的函数执行，允许正常调用当前可 yield 的 `ws.module` API。

```lua
local test = require "ws.test"
local module = require "ws.module"
local shared = require "ws.shared"

return test.suite {
    name = "配置刷新与订单",
    cases = {
        test.case("业务看到更新后的配置", function(t)
            local live = shared.open("app_config")
            local old = live:snapshot()
            t:defer(function() old:close() end)
            local old_version = old:version()

            -- 只写本 case 的临时配置目录，使用临时文件加原子替换。
            t:write_file("app.yaml", "limit: 20\n")
            t:eventually(function()
                local limit, version = live:get("limit")
                return limit == 20 and version > old_version, "等待配置发布"
            end, {timeout_ms=2000, interval_ms=10})

            local result = module.call_timeout(500, "order", "lua", "current_limit")
            t:eq(result, 20)
            t:eq(old:version(), old_version)
            t:eq(old:get("limit"), 10)
        end),
    },
}
```

上例假设 `testdata/app.yaml` 初始为 `limit: 10`，fixture 中的 config 发布者已经监控 `app.yaml`，并由 order 暴露 `current_limit`。启动成功屏障由 runner 负责，case 开始前指定的实例必须全部 READY。

RPC 不需要另造假 await：直接使用真实 `module.call/call_timeout`。`eventually` 仅用于快速、不会 yield 的状态查询；不要在谓词中发 RPC 或 sleep。

## 6. 首版 API 草案

以下 API 仅在测试模式注册。生产运行 `require "ws.test"` 应明确报 `TEST_MODE_REQUIRED`，不退回一个偶然同名的业务脚本。

| 拟议接口 | 约定 |
| --- | --- |
| `test.suite(spec) -> Suite` | `name` 必填；基础测试使用非空 `cases`；性能扩展后可使用非空 `cases`、`benchmarks` 或两者；`before_each/after_each` 可选函数；返回只用于注册的描述对象 |
| `test.case(name, fn [, options]) -> Case` | 名称非空且 suite 内唯一；options 可含 `timeout_ms` 和静态 `skip` 原因；函数不在注册时执行 |
| `t:eq(actual, expected [, message])` | 实际值在前；使用原始相等比较，不调用 `__eq`；table/userdata/function 比较身份 |
| `t:deep_eq(actual, expected [, message])` | 原始数据深比较，不调用元方法；支持已访问节点对检测；深度 32、值节点 10000 的比较预算，超限明确失败 |
| `t:truthy(value [, message])` | 按 Lua 真值判断 |
| `t:raises(fn [, contains]) -> error_value` | 预期普通业务错误；contains 是可选的字面子串，不是 Lua pattern；未抛错或不匹配则失败 |
| `t:fail(message)` | 记录断言失败并抛出测试断言错误 |
| `t:skip(reason)` | 标记当前 case 跳过并退出测试体，仍清理；不能覆盖此前已发生的失败 |
| `t:defer(fn)` | 登记本 case 的 LIFO 清理，函数可正常调用框架 API；一次失败不阻止后续清理 |
| `t:eventually(predicate [, options])` | predicate 返回 `true` 或 `false, detail`；默认 1000ms、间隔 10ms；基于单调时间，等待受剩余 case 时间约束；谓词禁止 yield，异常直接失败 |
| `t:mock_import(name, replacement)` | unit 模式首次导入前安装，仅当前 VM；名称必须正常解析到可访问的已捕获源码；替换值保持普通 require 的缓存身份 |
| `t:write_file(relative_path, bytes)` | 测试专用受控文件入口，写入 case 配置目录并原子替换；拒绝绝对路径、目录穿越、符号链接逃逸，单文件最多 4MiB |

断言函数正常返回表示检查通过。失败先写入原生 CaseContext，再抛出携带 case 身份的断言错误，因此被业务 `pcall` 或 `ws.conf` watcher 的错误回调吞掉后，case 仍然失败。

`t:raises` 不得清除已经记录的测试断言失败；测试业务抛错时不要在其 fn 中使用 `t:eq` 来伪造预期错误。测试框架自身的断言失败行为由内部自测试驱动验证。

错误诊断采用独立的有界原始渲染：默认深度 3、字符串 1024 字节、单条诊断 16KiB，不调用 `__tostring` 等业务元方法。它不受业务设置的日志等级或输出格式影响。

## 7. Mock 的边界

### 同 VM 普通 Lua 依赖

优先让业务函数接受显式依赖；这类依赖可直接传测试函数或普通 Lua table。`mock_import` 用于已有 require 风格代码。

loader 必须先解析真实源文件并完成原有 caller/target/VM owner 检查，然后按 canonical source 查询当前 case 的 override。缓存也走同样检查。公共脚本不会因为测试运行于某 owner VM 而获得该 owner 的私有导入权。

被替代源已经加载时报 `TEST_IMPORT_ALREADY_LOADED`；同一源通过不同别名重复登记时报冲突。MVP 不支持不存在的虚拟源，不允许替换 `ws.*` 原生库，也不开放 `package.loaded`、`debug`、任意 load 或 upvalue 修改。

`mock_import` 只在 unit 的 setup 阶段开放。integration 的业务入口已运行，依赖替换必须通过测试计划指定 fixture 文件，而非运行时补丁。

### 跨 module 依赖

使用真实 fixture module。业务仍调用 `module.call("db", ...)`，只是 db 的测试入口返回可控数据；MQ、参数复制、yield、超时、背压仍走真实实现。

不能把 driver VM 中的 Lua 闭包传给 db VM 当 handler。需要注入的数据通过普通启动参数或消息编码传递；需要代码则提供归属为 db 的 fixture 源码。

共享数据默认也使用真实 registry 和发布者。发布者替身必须保留配置指定的精确实例名，不能通过测试接口绕过 shared writer 身份检查。

## 8. 运行架构和隔离

```mermaid
flowchart TD
    A[ws test 父进程] --> B[有硬超时的计划准备与 suite 收集子进程]
    B --> C[用例清单与源码指纹]
    C --> D[每 case 一个全新 ws 子进程]
    D --> E[真实 loader / scheduler / MQ / shared]
    E --> F[owner 测试 VM 或 integration driver]
    E --> G[真实 fixture module VMs]
    F --> H[hooks / case / cleanup / leak check]
    H --> I[专用结果通道]
    I --> A
    A --> J[终端摘要 / JSON 报告 / artifacts]
```

选择进程隔离，是因为重启一个 module VM 不会重置 runtime 级 shared registry、logger、其他 VM、MQ、call 和既有源码捕获。首版不尝试通过重启 VM 或清空 require 缓存模拟完整环境还原。

每个 case 使用独立临时工作目录。runner 生成临时运行配置，引用捕获的业务源码，把配置数据 fixture 复制到临时配置目录；因此 `ws.conf` 相对配置路径和默认日志相对路径都落在该 case 的环境中。生产源码不被测试文件更新接口写入。

测试数据不自动复制整个应用目录，只复制清单列出的 fixture。业务使用外部依赖时，由测试配置显式装配。普通原生扩展若自行访问外部资源，需要依赖替身或 CI 的进程/容器设施，不能宣称目录隔离能阻止任意系统调用。

首版串行；后续 `--jobs N` 仅并发彼此独立的 case 进程，不把多个 case 放进同一个生产 VM 并发执行。显式 suite 级共享进程和 VM 快照恢复暂不提供。

## 9. 发现、启动和用例生命周期

1. 父进程只解析 CLI、定位清单路径，不执行 Lua。受硬超时保护的准备子进程执行清单和运行配置，规范化路径、归属、fixture 定义和时间预算，返回可序列化的测试计划；父进程校验协议、字段和预算上限。
2. 在受同样硬超时保护的收集子进程中编译/装载 suite，取得 case 名称和静态元数据，不运行 hooks 或测试体。配置和测试文件中的顶层 Lua 死循环均不会卡死父进程。
3. 对选中的每条 case 启动新子进程，重新装载同一 suite 并选择同名 case。函数不跨进程传输。
4. 安装固定的测试计划，创建所需 fixture。unit 创建 owner 测试宿主，不加载生产 entry；integration 创建 driver 并启动选择的真实业务入口。
5. 在真实调度器中按前述顺序完成 fixture READY 屏障；从首次创建开始观察启动事件和 incarnation。任一次初始化失败即记为 fixture 阶段错误，即使 auto_restart 后新 incarnation READY 也不清除；启动失败或超时均不进入测试体，不能只检查最终状态或 `rt.errors`。
6. 创建专用 `K_TEST` root task，调用 `before_each`，成功后执行 case。
7. 正常返回、普通异常、断言失败或 skip 后，都尝试 `after_each`；`before_each` 部分失败时也尝试 `after_each`，所以 hook 必须能处理未完成初始化的上下文。随后执行已登记的 defer，顺序为 LIFO。
8. 有界等待异步释放完成，检查 case 的后台失败及新增未释放资源，再停止 fixture、关闭 VM 和 runtime。
9. 子进程完成清理后发送最终结果并退出；父进程核对退出状态、收集日志、清理临时目录，再确认最终状态。

每轮使用固定排序的 suite/case ID：`相对测试路径::case名称`。准备后固定规范化计划，后续 case 不重新执行清单和运行配置。记录清单、运行配置、业务及测试源码指纹；收集和执行阶段校验，运行中源码变化应报 `SOURCE_CHANGED`，不能静默运行另一份代码或把消失的用例当作跳过。MVP 可在子进程捕获后校验父进程记录的指纹，后续优化为共享不可变捕获。

所有业务源码和测试源码仍保留真实 source tag。测试文件会作为 owner 的测试 entry 装载，不通过临时开放全局 require 来运行。

## 10. 超时、后台失败和清理

### 独立超时预算

默认计划准备超时 5000ms、每个 suite 收集超时 5000ms、fixture 启动 5000ms、setup+case 5000ms、清理 1000ms。准备超时由 runner 固定默认或 CLI 在执行清单前确定，不能依赖尚未返回的清单设置。清单可设后续阶段默认，case 的 `timeout_ms` 可覆盖执行预算。时间均以父进程单调时钟计算；重置阶段不能无限延长总期限。

`collect_timeout_ms`、`boot_timeout_ms`、`timeout_ms`、`cleanup_timeout_ms` 均为清单 defaults 的正整数毫秒字段。boot 预算覆盖该 case 的全部 fixture 启动，不因逐个实例重置。清理预算覆盖 `after_each`、全部 defer、drain、资源检查、fixture teardown、GC、VM/runtime 关闭和最终结果发送；不能给每个清理函数重新分配完整预算。

VM 中的计时检查只用于及时给出诊断。父进程 watchdog 才是硬保障：超过阶段预算后请求有界退出，短暂宽限后终止子进程，必要时强制结束其进程组。无限 Lua 循环、阻塞原生调用和不返回的 finalizer 都由此兜底。

超时不表示已经取消业务效果。RPC timeout 后 callee 仍可能继续运行；此 case 进程不能拿来运行下一 case。

首版不以通用 task cancellation 为前提。若执行体无法安全退出，就终止该进程并由父进程回收工作目录，报告 hooks/清理被中断；不能一边恢复原测试任务，一边执行 teardown，也不能保证硬超时后 Lua 清理函数一定运行。

### 不能只看 case 函数是否返回

- 测试断言先把 CaseContext 标记失败，再抛错，避免框架 callback 的 pcall 吞断言。
- 未处理的 child/event 错误使当前 case 失败；root 后续正常返回不清除该错误。
- RPC handler 错误若经调用者捕获，是可测试的正常错误路径，不自动全部判失败。
- hook/defer/协程关闭错误独立记录；保留原始失败，并附加清理错误，不能用最后一次错误覆盖根因。
- 普通业务代码内部捕获的普通 Lua 错误不自动算测试失败。测试需要通过返回值、状态或 `ws.test` 断言验证处理结果。

### 资源边界

分别记录因果归属 `CaseID`、资源寿命 owner 和父 TaskID。CaseID 沿 message/call → callee dispatch task → child 传播，保留请求原因链；fixture 常驻任务继续具有 fixture 寿命，其请求处理创建的 case 资源不能因此自动成为 fixture 基线。直接 `module.spawn_child` 也必须被观察，不能只跟踪测试 helper 创建的任务。活跃 case 期间 fixture 出现未处理后台错误，也计入该 case。

用户清理之后，先给异步停止留出有界 drain（默认 200ms，计入清理预算），再检查新增 case 任务、等待中的 RPC、待投递/未消费消息及具有释放约定的原生句柄。`conf:unwatch()` 置标志后 watcher 还可能等待最多一个 100ms 睡眠片段，因此不能在同一行立刻把它判为泄漏。

fixture 的常驻消费者/watcher 在 case 之前已登记为基线，允许存活到 fixture teardown。runtime 拥有的 logger 输出和 shared 当前版本不直接算泄漏；检查快照租约等资源时先清理已不可达 Lua 对象，仍被持有的新增资源才报告。

普通业务 table、缓存和允许改变的 shared 数据不属于需要显式释放的句柄。首版不提供隐式寿命转移：case 引起的长期任务、等待或需释放句柄，应通过 defer 完成业务停止/释放；未来若允许保留到 fixture teardown，必须增加显式 fixture 所有权登记，不能仅因资源位于 fixture VM 就忽略它。

泄漏检查在统一强制关闭 VM 之前进行，避免“进程退出总能释放”掩盖业务漏清理。最终关闭后还检查关闭错误和原生所有权不变量。诊断包含 TaskID、module 名、等待目标和创建位置。

完成用户清理和资源诊断后进入 `SHUTTING_DOWN`，禁止接纳新的业务任务/请求，再停止 fixture 和关闭 VM。关闭阶段仍受父进程 watchdog 监管。`lua_close()` 没有可供检查的错误返回值；需要安装 Lua warning 回调及关闭错误观察，记录 finalizer 异常，并检查 `lua_closethread` 的返回状态。普通业务日志 warn 不等于测试失败。

## 11. 命令和结果协议

首版拟议命令：

```sh
ws test --config ws.test.lua
ws test --config ws.test.lua --list
ws test --config ws.test.lua --filter 'order/tests/*::*计算*'
ws test --config ws.test.lua --timeout-ms 10000 --report-dir build/test-results
```

`--config` 默认 `ws.test.lua`；`--filter` 使用完整 case ID 的 glob，避免名称相同的用例混淆；`--timeout-ms` 为默认执行预算的命令行覆盖，正整数且不得为无限。后续增加 `--jobs N` 和 JUnit 输出。

当前清单已支持 `seed=1`（默认，范围 0..2147483647），每个测试 VM 启动时初始化独立 PRNG 的 `math.randomseed(seed)`。seed 记录到报告 environment/scenario，固定 seed 不代表调度已能确定性重放。并行、失败重跑及 JUnit 仍为后续。

退出码：0 表示所选用例全部通过或明确 skip；1 表示断言、测试异常、测试文件收集错误、timeout、泄漏或子进程崩溃；2 表示命令/清单错误或无法启动子进程、写报告等基础设施错误。筛选后没有用例也返回 2，避免拼错 filter 得到假绿。

父子进程使用独立控制管道传递有版本的结构化消息，不解析 stdout 中的 `OK`。stdout/stderr 单独捕获为日志；最终通过必须同时满足：完整结果、清理完成、正常退出、无后台失败。**默认仅终端输出，不写报告；显式 `--report-dir DIR` 才生成 `DIR/index.html`、`DIR/summary.json` 与 case/profile 产物。**

JSON 报告至少包含：协议版本、ws/Lua 构建指纹、源码指纹、case ID、owner/mode、阶段、状态、耗时、断言/业务/清理错误、泄漏摘要和日志 artifact 路径。状态区分 `PASS/FAIL/ERROR/SKIP/TIMEOUT/LEAK/CRASH`，收集错误单独标注 phase。

日志默认每 case 合计最多保留 1MiB，超出时显式截断但父进程继续消费管道，防止子进程因输出阻塞。控制消息单帧最多 64KiB，单条错误按前述诊断上限截断。子进程无完整结果、协议损坏或异常退出不能被解释成成功。

## 12. 对现有代码的改造点

| 位置 | 所需改造 |
| --- | --- |
| `src/main.c` | 分派 `ws test`，保留现有启动命令；测试父进程不启动业务运行配置 |
| 新增 test supervisor | 收集/筛选、case 子进程、单调 watchdog、控制管道、日志和报告 |
| `src/runtime.c:configure/module_boot/bootstrap` | 拆分解析定义与启动实例；在 start 前装配测试计划；unit 测试 entry 分支与 integration driver |
| `new_task/initialize_thread` | 新增 `K_TEST`，建立真实 Task/coroutine 和 CaseContext，不通过普通协程假装 managed task |
| `native_require` | 仅在测试模式提供 `ws.test`；生产模式明确拒绝测试入口 |
| `src/loader/loader.c` | 测试文件按正常 owner 加载；新增每 VM 的测试 import override，在鉴权后、缓存前处理 |
| `finish_task/report/消息与调用记录` | 归属后台错误，传播 case/scope 信息，提供任务和等待资源诊断 |
| coroutine/VM 关闭路径 | 检查 `lua_closethread` 返回状态；通过 Lua warning 回调和关闭观察记录 finalizer 异常，不能依赖 `lua_close` 返回错误 |
| `lualib/ws/test.lua` + 测试原生桥 | suite/case、hooks、断言、eventually、defer、受控 fixture 文件操作 |
| `Makefile/docs/api` | 接入框架自测试；实现 API 时同步可查询 HTML 文档和导出覆盖规则 |

当前 `configure` 会在处理 start 时立即创建 VM、装载业务 entry，然后才进入调度；因此不能把“配置加载完成后再 patch”当作可行的 mock 机制。

当前 runtime 在任务/MQ/等待全部耗尽时退出。测试运行器应增加显式 `CASE_FINISHED → CLEANUP → FINAL_RESULT` 控制，不依赖业务队列恰好耗尽，也不能因为仍有意外 watcher 就无限等待。

## 13. 实施顺序与验收

### P1：测试执行内核

实现命令、清单校验、受超时保护的发现、每 case 子进程、owner managed test task、基础断言/hooks/defer、真实 fixture 启动屏障、终端/JSON 报告和父进程 watchdog。

验收必须包括：

1. 私有规则测试成功；另一 owner 或 public 脚本越权 require 仍失败。
2. case 内真实 call/sleep/shared/conf/log 可用；普通 Lua coroutine 仍不能越过 managed task 校验。
3. 失败、before 失败、after/defer 失败分别报告；skip 不隐藏前序失败。
4. 无穷 Lua 循环、永不回复 RPC、永不退出的后台任务不会卡住整个测试命令，下一 case 可继续。
5. 被 watcher pcall 捕获的 `t:eq` 仍算失败；预期 RPC 错误被捕获后可通过。
6. 大量 print 不污染结果协议，不阻塞父进程；子进程无报告或异常退出不会假通过。
7. case A 发布 shared 或改日志设置后，case B 看到干净环境。

### P2：日常业务开发能力

增加 `mock_import`、case 来源/资源 observer、关闭错误收集、异步释放 drain、受控写文件 helper 和完整泄漏诊断。P1 已跟踪必要的后台错误，P2 补全具体资源清单与创建链。

验收 cached local require 在正确时序下取到替身、晚安装明确失败、跨 VM 仍使用 codec；配置 watcher 实际读盘、原子更新 shared、旧快照保持不变；module.stop/restart 可以完成。

上文示例中的 mock_import/write_file 属于 P2，因此 P1 完成不代表整份方案已经交付。建议 P1、P2 连续作为第一轮开发者版本完成后再推广使用。

### P3：扩展

增加 `--jobs`、JUnit和失败重跑。稳定 seed 初始化与记录已实现；虚拟时间、task join helper、覆盖率及根外测试源码挂载仍待扩展。

性能与报告按 [性能工具设计](ws_performance_tools_design.md) 单独分阶段交付：先补离线测试 HTML 和 benchmark，再做 runtime trace、Lua 火焰图、详细函数耗时曲线与基线对比。benchmark 的一个 repetition 复用同一进程反复测量，与正确性测试的每 case 进程隔离规则区分。

虚拟时间必须先把当前分散的 scheduler/RPC/sleep/restart 单调时钟接到统一 RuntimeClock；它不自动控制日志墙钟、真实文件更新、原生阻塞调用或未来 NIO。首版不承诺完全确定性的调度重放。

## 14. 当前落地边界

已增加 CLI、Lua 测试库、受监督执行器、基准与按需报告，已同步 HTML API 文档。P1/P2 的业务编写路径可用；资源观察仍是任务/MQ/shared lease 等基础范围，完整原因链与所有原生资源适配器不在首轮交付中。

开发者最终的正常流程应为：在 module 自己的 tests 目录写 Lua 用例 → `ws test --filter ...` 本地运行 → CI 执行完整 `ws test`。框架自身继续运行现有 `make test`、sanitizer 和原生故障注入测试，两者覆盖不同层次。
