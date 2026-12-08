> 来源 docs/language/data/language.json；保留全部字段与规则。

### 业务 VM 环境与编译期能力范围

#### id

framework-environment

#### 标题

业务 VM 环境与编译期能力范围

#### section

框架规则

#### 实现状态

implemented

#### 用途

业务 VM 开放 Lua 标准库；WS 静态导入与原生 Lua 动态装载分别遵循各自规则。

#### 行为与约束

- 业务及管理执行的类型环境保留 io、os、package、debug、load、loadfile、dofile、_G 和 string.dump 的内核标准声明。业务 VM 不再屏蔽这些标准能力；文件、进程、动态库与 hook 操作由调用方负责，原生阻塞调用不会自动 yield。
- 业务全局 require 保留 Lua 原生实现，依次使用 package.loaded 和可修改的 package.searchers（包括 preload、Lua 文件与 C 动态库）；原生搜索未命中时，最后的 WS searcher 提供 ws.*、登记类库和已捕获项目代码。原生路径可绕过 WS 的来源、归属、测试后缀与不可变版本捕获，不自动获得 WS 编译、源码映射或重启身份。
- WS 源码的静态 require 仍需字面量并通过依赖图、声明和 module/public 检查，编译时不执行原生加载器。Teal 宏继续禁用。run/gen 工具 profile 保留各自既有的能力范围。

#### 具体示例

### 检查标准库调用（仅编译，不读写文件）

#### 标题

检查标准库调用（仅编译，不读写文件）

#### 适用语言/范围

ws

#### 错误码/代码

```ws
local file = io.open("config.yaml", "r")
if file then file:close() end
print(os.time())
local chunk = load("return 42")
print(chunk)
```

#### expect

pass

#### 限制与注意

- 标准库资源按 Lua 规则释放，例如 io.open 成功后的文件由调用方 close；原生 require 使用本 VM 的 package.loaded 缓存，首次加载可额外返回 loader data。原生失败保留 Lua 的异常或 nil,error 语义，不由 WS 自动改写或记录每次失败。debug 可改 hook，os.exit 可退出进程；开放环境不是安全沙箱，也不保证原生能力遵守框架预算。

#### sources



### 协程、任务与 module 通信

#### id

framework-coroutines

#### 标题

协程、任务与 module 通信

#### section

框架规则

#### 实现状态

implemented

#### 用途

继续使用 Lua 协程及 WS 托管任务，不新增第二套协程或 Go 风格 chan。

#### 行为与约束

- module 内直接函数调用；跨 module 使用 ws.module.call/send，通过 MQ 传递受支持的数据。每个 module 实例仍是独立 Lua VM；普通值按 codec 编解码复制，ByteBuf 则保留不可变 pin，并在接收 VM 建立共享底层字节的只读视图，不复制字节负载。发送方后续修改使用写时复制（COW），双方包装独立释放并分别受资源预算约束。
- module.sleep/call 会挂起当前托管任务；spawn_child 创建当前 VM 内的子任务。使用这些能力需要处于框架允许的任务阶段，不能在源码加载顶层产生业务副作用。
- 编译器检查函数参数、API 名称和已声明的选项类型，不执行完整的 effect/yield 分析，也不证明不会死锁、超时、饥饿或触发 MQ 背压。

#### 具体示例

### 启动回调内创建子任务

#### 标题

启动回调内创建子任务

#### 适用语言/范围

ws

#### 错误码/代码

```ws
local module = require("ws.module")
return {init=function()
   module.spawn_child(function()
      module.sleep(10)
      module.send("worker", "lua", "tick")
   end)
end}
```

#### expect

pass

#### 限制与注意

- 原始 coroutine 操作受现有运行时封装约束。WS 语言没有自动产生 NIO 驱动、网络协议或跨 VM 对象引用。

#### sources

- https://www.lua.org/manual/5.5/#2.6

### 共享数据与不透明原生类型

#### id

framework-shared-sdk

#### 标题

共享数据与不透明原生类型

#### section

框架规则

#### 实现状态

limited

#### 用途

共享句柄、写句柄、快照和视图声明为原生 userdata；静态类型不替代租约与发布权限。

#### 行为与约束

- SDK 通过 is userdata 区分原生对象与可自行构造的普通 table。handle:get 一次读取当前版本路径；snapshot:get 在固定版本内读取，多次读取和跨等待的一致性依赖快照租约。
- WsSharedValue 为 nil、boolean、number、string 或 WsSharedView。处理标量时使用 is 缩窄类型。WsSharedView 首版保守建模为不透明类型，typed .ws 推荐通过 get 路径读取。
- 当前继承的 __index 声明也允许赋值，无法完整表达任意只读索引；因此 SDK 不声明视图的动态索引和迭代。原 Lua API 的这些操作仍存在，后续可在语言中加入真实只读视图规则。

