# 项目协作约定

## 统一发布版本

- 根目录 `VERSION` 是 WS 产品发布版本的唯一来源，保存一行不带 `v` 前缀的语义版本号。升级只改该文件；构建、SDK/文档生成和打包读取同一值，不再在源码或示例中增加发布版本字面量。维护流程见 `docs/versioning.md`。
- 源码插件清单中的版本属于派生元数据，通过 `make version-sync` 同步，提交前运行 `make check-version`；不能要求维护者分别修改两个插件的版本。VSIX 文件名、包内清单、XML 元数据及 SDK 的 WS 版本必须一致，打包工具直接读取 `VERSION`。
- 运行时版本、编译器语言版本、SDK、API/语言手册与测试报告使用同一 WS 发布版本。修改版本应进入相应构建/生成身份并使旧产物检查失败；发布文档路径使用 `<VERSION>`，Shell 示例通过 `make -s print-version` 查询。
- Lua/Teal 来源、自维护 `core_version`、ABI、profile、schema、原生 provider/module 实现版本与内容哈希保留各自兼容性含义，不为统一产品发布版本而伪造这些值。

## API 文档必须与实现同步

- WS及兼容Lua框架模块统一使用 `ws.*` 命名空间，例如 `ws.module`、`ws.shared`、`ws.log`、`ws.conf`；新增接口沿用此命名约定。
- 对外查询入口是 `docs/api/index.html`，文档必须为可离线打开的 HTML，不依赖 CDN、外部字体或在线服务。
- 按“系统 → 模块 → 功能”组织 API。业务WS/兼容Lua API、命令行/启动配置、内部 C 接口和实验接口分别标明范围与实现状态，不把设计中的未实现能力写成可用接口。
- 新增、修改或删除任何 API 时，必须在同一次修改中更新 API 文档。包括函数/方法、回调、配置字段、公开数据结构、返回字段、默认值、错误行为和生命周期/所有权约定。
- 每个功能必须包含：用途、完整签名、适用场景/调用前提、逐项参数说明（类型、必填、默认值、单位、范围）、返回值及字段、错误/失败方式、限制和具体使用样例。
- 涉及异步、MQ、实例选择、共享内存或原生对象时，明确说明是否 yield、返回是否表示接纳或完成、数据复制/共享、版本一致性、资源释放和线程/VM 边界。
- 示例使用当前已实现 API，说明必要初始化与运行方式。业务有副作用的调用放在启动任务或消息处理器中；实验模型样例明确使用内部测试解释器，不能当作 `ws` 业务 API。
- 可编辑内容位于 `docs/api/data/*.json`，页面样式/交互位于 `docs/api/assets/`，生成器为 `tools/build_api_docs.py`。不要只手改生成的 `index.html`。
- 内容修改后运行 `make docs` 生成 HTML；提交前必须运行 `make check-docs`。检查包含内容完整性、已导出 API 覆盖、链接/锚点和生成文件是否过期。`make test` 也包含该检查。
- 新增一种 API 注册方式或新的公开头文件/实验模块时，同步扩展生成器的覆盖识别规则。自动检查不能证明所有语义描述正确，仍须对照实现核对参数、默认值、返回字段和错误路径。
- Lua API 同时维护 `tools/lua_api_types.json` 的编辑器类型映射，运行 `make stubs check-stubs`；`stubs/` 为生成的声明库，不加入生产源码搜索路径。新增日志注册表等 `.inc` 文件也应纳入导出覆盖检查。

## WS 语言与工具链

