来源为项目协作约定快照；与当前 API/源码有时间差时，以实现功能节点的明确现状说明为准。尤其 Web 限时采集/函数指标现已实现。

## WS 语言与工具链

- 已确认架构方向：业务语言、工具和发布契约统一使用 WS，并保留受框架规则约束的 Lua 兼容入口；Lua 是内部执行内核，运行时由本项目维护。以 `docs/design/ws_language_design.md` 的“已确认的架构方向”为准，明确区分目标与当前能力；隐藏 Lua 不要求取消显式检查/构建。源码映射及未来热更新按原始WS身份与精确版本建立，不用重命名生成文件或重跑初始化冒充完整实现。
- 业务 module VM 开放 Lua 标准库（io/os/package/debug/load/loadfile/dofile/string.dump），原生 require 保留 package.loaded/preload、可修改 searchers、文件及 C 动态库装载语义，WS searcher 仅作原生搜索未命中的回退。原生 Lua 装载和缓存由调用方负责，框架不限制或承诺其来源、测试隔离、版本捕获、预算及失败日志；WS 静态导入和进入 WS 加载器的检查仍保留，不能把这些检查描述为覆盖原生 Lua。run/gen 工具与启动配置 profile 保留各自独立契约。
- WS 源码使用 `.ws`，类型声明使用 `.wd`；编译输出 Lua，由同一个 `ws` 的 `check` / `build` 子命令提供。编译器及自维护核心放在 `src/compiler/`、`src/compiler/core/`，私有命名空间为 `ws.compiler.core.*`。核心从 Teal 正式fork，来源及原始文件哈希记录在 `core/ORIGIN.json`，保留 `core/LICENSE`；Lua文件是当前可直接维护的源码，不依赖外部Teal、tl或vendor/teal。核心改动需进入构建身份并运行相应回归，不以恢复旧vendor作为回退。
- `.wd` 只提供编译期接口/类型，不会让 C 库自动可用。原生库仍需真实绑定实现和受控注册/装载；旧声明后缀 `.d.ws` 明确报错，避免按 `.ws` 实现执行。变更时同步 SDK 生成器、模块解析、测试隔离、插件索引和文档，不保留两套声明。
- 当前VM内的外部类库通过`lualib/**/library.json`显式注册，和`modules/c`、`modules/ws`中具有MQ身份的具名module分开。C使用当前内核的标准`luaopen_*`入口并静态链接，WS经内部工具检查/编译后嵌入，Lua兼容源码直接嵌入；不得依赖旧ws二进制自举，不得靠项目.wd伪造运行时实现。运行时、编译器、SDK和VSIX必须使用同一catalog；新增/修改/删除扩展同步生成声明、索引、文档并运行`make test-lualib`。只清理生成器已登记拥有的旧声明，不删除未知用户文件。检查和构建不得执行扩展入口；运行时初始化、profile、VM缓存和来源权限由宿主继续检查。
- 语言查询入口为离线 HTML `docs/language/index.html`。语言语法、类型规则、编译诊断、SDK、编译产物或编辑器配置变更时，必须同步更新该文档；明确区分已实现、有限支持和后续设计，不将继承自Teal的类型规则描述为严格非空或完整运行安全保证。
- 语言内容维护在 `docs/language/data/*.json`，生成器为 `tools/build_ws_language_docs.py`；SDK 由 `tools/build_ws_language_sdk.py` 从 API 数据和类型映射生成至 `language/sdk/`。不要单独手改生成的 HTML、SDK 声明或索引。
- WS 默认初始化规则为 `primitive-zero-v1`：业务 `.ws` 整条无右侧表达式的 local/global 声明，基础类型及其已解析别名默认 `0`、`0.0`、`false`、`""`，复杂类型保持 nil。`.wd`/SDK、record 字段、参数/返回值、显式 nil 及已有右侧表达式的多赋值不套用该规则；不能因此宣称严格非空。改变默认值语义时同步编译器构建身份、产物元数据、语言文档和执行测试。
- API 变更后依次运行 `make stubs language-sdk docs`，并运行 `make check-stubs check-docs test-compiler`。语言文档中的 WS 样例需标明预期成功/失败，由真实前端检查并解析生成的 Lua，不执行业务样例。
- VSCode统一WS Language扩展在`extensions/ws-language/`，一个VSIX同时提供语言工具与type=`ws`的launch/attach调试；旧Lua调试VSIX保留兼容。`make vscode-extension`打包，`make test-ide`验证协议；保持launch子进程所有权与外部attach分离行为明确。运行时仍保留权限、容量、序列化和生命周期检查。
- `ws.telnet_debug`是按需启动的内置系统管理module，支持`module.load("ws.telnet_debug")`及`ws --mod telnet_debug [CONFIG.ws]`，无参数/配置段覆盖时默认监听`127.0.0.1:32323`；真实内置来源自动获得`ws.admin`，不得要求用户重复设置`admin_modules`。该配置仍可授权自定义管理实例；业务同名、package声明或搜索根覆盖不能冒充内置身份。`--mod`仅接受系统catalog名称，不将任意业务module自动授予管理权限。终端脚本示例优先直接单行/多行`exec`，不要求配置`admin_script_root`；可选`execfile`继续执行原有目录边界。统计开关默认关闭，不随终端加载自动开启。
- 已实现来源格式为`ws-source-map-v1`，生成`.lua.wsmap`（WSMP1数据）绑定实际Lua SHA-256并封存原始WS字节、生成行表与绑定来源。未知行必须保持0；调试/日志等读取所属VM捕获版本，不用当前磁盘替换，也不按变量名前缀隐藏用户值。变更需同步编译器、loader、调试、采集和文档；行映射不等于完整列/表达式映射或活栈热更新。
- examples业务源码与运行/测试配置统一`.ws`，目录声明统一`package.wd`（受限字面量元数据，不是一般类型声明）。普通服务直接使用WS源码，由运行时严格检查并准备私有缓存；生产与测试产物分离，`ws.tests.ws`可用source_root覆盖测试代。可信配置profile保留标准库/lax、宏禁、编译期不执行import；可信启动配置的生产.test.ws/_test.lua与ws.test禁令覆盖其loadfile/dofile/require及缓存/preload；业务VM的原生Lua路径不受该限制。
- 保留的API文档Lua片段标明兼容范围，不能未经逐项严格类型检查就改标签宣称全部WS通过；完整可运行WS示例维护在examples并运行其构建/执行检查。

