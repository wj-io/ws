> 来源 `modules/ws/http_debug/README.md`；SHA-256 `984b8e64ee4f7c3360122220af794dbf89e9745c86877ef6700e055776db13ee`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。

# WS Web Debug

`ws.http_debug` 是按需加载的系统管理 module，使用 React 提供当前进程的 Web 调试后台。它在自己的 VM 中直接使用 `ws.http` 基础组件，不创建额外的 HTTP transport module。`ws.http_server` 是复用该组件的可选具名 MQ 适配器，供应用按路由调用其他 module；后台自身无需经过该适配器。

## 启动与配置

```sh
WS=$(make -s print-ws-path)
"$WS" --mod http_debug
# 打开 http://127.0.0.1:32324
```

`--mod ws.http_debug`是同一系统单例的全名。应用内`module.load("http_debug")`也会先归一到同一真实系统catalog项，并返回`ws.http_debug`；可信来源检查不变，重复READY加载不会重新初始化。也可随现有服务启动：

```sh
"$WS" --mod http_debug examples/demo/runtime.ws
```

在应用启动任务中可显式加载并指定参数；未接受全局 `http_debug` 段时，以下 WS 入口示例使用 8081：

```ws
local module = require("ws.module")

return {
   init = function()
      module.load("ws.http_debug", {args={host="127.0.0.1", port=8081}})
   end,
}
```

| 参数 | 默认值与范围 | 说明 |
|---|---|---|
| `host` | `127.0.0.1` | 数字形式的监听地址；IPv4 / IPv6 使用底层网络支持。非 loopback 地址必须同时配置 token。 |
| `port` | `32324`，整数 `0..65535` | `0` 由系统分配端口；监听成功日志记录实际端口。 |
| `max_clients` | `32`，整数 `1..64` | 同时接纳的连接上限，仍受所属 VM 和运行时网络资源预算约束。 |
| `token` | 省略 | 若配置，须为不含空格的可见 ASCII 字符，最多 4096 字节；非 loopback 监听要求至少 16 字节。浏览器登录后仅在页面内存保存。 |
| `allowed_hosts` | 空数组，最多 32 项 | 额外允许的 Host 主机名，不含端口；监听端口另行校验。使用反向代理或访问域名时按实际入口配置；不会放宽同源检查。 |

每次初始化按 **默认值 < 原 `module.load` args < 全局 `[http_debug]` 段** 合并：先建立上表默认值（`token=nil`），复制原参数，再调用 `conf.load_section("http_debug", 对象)`，最后严格校验并绑定监听器。`--mod` 没有加载参数，也会自动读取该段。只有 `CONF_SECTION_NOT_FOUND` 表示可缺省；其它读取错误、未知字段、非法类型/范围或安全校验失败均拒绝启动。绑定失败不会输出监听成功日志；成功记录为日志名 `http_debug`、INFO 等级，包含 host、实际 port 和 URL，仍遵守现有日志筛选与输出配置。

配置只在 init 读取一次。文件 reload 或后续全局缓存更新不会在线改变监听地址、端口、token 或 `allowed_hosts`；对 READY 单例重复 load 也不重新初始化。由其它管理实例或业务任务重启 `ws.http_debug` 时，框架保留最初的原 args，新的 init 重新读取最新缓存。当前段缺失时沿用原 args/default；若其它文件仍提供同名段，遵守缓存整段回退规则。后台页面不能停止或重启自身。

推荐使用 YAML 明确表示数组，例如 `debug.yaml`：

```yaml
http_debug:
  host: "127.0.0.1"
  port: 8081
  max_clients: 16
  token: "replace-this-debug-token"
  allowed_hosts:
    - "debug.example.test"
```

也可使用 `debug.ini`，以下示例只配置标量，保留默认空 `allowed_hosts`：

```ini
[http_debug]
host=127.0.0.1
port=8081
max_clients=16
token="replace-this-debug-token"
```

`allowed_hosts` 须为稠密字符串数组，最多 32 项，每项 1..255 字节。INI 在空默认数组上无法把单项 `allowed_hosts=debug.example.test` 或空值自动推断为数组，会在配置转换阶段失败；逗号分隔多项可用，已有非空 args 数组时单项也可按默认元素转换。推荐统一使用 YAML sequence，即使一项也写成列表。YAML `allowed_hosts: []` 可以清空来自 args 的列表。示例令牌应替换为自己的值。token建议始终加引号：例如INI `token="000123"` 保留字符串；无原args.token时，未加引号的纯数字会被自动推为number并被严格校验拒绝。YAML也建议使用带引号字符串。

