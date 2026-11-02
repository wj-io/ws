# 项目协作约定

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
- 语言查询入口为离线 HTML `docs/language/index.html`。语言语法、类型规则、编译诊断、SDK、编译产物或编辑器配置变更时，必须同步更新该文档；明确区分已实现、有限支持和后续设计，不将继承自Teal的类型规则描述为严格非空或完整运行安全保证。
- 语言内容维护在 `docs/language/data/*.json`，生成器为 `tools/build_ws_language_docs.py`；SDK 由 `tools/build_ws_language_sdk.py` 从 API 数据和类型映射生成至 `language/sdk/`。不要单独手改生成的 HTML、SDK 声明或索引。
- WS 默认初始化规则为 `primitive-zero-v1`：业务 `.ws` 整条无右侧表达式的 local/global 声明，基础类型及其已解析别名默认 `0`、`0.0`、`false`、`""`，复杂类型保持 nil。`.wd`/SDK、record 字段、参数/返回值、显式 nil 及已有右侧表达式的多赋值不套用该规则；不能因此宣称严格非空。改变默认值语义时同步编译器构建身份、产物元数据、语言文档和执行测试。
- API 变更后依次运行 `make stubs language-sdk docs`，并运行 `make check-stubs check-docs test-compiler`。语言文档中的 WS 样例需标明预期成功/失败，由真实前端检查并解析生成的 Lua，不执行业务样例。
- VSCode统一WS Language扩展在`extensions/ws-language/`，一个VSIX同时提供语言工具与type=`ws`的launch/attach调试；旧Lua调试VSIX保留兼容。`make vscode-extension`打包，`make test-ide`验证协议；保持launch子进程所有权与外部attach分离行为明确。运行时仍保留权限、容量、序列化和生命周期检查。
- 已实现来源格式为`ws-source-map-v1`，生成`.lua.wsmap`（WSMP1数据）绑定实际Lua SHA-256并封存原始WS字节、生成行表与绑定来源。未知行必须保持0；调试/日志等读取所属VM捕获版本，不用当前磁盘替换，也不按变量名前缀隐藏用户值。变更需同步编译器、loader、调试、采集和文档；行映射不等于完整列/表达式映射或活栈热更新。
- examples业务源码与运行/测试配置统一`.ws`，目录声明统一`package.wd`（受限字面量元数据，不是一般类型声明）。业务先显式构建；生产与测试产物分离，`ws.tests.ws`可用source_root覆盖测试代。可信配置profile保留标准库/lax、宏禁、编译期不执行import；生产.test.ws/_test.lua与ws.test禁令覆盖loadfile/dofile/require及缓存/preload。
- 保留的API文档Lua片段标明兼容范围，不能未经逐项严格类型检查就改标签宣称全部WS通过；完整可运行WS示例维护在examples并运行其构建/执行检查。

## 验证与范围

- 代码变更按影响运行对应测试；纯文档变更完成文档检查和页面检查即可，不为可逆文字修改新增镜像测试。
- 保持官方 Lua vendor 基线与锁文件的可追溯性，不直接修改 vendor 或生成的 Lua 构建树。

- 测试统一命名`*.test.ws`，使用`ws test/bench --project DIR`自动发现/隔离构建；保留suite/case与显式报告开关。普通源码即使在test编译中也不能导入测试文件或ws.test；测试互引仍遵守module边界。配置名使用`ws.tests.ws`，避免撞上测试后缀。
- 生成工具可用`*.gen.ws`或WS源码中行首`--ws:gen COMMAND ARGS`声明，由`ws gen`显式发现执行；普通check/build/run/test和保存不得自动执行注释指令。显式`ws run FILE.gen.ws`可以运行指定生成脚本。工具使用独立严格gen profile及进程预算，允许的I/O是可信工具能力，不宣称文件系统沙箱或跨文件回滚。产物`.ws-gen`、`.ws-test`和生产代隔离。

- `--ws:gen`只识别真实代码行首（可space/tab缩进）的精确指令，不把字符串、长字符串、既有注释中的文本或整数除法`//`改成注释。扫描与编译共用`src/compiler/directives.lua`，编译仅mask并保留原始WS字节及行列；不得在check/build阶段执行命令。
- `ws run`是独立脚本模式：自动严格检查/编译指定`.ws`，提供工具标准库及arg，保持调用cwd，不解释返回table为服务配置，不启动module。独立script profile只在没有根声明时于产物合成public，不修改磁盘源码metadata；生产/test profile不得跟随放宽。

- WS编译器核心版本独立于语言版本、Lua执行内核与Teal来源版本。`compiler_core`/`core_version`标识当前维护核心，`core_origin`及兼容`teal_base/teal_commit`仅用于来源追踪；不得把继承实现描述为从零重写。维护源码可直接修改，无需改上游基线哈希；新增/删除核心文件须维护受审查的inventory与回归。
- fork迁移验收必须在实际删除`vendor/teal`后使用全新的BUILD目录构建并运行测试，避免旧bundle/对象文件掩盖残留依赖。历史研究文档的外部Teal实验保留为历史材料，不加入当前构建或测试回退。