#### 具体示例

### 固定版本读取一个标量

#### 标题

固定版本读取一个标量

#### 适用语言/范围

ws

#### 错误码/代码

```ws
local shared = require("ws.shared")
return {init=function()
   local snapshot <close> = shared.open("config"):snapshot()
   local port = snapshot:get("server", "port")
   if port is number then print(port + 1) end
end}
```

#### expect

pass

#### 限制与注意

- 编译器不证明发布者权限、writer epoch、CAS 成功、快照未关闭或原生内存预算；这些仍由运行时验证。
- userdata record 方法字段并非完整的不可变类型系统，不宣称已静态阻止所有句柄写入。

#### sources



### 配置默认值与类型化调用

#### id

framework-conf-sdk

#### 标题

配置默认值与类型化调用

#### section

框架规则

#### 实现状态

limited

#### 用途

默认值对象按需覆盖，成功文件接受全局分段；跨module读取仍按各自schema转换。

#### 行为与约束

- conf.load(filename,obj,section1,sectionobj1,...) 更新已有默认值对象；编译器检查调用结构，实际 INI/YAML 解析、点路径覆盖、类型转换和 shared 发布在运行时完成。
- ConfigFile 是框架拥有的 Lua 对象，SDK 暴露 get/reload/watch/publish/close 等方法。显式 F|nil 返回用 is F 缩窄后访问方法。
- 外部文件可能在编译后变化，编译器不会把配置值内联到 Lua，也不会证明任意 conf.parse 结果符合业务 record；使用 required/validate 及业务入口检查建立这种保证。
- 业务conf.load/open与已提交File:reload接受文件全部命名分段到Runtime全局缓存；conf.parse保持纯解析与旧分段注册规则。未绑定INI段、有显式CONF时的未绑定YAML mapping只保留不混入原obj；无CONF的YAML仍是原根映射，同时每个顶层mapping可按大写段名读取。ENV仅展开，不能读取为段。
- conf.load_section(name,obj)不读FS、不走MQ、不yield，以调用时obj当前默认值原地overlay，成功返回true,nil,global_snapshot_version，缺段或ENV为false,CONF_SECTION_NOT_FOUND；已识别缺段、转换或配置预算失败保持obj。这是一次快照，不是live绑定；再次读取用当时obj为默认，原始类型/引号/null信息不受发布者默认值影响，变量在接受文件时冻结。
- 同名段按最近成功文件整段优先，不逐字段拼接；同源新代删除段后回退其它文件保留段。close/GC/发布module stop或restart不撤销缓存。源已被其它handle更新时旧File.reload先报CONF_SOURCE_STALE，即使字节相同；no-op reload不重新发布/提升版本，force成功才重提。普通解析、校验、CAS和提交前准备失败保留File/obj/cache/shared CAS全部旧值。
- File.status.source_version和global_version表示该句柄最后接受的源代及全局提交序号，无registry为nil；原version与reload第二返回值仍是shared DataVersion。业务File接受后可直接watch，无需显式shared.publish；NULLregistry兼容内部工厂继续旧前提。
- 原数据由Runtime registry及每来源稳定有预算Lua控制状态持有，不复制全文件到每个VM、不跨VM共享业务table指针；只对defaults/result做有限codec传输。缓存128来源/每源1024段、每源64MiB/总256MiB，wire16MiB+100000节点/48层，control每操作20000000指令/1000ms；原4MiB/100000节点/32层配置限制仍适用。
- 根conf_files plain稠密数组最多128项，先于CLI重复--conf（最多128项）逐文件接受，发生在任何module VM前；相对CONFIG实际目录，无CONFIG时cwd，失败终止启动，不自动watch。普通文件接受是用户选择的ambient配置写作用域，所有module可读取包括token等字段，不声称秘密隔离。
- 启动统一预载 conf_files/--conf 后，日志组件先用 conf.load_section("log", {}) 读取已接受的日志段，再初始化其它运行时内容和 module。YAML 顶层 log / INI [log] 的字段按日志 API 校验，缺段用默认，非法日志配置终止启动。已移除 runtime.logging 和 --log-config/--log-watch-ms；日志不自行读文件或监听，缓存更新须通过管理显式 reload 才应用到日志基线。
- 日志 [log].output 可指定 type="file" 和 filename，自动创建缺失父目录；interval=day/hour 按本地日历切换，max_bytes 控制分卷字节阈值，max_files 限归档数量，max_age_days（0..36500，默认0）按归档mtime限制保留天数。记录不拆分，单条超过阈值可独占超限卷；清理由实际写入触发，只处理当前文件的数字归档族。
- 日志 console={enabled=true,stream="stderr"} 是独立附加终端配置，可与 output.type="file" 同时使用；默认 disabled 保持原路由行为。它按 enabled/stream 部分 overlay，共享过滤和单次渲染；双写任一失败可能已有另一目标写入，返回错误不表示两个目标都未写入。