- 已确认架构方向：业务语言、工具和发布契约统一使用 WS，并保留受框架规则约束的 Lua 兼容入口；Lua 是内部执行内核，运行时由本项目维护。以 `docs/design/ws_language_design.md` 的“已确认的架构方向”为准，明确区分目标与当前能力；隐藏 Lua 不要求取消显式检查/构建。源码映射及未来热更新按原始WS身份与精确版本建立，不用重命名生成文件或重跑初始化冒充完整实现。
- WS 源码使用 `.ws`，类型声明使用 `.wd`；编译输出 Lua，由同一个 `ws` 的 `check` / `build` 子命令提供。编译器及自维护核心放在 `src/compiler/`、`src/compiler/core/`，私有命名空间为 `ws.compiler.core.*`。核心从 Teal 正式fork，来源及原始文件哈希记录在 `core/ORIGIN.json`，保留 `core/LICENSE`；Lua文件是当前可直接维护的源码，不依赖外部Teal、tl或vendor/teal。核心改动需进入构建身份并运行相应回归，不以恢复旧vendor作为回退。
- `.wd` 只提供编译期接口/类型，不会让 C 库自动可用。原生库仍需真实绑定实现和受控注册/装载；旧声明后缀 `.d.ws` 明确报错，避免按 `.ws` 实现执行。变更时同步 SDK 生成器、模块解析、测试隔离、插件索引和文档，不保留两套声明。
- 当前VM内的外部类库通过`lualib/**/library.json`显式注册，和`modules/c`、`modules/ws`中具有MQ身份的具名module分开。C使用当前内核的标准`luaopen_*`入口并静态链接，WS经内部工具检查/编译后嵌入，Lua兼容源码直接嵌入；不得依赖旧ws二进制自举，不得靠项目.wd伪造运行时实现。运行时、编译器、SDK和VSIX必须使用同一catalog；新增/修改/删除扩展同步生成声明、索引、文档并运行`make test-lualib`。只清理生成器已登记拥有的旧声明，不删除未知用户文件。检查和构建不得执行扩展入口；运行时初始化、profile、VM缓存和来源权限由宿主继续检查。
- 语言查询入口为离线 HTML `docs/language/index.html`。语言语法、类型规则、编译诊断、SDK、编译产物或编辑器配置变更时，必须同步更新该文档；明确区分已实现、有限支持和后续设计，不将继承自Teal的类型规则描述为严格非空或完整运行安全保证。
- 语言内容维护在 `docs/language/data/*.json`，生成器为 `tools/build_ws_language_docs.py`；SDK 由 `tools/build_ws_language_sdk.py` 从 API 数据和类型映射生成至 `language/sdk/`。不要单独手改生成的 HTML、SDK 声明或索引。
- WS 默认初始化规则为 `primitive-zero-v1`：业务 `.ws` 整条无右侧表达式的 local/global 声明，基础类型及其已解析别名默认 `0`、`0.0`、`false`、`""`，复杂类型保持 nil。`.wd`/SDK、record 字段、参数/返回值、显式 nil 及已有右侧表达式的多赋值不套用该规则；不能因此宣称严格非空。改变默认值语义时同步编译器构建身份、产物元数据、语言文档和执行测试。
- API 变更后依次运行 `make stubs language-sdk docs`，并运行 `make check-stubs check-docs test-compiler`。语言文档中的 WS 样例需标明预期成功/失败，由真实前端检查并解析生成的 Lua，不执行业务样例。
- VSCode统一WS Language扩展在`extensions/ws-language/`，一个VSIX同时提供语言工具与type=`ws`的launch/attach调试；旧Lua调试VSIX保留兼容。`make vscode-extension`打包，`make test-ide`验证协议；保持launch子进程所有权与外部attach分离行为明确。运行时仍保留权限、容量、序列化和生命周期检查。
- `ws.telnet_debug`是按需启动的内置系统管理module，支持`module.load("ws.telnet_debug")`及`ws --mod telnet_debug [CONFIG.ws]`；真实内置来源自动获得`ws.admin`，不得要求用户重复设置`admin_modules`。该配置仍可授权自定义管理实例；业务同名、package声明或搜索根覆盖不能冒充内置身份。`--mod`仅接受系统catalog名称，不将任意业务module自动授予管理权限。终端脚本示例优先直接单行/多行`exec`，不要求配置`admin_script_root`；可选`execfile`继续执行原有目录边界。统计开关默认关闭，不随终端加载自动开启。
- 已实现来源格式为`ws-source-map-v1`，生成`.lua.wsmap`（WSMP1数据）绑定实际Lua SHA-256并封存原始WS字节、生成行表与绑定来源。未知行必须保持0；调试/日志等读取所属VM捕获版本，不用当前磁盘替换，也不按变量名前缀隐藏用户值。变更需同步编译器、loader、调试、采集和文档；行映射不等于完整列/表达式映射或活栈热更新。
- examples业务源码与运行/测试配置统一`.ws`，目录声明统一`package.wd`（受限字面量元数据，不是一般类型声明）。业务先显式构建；生产与测试产物分离，`ws.tests.ws`可用source_root覆盖测试代。可信配置profile保留标准库/lax、宏禁、编译期不执行import；生产.test.ws/_test.lua与ws.test禁令覆盖loadfile/dofile/require及缓存/preload。
- 保留的API文档Lua片段标明兼容范围，不能未经逐项严格类型检查就改标签宣称全部WS通过；完整可运行WS示例维护在examples并运行其构建/执行检查。