YAML `null` 沿conf既有语义删除合并键，随后严格配置器回到该字段的框架默认值，**不是原args**：host/port恢复`127.0.0.1`/`32324`，token无、`allowed_hosts`为空数组。最终仍检查非回环监听的强token要求。

预载后启动（两个文件择一）：

```sh
WS=$(make -s print-ws-path)
"$WS" --conf debug.yaml --mod http_debug
# 或："$WS" --conf debug.ini --mod http_debug
# 浏览器访问 http://127.0.0.1:8081，并输入对应令牌。
```

也可在运行配置中声明预载文件，`debug.yaml` 相对该配置文件目录：

```ws
-- runtime.ws
return {
   conf_files={"debug.yaml"},
   modules={},
   start={},
}
```

```sh
"$WS" --mod http_debug runtime.ws
```

`conf_files` 先于可重复的 CLI `--conf` 按列表顺序接受，均发生在任何 module VM 创建前；无 CONFIG 时，`--conf` 相对调用 cwd。预载不自动 watch。业务 `conf.load/open` 和已提交的 `File:reload` 同样发布全局来源；须在后台 init 前接受才能用于本次启动。段读取本身不读文件、不走 MQ、不 yield，只取得当前 VM 的快照。

全局配置是所有 module 可读的配置作用域，包括 token，不能用于 module 间的秘密隔离。同名段按最近成功文件整段优先，不逐字段跨文件拼接；句柄 close/GC 或发布 module 停止不撤销缓存。

真实内置来源自动取得 `ws.admin`，无需设置 `admin_modules`。自定义业务 module 不能通过同名、`package.wd` 或 `module_paths.ws` 覆盖取得该权限。部署保留 `bin/ws`、配套能力库及 `modules/ws/http_debug/current` 的完整构建代；前端资源属于捕获的构建代，不在运行时读取开发源码目录。

## 页面能力

| 页面 | 可执行操作 |
|---|---|
| Module 总览 | 搜索实例、状态、任务 / MQ、会话、资源占用；加载具名单例/多例并指定编号与参数；启动、停止、运行中重启及重启诊断；导出当前诊断 JSON。 |
| WS 工作台 | 选择单个精确实例或全部 READY module，直接输入多行 WS 代码执行；按实例查看打印、返回值、错误与截断状态；设置执行预算和终端 print 回显；保留当前页面最多 10 条会话记录。 |
| 日志管理 | 全局/按名等级与开关、终端/滚动文件输出、临时屏蔽与解除、JSON 配置补丁、YAML/INI 文件加载、重置覆盖、重载基线、刷新输出及状态查询。 |
| 性能采集 | 选择精确实例和 VM 世代，设置 0.1–1000 秒，查看指令样本火焰图或导出 speedscope JSON。 |
| 运行能力 | 显示当前产品版本、后台监听信息、热更新与 Web 性能采集能力。 |

在**Module总览右侧第4张“CPU / 内存采集”卡**点击“开启采集”，或使用列表上方同名引导按钮；开启后按钮变为“停止采集”。该开关控制当前进程全部module，默认关闭，打开页面不会自动开启。CPU至少需要两个同统计代、同VM世代的有效样本，首次开启请等待采样；它不是函数级profiler或火焰图开关。

资源统计默认关闭，页面不会因加载而开启统计。手动开启后采集每实例 Lua 堆、ByteBuf 和网络指标；CPU 使用同一统计代和同一 VM 的任务 CPU 差值计算，首次采样、重建 VM 或统计代切换时重新建立基线。未采集指标显示“未采集”。页面隐藏时暂停自动轮询，不自动关闭已经开启的进程统计；每实例最多保留120个资源采样。

实际操作、请求或执行失败会显示**持久错误弹窗**，列出操作、目标实例（如有）、code/message、HTTP状态与uncertain。轮询、成功操作、登录成功、切换页面或定时器都不会清掉它；通过“关闭错误”×、“关闭此错误（下一项）”或Escape才关闭当前项，点击遮罩不关闭，并可复制详情。Tab焦点保持在弹窗内。队列最多32项，重复轮询错误合并计数，超容量显示明确计数提示。未知结果和脚本失败仍可能已有副作用，页面不会自动重试POST。纯浏览器失败只写console.error的固定安全metadata，不另发服务端日志上报请求。