#### 具体示例

### 加载默认值或显式打开配置

#### 标题

加载默认值或显式打开配置

#### 适用语言/范围

ws

#### 错误码/代码

```ws
local conf = require("ws.conf")
local type T = require("ws.types")
return {init=function()
   local defaults: table = {server={port=8000}}
   local ok, err = conf.load("app.yaml", defaults)
   assert(ok, err)
   local file, why = conf.open("app.yaml", {format="yaml"})
   if file is T.WsConfigFile then
      print(file:get("server", "port"))
      file:close()
   else
      error(why)
   end
end}
```

#### expect

pass

### WS：以当前VM默认值读取预载全局段

#### 标题

WS：以当前VM默认值读取预载全局段

#### 适用语言/范围

ws

#### 错误码/代码

```ws
local conf=require("ws.conf")
return {init=function()
 local options: {string:any} = {port=2323,max_clients=4}
 local ok,err,version=conf.load_section("telnet_debug",options)
 assert(ok,err)
 print(options.port,version)
end}
```

#### expect

pass

#### 限制与注意

- schema、只读数据和配置版本仍属于运行时边界；类型断言不能验证外部输入。
- load_section返回元组不具备跨返回值的完整静态判别；缓存版本只用于快照诊断，不使table变只读或实时更新，类型断言不能验证外部配置。
- 仅有界、可信的内部原子提交/回滚暂停GC和Lua hooks；读取、解析、转换、用户validate及候选准备照常受预算约束。完成后恢复原GC状态及精确hook倒计数，反复提交不能重置指令预算。
- 外部admin/script预算hook可能在整笔事务提交、hooks恢复后才报错；外层脚本报错或pcall失败不能证明配置未更新。核对当前对象、File状态和缓存版本，不把完整提交后的预算中断当作未发生副作用。

#### sources



### WS来源快照、源码调试与统一插件

#### id

framework-ws-source-debugging

#### 标题

WS来源快照、源码调试与统一插件

#### section

框架规则

#### 实现状态

implemented

#### 用途

原始.ws与构建代一起封存，统一WS Language插件提供WS行断点、单步、捕获源码和只读变量。

#### 行为与约束

- 每个生成实现带.lua.wsmap二进制WSMP1，记录原始WS路径/完整字节、生成Lua SHA-256、生成行到WS行及source/compiler绑定区间。加载器校验并捕获后，显示来源使用该不可变版本，不重新读取当前磁盘WS。
- source_map_kind=ws-source-map-v1。未知行用0表示，不猜测第1行；没有映射的纯类型行不自动移位。局部变量和表有界只读查看，编译器临时绑定依据明确来源过滤，保留同名用户变量；DAP变量查看不执行__index、__tostring，也不支持任意表达式evaluate。Telnet管理终端的exec是独立的目标VM任务能力。
- 安装一个WS Language VSIX即可同时获得语言工具和type=ws调试。launch可先build业务再拥有一个子进程；attach共享本机监听，多个外部ws独立连接。停止launch会话终止其子进程，分离外部attach只恢复与断开对应进程。
- 运行配置runtime.ws与测试清单ws.tests.ws使用可信控制面单文件profile，保留stdlib和lax边界；业务模块仍走严格check/build。生产配置的loadfile/dofile/require继续禁止.test.ws/_test.lua与ws.test，缓存和preload不能绕过。

#### 具体示例

### 构建WS示例和统一VSIX

#### 标题

构建WS示例和统一VSIX

#### 适用语言/范围

sh

#### 错误码/代码

```sh
WS_VERSION=$(make -s print-version)
BUILD_DIR=$(make -s print-build-dir)
make examples vscode-extension
# Install "$BUILD_DIR/extensions/ws-language-$WS_VERSION.vsix"
# Open examples/debugging/modules/demo/main.ws and set a mapped line breakpoint.
```

### 一个WS launch会话

#### 标题

一个WS launch会话

#### 适用语言/范围

json

#### 错误码/代码

```json
{"type":"ws","request":"launch","name":"WS demo","wsExecutable":"${command:wsLanguage.defaultExecutable}","wsProgram":"${workspaceFolder}/examples/debugging/runtime.ws","cwd":"${workspaceFolder}","project":"${workspaceFolder}/examples/debugging/modules","buildOutput":"${workspaceFolder}/build/examples/debugging"}
```

#### 限制与注意

