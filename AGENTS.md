# 项目协作约定

## 统一发布版本

- 根目录 `VERSION` 是 WS 产品发布版本的唯一来源，保存一行不带 `v` 前缀的语义版本号。升级只改该文件；构建、SDK/文档生成和打包读取同一值，不再在源码或示例中增加发布版本字面量。维护流程见 `docs/versioning.md`。
- 源码插件清单中的版本属于派生元数据，通过 `make version-sync` 同步，提交前运行 `make check-version`；不能要求维护者分别修改两个插件的版本。VSIX 文件名、包内清单、XML 元数据及 SDK 的 WS 版本必须一致，打包工具直接读取 `VERSION`。
- 运行时版本、编译器语言版本、SDK、API/语言手册与测试报告使用同一 WS 发布版本。修改版本应进入相应构建/生成身份并使旧产物检查失败；发布文档路径使用 `<VERSION>`，Shell 示例通过 `make -s print-version` 查询。
- Lua/Teal 来源、自维护 `core_version`、ABI、profile、schema、原生 provider/module 实现版本与内容哈希保留各自兼容性含义，不为统一产品发布版本而伪造这些值。

## 生成文件的 Git 范围

- SDK声明/索引、编辑器stubs、API/语言HTML及合成CSS、Web嵌入assets.ws为本地生成物，由.gitignore排除，不提交；生成器、API/语言JSON、类型映射、手写assets及README继续跟踪。新checkout先运行make（或make native stubs docs）；检查命令仍负责识别缺失/过期产物，不把生成文件移出索引当作删除源码。
- HTTP Web的dist离线资源及manifest继续提交，保证普通make/native无npm/网络依赖；assets.ws可由这些已校验离线字节自动嵌入。编译核心inventory内的precompiled/default_env.lua和显式gen示例generated.ws作为固定构建/回归输入保留，不按文件名或Generated标记全局忽略源码。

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

## 日志文件输出

- `console={enabled,stream}` 为全进程独立附加终端，默认 false/stderr，与 output/具名 output 主路由并行。统一过滤和一次渲染，去重相同 stdout/stderr；一端失败仍尝试另一端，普通记录不重试，部分成功返回 nil,error。汇总按目标保存已送达计数，重试不得向成功目标重发旧计数；emitted/summaries按全部目标成功的逻辑记录/批次统计。

- `[log].output` 与 `log.set_output/configure` 使用同一文件输出规则。`filename` 相对进程 cwd，缺失父目录递归创建并遵守 umask；候选字段校验不得创建目录。`interval=day/hour` 在新本地日历周期首条写入前滚动，`max_bytes` 写入前分卷，单条记录不拆分。数字归档族由该输出独占；`max_files` 限数量，`max_age_days`（默认0关闭、最大36500）按mtime/86400秒限年龄，任一超限即清理；年龄清理由实际写入/滚动触发，不另启线程或保持进程存活。配置失败保留旧日志设置，目录创建及已发生的归档移动/删除不承诺回滚。

## 错误与失败必须记录日志

- 框架及所有 C/WS module 开发中，实际错误或操作失败必须在负责该操作的边界写入框架 ERROR 日志；抛异常、`pcall/xpcall` 捕获后恢复、`false,error` / `nil,error` 返回、初始化失败、后台任务及异步接纳后的最终失败均须覆盖。向调用方返回错误、保存状态字段、在终端打印或弹出页面提示，不能替代错误日志；记录后仍保留原错误返回、异常、清理与生命周期语义。
- 区分失败与 API 约定的正常控制流：可选配置缺段、reload未变化、日志被筛选、已约定的取消/不存在探测、用于轮询的预期TIMEOUT等，不因返回false/nil或带状态码就一律记ERROR。需要完成的操作实际超时、违反输入/权限契约、资源/IO故障及执行失败仍属于失败；新接口应在实现与文档中明确分类。
- 使用稳定日志名和结构化字段，记录安全的操作名、错误码、阶段、精确module实例及可用的incarnation、任务/请求关联标识、目标与有界诊断；异步准备或切换失败须能关联原操作。只记录排查所需的安全摘要，不直接输出token/Authorization、密码、完整请求体、执行源码或任意业务对象；错误文本也须考虑泄密并裁剪/脱敏。
- 同一失败由明确边界负责记录，跨层传播用关联上下文避免逐层重复刷屏。重复外部输入、轮询及高频失败须采用有界去重/限流或汇总，并保留可诊断的错误计数/摘要；日志字段、记录大小和去重状态不能无限增长。不得绕过用户明确设置的日志筛选、输出与限流策略。
- 日志自身失败不能递归调用同一日志路径、阻塞恢复流程、吞掉原业务错误或重执行业务副作用；采用已有的有界stderr兜底或等价宿主诊断，并继续原失败传播。新增/修改失败路径时同步核对同步、受保护捕获、异步及日志失败边界的验证，不以“错误已被捕获”为由静默丢失诊断。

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