## WS 文档注释与编辑器导航

- WS、兼容 Lua 和 `.wd` 使用 EmmyLua 风格的文档注释：连续的 `---` 摘要与 `---@param`、`---@return`、`---@class`、`---@field`、`---@type` 等标签紧邻被说明的声明，中间不插入空行。普通实现说明继续使用 `--`；生成指令保持精确的 `--ws:gen`。
- 新增或修改对外函数、方法、类型和字段时，同步补充文档注释。函数说明用途、每项参数和返回值；涉及单位、范围、nil、错误、yield、资源所有权及释放时写清相应约定。说明以行为为主，不重复显而易见的实现步骤。
- WS 原生函数签名、record/type 和泛型语法是编译契约；EmmyLua 注释用于文档与编辑器提示，不替代真实类型声明，也不改变运行时行为。`@private/@public` 或 `@field private` 不授予或撤销 `package.wd` 的 module/public 权限。
- 导航按词法作用域及声明绑定识别符号，跨文件导入沿用项目根、最近 `package.wd`、生产/测试/生成文件和 SDK 规则。动态导出或无法确定的值保持未知，不能通过全工作区同名搜索伪装成确定定义。
- 编辑器可读取未保存文本进行只读导航；编译器检查仍遵守保存后的磁盘输入契约。新增导航或注释能力时，维护对应 provider/解析测试、语言手册和插件 README，并通过版本统一的打包工具生成 VSIX。

## 验证与范围

- 代码变更按影响运行对应测试；纯文档变更完成文档检查和页面检查即可，不为可逆文字修改新增镜像测试。
- 保持官方 Lua vendor 基线与锁文件的可追溯性，不直接修改 vendor 或生成的 Lua 构建树。
- Lua 5.5 的外部字符串可能保存创建时的 allocator 函数和上下文，直到后续GC/VM关闭才调用。临时管理脚本预算不能把短生命周期请求指针作为allocator上下文；使用存活至VM关闭之后的稳定上下文，活动预算另用作用域帧切换。验证需覆盖脚本结束后保留字符串、正常业务GC和VM关闭，以及永久OOM下跳过Lua finalizer的原生资源回收。

- 测试统一命名`*.test.ws`，使用`ws test/bench --project DIR`自动发现/隔离构建；保留suite/case与显式报告开关。普通源码即使在test编译中也不能导入测试文件或ws.test；测试互引仍遵守module边界。配置名使用`ws.tests.ws`，避免撞上测试后缀。
- 生成工具可用`*.gen.ws`或WS源码中行首`--ws:gen COMMAND ARGS`声明，由`ws gen`显式发现执行；普通check/build/run/test和保存不得自动执行注释指令。显式`ws run FILE.gen.ws`可以运行指定生成脚本。工具使用独立严格gen profile及进程预算，允许的I/O是可信工具能力，不宣称文件系统沙箱或跨文件回滚。产物`.ws-gen`、`.ws-test`和生产代隔离。