- 来源显示不授予导入权限；原始.ws入口根据真实map定位实现，不是直接改后缀。
- 当前支持行与绑定区间；DAP调试尚不支持任意表达式求值或写变量，不承诺完整列级/表达式映射或活栈热更新。
- 稳定ScriptID/FunctionID/VarID和持久Cell热更新协议仍为后续设计。
- WS日志与Runtime profiler已使用所属VM封存的原始WS路径及定义行范围，未知行保持0；函数身份仍为会话内来源范围分组，不代表稳定FunctionID或完整列/表达式映射。

#### sources



### 测试编译模式与 ws.test

#### id

framework-test-profile

#### 标题

测试编译模式与 ws.test

#### section

框架规则

#### 实现状态

implemented

#### 用途

*.test.ws自动发现并隔离构建；测试可以互引，普通代码不能引用测试。

#### 行为与约束

- 测试统一命名*.test.ws，生成*.test.lua；普通源即使使用--test也不能引用测试文件或ws.test。测试文件可以require "helper.test"引用同包测试助手，仍执行module/public归属规则。生产也继续阻止旧*_test.ws/*_test.lua。
- 测试代码使用相同框架 SDK 和模块环境。测试模式只表示允许检查与生成测试源码，不会把测试能力加入普通生产 VM。实际运行仍交给 ws test/bench。
- 测试上下文的 eq/deep_eq/truthy/raises/defer/eventually 等方法有声明；_collect/_run 是内部执行 API，语言 SDK 为导出覆盖保留它们，但不作为推荐业务测试入口。
- ws test/bench --project DIR自动发现所有*.test.ws，--module和--path筛选；保持suite/case API，普通table导出的helper跳过。无需先手动build，隔离产物放PROJECT/.ws-test。测试配置可使用ws.tests.ws补充fixture。默认终端汇总；--report-dir显式写HTML/JSON。

#### 具体示例

### 测试模式下的 suite

#### 标题

测试模式下的 suite

#### 适用语言/范围

ws

#### mode

test

#### 错误码/代码

```ws
local test = require("ws.test")
local type T = require("ws.types")
return test.suite({name="arithmetic", cases={
   test.case("addition", function(t: T.WsTestContext)
      t:eq(2 + 3, 5)
   end),
}, benchmarks={
   test.bench("addition", function(): integer return 2+3 end),
}})
```

#### expect

pass

#### entry

arithmetic.test.ws

#### 限制与注意

- 测试回调可有被忽略或用于测量 sink 的返回值，但有返回值的匿名函数仍应写出其类型。
- 无case默认显示[no tests]成功；显式--filter没有匹配仍失败，避免拼写错误假绿。

#### sources



### 哪些检查已前移，哪些必须留在运行时

#### id

framework-compiler-migration

#### 标题

哪些检查已前移，哪些必须留在运行时

#### section

设计与演进

#### 实现状态

limited

#### 用途

前移确定性静态错误，保留依赖实时状态、资源和外部输入的运行时检查。

#### 行为与约束

- 已前移：已知依赖是否存在、导入路径歧义、package.wd 语法及私有包隔离、生产测试禁令、业务缺失全局、宏禁令、API 参数类型和参数数量、record 字段拼写，以及日志等级、当前消息协议等有限枚举值。
- 部分可检查：配置选项结构、RPC 顶层参数类别和函数返回形状。动态变参的日志键值配对、conf.load 分段配对、record 必填与空值并未得到完整证明；table 嵌套内容仍需运行时验证。
- 保留运行时：实际 VM 归属、实例存在与路由选择、MQ 容量和背压、超时及 yield 阶段、codec 环/深度/大小、共享发布权限与版本 CAS、租约释放、文件变化、故障恢复、诊断采集预算和外部配置验证。
- ws native export已可从原生module显式接口元数据生成.wd、类型化RPC代理与schema。面向普通业务module的通用协议schema和代理生成、真正的只读视图、effect/yield标记及完整列/表达式源码映射仍待扩展，需要相应语言及运行时契约。

#### 具体示例



#### 限制与注意

- 运行时校验不能因为编译器已有相似检查而移除；现有 Lua 程序、断言和动态输入仍可能到达原生接口。

#### sources



### 架构方向：WS 业务语言、自有运行时与 Lua 执行内核

#### id

language-runtime-architecture-direction

#### 标题

架构方向：WS 业务语言、自有运行时与 Lua 执行内核

#### section

设计与演进

#### 实现状态

planned

#### 用途

以 WS 作为唯一业务语言契约，WS自维护核心提供前端，Lua 继续作为内部执行内核；自有 WS 运行时承载服务能力、优化与未来受管理热更新。

#### 行为与约束

- 目标分层已确认：业务面向 WS 语言、ws.* API 和 WS 工具链编程；WS核心继承Teal的语法、类型检查与生成基础并由本项目维护；Lua 是内部执行后端。模块、消息、调度和状态的对外约定由 WS 定义，不由某个后端库或 Lua 内部对象布局直接定义。
- 当前自有 WS 服务运行时已实现 module/独立 VM、MQ、任务调度、共享数据和诊断等能力；后续运行时优化与受管理热更新继续由 WS 层及必要的执行内核适配承担。完整 managed VM、共享Cell、多代栈帧与状态迁移仍属规划，不能把这次架构决策解读为新执行内核或完整热更新已经可用。
- 保留显式 check/build 作为当前工作流。现阶段编译结果仍是 Lua 源码，运行/测试配置可用可信.ws，调试已按WSMP1的真实行映射使用原.ws和捕获版本；可见Lua产物仍是过渡的后端实现。后续继续完善列/表达式与稳定身份，本条目没有引入新的可用命令、API、字节码或IR契约。
- Lua兼容分三层界定：普通语法尽量兼容 Lua 的表达式、控制流、table 和函数习惯，但 WS 的类型、包隔离、静态导入及默认值规则仍有效；既有 .lua 应用继续使用当前兼容运行路径，不自动获得 WS 静态证明；原生库通过明确声明、类型化封装和受控桥接接入 WS，具体桥接契约需继续设计。兼容不等于严格 WS 可以直接接受任意动态 Lua 源码。
- 后端内部沿用的 Lua C API 与原生模块仍受所绑定版本及构建约定约束，不承诺跨 Lua 版本的稳定 C ABI。外部 Lua/C 库也不自动获得全热更新：闭包、全局状态、userdata、外部资源及原生调用的生命周期必须按 WS 的兼容与迁移规则分别处理，这些规则尚未完整实现。
- 当前编译和运行链已保留原始.ws身份、WS字节快照及生成行/绑定来源，ws-source-map-v1由WSMP1绑定实际Lua摘要。未来仍须建立稳定ScriptID、FunctionID、VarID与多代执行身份，使旧帧/闭包对应真实版本；当前磁盘或单次TypeReport编号不能替代这些稳定身份。
- 未来被状态模型纳入持久化的共享Cell应在热更新时保留并复用已有值，不能通过重跑模块的默认初始化把持久状态覆盖为0、false、空串或nil。新Cell的初始值和显式迁移按后续状态协议决定；普通新函数调用产生的局部变量仍按 WS 声明规则初始化。哪些变量进入持久Cell及如何迁移，仍需独立设计，当前默认值实现没有这些热更新能力。

#### 具体示例



#### 限制与注意

- 本条目是架构方向规划。可用语法、API、命令和产物格式仍以标为已实现的条目为准。
- 语言契约、服务运行时和执行内核是三个职责层次；演进时须同时维护WS语义、版本元数据、运行时生命周期与Lua后端适配。

#### sources



### 尚未实现的语言与热更新能力

#### id

language-future-work

#### 标题

尚未实现的语言与热更新能力

#### section

设计与演进

#### 实现状态

planned

#### 用途

将后续语言设计与当前可用能力明确分开。

#### 行为与约束

- 尚未实现：严格非空、合同/前后置条件、状态权限与线性所有权、强类型远端协议推断、Go 风格 chan、语言级 NIO、任意只读结构的完整静态表达、完整列级 source map，以及独立 WS 语义 LSP。
- 现有运行时的完整热更新仍处于独立实验模型阶段。增加 .ws 编译器不会自动替换活跃函数、迁移 upvalue、更新挂起栈帧或完成跨 module prepare/commit。
- 编译结果、依赖图和原始位置为未来热更新及工具链提供基础，但不能被解释为稳定函数 ID、热更新 ABI 或状态迁移方案已经落地。

#### 具体示例



#### 限制与注意

- 后续新增语法或框架契约时，应同时更新本参考、SDK、编译器检查与编辑器支持。

#### sources



### 显式代码生成与*.gen.ws

#### id

framework-generation

#### 标题

显式代码生成与*.gen.ws

#### section

框架规则

#### 实现状态

implemented

#### 用途

显式ws gen发现--ws:gen命令和*.gen.ws工具；普通build/run不自动触发。

#### 行为与约束

- 真实代码行首的--ws:gen COMMAND ARGS为生成指令，可以有space/tab缩进，前缀必须精确且后接空白或行尾。字符串、长字符串、已有注释里的相同文本不作为任务；普通整数除法//仍是语言运算符。
- 普通check/build/test/config/run只把指令行视为注释，不执行。扫描与编译共用同一个词法helper；原WS文本与行列保存，WSMP1仍封存原始字节。
- ws gen扫描项目.ws，--module/--path筛选，按module名、相对文件路径、源行号顺序执行。命令的cwd为源文件所在目录；分词后做一次环境展开，再以argv调用，不隐式启动shell，也不展开glob/管道/重定向。需要shell时显式写sh -c "..."。
- 源文件可无package.wd，指令任务此时module为空、public=false；有目录声明时沿用真实owner/public。WSFILE、WSLINE、WSMODULE、WSPACKAGE、WSROOT和DOLLAR提供任务上下文。首命令ws使用当前ws二进制，无需额外配置PATH。
- 保留无指令*.gen.ws的旧自动脚本执行；含指令的.gen.ws只执行其指令。能明确解析的ws run目标若同时是旧自动脚本，则抑制该旧自动任务，避免重复；用户明确写的多条命令不合并。
- --list只列计划，--check验证指令参数并检查旧自动工具，不运行外部命令，也不保证外部工具或它生成的源码正确。任一任务失败停止后续；外部命令受墙钟、输出上限和取消监管，Luaheap限额仅对内置脚本工具适用。生成写入不承诺回滚。

#### 具体示例

### 业务WS中的生成指令与整数除法

#### 标题

业务WS中的生成指令与整数除法

#### 适用语言/范围

ws

#### 错误码/代码

```ws
--ws:gen external-tool "one argument"
local quotient = 13 // 5
print(quotient)
```

#### expect

pass

### 独立脚本的显式生成命令

#### 标题

独立脚本的显式生成命令

#### 适用语言/范围

sh

#### 错误码/代码

```sh
WS=$(make -s print-ws-path)
"$WS" gen --project examples/scripts --list --json
"$WS" gen --project examples/scripts
"$WS" run examples/scripts/hello.ws -- Alice
```

#### 限制与注意

- 这是WS定义的生成指令语法，不承诺完整兼容Go generate；当前不提供Go的-command别名或-run/-skip正则旗标。
- 命令来自用户显式运行的可信开发源码；可执行外部程序，不是操作系统沙箱。

#### sources

- https://pkg.go.dev/cmd/go#hdr-Generate_Go_files_by_processing_source

### 独立脚本：ws run与script profile

#### id

framework-script-run

#### 标题

独立脚本：ws run与script profile

#### section

框架规则

#### 实现状态

implemented

#### 用途

自动严格检查并执行指定.ws，可读写文件、接收arg，保留调用cwd，不启动module。

#### 行为与约束

- ws run FILE.ws直接执行顶层并忽略返回值；runtime.ws返回配置table也不会因此启动服务。要启动服务仍使用ws runtime.ws。服务默认不限制累计调度轮次；仅显式指定--max-steps N（正整数）时启用整个Runtime的预算，包含空闲等待轮次。任务和等待资源耗尽时仍正常退出，轮次预算不能抢占Lua/C长调用。允许普通.ws或.gen.ws，禁止测试/声明/metadata入口，普通脚本也不能导入测试或gen作为依赖。
- 没有--project时项目根为脚本所在目录，相对FILE基调用cwd；显式--project时相对FILE基该根，已有目录归属仍有效。缺根声明时在产物中合成public，不在源码旁写package.wd。
- arg[0]是源脚本canonical绝对路径；文件后参数进入arg[1...]，可用--分隔。执行cwd仍为命令启动cwd；从--ws:gen启动时，cwd由生成指令先设为源文件目录。
- script profile提供typed io/os文件操作、arg及标准纯库；不注册服务用ws.module/shared/test。用ws check/build --script或VSCode显式profile=script检查这些独立文件，不放宽生产server规则。
- 每次独立任务进程与VM，默认整任务30秒、执行Luaheap128MiB；stdin/stdout/stderr实时继承。编译失败不执行，信号与超时会终止进程组并回收；已经写入的文件不回滚。

#### 具体示例

### 可运行的独立脚本

#### 标题

可运行的独立脚本

#### 适用语言/范围

ws

#### profile

run

#### entry

hello.ws

#### 错误码/代码

```ws
--ws:gen ws run $WSFILE generated
local name: string = arg[1] or "world"
print("Hello, " .. name)
```

#### expect

pass

### 运行与显式检查

#### 标题

运行与显式检查

#### 适用语言/范围

sh

#### 错误码/代码

```sh
WS=$(make -s print-ws-path)
"$WS" run examples/scripts/hello.ws -- Alice
"$WS" check --script --project examples/scripts hello.ws
```

#### 限制与注意

- 独立脚本是可信本机工具，不提供文件系统沙箱或进程RSS上限。
- 当前执行错误保留内部Lua错误文本；编译诊断具备原WS来源，不凭纯后缀制造错误映射。

#### sources



### lualib静态类库与嵌入源码

#### id

language-linked-libraries

#### 标题

lualib静态类库与嵌入源码

#### section

编译与产物

#### 实现状态

implemented

#### 用途

C、WS和Lua类库编译进同一个ws，由可信catalog同步连接运行时、类型检查和编辑器。

#### 行为与约束

- 每包提供lualib/**/library.json，显式登记库名、实现、.wd、构建依赖和profiles。C使用当前WS执行内核的luaopen_*绑定；WS在内部构建工具中严格检查并验证导出类型，随后嵌入生成代码和原始WS映射；Lua兼容实现只做语法检查，不证明与.wd类型一致。
- 业务通过require("example.native")直接取得当前VM的库导出，调用不会经过MQ。缓存按VM隔离；C静态变量仍是进程共享。类库不能冒用业务调用者身份导入私有源码。具名module.load的C/WS实例机制独立保留。
- 默认允许server/test/run/gen，config需要清单显式加入。编译器和运行时均校验环境；初始化不可yield；生产.test.ws、ws.test限制不因类库而放宽。单独的项目.wd不会获得可信catalog权限。
- make自动刷新目录清单和SDK，make vscode-extension自动把扩展声明加入VSIX。编译/检查和索引生成不执行扩展入口。SDK与实际ws应一起发布；静态C实现或内核ABI改变后重新构建，不把重链接视为在线热更新。