## 全局配置分段

- 启动必须先接受 `conf_files` / `--conf` 到Runtime全局缓存，随后日志组件通过 `conf.load_section("log", {})` 读取自己的配置，再初始化其它运行时内容与module。runtime不再支持 `logging`，移除 `--log-config/--log-watch-ms` 及独立日志文件监听；段缺失用默认，非法段启动失败。日志只在启动或管理显式reload时读取缓存，不自动跟随磁盘或缓存提交；管理 `config_status` 公开最近成功应用的段版本，不再提供 `file_status`。

- Runtime业务`conf.load/open`和已提交`File:reload`必须将文件全部分段接受到Runtime全局缓存；`conf.parse`及NULL registry内部standalone/日志工厂保留纯解析/旧分段语义。INI未绑定段、有显式CONF的YAML未绑定mapping不混入原obj；YAML无CONF仍是原根映射，同时每个顶层mapping可按段读取。缓存保留schema-neutral INI原值和YAML标签/引号/null，变量在接受时冻结；ENV只用于展开，不是可读取段。
- `conf.load_section(name,obj)`不读FS、不走MQ、不yield，用调用时obj默认值原地overlay，普通缺段/转换/配置预算失败保持obj；成功返回`true,nil,global_snapshot_version`，缺段/ENV返回`false,CONF_SECTION_NOT_FOUND`。只复制有限defaults/result到当前VM普通table，不建立live绑定，不共享业务Lua对象指针。所有module均可读取包括token的已接受段，这是用户明确选择的ambient配置写作用域，不声称秘密隔离。
- 同名段按文件最近成功整段提交优先，不逐字段跨文件拼接；同源整代替换，删除段回退其它来源最近保留段。close/GC/发布module停止或重启保留cache，Runtime销毁才释放。旧handle即使文件字节未变也先核对source世代，过期`CONF_SOURCE_STALE`；no-op reload不发布/提升优先级，force成功才重提。普通解析、校验、CAS及提交前准备失败必须共同保留File/obj/cache/shared旧值，不能在可失败缓存步骤前先发布shared。
- Registry与每来源稳定control状态持有原数据：128来源、每来源1024段；单control VM+native索引64MiB、已发布+候选总256MiB，defaults/result wire16MiB且codec100000节点/48层，独立control操作20000000指令/1000ms；普通配置4MiB输入、100000节点/32层预算仍适用。来源allocator上下文必须覆盖control VM关闭；Runtime registry必须比所有绑定业务VM长寿。
- 启动根`conf_files`和可重复CLI`--conf FILE`各最多128项，在任何module前按根列表后CLI列表顺序同步预载open/close，相对CONFIG实际目录，无CONFIG时cwd；失败终止启动，不自动watch。已全局接受的业务File可直接watch，NULLregistry兼容工厂仍要求shared writer。Telnet参数严格为默认 < load args < 全局`[telnet_debug]`，缺段沿前两层，非法值启动失败；只在init读取，监听/token不自动切，restart按最新cache和原args重新合并。文档/API/type映射与现有help均须保留并同步。