- `--ws:gen`只识别真实代码行首（可space/tab缩进）的精确指令，不把字符串、长字符串、既有注释中的文本或整数除法`//`改成注释。扫描与编译共用`src/compiler/directives.lua`，编译仅mask并保留原始WS字节及行列；不得在check/build阶段执行命令。
- `ws run`是独立脚本模式：自动严格检查/编译指定`.ws`，提供工具标准库及arg，保持调用cwd，不解释返回table为服务配置，不启动module。独立script profile只在没有根声明时于产物合成public，不修改磁盘源码metadata；生产/test profile不得跟随放宽。

- WS编译器核心版本独立于语言版本、Lua执行内核与Teal来源版本。`compiler_core`/`core_version`标识当前维护核心，`core_origin`及兼容`teal_base/teal_commit`仅用于来源追踪；不得把继承实现描述为从零重写。维护源码可直接修改，无需改上游基线哈希；新增/删除核心文件须维护受审查的inventory与回归。
- fork迁移验收必须在实际删除`vendor/teal`后使用全新的BUILD目录构建并运行测试，避免旧bundle/对象文件掩盖残留依赖。历史研究文档的外部Teal实验保留为历史材料，不加入当前构建或测试回退。

## 独立 C 能力库与 ABI

- `clib/wsio`维护ByteBuf/net/reactor纯C核心，不得依赖Lua头文件、Runtime私有结构或宿主调度器。`src/buffer`与`src/net/runtime_adapter.inc`只保留VM/Task/MQ适配；ws必须通过`src/extension`版本化函数表加载，不能把核心对象或静态archive链接回ws。
- 可信能力目录为`clib/*/extension.json`，使用公开`ws_extension_entry_v1`描述符；与`modules/c`具名module及`lualib`类库分开。当前只有`wsio-v1`宿主适配器注册WS接口；任意新metadata/.wd不得授权尚不存在的API工厂。`check/build`以及编辑器不得dlopen或执行扩展。
- 同进程保持唯一同名provider实现，pool/owner/view/pin/op不得跨provider释放。每个Runtime有自己的共享池。接受的动态库驻留至进程退出，不支持热卸载；原生更新需重启。修改公开结构布局或已有表项ABI须升级major，新增末尾表项使用struct_size检查，完整维护layout校验与函数指针验证。
- 新增/修改能力库同步可信catalog、公开头文件、API数据、SDK/VSIX身份和发布哈希；运行`make framework-extensions test-framework-extensions`与独立核心测试。`build/<platform>/extensions/native/`为发布包；运行部署保留`bin/ws`与`lib/libwsio.*`相对布局。API覆盖与指纹必须包含clib公开头文件和api.def。

## 按平台隔离构建

- 默认原生构建产物位于`build/<platform>/`，例如`macos-arm64`、`linux-x86_64`、`linux-arm64`；不同系统和架构的对象、内核、二进制、动态库、具名module与原生发布包不能共用目录。`make print-platform/print-build-dir/print-ws-path`可查询实际路径；显式`BUILD`仍是精确路径覆盖，平台标记必须检查复用冲突。
- 默认`make`等同`make build`，完成本机的`native stubs docs vscode-extension`，生成原生产物、SDK/声明、API/WS语言HTML和两个VSIX；显式`make native`只更新本机原生产物。显式`make all`经`tools/build_all.py`编排macOS与Linux，`make macos`/`make linux`可单选。Linux默认arm64，`LINUX_ARCH=x86_64|all`可改；各产物由真实对应构建环境生成，不允许改名或复用另一系统对象冒充目标。
- macOS构建要求macOS工具链和Apple SDK；当前Linux主机没有远程Mac builder实现，`all`/`macos`应明确失败。Linux使用Debian bookworm builder容器；首次镜像准备可联网安装系统依赖，源码不fetch，实际源码构建容器使用network none。引擎/VM由用户预先启动，编排器不自动启停，不以`--plan`或目录名冒充编译/运行验证。
- 双系统的工具链参数通过`MACOS_`/`LINUX_`前缀分别配置，不把宿主通用CC/CFLAGS或递归Make环境传给另一目标。`BUILD_JOBS`默认4；部分目标成功但另一目标失败时整体非零。容器镜像与引擎缓存不属于项目clean范围。
- `all`/`macos`/`linux`固定使用各目标平台目录，命令行或环境显式`BUILD`须拒绝，不能默默忽略或让两系统混写。默认构建、`build`、`native`、测试与清理目标仍保留精确`BUILD`覆盖。
- CI原生矩阵分别运行本机native/test，不应递归all或要求Linux runner拥有Apple SDK。单Mac的all需要已配置容器执行能力的专用环境；不假定GitHub托管ARM macOS runner支持嵌套虚拟化。
- Python工具/测试默认路径统一使用`tools/build_paths.py`，Make导出`WS_BUILD_DIR`保持自定义构建和sanitizer路径一致；编辑器与文档不回退到旧`build/bin/ws`。`make sanitize`在所选构建目录的`sanitize/`中独立编译。现有`build/examples`保存平台无关WS/Lua文本构建代，`language/sdk`保存统一声明；不得将原生库/可执行文件输出到该共享目录。

