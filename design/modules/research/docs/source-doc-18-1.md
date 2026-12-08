> 来源 `docs/design/teal_ws_feasibility.md`；SHA-256 `c9c5e30f2382c53452c3366181c7bec105c75924fe59a26fa4764a129c9d5b46`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。

# Teal 作为 ws 业务语言及编译器基础的可行性评估

> 历史评估：本文保留采用Teal前的比较与当时实现。当前核心已正式fork至`src/compiler/core`由WS维护，构建/测试不再依赖`vendor/teal`；当前能力以语言/API HTML和回归为准。

评估日期：2026-11-02。范围：评估时的 ws、官方 Teal 稳定版和固定开发版。本文保留选型阶段的实测与建议；其中“尚未接入”描述当时状态。后续已经实现基于 Teal 的 WS 语言首版、`ws check/build`、SDK 和插件，当前能力见 [WS 语言设计](ws_language_design.md) 与 [HTML 语言参考](../language/index.html)。

## 1. 结论

**相对长期使用无强制静态检查的 Lua，Teal 是更适合我们业务开发和 LLM 协作的方向；建议采用“Teal 业务前端 + ws 服务运行时”的分层方式。** 语言、框架和热更新内核不必一起重写。

但不能直接得出“所有代码编译通过，所以服务器就安全”的结论。标准 Teal 存在重要空值边界，不认识 ws 的 module 权限、RPC 协议和运行环境，也不实现已有设计要求的完整热更新。对我们的需求，真正有价值的目标是：

```text
Teal 的类型与语法基础
  + ws 的模块解析、API声明、RPC/schema检查
  + 必须通过检查的构建门禁
  + 热更新需要的身份、依赖与源码映射元数据
  + 现有及后续的 ws/Lua 运行时机制
```

**可以改造编译器，而且比从零实现整门语言更合适。** 建议先做受控构建器和框架检查，再建立小范围编译器分支；严格空值、深只读、所有权或新语法属于较大的语言工程，应单独决定。不能把这几种改造都当成增加几条规则。

当前不建议直接切到不断变化的main，也不建议立即重写Teal类型系统。推荐先锁定版本做可选前端试点，用我们的真实module代码验证收益；Lua运行时和完整热更新内核继续沿原计划推进。

## 2. 它与 Lua、ws 的关系