- 配置原子提交/回滚仅在有界可信内部提交区间暂停GC和Lua hooks；读取、解析、转换、用户validate及候选准备仍按原预算执行。退出必须恢复原GC状态及精确hook倒计数，不能因反复提交重置预算。外部admin/script预算hook可能在整笔事务完成、hooks恢复后才报错，外层脚本报错或pcall失败不能证明没有配置副作用，不得将该情形文档化为无条件回滚。

## 信号按需调试

- 普通服务默认登记SIGUSR1，可用`--debug-signal USR2`改选，`--no-signal-debug`关闭；C options对应disable_signal_debug/debug_signal。进程唯一所有者，保留既有非默认处置（冲突拒启动），关闭恢复自己登记的处置与owner选中信号屏蔽位，不覆盖宿主后改的处置。关闭不把信号改成忽略。
- 信号处理器只置无锁原子合并标记；初始cwd的debug.conf读取、解析和真实系统catalog加载仅在VM外scheduler边界完成。文件缺失选择telnet_debug，存在的INI上限64KiB，[debug].module仅允许telnet_debug/http_debug及ws.全名；错误不静默回退，不执行源码。通过统一conf接受全部分段；对应module仍按已有全局段合并/校验。READY/启动中/pending不重复初始化，关闭/失败复用源码restart；切换类型不自动停止旧模块。
- 调试触发本身不延长空进程寿命、不安装额外COUNT hook、不自动开统计，长Lua/C无调度边界时可延迟。激活失败不计业务Runtime.errors；配置/接纳失败用ws.debug_signal安全ERROR（一秒最多一次，饱和计数），异步失败沿ws.module生命周期日志，不输出原始错误或token，日志失败用有界宿主兜底。配置接受与加载不构成跨层事务，删除文件不撤销缓存。

## HTTP 组件与 Web 调试后台