启动只适用于无待处理重启的 CLOSED/FAILED 单例定义。重启可直接作用于 READY、STARTING、QUIESCING、CLOSED 或 FAILED 的已有实例，保留精确名称、编号及原启动参数；当前后台自身仍禁止从页面停止或重启。请求返回只表示接纳，不表示已完成准备或初始化。

重启先在后台准备新代码，准备期间旧 READY VM 继续服务；`restart_pending=true` 覆盖准备、切换和新 VM 初始化，结束于 READY 或 FAILED。待处理期间禁用重复启动/重启，停止仍可取消尚未提交的准备；取消后显示 `RESTART_CANCELLED`。准备失败保留旧 VM 与 incarnation，页面独立显示 `restart_error`；新代码 init 失败则实例进入 FAILED，按已有自动重启策略处理。最终状态通过刷新查询，CPU 历史只在真实 incarnation 变化后重建基线。

代码来源由受信运行配置决定，页面不接受源码或输出目录路径。可按定义配置 `restart_sources` 的 `project_root` / `build_root`，由框架自动检查编译 WS；未配置时重新读取最新已发布构建代。提交后重新初始化 VM，旧 Lua 状态和协程不保留；该流程是重启，不是保留状态的完整热更新。

WS 代码在目标实例 VM 内执行，可以影响它的全局状态及可访问的库；不能直接读取已有函数的 lexical local / upvalue。系统 module 和 C module 也可作为目标，脚本保留目标自身权限；没有 WS 入口的 C module 只能导入内置 API 和登记类库。默认每实例预算为 1000 ms、1,000,000 指令、64 KiB 打印/返回值展示、8 MiB 活动 Lua 分配正增长累计量；页面允许的输出上限为 512 KiB。源码最多 64 KiB。其他预算范围、取消与内存边界见 API 手册。可选文件执行仍需可信 `admin_script_root`，并保留相对路径边界；直接输入代码不需要该配置。

“同时将 print 输出到进程终端”默认勾选，对应 HTTP `options.echo_print=true`。
`print` 既作为有界 `output` 返回页面，也把该次安全捕获的新字节尽力写到运行 WS
的进程 stdout；不增加前缀、不额外输出返回值，不经过 `ws.log` 等级、格式或文件
路由。关闭勾选只关闭 stdout 回显，页面捕获仍保留。直接调用原生
`admin.exec` / `admin.exec_file` 时，`echo_print` 默认仍为 `false`。回显使用同一
输出预算；stdout 满、关闭、部分写或错误会停止本次脚本后续回显，不改变脚本结果
或捕获内容，也不会重执行脚本。

单目标和全部执行都会携带点击时的 `expected_incarnation`。它是 `/exec` 或
`/exec-file` 请求 body 的可选顶层正安全整数，范围为 `1..9007199254740991`，
由原生执行入口原子检查并绑定目标 VM 世代。目标已重启时返回
HTTP `409 / ADMIN_INSTANCE_CHANGED`、`uncertain=false`，明确本次脚本未执行；
`NO_INSTANCE`、`MODULE_NOT_READY`、`INSTANCE_ACTION_BUSY` 也按 409 明确拒绝。
省略该字段的直接 HTTP 客户端仍按原生入口此次绑定的当前实例世代执行。

### 全部 module 执行

在目标下拉选择“全部 module（当前 READY 实例）”，输入代码后点击“全部执行”。
可选文件模式使用同一批次调度。点击时复制当前已加载列表的
`name/incarnation/state` 快照；READY 的业务、系统、C、单例和多例每个实例各执行
一次，非 READY 在结果中显示跳过。之后出现的新实例不自动加入，重建的同名实例
也不会替代快照目标。客户端逐实例调用原有单目标 API，没有新的广播 HTTP 端点。

最多 4 个请求并发，单个失败或结果未知后继续其它目标；时间、指令和内存预算
仍按每个 VM 独立应用，整批不是事务。批次文本总预算为 1 MiB，按快照中的 READY
数量 `N` 分配每实例输出额度：

```text
max_output_bytes = min(用户设定, max(1024, floor(1048576 / N)))
```