#### 具体示例

### 直接引用静态C库和WS包装层

#### 标题

直接引用静态C库和WS包装层

#### 适用语言/范围

ws

#### 错误码/代码

```ws
local native = require("example.native")
local text = require("example.text")
local value: integer = native.add(20, 22)
print(text.greet(tostring(value)))
```

#### expect

pass

### 扩展.wd也参与参数检查

#### 标题

扩展.wd也参与参数检查

#### 适用语言/范围

ws

#### 错误码/代码

```ws
local native = require("example.native")
native.add("wrong", 1)
```

#### expect

error

#### 限制与注意

- 外部成员索引对可识别的声明成员提供补全/跳转；不是完整LSP，也不自动证明原生实现遵守契约。
- C扩展是受信宿主代码，profile不是操作系统沙箱；普通userdata也不会自动获得跨MQ能力。

### 内置系统module与Telnet调试终端

#### id

framework-system-module-console

#### 标题

内置系统module与Telnet调试终端

#### section

框架规则

#### 实现状态

implemented

#### 用途

通过启动参数或module.load启用系统终端，直接在指定module的VM中执行WS代码。

#### 行为与约束

- ws --mod telnet_debug使用默认参数启动内置终端，也接受完整名称ws.telnet_debug；可随业务CONFIG.ws启动，省略配置时独立运行。默认监听127.0.0.1:32323，重复名称与别名复用同一单例。完整启动参数见“运行与启动”章节。
- 真实内置ws.telnet_debug由框架根据固定部署来源自动取得ws.admin权限，应用无需重复配置admin_modules；业务代码仅声明同名或修改package.wd不会取得系统身份。自定义管理module仍可通过admin_modules精确授权。
- 定制参数可在managed任务module.load("ws.telnet_debug",{args=...})；优先级内置默认 < load args < 全局[telnet_debug]。CLI --mod不提供args，但同样在init读取已接受全局段；缺段沿默认/args，非法值失败。已运行监听/token不随cache自动切换，restart按最新cache和原args重合并。
- 监听成功后输出日志名telnet_debug、级别info的启动记录，message为telnet_debug listening，host和port记录实际绑定结果，port=0时显示系统分配后的端口。绑定失败不输出成功记录；日志继续遵守等级过滤与输出路由。
- Telnet内使用exec INSTANCE -- SOURCE输入单行WS源码，或exec INSTANCE进入多行输入，以.end执行、.abort取消；不需要脚本文件或admin_script_root。INSTANCE使用list列出的精确实例名。独立启动时可选择ws.telnet_debug本身；业务进程中可选择app、room#7等实例。
- 源码在目标VM的独立managed任务中检查和执行，可通过print查看输出、访问该VM的全局状态，以及调用module.call/sleep等协程API。目标VM的原有导入权限继续生效，不继承终端的管理权限，也不会自动取得已有函数的local/upvalue。
- 部署需保留ws旁的../modules/ws/telnet_debug/current及完整构建代，WS实现未嵌入可执行文件。无配置启动不捕获调用cwd中的业务源码，统计默认关闭，按需通过stats on/off启停。
- help列出命令用途与语法，help COMMAND查看详细参数、子命令、默认值、前提、结果语义和示例；例如help log、help exec、help restart。未认证只开放help/auth/quit主题，帮助查询不会执行命令或显示真实token。
- conf_files/--conf可在所有module前预载Telnet段；全局段所有module可读（包括token），无按module秘密隔离。业务conf.open/load/reload可更新缓存，但更改监听需显式restart。
- module.load也接受真实系统catalog的短别名telnet_debug、http_debug、http_server，在定义/实例查找前原子归一为ws.telnet_debug、ws.http_debug、ws.http_server；随后仍核对固定可信来源和catalog模式，短名不是业务搜索根或授权绕过。未知短业务名仍INVALID_EXTENSION_NAME，普通目录module继续用c./ws.前缀。