- HTTP 协议与连接能力放在当前 VM 可直接 `require("ws.http")` 的基础组件中：handler 是本 VM 的函数调用，不要求独立具名 module、MQ 或管理权限。`ws.http_server` 仅作为可选具名 MQ 适配器复用该组件，用于按声明路由跨 module 调用；不得复制另一套解析器或将普通 HTTP server 自动授权为管理实例。
- `ws.http_debug` 是按需加载的内置系统管理 module，通过 `module.load("ws.http_debug")` 或 `ws --mod http_debug [CONFIG.ws]` 启动，默认 `127.0.0.1:32324`。它直接在自己的 VM 中使用 `ws.http`，不再创建 transport module；管理请求必须经其真实 HTTP handler，不能将任意 MQ 表伪装成 HTTP 管理请求。真实系统来源自动获得 `ws.admin`；业务同名或目录覆盖不能取得该权限。统计默认关闭，加载页面或后台不得自动开启采集。
- HTTP Debug每次init按默认值 < 原load args < 全局`[http_debug]`合并：先建立host=127.0.0.1/port=32324/max_clients=32/allowed_hosts空数组/token=nil，复制args后`conf.load_section`，仅忽略`CONF_SECTION_NOT_FOUND`，再严格校验并bind；未知字段/非法类型/范围/安全检查失败拒启动。只在init读取，reload/后续缓存更新和重复READY load不在线改listener/token/allowed_hosts；restart保留原args并读取最新cache，缺段沿原args/default，其它来源仍按整段回退。启动`conf_files`/`--conf`可预载，所有module均能读取字段包括token；读段无FS/MQ/yield，不声称秘密隔离。INI空默认allowed_hosts的单项/空值会在配置转换阶段失败，逗号多项或非空args数组单项可按已有规则转换，文档优先用YAML显式sequence（单项仍列表、[]清空）。 token示例显式quote，纯数字未quote可被自动推number；YAML null删除merged键后由configured回框架默认，不回原args，最终安全校验仍执行。
- Web Debug 保留同源、Host/Origin、显式请求头及 JSON POST 检查；非 loopback 监听要求至少 16 字节 token。前端令牌只在页面内存保存，不写 URL、localStorage 或 sessionStorage，不将后端字符串作为 HTML 插入。超时只结束等待，不能据此声称撤销业务副作用；POST 不自动重试，不确定结果应提示先查询状态。
- Web后台Module总览必须明确提供“CPU / 内存采集”文字开关（右侧第4张卡与列表上方引导），控制全进程module，默认关闭；CPU至少两个有效样本，隐藏只暂停轮询。实际失败使用持久错误alertdialog，展示操作/安全目标/code/message/HTTP状态/uncertain；轮询、成功操作、登录、切页和定时器不得清掉，仅用户关闭/Escape关闭当前项，遮罩不关，提供复制和焦点圈。错误队列最多32项、重复poll合并计数、超量明确提示；纯浏览器失败只console.error安全metadata，不宣称已上报服务器，POST不重试。
- HTTP Debug实际失败写`http_debug` ERROR，`event=operation_failed`，仅固定白名单method/route、phase、安全code、status/uncertain、校验后target/世代和常量summary；不得记录query/headers/body/token/source/args/原始异常/业务输出或返回值。生命周期观察按实例/世代/阶段/错误存在性去重，缓存最多1024且清除已消失实例；HTTP200内明确执行失败也记录。该WS日志边界best effort且不改变响应/执行语义，不递归或print，不声称有未实现的WS stderr兜底；module.load宿主边界继续自己的有界诊断。
- HTTP `/exec` 与 `/exec-file` 的 `options.echo_print` 默认 true，原生 `admin.exec/exec_file` 默认 false；print 继续有界捕获供页面显示，只把同预算内新增安全 print 字节尽力回显至进程 stdout，不额外打印返回值、不经 `ws.log` 路由。stdout 满、关闭、部分写或错误只能停止本次后续回显，不能改变脚本结果、丢弃页面捕获或重执行；关闭回显不关闭捕获。
- 工作台单/全部执行携带点击快照的 `name/incarnation/state`，通过 HTTP body 顶层 `expected_incarnation`（1..9007199254740991）交给原生入口原子检查并绑定目标世代，不能只在 Web 层预查后无条件提交。换代 `ADMIN_INSTANCE_CHANGED`、不存在 `NO_INSTANCE`、不就绪 `MODULE_NOT_READY` 及生命周期忙 `INSTANCE_ACTION_BUSY` 返回 HTTP409、`uncertain=false`，明确本次未执行；不得改投同名新 VM。
- 全部 module 执行只对点击快照中的 READY 实例各提交一次，包含系统/C/单例/多例的每个实例，非 READY 明确跳过；不新增自动广播/重试语义。最多 4 并发，单目标失败继续；每 VM 时间/指令/内存预算独立。批次捕获/保留文本总预算 1MiB，READY 数 N>0 时每实例 `max_output_bytes=min(用户设定,max(1024,floor(1048576/N)))`，N=0 不提交；逐实例展示结果、错误、截断及跳过/未知状态。停止调度、离开工作台或页面卸载只停止尚未开始目标和浏览器等待，在途任务/副作用可能继续，不承诺撤销或跨 module 事务。
- React 源码与其依赖、测试、预构建资源统一放在该 module 的 `modules/ws/http_debug/web/` 下，源码入口为 `web/src/`，锁定依赖及 `dist/` 预构建资源一同维护；`dist/manifest.json` 记录完整源码输入与资源输出 SHA-256。普通 `make` / `make native` 只验证并使用已提交的离线资源，不能执行 npm 安装、联网或隐式重建前端。修改前端后显式安装锁定依赖，执行 `make web-debug` 重建并生成不纳入Git的 `modules/ws/http_debug/assets.ws`；运行 `make check-web-debug test-web-debug`。不要只手改 dist、manifest 或嵌入 WS；资源随捕获的 module 构建代发布，不在运行时读取源码树或 CDN。
- 页面生命周期控制必须符合运行时前提：`module.start` 接受已登记定义，多例可指定全局唯一实例名称；页面start按钮仍限制单例，精确实例重启走restart；重启可直接接纳 READY/STARTING/QUIESCING/CLOSED/FAILED 精确实例，不要求先停止，LOADING/closing 拒绝。重启返回名称或 HTTP accepted 只表示接纳，结合 `restart_pending/restart_error/state/incarnation` 观察准备和新初始化完成；pending 时禁止重复提交，准备失败允许旧 READY 继续工作。保护当前 Web Debug 实例，不能通过页面停止或重启自身。CPU 历史按 `stats_generation` 与 VM `incarnation` 建立基线，统计关闭或不可用显示未采集，不伪造 0；页面隐藏时暂停轮询，每实例最多保留 120 点。
- 热更新与 Web 性能采集按 `ws.admin.runtime_info` 的真实能力公布。当前完整保留状态/旧协程的代码热更新与 Web 函数级采集接口未实现；保留明确的不可用状态和未来接口，不用重启、重新运行初始化、CPU 曲线或现有 CLI 采集冒充已实现能力。HTTP、调试端点、配置或公开结构变更同步 API/语言文档、SDK 及对应 HTTP/前端测试。