`N=0` 时不发执行请求。当前列表最多 1000 个实例，每实例最低 1 KiB；页面同时
限制累计保留的 `output/values/error` 文本不超过 1 MiB，在 UTF-8 边界截断，
不无限保留大结果。实例名称、状态等元数据不属于执行输出。多 VM 的终端 print
可能交错，页面按实例分别显示结果、错误、截断和跳过/未知原因。

“停止调度”、离开工作台或卸载页面，只停止未开始的目标并结束浏览器等待；
排队目标显示跳过，在途目标显示结果未知。服务器任务及副作用可能继续，不能把
停止等待解释为取消或回滚。页面不会自动重试这些 POST 请求。

可以用下面的代码确认每个执行目标的实际 VM 身份：

```ws
local m=require("ws.module")
print("当前实例",m.self())
return m.self()
```

直接 HTTP 调用的参数示例；`expected_incarnation` 需替换为 `/api/v1/state` 中
目标的当前世代：

```json
{
  "instance": "app",
  "source": "print(\"hello WS\"); return 6*7",
  "expected_incarnation": 7,
  "options": {"echo_print": true}
}
```

执行失败、指令/内存预算或等待超时不会撤销已发生的状态修改、MQ 或外部副作用。页面不自动重试 POST；发生连接中断或结果不确定时先刷新状态再决定后续操作。

## 失败日志