#### 具体示例

### 不带配置文件，以默认参数启动

#### 标题

不带配置文件，以默认参数启动

#### 适用语言/范围

sh

#### 错误码/代码

```sh
make native
WS=$(make -s print-ws-path)
"$WS" --mod telnet_debug
# 另一终端：telnet 127.0.0.1 32323
```

### 随业务配置启动终端

#### 标题

随业务配置启动终端

#### 适用语言/范围

sh

#### 错误码/代码

```sh
make examples
WS=$(make -s print-ws-path)
"$WS" --mod ws.telnet_debug examples/demo/runtime.ws
```

### 在应用启动任务中设置动态端口

#### 标题

在应用启动任务中设置动态端口

#### 适用语言/范围

ws

#### 错误码/代码

```ws
local module = require("ws.module")

local function init()
   module.load("ws.telnet_debug", {args={host="127.0.0.1", port=0}})
end

return {init=init}
```

#### expect

pass

### 在独立终端的VM中直接执行单行代码

#### 标题

在独立终端的VM中直接执行单行代码

#### 适用语言/范围

text

#### 错误码/代码

```text
exec ws.telnet_debug -- local m=require("ws.module"); print(m.self()); return 6*7
```

### 在业务实例中执行多行WS代码

#### 标题

在业务实例中执行多行WS代码