## 安装运行时

- `make install` 先完成本机 `native` 构建，再调用 `tools/install_ws.py --build BUILD --prefix PREFIX`。`PREFIX` 默认 `$(HOME)/.local`，可显式覆盖；默认 `make`/`make build` 保持开发构建，不自动写入安装目录。
- 运行时安装在 `PREFIX/share/ws/releases/<VERSION>-<platform>-<digest前16位>/`，保留内部 `bin/lib/modules` 相对布局；`PREFIX/share/ws/current` 相对链接选择发布槽，`PREFIX/bin/ws` 相对链接到 `../share/ws/launcher`。受管理的POSIX launcher先取得 `current` 的稳定绝对发布槽路径，再exec该槽中的 `bin/ws`，保留参数、cwd和PID/信号。文件独立复制，不把入口或运行库链接回源码/build。
- 安装根由 `.ws-install-root.json` 登记，发布槽由 `.install-manifest.json` 记录版本与内容身份。安装前核对源码 `VERSION`、二进制及构建信息的一致性；只切换有完整内容的已验证发布槽，不覆盖未知文件、目录或非本工具管理的链接。
- 升级原子切换 `current`，保留旧发布槽；安装动作不重启业务或冒充热更新。运行时依据真实可执行路径寻找配套能力库与系统 module。默认安装独立于项目生成物，清理工具不得扩展扫描到用户安装目录。
- 安装仅包含运行时、动态库和具名 module；外置 SDK/stubs/HTML/VSIX 仍由开发构建生成，不自动安装编辑器插件。安装器不得修改 shell 配置；`PREFIX/bin` 不在 `PATH` 时给出明确提示。

## 清理生成物

- 默认`make clean`（未显式设置`BUILD`）和`make clean-all`清理全项目标准生成物：整个根`build/`，包括legacy布局、所有平台、sanitizer、共享examples、报告和发布包；以及`clib/<library>/build`与`build-*`独立构建目录。`clean-all`忽略`BUILD`选择。
- 显式`make clean BUILD=DIR`只清理项目`build/`树内的精确DIR，环境显式设置也算覆盖；`make clean-current`只清理当前选定BUILD，默认本机平台目录。不要把定点清理误写成全项目清理。
- 全项目清理可移除仓库内`.ws-build`、`.ws-test`、`.ws-gen`、`.ws-run`，前提是其正规`.ws-build-root`标记与对应项目根匹配；同名未知目录保留。Python`__pycache__`只清直接`.pyc`和空目录，未知内容保留。
- 保留`language/sdk`、`stubs`、HTML/data/assets与所有源码，包括`ws gen`产出的业务源码和未跟踪的新扩展文件。清理不是`git clean`，不得将所有ignored/untracked文件视作可删产物，也不扫描删除任意用户`--out`、`--report-dir`或临时路径。
- 不跟随符号链接删除目标；真实删除错误必须报告并非零退出，不能用`ignore_errors`伪装清理成功。清理语义变更同步README、API文档及对应回归。