HTTP后台使用日志名`http_debug`、ERROR等级记录`event=operation_failed`，覆盖请求拒绝/异常、执行结果失败、日志操作失败、响应编码超限、伪MQ请求及后续状态查询观察到的module/restart/shutdown失败。字段为白名单method/route、phase、安全code、status/uncertain、可安全识别的target与incarnation/expected_incarnation及常量summary；HTTP200也可能对应已明确返回的执行失败或观测事件。未知路径记`<unmatched>`，不记录query、headers、body、token、源码、args、原始错误、print或返回值。完整字段见[失败日志API](../../../docs/api/index.html#http-debug-error-log)。

生命周期日志按实例/世代/阶段/错误存在性去重，最多1024项并随state清理已消失实例；错误消失后重现可再次记录。日志遵守既有筛选和输出配置，记录本身受保护且best effort；抛错、nil/error或过滤不会改变原HTTP/脚本结果，也不递归日志、print或重执行业务。WS此层没有公开安全stderr接口，不承诺额外兜底；底层module.load失败另由`ws.module`记录安全加载上下文。纯浏览器连接/本地错误只有console.error安全metadata，不能保证服务器收到或产生日志。

## 协议与能力边界

静态资源与 `/api/v1/*` 在同一 HTTP origin。受保护 API 要求 `X-WS-Debug-Request: 1`；POST 使用 `application/json`；配置 token 时同时要求 `Authorization: Bearer <token>`。后台校验 Host 与浏览器 Origin，不开放跨域 CORS。响应采用 `{ok:true,data:...}` 或 `{ok:false,error:{code,message,uncertain?}}`；完整路径、参数与错误见 [API 手册](../../../docs/api/index.html)。

当前热更新引擎尚不支持保留业务状态与旧协程的完整代码更新，页面如实显示不可用，预留接口返回明确的未实现结果；Module 重启不是热更新。Web 支持有时限的 WS/Lua 指令栈采样，已有 `ws monitor` 仍可独立按原有预算采集。火焰图宽度表示指令样本占比，不是 CPU 时间百分比；不能细分原生 C 内部耗时。

## 前端维护

React 源码、锁定依赖、许可和预构建资源位于 [web/](web/README.md)。运行时不依赖 Node.js、CDN 或外部字体。普通 `make` / `make native` 校验源码和资源哈希并使用已提交的 `dist/`，不安装 npm 依赖。

修改前端后显式执行：

```sh
npm --prefix modules/ws/http_debug/web ci --no-audit --no-fund
make web-debug
make check-web-debug test-web-debug
make native
make test-http
```

`make web-debug` 重建 React 资源与 manifest，再生成嵌入的 `assets.ws`；不要分别手改派生产物。`make test-http` 验证协议、MQ 适配器与后台集成，`make test-web-debug` 验证请求、采样与前端资源一致性。

## 运行中信号开启

更新后的服务默认接收 SIGUSR1；在初始 cwd 的 `debug.conf` 中通过 `[debug] module=telnet_debug` 或 `module=http_debug` 选择本模块，并在对应 `[telnet_debug]` / `[http_debug]` 配置段设置参数。文件缺失时选择 Telnet；READY 实例重复触发不重新初始化，关闭后可再触发。`--debug-signal USR2` 改选信号，`--no-signal-debug` 完全关闭。配置接受遵循全局缓存规则，后续错误不撤销已接受段；信号到达不表示加载完成。入口关闭/旧版本进程收到用户信号可能退出。完整配置、失败与调度边界见 [信号调试 API](../../docs/api/index.html#signal-debug-startup)。

“业务工具”页读取 `GET /api/v1/tools`，按 `ws.debug.register` 的参数定义自动生成表单，
支持metrics/table/form/json声明式布局。执行走 `POST /api/v1/tools/call`，
绑定目录快照的实例incarnation，副作用操作需确认，不自动重试。业务回调与Telnet共用，
没有自定义HTML/JS注入。完整示例见 `examples/debug_tools/README.md`。

`POST /api/v1/modules/start` 可传 `{name:"worker",instance_name:"worker-east"}`，
为已登记的多例定义创建全局唯一名称；返回实际 `data.name`。省略instance_name时保留既有关闭记录的restart兼容行为。
页面现有start按钮仍限制单例；具名多例也可从WS工作台调用module.start，或在Telnet使用start NAME INSTANCE。

## 有时限的火焰图采集

从 Module 行的“火焰图”按钮或侧栏“性能采集”进入，选择实例与时长（0.1–1000 秒，默认 3 秒），点击“开始采集”。绑定点击时的 `name/incarnation`，目标换代或停止即结束，不改投新 VM。同进程最多一个 Web/monitor collector；已连接 DAP 时拒绝开始。支持提前停止、函数来源/行号查看、点击放大和导出离线 speedscope JSON。

仅显式开始时才安装 COUNT 采样 hook（函数计时时另启 CALL/RET）、分配固定 collector；不采集时不安装 hook、不新增采集线程或计时任务、不维护额外 coroutine 注册表。结束由宿主 scheduler/指令安全点的单调时钟截止控制，先卸载 hook，再有界序列化并释放 collector/控制 VM；页面关闭、切页、隐藏或断线不延长采集。长时间不返回的 C 调用不能抢占，停止可能延迟。

保留最近一个不超过 1MiB wire 的结果 60 秒，新采集替换旧结果；导出/控制 VM 内存预算 4MiB，失败仍卸载采样。返回的浏览器结果可在当前页面继续查看。栈来源使用目标 VM 封存版本，未知行号保持 0。全窗口采用最多 128 个样本的有界 reservoir 保留；显示丢样/截断/PARTIAL，空样本不会显示成 CPU 为0。采集默认关闭且与 CPU/内存统计开关独立。

`GET /api/v1/profile` 查询最近会话；`POST /api/v1/profile` 的 `op=start/status/stop/result` 由 `ws.admin.profile` 执行，start 必须带 `instance/expected_incarnation/duration_ms`，stop/result 必须带 `id`。沿用同源、请求头和 token 校验，POST 不自动重试。运行时新增接口需要升级二进制；旧进程不能仅重启 Web module 获得该能力。

### CPU 与函数调用统计

“CPU 时间与调用次数”默认勾选；仅在显式采集窗口内启用函数调用/返回hook，开销高于仅指令采样，取消勾选可保持原先的采样方式。新内核通过 `profiling_metrics_supported` 和 HTTP `capabilities.profiling.function_metrics` 公布能力。

结果增加目标 VM 运行段的 CPU 时间、窗口平均单核 CPU、运行段经过时间，以及可按自身 CPU/调用进入次数/经过时间排序的函数表。表中区分自身/含子调用 CPU、实际观察到的调用进入、完整返回、不完整与尾调用，以及累计经过时间、自身运行时间、完整返回的平均/最大单次耗时。含子调用仅指同协程同步调用，跨协程运行分别归属，避免重复计数；含子调用数据存在嵌套，不能逐行求和；窗口边界上的调用单列，平均值只用完整返回计算。

线程 CPU 由 owner 线程时钟差值测量，包含采集开销，不包含原生后台线程。同步 C 调用可被观察到边界 CPU/经过时间，但不能细分其内部 IO；yield 挂起期间不计入该 VM CPU。经过时间包含等待与子调用，不能直接标为 IO 耗时。时钟或函数指标不可用时显示未采集；指令火焰图宽度仍然是样本占比。完整 JSON 导出包含这些指标，原 speedscope 导出继续仅包含指令样本。