#### 适用语言/范围

text

#### 错误码/代码

```text
list
exec app
local m = require("ws.module")
global debug_count: integer = 41
m.sleep(10)
print(m.self(), debug_count + 1)
.end
```

### 监听成功的日志字段示意

#### 标题

监听成功的日志字段示意

#### 适用语言/范围

text

#### 错误码/代码

```text
[info] [telnet_debug] module=ws.telnet_debug ... message="telnet_debug listening" host="127.0.0.1" port=32323
```

### 终端帮助导航

#### 标题

终端帮助导航

#### 适用语言/范围

text

#### 错误码/代码

```text
help
help log
help exec
help restart
help help
```

### 启动前预载全局Telnet段

#### 标题

启动前预载全局Telnet段

#### 适用语言/范围

sh

#### 错误码/代码

```sh
WS=$(make -s print-ws-path)
"$WS" --conf app.ini --mod telnet_debug
# app.ini内的[telnet_debug]端口等覆盖默认/load args，启动后更新需restart。
```

### 系统短别名加载仍返回canonical单例名称

#### 标题

系统短别名加载仍返回canonical单例名称

#### 适用语言/范围

ws

#### 错误码/代码

```ws
local m=require("ws.module")
return {init=function()
 local name=m.load("telnet_debug",{args={port=0}})
 assert(name=="ws.telnet_debug")
end}
```