- `module.load`仅对真实系统catalog的`telnet_debug/http_debug/http_server`短别名在定义/实例查找前原子归一为对应`ws.`全名，别名与全名共享定义/编号空间且返回canonical精确名；必须继续可信来源/固定模式检查，未知短业务名仍`INVALID_EXTENSION_NAME`。加载实际失败（含pcall恢复与READY等待TIMEOUT）写`ws.module` ERROR，`operation=module.load`、`phase=load`、安全target/code及调用方module/task/incarnation；不记录raw args、原始错误、源码或token，不增加Runtime.errors、不改变原异常/等待超时副作用，写日志失败用已有有界stderr兜底。

## 后台源码重启

- `module.restart(name)` 接纳精确实例的异步源码重启，保留名称、编号、每实例最初保存的实际 `startup_args` 和宿主预算，不保留 Lua 状态。每 Runtime 最多一个后台准备任务；旧 READY 在准备时继续服务，失败保留旧 VM 并记录最多 2047 字节 `restart_error`。成功后只在调度安全边界关闭旧任务/MQ/RPC/net/VM，再以候选 loader 建立新 incarnation 并运行原参数 init；不得并发关闭正在执行的 VM，也不重放旧请求。
- `restart_pending` 包含自动退避、prepare/commit 与新 VM 的 STARTING，READY/FAILED 或取消后结束。接纳新请求/成功 READY 清错；同实例重复 `RESTART_PENDING`，准备槽占用 `RESTART_BUSY`，LOADING/closing `MODULE_BUSY`。`stop` 取消未提交准备，立即清 pending 并记 `RESTART_CANCELLED`；后台编译只能丢弃结果，不能因任务稍后返回复活已停止实例。新 init 失败发生在旧 VM 已关闭之后，不承诺回滚初始化副作用。手动与 auto_restart 均读取新来源，自动路径保留原退避/次数规则。
- 可信启动配置 `restart_sources[定义名]={project_root,build_root?}` 最多 128 项，路径相对配置目录固定选择；默认输出 `project_root/.ws-restart/<定义名>`。仅普通 WS 入口适用（包括目录 module 的 main.ws），使用生产 server profile、独立缓存及 compiler report build_id 固定物理代；不得覆盖共享生产 output。拒系统 catalog 保留名、c. 或已知 native 入口，不接受 HTTP/业务 load 参数提供源码根。后台只接收复制的来源参数，不执行源码入口、不读取其它 VM 堆或借用调用方权限。
- 重启缓存按真实路径检查冲突：不同定义不能共用同一真实 `build_root`，缓存根不能等于或包含进程初始 `source_root` / 各 Definition 的 `source_root`，不能位于内置系统 catalog 内部或包含其目录；项目输入/输出所有权继续由编译器检查。后台以 `RESTART_CACHE_CONFLICT` 写入 `restart_error` 并保留旧 VM，不修改启动配置或已有发布代，不能把异步准备失败伪装成接纳请求未发生。
- 可选关闭回调由 `shutdown_export`（默认 `shutdown`）指定，参数为 `stop` / `restart`；定义和首次 `module.load` 的 `shutdown_timeout_ms` 默认 5000，范围 1..60000 毫秒。回调在旧 VM 的 QUIESCING 阶段可 yield，结束/报错/超时后取消剩余旧任务，完整关闭旧 VM 与原生资源才执行新实例 init。用户选择的策略为关闭异常记日志后强制旧关并继续重启；`shutdown_error` 独立保留，不由新 READY 清除。没有回调的普通 stop 保留原排空语义；fatal/OOM/初始化失败/进程销毁不调用业务回调。相关失败必须写 `ws.module` 错误日志，包含精确实例、编号、阶段和旧/新世代；日志自身失败有有界 stderr 兜底，不把恢复性准备失败计入进程致命错误。
- 普通WS源码入口重启时从保存的原 `source_root` 或源码catalog准备最新代码，无需登记restart_sources；显式编译来源仍刷新已发布代。修改磁盘WS不会自行替换活跃VM。manifest/wsmap/display 原始路径不是重编译读取权限。其它实例继续自己的不可变捕获；测试框架保持封存身份/profile 检查。C 动态库在实例重启期间不换载，原生库升级仍需宿主进程重启。完整热更新的多代状态/协程保留能力仍未实现。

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
- 对外版本入口统一为 `PREFIX/share/ws/releases/<VERSION>`，不拼接平台或哈希；该入口相对链接到 `../.builds/<digest>`，内部隐藏目录保存不可变内容快照，保留 `bin/lib/modules` 相对布局。`PREFIX/share/ws/current` 相对链接到 `releases/<VERSION>`，`PREFIX/bin/ws` 相对链接到 `../share/ws/launcher`。受管理的POSIX launcher先取得 `current` 的稳定物理快照绝对路径，再exec其中的 `bin/ws`，保留参数、cwd和PID/信号。文件独立复制，不把入口或运行库链接回源码/build。
- 安装根由 `.ws-install-root.json` 登记，快照由 `.install-manifest.json` 记录版本、平台与内容身份；内容摘要同时用于内部隐藏快照路径。安装前核对源码 `VERSION`、二进制及构建信息的一致性；只切换有完整内容的已验证快照，不覆盖未知文件、目录或非本工具管理的链接。
- 同版本重装与跨版本升级均先准备完整快照，再原子更新版本入口和 `current`；保留旧快照及此前受管理的长目录名安装，避免覆盖既有进程使用的文件。安装动作不重启业务或冒充热更新。运行时依据固定物理快照中的真实可执行路径寻找配套能力库与系统 module。默认安装独立于项目生成物，清理工具不得扩展扫描到用户安装目录。
- 安装仅包含运行时、动态库和具名 module；外置 SDK/stubs/HTML/VSIX 仍由开发构建生成，不自动安装编辑器插件。安装器不得修改 shell 配置；`PREFIX/bin` 不在 `PATH` 时给出明确提示。