Teal 是编译到 Lua 的静态类型语言前端，不是另一个服务器VM。records、interfaces、泛型等提供编译期信息，生成代码仍使用Lua对象、GC、协程和错误机制。主要类型信息会被擦除；`is`、宏和兼容转换等仍可能生成运行代码，不能笼统宣称任何写法都没有额外代码。[官方介绍](https://teal-language.org/)、[生成器源码](https://github.com/teal-language/tl/blob/28b9e8148adf3aaec029c753c96034adcfd86c6b/teal/gen/lua_generator.tl)

```mermaid
flowchart LR
    A[Teal源码与声明] --> R[ws输入快照与受控resolver]
    R --> B[类型、模块与协议联合检查]
    B --> D[生成Lua、清单和源码映射]
    D --> E[ws受控加载器]
    E --> F[每module独立Lua VM]
    F --> G[MQ、协程、共享数据、监督与诊断]
    B -.后续阶段.-> H[稳定身份与捕获关系元数据]
    H -.后续阶段.-> I[受管理VM热更新内核]
```

因此采用Teal不会自动带来Go式调度、chan、NIO、数据库框架或更强的进程隔离。这些仍由ws及其原生库提供。生成Lua也不会自动获得原生机器码性能；性能和内存模型主要仍取决于生成结果及Lua VM。

## 3. 当前版本与 Lua 5.5.1 的实际关系

官方发布页当前列出的最新稳定版是 **v0.24.8，2025-10-13**。评估还固定了2026-10-26的main提交，不能将开发分支能力写成稳定版能力。[发布记录](https://github.com/teal-language/tl/releases/tag/v0.24.8)

| 项目 | v0.24.8 | 固定main |
| --- | --- | --- |
| 提交 | `2b6b3c2e53249f3b910e07fc9e7cc03f6b14f3ea` | `28b9e8148adf3aaec029c753c96034adcfd86c6b` |
| 自报版本 | `0.24.8` | `0.25.0-alpha+dev` |
| 编译器实现 | 主要是单体 `tl.tl`，生成 `tl.lua` | 已拆分lexer、parser、checker、generator、API、CLI模块 |
| 明确的生成目标 | 5.1、5.3、5.4 | 增加5.5 |
| Lua5.5版本识别 | `target_from_lua_version("Lua 5.5")` 没有有效返回 | 返回5.5，CI包含5.5 |
| Lua5.5命名可变参数 | 本次输入被拒绝 | 本次输入通过并正确运行 |

依据：[稳定版源码](https://github.com/teal-language/tl/blob/v0.24.8/tl.tl)、[main目标定义](https://github.com/teal-language/tl/blob/28b9e8148adf3aaec029c753c96034adcfd86c6b/teal/gen/targets.tl)、[main CI](https://github.com/teal-language/tl/blob/28b9e8148adf3aaec029c753c96034adcfd86c6b/.github/workflows/ci.yml)。README和在线手册的部分内容仍按稳定系列介绍，不能仅据其中“5.1–5.4”判断整个项目从未支持5.5。

本次使用仓库自带Lua5.5.1运行两个编译器，稳定版显式生成5.4目标，开发版显式生成5.5目标，均关闭compat代码。两者的普通函数、泛型、多返回值、协程、`<close>`及真实ws RPC案例都能运行。

**但5.4目标不能当成完整的5.5兼容方案。** 数字for循环中重新赋值循环变量，稳定版类型检查为0错误，却生成被Lua5.5.1拒绝的代码；main会插入局部变量转换，本次能运行。这说明还必须用实际目标Lua解析生成代码，不能只看Teal检查结果。开发版通过这些定向案例，也不等于完成全面生产兼容认证。

所以有两条可评估路径：稳定版加明确的受限语言子集和必要兼容补丁；或固定main基线，对模块化编译器做充分验收后再维护。**当前没有证据支持直接把原版0.24.8作为完整Lua5.5前端上线。** 若深度改造编译器是确定目标，应优先比较模块化main，避免先大改单体stable后又整体迁移。

## 4. 哪些错误能前移，哪些不能

| 问题 | 标准Teal | 加入ws编译规则后 | 运行时是否仍要检查 |
| --- | --- | --- | --- |
| 参数类型、返回类型、必需参数个数 | 通常可以检查 | 通过完整SDK声明覆盖ws API | 原生/外部边界需要 |
| 未声明变量、拼错record字段 | 可以检查 | 可以提供框架专属诊断 | 动态来源仍需要 |
| 字面量require找不到模块/声明 | 可以发现无法解析的依赖 | 使用与ws相同解析规则和实现清单 | 保留加载器检查 |
| 私有跨module require | 不认识package.wd | 可以提前拒绝 | 必须保留 |
| 动态require字符串 | 不能证明目标 | 可禁止或限定候选集合 | 必须保留 |
| 裸字符串module.call远端签名 | 不自动知道 | 从协议生成client/dispatch与校验器 | 需要实例、版本、数据检查 |
| 所有值非nil、字段必有值 | 不保证 | 严格空值模式需要较大改造 | 外部输入需要 |
| RPC数据无环、无元表、有限数、大小不超限 | 普通类型不能完全证明 | 可限制可传输类型 | codec仍检查实际值 |
| shared数据只读和发布权限 | 普通泛型/record不保证 | 可生成只读accessor和权限诊断 | 原生对象仍是权威边界 |
| OOM、原生崩溃、超时、并发交错 | 不能消除 | 可减少部分误用 | ws负责 |
| 旧闭包、旧帧和状态的热更迁移 | 不提供 | 可生成辅助元数据 | 内核负责 |

Teal支持名义类型，可把同为integer的UserId与OrderId区分；支持泛型函数、泛型record、interface约束和union。它不强制我们采用一套类继承框架，适合继续使用函数、数据、module组合。不要把“支持泛型”扩大成拥有任意依赖类型、effect或ownership证明。[类型别名与名义规则](https://github.com/teal-language/tl/blob/28b9e8148adf3aaec029c753c96034adcfd86c6b/docs/src/aliasing.md)、[泛型说明](https://teal-language.org/book/latest/generics.html)

编译器找到 `.d.tl` 只能证明声明可解析，不证明部署包中存在对应Lua/C实现；SDK和产物清单还必须核对实现及版本。

### 4.1 最大的限制：没有严格空值安全

Teal当前把nil视为所有类型可接受的值。直接赋nil后立即解引用，有时能被流分析发现；这不等于函数、map、record入口都有非空保证。[main说明](https://github.com/teal-language/tl/blob/28b9e8148adf3aaec029c753c96034adcfd86c6b/docs/src/local_variables.md)、[nil回归测试](https://github.com/teal-language/tl/blob/28b9e8148adf3aaec029c753c96034adcfd86c6b/spec/lang/subtyping/nil_spec.lua)

本次两个版本均接受：

```lua
local function size(s: string): integer
    return #s
end
print(size(nil)) -- 0个类型错误，运行时失败
```

它们也接受缺少字段的普通record初始化，之后访问字段可能得到nil。`<total>`能检查字面量是否列全字段，本次确实拒绝了缺字段；但显式写 `{id=nil}` 仍能通过并在后续算术中失败。因此不能把Teal直接理解为具有严格非空类型的语言。

如果“LLM必须先处理空值”是核心目标，应把严格空值模式列为独立工程：非空默认/可空表示、map索引、数组越界、字段完整初始化、函数返回、多返回值、泛型、标准库与ws声明都要一起迁移。只禁止字面量 `nil` 不能解决动态返回值和缺失key的问题。

### 4.2 编译、检查和运行环境必须分开

本次 `tl.gen` 对参数错误、字段错误等仍返回了Lua代码，同时给出 `type_errors`。所以ws构建门禁必须主动拒绝完整依赖图中各单元的语法/类型错误，或使用对应CLI的 `tl gen --check`；不能只看入口结果或以“生成了.lua文件”作为检查通过。类型声明也不能证明运行时确有对应能力。[稳定版CLI](https://github.com/teal-language/tl/blob/v0.24.8/tl)、[main API](https://github.com/teal-language/tl/blob/28b9e8148adf3aaec029c753c96034adcfd86c6b/teal/api/v2.tl)

真实ws实验中，Teal对 `io.open(...)` 的检查通过，但ws业务VM没有io，运行时失败。为ws编译必须使用对应标准库与SDK能力清单，禁止声明了但未提供的API。main的 `no_stdlib` 可辅助建立专属环境；这不意味着现有ws SDK已经生成或接入。[main CompilerOptions](https://github.com/teal-language/tl/blob/28b9e8148adf3aaec029c753c96034adcfd86c6b/teal/init.tl)

`.lua`混用采用宽松模式，unknown可能隐藏错误；动态require返回any，显式 `as` 可以使编译器信任错误假设。Teal的any并非所有操作都无条件放行，但仍不能把类型断言当作数据验证。核心业务建议严格`.tl`，将必要的Lua/C桥接集中到有声明、有验证的边界。[Lua混用规则](https://teal-language.org/book/latest/using_tl_with_lua.html)、[动态require测试](https://github.com/teal-language/tl/blob/28b9e8148adf3aaec029c753c96034adcfd86c6b/spec/lang/stdlib/require_spec.lua)

## 5. 对服务器端与LLM开发是否更稳妥

对开发阶段，答案是肯定的方向：字段、参数、ID和协议形状可以进入编译器反馈，LLM不必完全依靠自然语言记忆API。我们还能让诊断直接说明“其他module私有实现不可导入，请使用生成的RPC客户端”，比运行后才发现路径或调用错误更有效。

但这是一种**可检查约束增加带来的工程判断**，不是本次已经测得的LLM正确率提升。业务逻辑、权限意图、金额单位、幂等性、异步时序和状态迁移仍需设计和测试；模型还可能用any/as掩盖问题。试点应比较同一业务任务的缺陷、修复轮次、测试结果和维护成本，而不是只比较类型标注数量。

运行阶段仍使用同一Lua VM。Teal本身不会减少每module VM数量，也不会自动降低GC压力、提供深只读或防止长任务阻塞。编译阶段增加了工具链和产物一致性的责任，必须换取足够的检查收益，才称得上整体更稳妥。

## 6. 编译器能否改造，应该在哪一层改

**源码和授权都允许改造。** Teal使用MIT，修改、分发需保留版权与许可文本。编译器主要用Teal编写，我们可以修改`.tl`真源再自举，不要求先改C。[许可证](https://github.com/teal-language/tl/blob/v0.24.8/LICENSE)

稳定版主要真源是 `tl.tl`，`tl.lua`为生成物；其Makefile两次自编译并比较输出，再运行语言/API/CLI测试。main已经拆分，并通过组合生成编译器发布文件。不能只手改生成的`.lua`，否则下次自举就会覆盖。[稳定版Makefile](https://github.com/teal-language/tl/blob/v0.24.8/Makefile)、[main Makefile](https://github.com/teal-language/tl/blob/28b9e8148adf3aaec029c753c96034adcfd86c6b/Makefile)

| 层次 | 我们可以加入什么 | 难度判断 | 是否优先 |
| --- | --- | --- | --- |
| 构建包装与声明生成 | 强制check、ws `.d.tl`、输入快照、产物清单、实际Lua解析门禁 | 低到中 | 第一批 |
| 框架语义检查 | package归属、公共/私有引用、受限动态require、RPC代理、可传输类型诊断 | 中 | 第一批之后 |
| 编译器中间阶段 | 自定义诊断、受控resolver、符号/捕获关系、源码映射、插桩 | 中到高 | 有明确内核需求时 |
| 类型系统 | 严格nil、深只读、状态权限、effect/ownership | 高 | 独立立项 |
| 新语法 | module/protocol/state等声明、特殊调用或生命周期语法 | 中到高；语义复杂时更高 | 现有语法无法清楚表达时 |
| 运行时语义 | Cell、旧帧、代码多代、迁移与回收 | 高，且跨VM内核 | Teal不能独自承担 |

这些是相对工程判断，不是未经测算的人日承诺。我们不必一次实现全部语言特性。

### 6.1 已有API能支持到哪一步

公开接口能够词法分析、解析、检查、生成代码和提供类型报告。main提供 `Compiler → Input → TokenList → ParseTree → Module` 的分阶段接口，适合嵌入构建工具。[新API定义](https://github.com/teal-language/tl/blob/28b9e8148adf3aaec029c753c96034adcfd86c6b/teal/init.tl)

但公开Node刻意保持抽象；没有发现承诺稳定的自定义语义pass或codegen pass插件注册接口。需要深度检查时，我们应建立 `WsCompilerAdapter` 这类自有边界，集中适配AST/符号变化，不能让业务和各种工具直接散用私有字段。

尤其应把ws resolver做成每次编译环境的输入，按捕获快照解析，避免全局monkeypatch搜索器。权限与依赖规则必须从检查开始就贯穿加载过程，不能先让默认resolver跟随任意依赖、执行其编译时逻辑，再事后做权限拒绝。上游目前的搜索会使用TL_PATH/package.path及当前磁盘；这与ws的冻结源码与权限模型并不相同。[require解析实现](https://github.com/teal-language/tl/blob/28b9e8148adf3aaec029c753c96034adcfd86c6b/teal/check/require_file.tl)

main还新增了执行编译时代码的AST宏，并有自己的有限沙箱。若在服务器上自动编译，不能把“编译”假设成绝不执行源程序中的编译时逻辑；需要决定是否开放宏，以及编译任务的时间、内存和隔离边界。建议首轮禁用这类宏或只允许审核过的能力，不在业务调度路径直接运行不受限编译任务。[宏文档](https://github.com/teal-language/tl/blob/28b9e8148adf3aaec029c753c96034adcfd86c6b/docs/src/macros.md)、[宏执行器](https://github.com/teal-language/tl/blob/28b9e8148adf3aaec029c753c96034adcfd86c6b/teal/macro_eval.tl)

### 6.2 工具链必须一起维护

官方teal-language-server的`0.2.1-1` rockspec精确依赖 `tl == 0.24.8`，并使用独立tree-sitter解析器。因此切换main或加语法后，不能承诺原有LSP直接兼容；还需要维护语法、高亮、补全和诊断。官方vscode-teal调用PATH中的`tl check`，可评估兼容包装，但需验证参数与诊断输出。[LSP依赖](https://github.com/teal-language/teal-language-server/blob/main/teal-language-server-0.2.1-1.rockspec)、[VSCode扩展](https://github.com/teal-language/vscode-teal/blob/master/README.md)

核心可作为Lua模块使用，不等于整套开发工具无依赖；完整CLI、自举和测试还涉及argparse、LFS、Busted等。一次正式fork至少要维护真源、生成器、自举一致性、语言/API/CLI测试、声明、LSP和ws集成回归。

## 7. 按我们的module模型加入编译期规则

### 7.1 require与目录权限

当前[加载器](../../src/loader/loader.c)只捕获Lua文件，执行时校验最近的 `package.wd`、caller来源、target归属和实际VM身份。标准Teal没有这些概念。

本次真实案例中，client导入 `server.helper`：两个Teal版本都检查通过；生成Lua交给ws后，加载器按 `IMPORT_NOT_ALLOWED` 正确拒绝。这说明编译器应该提前复用ws的目录解析规则，但运行时边界不能删除。

需要处理实际文件归属、相对/全局查找、歧义、大小写及真实路径；也要检查类型导入。跨module公开协议可从独立契约目录提供，不应为获得类型而直接引用其他module私有实现。

### 7.2 module.call与协议生成

普通调用 `module.call("room", "lua", "query", id)` 不会自动让Teal知道query签名。建议从一份公开协议定义生成：

- Teal客户端类型和普通函数入口；其内部仍调用现有 `module.call`。
- 服务端dispatch检查与参数/结果validator。
- 可传输数据描述、协议版本和兼容性摘要。

这是让“模块名、命令名、参数和返回值”进入编译期的主要办法，无须马上新增关键字。若希望保留裸调用形式并对字符串字面量精确推断，可增加编译器intrinsic，但那会提高与checker内部的耦合。

编译通过仍不证明目标实例存活或必然响应。热更期间新客户端可能遇到旧服务端，尤其组路由中存在混合版本时，需要协议兼容策略或运行时版本绑定；单独检查新版源码不等于所有运行中参与者兼容。

### 7.3 shared和跨VM数据

从同一API数据源生成 `.d.tl`，不把现有EmmyLua声明直接当Teal声明用。共享对象应表达成真实原生handle/userdata及只读accessor，不能伪装成普通可写table。

泛型可表达 `Snapshot<T>` 等一部分关系，但动态路径get的精确返回类型、深只读和发布权限仍需要生成访问器或专门检查。复制/共享、最新值/固定快照、版本CAS和关闭后的有效性继续由现有原生实现保证。RPC的环、元表、非有限数、深度及字节上限也继续由codec检查。

## 8. 与完整热更新的关系

当前ws还是M1；`--version`输出 `ManagedVM=false`、`HotReload=experimental-model-only`。本文RPC实验只证明生成代码可以进入现有框架，**不证明Teal已经完成热更新**。目标机制见[热更新内核设计](lua_runtime_architecture.md)。

Teal前端最值得保留的信息包括：脚本/函数/绑定身份候选、导出签名、静态依赖、捕获变量关系、状态schema、源码位置和规范化代码摘要。这些应在类型擦除和降级生成前取得，再绑定实际生成Lua/Proto/局部槽位。

不能直接把TypeReport的整数序号用作跨构建稳定ID，也不能只靠名字、行号或代码哈希匹配。比如本次main为Lua5.5生成了循环变量shadow local；生成器还会擦除声明、展开宏或插入helper，直接把所有生成局部变量都当业务Cell会产生错误身份。我们需要维护源绑定与生成绑定的映射。[类型报告实现](https://github.com/teal-language/tl/blob/28b9e8148adf3aaec029c753c96034adcfd86c6b/teal/type_reporter.tl)

以下能力仍需ws/Lua内核实现：

- 稳定的函数入口及按执行上下文解析实现。
- 真实共享Cell/upvalue身份，不能为多个闭包错误复制同一状态。
- 旧活动帧继续旧实现，新入口进入新批次。
- 多脚本prepare/commit、依赖一致性、迁移和旧代回收观测。

相同类型不证明相同状态含义，相同函数签名也不证明闭包环境可迁移；类型元数据只能提供证据和保守拒绝条件，不能替代实际引用图和状态迁移。跨VM协议与状态也不能因单VM代码发布而宣称全局原子。

## 9. 构建、部署和调试需要一起调整

旧设计要求“直接部署源码目录，无强制业务打包”。如果采纳Teal，需要明确选择，不能悄悄改变这项约定：

| 路径 | 优点 | 代价 |
| --- | --- | --- |
| 离线严格构建，发布不可变产物目录 | CI可前移发现错误，生产不加载编译器，产物可复现 | 增加显式构建步骤，需要正式修订原部署约定 |
| ws在启动/prepare内部受控编译 | 用户仍保存源码后启动/发布，不必手动打包 | 服务端承担编译器、缓存、资源隔离和编译失败处理 |

本次建议先用第一种做试点；若最终仍要求直接源码发布，再把同一检查链自动放到受控prepare阶段。两种方式都必须在任何业务执行/发布前完成完整候选图检查，不能在业务VM第一次require时才临时编译个别文件。

建议产物链：

```text
捕获 .tl/.d.tl/package.wd/协议/配置，设置ws权限resolver
  → 在受控解析中捕获并检查完整依赖
  → 类型检查 + ws规则检查，任一失败则拒绝
  → 生成Lua及sidecar
  → 用实际目标Lua5.5.1解析产物，不执行业务入口
  → 写入新的不可变目录，保留package.wd与测试标记
  → 校验清单后交ws加载/未来批次发布
```

清单至少区分 `TealBase/TealCommit`、自有编译器补丁/构建版本、语言profile、目标Lua/VM ABI、SDK和协议哈希、完整输入输出哈希、源码映射及身份元数据版本。上游编译器升级、SDK变更和运行时升级都能改变结果，不能只记录“使用Teal”。

生产和测试图分开；`foo_test.tl`至少保持生成名 `foo_test.lua`，生产继续禁止测试入口与ws.test。不能靠改名或类型声明绕过归属检查。不得安装标准 `tl.loader()` 替换业务受控require。

现有DAP、日志和profiler显示的是捕获Lua来源。需要建立 `.tl位置 ↔ 生成Lua位置 ↔ 运行时source tag/Proto` 映射；保留换行不是完整source map。旧活动帧必须保留对应旧版Teal、Lua和映射，不能显示当前磁盘最新版源码冒充旧代码。

## 10. 推荐分阶段落地

| 阶段 | 工作 | 退出条件 |
| --- | --- | --- |
| T0：当前评估 | 固定stable/main对照、真实ws执行、关键漏洞边界 | 已完成本次定向实验；不等于全面兼容认证 |
| T1：可选前端 | 完整ws `.d.tl`、严格错误门禁、目标Lua验证、不可变产物 | 一组真实module及现有测试通过，默认Lua路径仍可用 |
| T2：框架规则 | 统一resolver、package权限、RPC生成、环境profile、Teal调试映射 | 代表性错误能在构建前拒绝，运行边界无回退 |
| T3：受管理编译 | 稳定身份、捕获布局、依赖及兼容报告，接M2–M4 | 旧帧/Cell/多批次语义由真实内核验收 |
| T4：必要语言改造 | 按明确需求加入严格nil、只读或新声明语法 | 编译器/LSP/库声明迁移和上游合并回归齐全 |

fork维护上延续ws现有上游管理原则：保留干净Teal基线和锁定提交，将ws适配与补丁集中，禁止长期散改生成物；每次升级跑上游自举/语言/API/CLI测试和ws集成矩阵。开发分支可以作为研究基线，但生产不能无锁定自动跟随main。

## 11. 本次实测证据与未覆盖范围

每个编译器19个语言案例、3个真实ws案例，全部记录在 [results.json](../research/teal/results.json)，复现见[研究说明](../research/teal/README.md)。

| 案例 | 结果 |
| --- | --- |
| 参数类型错误、拼错字段、缺静态模块、混用UserId/OrderId | 两版本均报类型错误，但 `tl.gen` 仍可能生成Lua |
| 直接nil的局部流分析 | 本例能报错，不能据此推导严格非空保证 |
| nil函数参数、缺record字段、缺map key、错误as、动态require | 两版本均有0类型错误但运行失败的案例 |
| `<total>`缺字段 / 显式nil字段 | 前者报错，后者通过但后续运行失败 |
| 泛型、多返回值、协程、`<close>` | 两版本生成代码均在Lua5.5.1按例运行 |
| 数字for循环变量赋值 | stable产物被Lua5.5.1拒绝；固定main产物按例运行 |
| Lua5.5命名可变参数 | stable语法拒绝；固定main按例运行 |
| 真实ws两个module的RPC | 两版本生成代码均输出 `TEAL_WS_RPC_OK 42`，正常退出 |
| 私有跨module require | 两版本Teal检查通过，ws均以IMPORT_NOT_ALLOWED拒绝 |
| 默认stdlib中的io | 两版本检查通过，ws业务VM均在执行时拒绝/失败 |

本次没有运行Teal完整上游测试、自举和性能基准，没有测LLM任务成功率、全量SDK、LSP与`.tl`断点映射。研究脚本生成了最小实验声明，不是已实现的ws Teal SDK；本次不修改运行时代码或现有生产默认行为。