#### expect

pass

#### 限制与注意

- 业务实例示例中的app需替换为当前list列出的真实实例名；exec会影响目标VM的状态，执行失败不会回滚已发生的状态修改或外部副作用。
- 此处终端输入是管理命令，不是普通.ws文件的顶层语法；管理执行使用有预算的内部动态profile，具体类型与来源映射范围见“目标VM中的WS管理脚本”。
- execfile作为可选兼容入口保留；admin_script_root只影响从文件读取的路径，不是直接exec的前置条件。
- 每次实际module.load失败（包括被pcall恢复及READY等待TIMEOUT）由框架记录日志名ws.module的ERROR：operation=module.load、phase=load、target和安全code，并带调用方module/任务/incarnation上下文。日志不输出raw args、原始错误文本、脚本源码或token；失败日志不增加Runtime.errors、不改变原异常或超时仅结束等待的副作用语义。日志写入失败采用已有有界stderr兜底；正常筛选仍遵守日志配置。

#### sources



### 目标VM中的WS管理脚本

#### id

language-admin-dynamic

#### 标题

目标VM中的WS管理脚本

#### section

语言基础

#### 实现状态

limited

#### 用途

Telnet终端可在指定module VM中运行WS管理脚本，使用独立内部动态profile。

#### 行为与约束

- 真实内置系统module ws.telnet_debug由框架按来源自动授予ws.admin；自定义管理module仍可通过可信配置admin_modules精确授权。CLI ws --mod telnet_debug [CONFIG.ws]可使用默认参数启动，省略配置时独立运行管理终端；应用内可module.load("ws.telnet_debug")。仅同名业务代码不会取得内置身份。