## 清理生成物

- 默认`make clean`（未显式设置`BUILD`）和`make clean-all`清理全项目标准生成物：整个根`build/`，包括legacy布局、所有平台、sanitizer、共享examples、报告和发布包；以及`clib/<library>/build`与`build-*`独立构建目录。`clean-all`忽略`BUILD`选择。
- 显式`make clean BUILD=DIR`只清理项目`build/`树内的精确DIR，环境显式设置也算覆盖；`make clean-current`只清理当前选定BUILD，默认本机平台目录。不要把定点清理误写成全项目清理。
- 全项目清理可移除仓库内`.ws-build`、`.ws-test`、`.ws-gen`、`.ws-run`，前提是其正规`.ws-build-root`标记与对应项目根匹配；同名未知目录保留。Python`__pycache__`只清直接`.pyc`和空目录，未知内容保留。
- 默认重启缓存`project/.ws-restart/<definition>`只逐叶清理：必须有正规`.ws-build-root`且精确匹配真实project根；未知/错误marker、符号链接与未知内容保留。只在清过登记叶缓存后剪除最终为空的`.ws-restart`父目录。自定义`restart_sources.build_root`不被额外扫描删除，除非它本来位于标准ROOT/build生成树；不能把可信输出配置泛化成任意路径的删除授权。
- 保留`language/sdk`、`stubs`、HTML/data/assets与所有源码，包括`ws gen`产出的业务源码和未跟踪的新扩展文件。清理不是`git clean`，不得将所有ignored/untracked文件视作可删产物，也不扫描删除任意用户`--out`、`--report-dir`或临时路径。
- 不跟随符号链接删除目标；真实删除错误必须报告并非零退出，不能用`ignore_errors`伪装清理成功。清理语义变更同步README、API文档及对应回归。

## 统一业务调试工具

- `ws.debug.register/unregister` 在业务所属VM登记回调与参数/声明式页面，目录独立于调试监听；不自动启动服务、不授予管理权限。每VM16工具、每工具32命令/每命令16参数，元数据128KiB，参数wire64KiB、目录查询1MiB。回调不跨VM传递；目录与参数/结果为codec快照。
- `ws.debug.list/call` 仅管理授权实例可用；call必须携带精确expected_incarnation并复用原生管理任务预算，不生成或执行拼接源码，不走业务dispatch。关闭VM自动撤销，重启重新注册；有副作用命令要求confirmed，超时不保证撤销副作用，不重试。错误日志只保留安全摘要与有界累计计数，日志失败有界宿主兜底。
- Telnet通过tools/tool使用统一功能；Web业务工具页自动表单及metrics/table/form/json布局。自定义HTML/JS资源包未实现，不向主后台注入脚本。HTTP入口继续认证与Host/Origin/请求头检查，MQ不能冒充管理HTTP；页面绑定目录快照世代，实际失败进入持久错误对话框。
- Telnet历史每连接100条/64KiB、不落盘、不保存auth与exec源码；上下键支持分包CSI/SS3、草稿恢复，history clear清理。字符模式通过ECHO/SGA协商，普通输出仍转义控制字符，固定编辑序列原样发送。注册、调用、关闭及永久OOM资源回收变更须维护对应端到端与故障注入验证。

## 运行时源码准备与缓存

- 开发者发行WS/WD/package.wd与业务资源，source_root/module_paths.ws指向源码；普通启动、module.load/start/spawn与源码restart共用独立编译器和不可变代码代，不要求预构建Lua。显式编译代与Lua兼容契约保留，ws check/build仍用于可选预检/高级显式输出，普通服务不执行gen指令。
- 私有缓存优先级CLI --cache-dir > root cache.directory（相对CONFIG）> WS_CACHE_DIR > OS用户缓存。缓存与WS项目目录不相互包含；键绑定双次捕获的WS/WD/package源字节、入口、profile、编译器/SDK/catalog及VM/Host构建身份，验证代码代内容与映射后复用，损坏重建，新源码失败不回退旧缓存。
- 每Runtime单槽初始准备队列，LOADING保留名称和incarnation；工作线程不访问业务堆，只传复制路径/独立结果，提交及VM建立在调度边界。stop取消候选不得复活；源码restart仍旧READY准备失败保留、成功安全关闭后新init。测试运行器继续使用封存测试代，不走生产自动源码编译。
- 活跃VM/候选持有跨进程flock pin；清理不等待或强删使用中版本，只操作有所有权标记的条目，不跟随链接。启动日志/配置完成后有界清理，默认30天/1GiB代码内容全局估算配额、扫描128/删除16/25ms软预算，IO系统调用不可抢占，容量是全局代码内容账本估计而非实际磁盘硬限额。失败ERROR但缓存可用时不终止启动；底层ws_cache_prune保留部分结果，admin.cache_prune由管理任务yield等待后台工作，取消不回滚删除，无常驻线程。
