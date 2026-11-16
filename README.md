# ws

自己的 WS 语言与服务运行框架，保留 Lua 兼容能力，使用 C17 与固定的 Lua 5.5.1 执行内核。每个具名 module 实例拥有独立 VM；同进程实例通过 MQ 调用，通过原生共享数据直接读取公共配置。源码目录用 `package.wd` 声明归属。

已确认的架构方向是：业务语言、工具和发布契约统一使用 WS，Lua 作为内部执行后端；运行时由我们维护和持续优化。当前编译器仍显式生成 Lua，WS行与绑定来源映射已贯通调试；稳定身份、受管理热更新及直接代码生成后端按阶段推进，见 [WS 语言与自有运行时决策](docs/design/ws_language_design.md)。

当前是 **M0 语义模型与 M1 首轮可运行实现**。已有原生执行器、加载器、通信、共享数据及验收场景；已提供 TCP/UDP NIO 与跨 module ByteBuf；完整受管理 VM 热更新和多 worker 尚待后续阶段。可执行程序的 `--version` 明确输出 `ManagedVM=false`，没有把模型注册成业务 `hot` API。

完整接口查询见 [HTML API 参考手册](docs/api/index.html)：按系统、模块和功能组织，支持离线搜索、状态筛选和样例复制。接口维护要求见 [AGENTS.md](AGENTS.md)。

WS 发布版本统一维护在根目录 [`VERSION`](VERSION)。运行时、编译器、SDK、HTML 手册和 VSCode 安装包都读取同一值；`make -s print-version` 可查询，升级与发布步骤见 [版本号维护说明](docs/versioning.md)。Lua 基线、编译核心版本、ABI 与数据格式继续使用各自的兼容性身份。

已加入使用自维护 WS 编译器核心的 **WS 语言 0.1**：`.ws` 源码由同一个 `ws` 的 `check` / `build` 检查并编译为 Lua 5.5，复用现有 module 运行环境。语言、类型、SDK、编译命令与后续设计见 [HTML 语言/API 手册](docs/language/index.html)，实现边界见 [WS 语言设计](docs/design/ws_language_design.md)，前期研究见 [Teal 与 ws 可行性评估](docs/design/teal_ws_feasibility.md)。

独立工具脚本可以直接运行，无需手动构建：

```sh
WS=$(make -s print-ws-path)
"$WS" run examples/scripts/hello.ws -- Alice
"$WS" gen --project examples/scripts
```

源码行首 `--ws:gen COMMAND ARGS` 由显式 `ws gen` 执行，例如 `--ws:gen ws run $WSFILE generated`。普通检查、构建、测试和运行都不会自动执行注释指令。`ws run` 保留调用cwd、接收 `arg` 并实时使用标准输入输出，不把脚本返回的table当作服务配置；服务仍使用 `ws runtime.ws`。独立脚本可用 `ws check --script` 或 VSCode `wsLanguage.profile=script` 检查。

## 构建与运行

本机构建需要 C17/POSIX 工具链、Make、Python 3.10+ 和 `patch`。数据库原生 module（`ws.mysql`/`ws.redis`）额外需要 MariaDB Connector/C 3.x 与 libvalkey 动态库及头文件，可用 `MARIADB_CONFIG`、`LIBVALKEY_PREFIX` 指定；这两个动态库不随 `ws` 静态链接。源码与测试归档已放入仓库，不在构建时下载源码，也不使用系统 Lua 或系统 liblua。双系统构建的 Linux builder 镜像首次准备可能联网拉取 Debian 基础镜像并安装系统工具；镜像准备完成后的源码构建禁用容器网络。

原生产物按实际目标 OS/CPU 分目录：常见为 `build/macos-arm64`、`build/linux-x86_64`、`build/linux-arm64`；`aarch64` 统一为 `arm64`，`amd64` 统一为 `x86_64`。文档中的 `build/<platform>` 表示对应目录。`make -s print-platform` 返回当前本机平台，`print-build-dir`、`print-ws-path` 返回本机构建目录和 `ws` 的绝对路径；它们不列出 `make all` 的所有目标。

| 命令 | 构建范围 |
|---|---|
| `make`、`make build` | 默认执行本机完整构建，等同 `native stubs docs vscode-extension`：一次生成 `ws`、独立库与具名扩展、SDK/声明、API/WS 语言 HTML 和两个 VSIX；支持增量构建与精确 `BUILD` 覆盖。 |
| `make native` | 只更新本机原生产物，保留快速开发入口。 |
| `make install` | 先构建本机运行时，再安装到默认 `~/.local` 前缀；提供 `~/.local/bin/ws` 全局命令，支持 `PREFIX` 与 `BUILD` 覆盖。 |
| `make all` | 编排 macOS 与 Linux 两系统构建；Linux 默认 `arm64`。 |
| `make macos` | 只构建 macOS，当前要求在 macOS 环境执行。 |
| `make linux` | 只在 Linux builder 容器中构建所选 Linux 架构。 |
| `make web-debug` | 显式重建 React 调试前端及嵌入 WS 的静态资源；需要事先安装 `modules/ws/http_debug/web` 的锁定依赖。普通 `make` 使用已提交的离线资源，不执行 npm。 |
| `make check-web-debug`、`make test-web-debug` | 校验前端源码与预构建资源哈希；后者另运行 Node 前端测试。 |
| `make test-http` | 验证 HTTP 解析、可选 MQ 适配器及 Web 调试后台的真实运行行为。 |

`all`、`macos`、`linux` 使用目标系统固定分目录，拒绝命令行或环境显式传入 `BUILD`；不能让两个系统共用一个输出目录。默认 `make`、`make build` 和 `make native` 的本机构建均支持精确 `BUILD` 覆盖，测试与清理的 `BUILD` 语义保持不变。

macOS 使用本机工具链及 Apple SDK；Linux 在 Debian bookworm 容器中执行 `make native`，使用 epoll 和 `.so`。这不是把 macOS 对象改名成 Linux 文件。Linux 主机没有 macOS builder 时 `make all`/`make macos` 明确失败，当前不实现远程 Mac 构建。容器引擎及其 VM/daemon 需由用户预先启动，脚本不自动启动或停止；异构架构还需要引擎具备对应执行/模拟能力，不会静默换成另一架构。

```sh
make all                            # macOS本机 + Linux arm64
make linux LINUX_ARCH=x86_64
make all LINUX_ARCH=all              # macOS + 两种Linux架构
make all CONTAINER_ENGINE=podman BUILD_JOBS=4
python3 tools/build_all.py --target all --linux-arch arm64 --engine auto --jobs 4 --plan
```

`--plan` 只输出计划，不探测或准备引擎、不拉镜像、不编译，不能当作构建或测试通过。`CONTAINER_ENGINE` 接受 `auto`、`podman`、`docker` 或绝对 CLI 路径；`auto` 优先寻找 Podman，再找 Docker。`BUILD_JOBS` 默认 4，范围 1..1024。`MACOS_CC/AR/CFLAGS/CPPFLAGS/LDFLAGS` 与 `LINUX_` 同名变量分别传给各目标，普通宿主 `CC/CFLAGS` 和递归 Make 环境不会混传到另一个系统。

Linux 构建按宿主 UID:GID、同一绝对工作区挂载并使用 `--network none`；输出通过 ELF/Mach-O 格式、CPU 和平台标记校验。一个目标失败时整体非零，不把已有另一目标当作完整成功。容器镜像和引擎缓存属于用户环境，不纳入 `make clean`。CI 的两系统本机验证及单 Mac 编排验收边界见 [CI 构建说明](.github/README.md)。

对本机目标，显式 `BUILD` 是精确覆盖，不再追加平台名。查询时传入同一覆盖，例如：

```sh
make native BUILD=build/custom-native -j4
WS=$(make -s print-ws-path BUILD=build/custom-native)
"$WS" --version
```

Make 将所选绝对目录通过内部变量 `WS_BUILD_DIR` 传给 Python 工具和测试；直接调用工具时也可显式传入对应 `--build`/`--binary`。构建目录以 `.build-platform.json` 记录真实本机身份，另一 OS/CPU 或未标记的旧原生对象不会被静默复用，应选择新目录或清理原目录。此检查只允许项目 `build/` 树内的原生产物。

`build/examples` 仍共用，里面是可移植 WS/Lua 文本构建代；不要往其中放原生库、可执行文件、VSIX 或原生发布包。

```sh
WS=$(make -s print-ws-path)
make -j4
"$WS" --version
make examples
make test-examples
make demo
make test
make sanitize
make test-upstream
make docs
make check-docs
make stubs
make check-stubs
make language-sdk
make test-compiler
make vscode-extension
```

`make test` 需要 Node.js 18+。首次运行前，执行 `npm --prefix modules/ws/http_debug/web ci --no-audit --no-fund` 安装锁定的 React 页面交互测试依赖；普通构建不会隐式安装依赖或联网。编辑器调试插件测试可用 `TEST_IDE=0` 跳过，本机 socket 监控测试可用 `TEST_MONITOR=0` 跳过。

每个系统的 `native` 构建生成唯一业务可执行入口 `build/<platform>/bin/ws`、独立 I/O 库 `build/<platform>/lib/libwsio.dylib`（macOS）或 `libwsio.so`（Linux），并构建 `build/<platform>/modules/c/`（包含 `ws.mysql`、`ws.redis` 原生动态库）与 `build/<platform>/modules/ws/` 中的具名扩展。`lualib/**/library.json` 登记的C类库仍静态链接、WS/Lua类库嵌入可执行文件，`.wd` 自动合并到SDK。Lua 已静态链接进 `ws`；部署保留 `bin/ws` 与 `lib/libwsio.*` 的相对位置，另带所需具名module动态库/构建代、业务WS源码/声明/资源和配置，无需另带 `lua`。服务启动加载 I/O 库；`check/build/--version` 不加载该库。

构建与测试会按需生成内部解释器 `build/<platform>/tools/lua`，供编译器自举、热更新模型与上游测试使用，不属于业务发布文件。

demo 会输出 `DEMO_OK` 和 `ROOM_CONTINUATION_OK`。它创建 config、room#1、room#17、demo 四个独立 VM：旧请求等待时另一个处理器继续执行，配置发布后最新读取看到新版，先前快照保持旧版，精确路由与轮询分别生效。

`make sanitize` 在所选 `BUILD` 的 `sanitize/` 中单独重建全部 Lua 源码及框架，默认是 `build/<platform>/sanitize/`，以 AddressSanitizer、UndefinedBehaviorSanitizer 和 Lua C API 检查运行同一套测试。

清理命令的范围如下：

| 命令 | 清理范围 |
|---|---|
| `make clean` | 未显式设置 `BUILD` 时，清理整个项目的标准生成物，包含旧布局和所有平台。 |
| `make clean BUILD=build/custom-native` | 只清理这个精确目录，不追加平台名；路径必须位于项目 `build/` 树内。环境中显式设置 `BUILD` 也采用此规则。 |
| `make clean-current` | 只清理当前选中的 `BUILD`，默认是本机平台目录。 |
| `make clean-all` | 无论是否设置 `BUILD`，都清理整个项目的标准生成物。 |

全项目清理包括完整的根 `build/`（旧目录、所有平台、sanitizer、共享 `build/examples`、其中的报告和发布包），以及各 `clib/<library>/build`、`clib/<library>/build-*` 独立构建目录。还清理仓库内具有匹配正规 `.ws-build-root` 标记的 `.ws-build`、`.ws-test`、`.ws-gen`、`.ws-run` 缓存；没有匹配标记的同名目录保留。Python `__pycache__` 只删除直接包含的 `.pyc` 文件，目录为空时才删除，未知文件或子目录保留。

默认重启构建缓存 `project_root/.ws-restart/<definition>` 仅在其中的正规 `.ws-build-root` 精确匹配原项目时清理；未知内容和符号链接保留。自定义重启构建目录不会被额外扫描删除。

`language/sdk`、`stubs`、HTML 文档和全部源码保留，包括生成器写出的业务 `.ws` 源文件。清理不是 `git clean`，不按忽略规则删除所有未跟踪文件，也不猜测任意 `--out`、`--report-dir` 或临时文件的位置。不会跟随符号链接删除其目标；真实删除错误返回非零，不静默忽略。删除不是跨目录事务，之前已经成功删除的生成物不会自动恢复。

执行器读取配置后运行到任务、定时等待、MQ 和网络资源全部结束再退出；失败返回非零。默认不限制累计调度轮次；只有显式指定 `--max-steps N`（正整数）才限制整个 Runtime 的调度轮次（含空闲等待轮次），不能抢占正在执行的 Lua 长循环或阻塞 C 调用。活动 socket 会保持事件循环运行。

## 安装运行时

在仓库根目录执行：

```sh
make install
ws --version
```

`make install` 先执行本机 `native` 构建，将 `ws`、独立运行库及 C/WS 具名 module 复制到 `~/.local/share/ws`，在 `~/.local/bin/ws` 提供命令入口。编译器和框架 SDK 已嵌入 `ws`；安装只部署运行时，不复制外置 SDK、stubs、HTML 手册或 VSIX。默认 `make`/`make build` 仍生成完整开发产物，不执行安装。

安装后的版本入口只使用 `releases/<VERSION>`，不在版本名中追加平台或哈希：

```text
~/.local/bin/ws -> ../share/ws/launcher
~/.local/share/ws/
  .ws-install-root.json
  launcher
  current -> releases/<VERSION>
  releases/<VERSION> -> ../.builds/<digest>
  .builds/<digest>/
    .install-manifest.json
    bin/ws
    lib/libwsio.dylib 或 libwsio.so
    modules/c/...
    modules/ws/...
```

使用时只需关注版本入口和 `current`。内部 `.builds/<digest>` 保存按内容摘要区分的不可变快照、独立副本和相对布局，不链接回源码仓库或 `build`；平台和内容身份保留在清单中。入口先确定 `current` 对应的物理快照绝对路径，再启动其中的 `bin/ws`，保留命令参数、工作目录及进程信号；运行时据此定位同一快照中的配套库和系统 module。默认安装目录独立于项目构建目录，之后 `make clean` 不影响该安装。

`PREFIX` 默认 `$(HOME)/.local`，可以选择其它前缀；`BUILD` 仍是本机精确构建目录：

```sh
make install PREFIX="$HOME/tools/ws" BUILD=build/custom-native
"$HOME/tools/ws/bin/ws" --version
```

若 `PREFIX/bin` 不在 `PATH`，将它加入当前 shell 的环境，例如默认前缀使用 `export PATH="$HOME/.local/bin:$PATH"`。安装器会提示所需路径，不修改 shell 配置文件；VSCode 调用 `ws` 时也需要继承含该目录的 `PATH`。

再次执行 `make install` 会校验当前源码版本与构建产物，准备完整快照后原子更新 `releases/<VERSION>` 并切换 `current`。同版本重装也可更新到新内容，旧快照继续保留，既有进程使用的文件不被覆盖。兼容此前受管理的长目录名安装时保留旧目录，不自动删除。安装器只更新自己登记管理的入口和链接，遇到未知内容或不安全链接时拒绝覆盖。安装动作不重启已有业务进程，也不执行运行中代码热更新。

## WS 语言开发

```sh
WS=$(make -s print-ws-path)
"$WS" check --project examples/ws_language/modules
# 可选：提前检查/构建；直接运行不需要此步
python3 tools/build_examples.py --only ws_language
"$WS" examples/ws_language/runtime.ws
```

全部示例作者态均为`.ws`（目录元数据`package.wd`及YAML/INI/Python保留各自格式），说明见[examples/README.md](examples/README.md)。`make examples`统一生成10组生产代和2组独立测试代，`make demo`与运行测试依赖该构建；`python3 tests/test_examples.py`验证真实运行与测试隔离。运行/测试配置可用`runtime.ws`/`ws.tests.ws`，由可信控制面单文件编译，业务模块从WS源码透明检查并准备缓存。未指定测试配置时优先当前目录`ws.tests.ws`再回退兼容`ws.test.lua`；都不存在时自动发现源码测试；清单未指定runtime时，同目录优先`runtime.ws`再回退`runtime.lua`，显式字段优先。测试清单的`source_root`可覆盖到`build/examples/<name>-test/current`；`entry_script`和测试`file`可使用原`.ws`身份，运行时通过真实映射定位Lua，不做纯后缀改名。

完整示例输出 `WS_LANGUAGE_RPC_OK … 42`，包含泛型、多返回值、`<close>` 和多 VM RPC。`.ws` 与现有源码一样用 `package.wd` 声明 module/public 归属；编译器提前拒绝跨 module 私有导入、生产测试引用和可静态发现的类型错误。产物在输出目录的独立 generation 中，完整构建成功后才原子切换 `current`；普通运行配置的 `source_root` 指向WS源码目录；显式current路径仅保留兼容工具用途。

运行时源码缓存默认位于macOS `~/Library/Caches/ws`、Linux `${XDG_CACHE_HOME:-~/.cache}/ws`；
优先级为 `--cache-dir DIR` > 启动配置 `cache.directory` > `WS_CACHE_DIR` > 系统默认。
缓存目录与WS项目目录必须分开，源码目录可以只读。代码版本固定源码/编译器/SDK/VM身份，校验完整性后复用；
源码错误不会静默使用旧缓存。启动默认有界整理（30天、1GiB代码内容估算配额、128扫描/16删除/25ms软预算），
管理实例可 `require("ws.admin").cache_prune({clear=true})` 显式后台清理，当前或其它进程使用中的版本跳过。
`cache_status()` 查询位置与本Runtime清理状态；这些操作仅管理权限可用，不执行自定义业务源码。

实现文件使用 `.ws`，接口/类型声明使用 `.wd`（WS Declaration）。框架 SDK 的 `.wd` 自动生成，普通业务不必为已有 `.ws` 实现重复写声明。`.wd` 不生成执行代码；C 库仍需实际绑定和框架注册/装载，单独声明不能让任意 C 库直接运行。旧声明后缀 `.d.ws` 会提示改用 `.wd`。

`make vscode-extension` 同时生成 `build/<platform>/extensions/ws-language-<VERSION>.vsix` 和 `ws-lua-debug-<VERSION>.vsix`，其中 `<VERSION>` 由根目录 `VERSION` 决定，可用 `make -s print-version` 查询。安装 WS Language 后设置 `wsLanguage.compilerPath` 为 `ws` 路径，可使用保存检查、构建、SDK 补全/悬停/声明跳转。统一WS Language VSIX已包含type=`ws`的launch/attach：WS行断点、单步、原始捕获源码及有界只读变量。launch拥有其启动的子进程，外部attach只连接/分离；旧Lua调试插件仍为可选兼容。不承诺完整列/表达式映射或evaluate。仓库已有F5的WS launch配置。

没有初始化表达式的基础类型变量使用默认值：`integer=0`、`number=0.0`、`boolean=false`、`string=""`；复杂类型保持 `nil`。规则只用于 `.ws` 中整条没有右侧表达式的 local/global 声明，不自动填充 record 字段，也不改写显式 `nil`、参数、返回值或缺失索引；`.wd` 仍是纯声明。基础类型别名同样支持默认值。执行无右侧表达式的业务 global 声明会初始化或重置该全局；仅为外部全局提供类型时使用声明文件。

首版保留 Teal 的 nil 赋值兼容性，尚无严格非空、强类型跨 module RPC、深只读或完整 LSP。共享数据权限和对象生命周期等规则继续在运行时检查。编译链接切换也不等于正在运行的 VM 已完成代码热更新；完整热更新仍按后续阶段推进。

WS日志上下文现可使用原WS相对文件/行，Lua兼容位置保持原样；性能采集图表仍使用生成代码位置，尚未宣称全部WS映射。

文档与 SDK 维护命令为 `make stubs language-sdk docs`，一致性检查为 `make check-stubs check-docs`。`make test-compiler` 检查前端、SDK、文档样例和真实构建发布；`make test` 和 `make sanitize` 均包含这组测试。

## 当前能力

| 部分 | 已落地行为 |
| --- | --- |
| Lua 基线 | 官方 5.5.1 干净源码、归档/文件哈希锁、四项上游修复、独立锁定的 WS 本地 OOM 修复、有序补丁、生成构建指纹 |
| WS 语言 | WS 自维护核心的 `.ws` → Lua 5.5；类型/导入/环境检查、129 项 SDK API、原子构建、VSCode 语言扩展与离线 HTML 手册 |
| module | 每实例独立 Lua state；单例、多例、自动/指定正整数编号；精确名称与组名分开 |
| 加载 | 最近 `package.wd` 完整覆盖/继承；真实路径归属；公共源码；缓存前检查；生产禁止`*.test.ws`/`*.test.lua`、旧`*_test.ws`/`*_test.lua`、生成工具与`ws.test`；隐藏原版装载入口 |
| 源码捕获 | 启动时两次扫描整个源码根并比较；运行期间从捕获内容加载；显式重启从可信来源准备新代码，切换后建立新捕获 |
| 调度与通信 | 单 worker、协作 coroutine、实例 MQ、异步 call/自动 reply、send、sleep、超时、同实例 self-call |
| 组路由 | round_robin、least_traffic、least_load；精确目标不可用时不转投其他实例 |
| 主动消费 | 定义级组 MQ、消费者 credits、暂停/恢复；精确实例 MQ 单独归属，使用本实例 consumer 处理 |
| 框架扩展 | `modules/c/` 与 `modules/ws/` 分开维护；`module.load` 按需加载并等待初始化；C 动态库使用 WS SDK v1，每实例独立状态，元数据导出 `.wd` 与类型化 RPC 代理 |
| 静态类库 | `lualib/**/library.json` 显式登记C/WS/Lua实现，编译进单一`ws`，当前VM直接`require`；声明自动进入SDK和VSIX，按VM缓存和按profile装载 |
| WCP | `ws.wcp` 在当前VM中提供可靠UDP消息、多link及显式重连，使用 `ws.bytebuf`；可丢策略仅单包，示例见 `examples/wcp` |
| HTTP | `ws.http` 在当前 VM 内提供 HTTP/1.1 服务与函数 handler；`ws.http_server` 是可选的具名 MQ 适配器，需要跨 module 路由时再加载 |
| 管理后台 | `ws.telnet_debug` 提供 Telnet；`ws.http_debug` 直接使用 `ws.http` 提供离线 React 后台。两者支持 module/log 管理及指定 VM 的 WS 代码执行，资源统计默认关闭 |
| 网络与缓冲 | macOS kqueue / Linux epoll、TCP/UDP server/client、协程等待；池化 ByteBuf、切片/拼接/MQ 零拷贝、COW 与内存/发送预算 |
| 共享数据 | 单发布者、原生不可变树、最新读取/固定快照、嵌套只读、版本 CAS、容量与租约回收 |
| 配置文件 | YAML/INI、默认对象绑定、点路径和全局分段；原子更新对象、缓存与 shared，支持重载和定时监控 |
| 日志 | 具名四级、上下文、有界对象渲染、终端/滚动文件；按位置限流及摘要、临时屏蔽、运行开关、分层配置与文件重载 |
| 生命周期 | 启动、排空停止、运行中异步重启；保留实例编号与原启动参数；单例失败退避重建；共享数据保留，实例世代变化 |
| 业务测试 | `ws test`、`ws.test`、私有 owner 单测、真实 RPC fixture、进程隔离、硬超时、断言/清理与基础泄漏检查 |
| 性能与报告 | `ws bench`、可选离线 HTML/JSON、Lua 指令火焰图、函数耗时散点、运行 trace；报告与采集默认关闭 |
| 在线诊断 | 本机0600控制socket，`ws monitor` 限时采集与资源阈值 |
| 编辑器与调试 | 独立EmmyLua/LuaLS声明；统一WS Language VSIX、launch/attach和多个ws独立会话，WS/Lua行断点、单步、只读变量和不可变原始源码 |
| 异常边界 | 初始化/任务/关闭/OOM可恢复边界，有界上下文诊断；原生致命信号保留诊断后退出，交外部重启 |
| 热更新模型 | 独立实验模型验证稳定引用、旧依赖、Cell 身份、多代迁移与实际 GC；见下文限制 |

原生共享树只保存普通数据，不含任何 VM 的 table、字符串对象、闭包或指针。各 VM 的句柄不会全量复制数据；字符串转成普通 Lua string 时仍有本地存储成本。树按发布整份构建，字段索引采用排序键二分查找。被快照持有的旧版本继续计入预算，最后引用实际释放后才返还容量。

## 独立 C 能力库

[clib/wsio](clib/wsio/README.md) 独立维护池化 ByteBuf、TCP/UDP 和 kqueue/epoll reactor；纯 C 核心不依赖 Lua、VM 或 WS 调度器。WS 仅保留协程、Lua userdata、MQ 和生命周期适配，业务继续使用 `ws.net` / `ws.bytebuf`。所有 Runtime 使用进程中同一个 provider 的函数表，每个 Runtime 保留自己的共享缓冲池；跨 module 的切片、拼接、异步发送和 MQ 仍共享底层块，写入采用 COW。

```sh
make -C clib/wsio           # 仅构建独立 .so / .dylib
make -C clib/wsio static    # 可选 .a，供其他 C 宿主使用
make -C clib/wsio test      # 独立核心测试
make framework-extensions  # 发布已经构建好的库及配套 SDK
make test-framework-extensions
```

`build/<platform>/extensions/native/wsio/` 包含动态库、公开 C 头文件、`.wd`、API 数据及记录哈希/平台/架构的 `manifest.json`。该目录是独立库开发包；实际运行仍将库部署在 `bin/ws` 旁的 `lib/`。编译器、SDK 与 VSIX 使用同一可信目录声明，VSIX只包含声明和索引。发布工具读取二进制头和文件哈希，不执行库；服务启动时再校验描述符、精确版本、Host ABI、能力表大小、结构布局与全部函数指针。

新能力可通过公开的 `ws_extension_entry_v1` 描述符和版本化 C 能力表扩展，显式依赖须先加载。当前提供 `wsio.core` ABI 1、provider `wsio` 1.0.0；`ws.net` / `ws.bytebuf` 使用已编译的 `wsio-v1` 适配器。通用第三方 WS API 工厂和调度器插件尚未实现，新增 `.wd` 或 manifest 不会凭空注册运行时绑定。能力库与有MQ身份的C module、VM内静态类库分别管理。

接受的库驻留至进程退出，不提供原生热卸载；更新库需重启进程，以保障存活的 ByteBuf、MQ pin、网络请求及回收回调有效。库缺失或 ABI 不匹配会明确报错，无静态回退。WS 代码热更新的后续设计继续独立推进。

## C / WS 框架扩展

框架提供的扩展分开存放，C 扩展构建为动态库，WS 扩展构建为普通业务产物：

```text
modules/c/counter/module.c          → build/<platform>/modules/c/counter/module.dylib（macOS）或 module.so（Linux）
modules/ws/counter/main.ws          → build/<platform>/modules/ws/counter/current/
```

其他 module 通过 `ws.module` 按需加载。返回前已完成初始化；单例重复加载不重复初始化，多例可自动或指定编号。以下为 Lua 兼容片段，严格 WS 写法见完整示例。

真实系统catalog还接受`module.load("telnet_debug")`、`module.load("http_debug")`、`module.load("http_server")`短名，先归一为对应`ws.`全名再继续可信来源/模式检查，返回canonical实例名。别名与全名共享定义；普通业务仍用`c.`/`ws.`前缀，未知短名报`INVALID_EXTENSION_NAME`。实际加载失败（包括pcall捕获和READY等待TIMEOUT）会记录`ws.module` ERROR，含安全操作/目标/错误码及调用上下文，不输出原参数、原始错误或源码；不改变原异常和超时副作用语义。

```lua
local module = require "ws.module"
return {init = function()
   local counter = module.load("c.counter", {args={initial=10}})
   print(module.call(counter, "lua", "add", 2))
   local ws_counter = module.load("ws.counter", {instance_mode="multiple", id=7})
   print(module.call(ws_counter, "lua", "get"))
end}
```

C 扩展使用 [WS C SDK](src/native/ws_native.h)，不包含 Lua 头文件、不链接另一份 Lua。每个实例仍由独立 VM 与框架 Task 调度，享有现有 MQ、名称路由和生命周期；可等待的宿主调用通过 continuation 接回调度器，取消时释放 C context。动态库由框架保留至所有 VM 关闭，首版更新 C 二进制需重启进程。

`ws native export LIBRARY --out NEW_DIR` 从显式注册的接口元数据生成 `interface.wd`、`client.ws`、`schema.json` 和公共 `package.wd`。类型化代理先校验契约 ID，再通过 `module.call` 调用，并验证实际参数和结果；普通 `check/build` 不装载动态库。导出目录不可变，更新接口请使用新目录。

完整运行示例见 [examples/native_module](examples/native_module/README.md)，实现边界见 [原生模块设计](docs/design/ws_native_module_design.md)。可信配置也可使用 `native_library` 定义 C module，和 `entry_script` 二选一；`module_paths.c/ws` 可覆盖扩展目录。

需要在当前VM直接调用的外部类库，放到 `lualib/<package>/` 并提供 `library.json`。
标准 `luaopen_*` C binding 使用当前内核头文件；WS包装层在构建时检查后嵌入。
例如 `local codec = require("example.native")`，随后直接调用 `codec.add(20, 22)`。

每个VM分别初始化并缓存导出；没有MQ身份。默认允许server/test/run/gen，配置求值
需显式登记config。`make` 自动合并 `.wd`，`make vscode-extension` 自动打包声明。
接入说明见 [lualib/README.md](lualib/README.md)，完整示例见
[examples/lualib](examples/lualib/README.md)。


业务 module VM 开放 Lua 标准库，包括 `io/os/package/debug/load/loadfile/dofile/string.dump`。全局 `require` 保留 Lua 原生缓存和搜索器，原生搜索未命中时才进入 WS 加载器；可自行修改 `package.path/cpath/searchers`、使用 preload 或装载 Lua/C 库。原生路径由调用方负责，不经过 WS 编译、来源捕获或测试隔离，也不自动适配框架调度与预算。WS 静态导入和 WS 回退路径继续执行各自的归属与类型检查；独立 run/gen 和启动配置使用各自的 profile。

运行中的服务默认还可通过 **SIGUSR1** 临时开启调试，无需启动时加载 debug module。信号到达后，在调度器安全边界检查**进程启动时的工作目录**中的 `debug.conf`；缺文件默认选择 `telnet_debug`。例如：

```ini
[debug]
module=http_debug
[http_debug]
host=127.0.0.1
port=32324
```

```sh
ws runtime.ws &
service_pid=$!
kill -USR1 "$service_pid"
# 可选：ws --debug-signal USR2 runtime.ws，随后使用 kill -USR2 PID
# 禁用：ws --no-signal-debug runtime.ws
```

只接受 `telnet_debug` / `http_debug`（或对应 `ws.` 全名），重复触发不会重复初始化 READY 实例；停止后可再次触发。文件为最多64KiB的INI，存在但无效时记录安全错误并保持业务运行，不静默回退。模块参数仍按已接受全局段合并；配置文件不是Lua脚本。信号处理器只置标记，不执行Lua或读文件；不强抢不yield的Lua长循环或阻塞C调用，不自动开启统计。关闭入口后信号遵循原处置，默认可能终止进程，不能向禁用入口或旧二进制试探性发送信号。详见 [信号调试 API](docs/api/index.html#signal-debug-startup)。

`ws.telnet_debug`是按需启动的内置系统管理module，默认监听`127.0.0.1:32323`。无需配置文件即可启动：

```sh
WS=$(make -s print-ws-path)
"$WS" --mod telnet_debug
# 另一终端连接：telnet 127.0.0.1 32323
# 随应用启动："$WS" --mod telnet_debug examples/demo/runtime.ws
```

也可在应用启动任务内调用
`module.load("ws.telnet_debug", {args={host="127.0.0.1",port=2323}})`。
真实内置来源自动拥有 `ws.admin`，不需要再设置 `admin_modules`；该配置保留给
自定义管理 module，业务代码不能仅凭同名取得内置权限。
`--mod` 可重复传入，接受系统 catalog 中的 `telnet_debug`、`http_debug`、`http_server` 及对应 `ws.*` 全名；不会将任意业务 module 授予管理权限。
Telnet 和 Web Debug 的别名与重复项复用各自单例，只初始化一次。部署需保留二进制旁
`../modules/ws/telnet_debug/current` 的完整构建代；内置 WS 源码未嵌入二进制，
业务 `module_paths.ws` 不会替换该系统来源。
监听成功会写入日志名 `telnet_debug` 的 INFO 记录，包含实际绑定地址和端口；端口为 0 时
记录系统分配值。该记录遵守现有日志等级、过滤和路由，绑定失败不写成功记录。
`list`、`status` 查看实例，`load/stop/restart` 管理生命周期，`log` 管理日志。
`exec INSTANCE -- WS_SOURCE` 在指定 VM 中直接执行 WS；`exec INSTANCE` 可收集多行，
以 `.end` 执行、`.abort` 放弃，无需预先创建脚本文件或配置脚本目录。
统计默认关闭；`stats on` 后才能查看附加内存指标与区间 CPU，`stats off` 结束统计。
完整示例见 [examples/telnet_debug](examples/telnet_debug/README.md)，配置和命令见
[终端说明](modules/ws/telnet_debug/README.md)。

## HTTP 与 Web 调试后台

HTTP 分成当前 VM 内的基础组件与可选的跨 module 适配器：

| 层次 | 用途与调用边界 |
|---|---|
| `ws.http` | 通过 `require("ws.http")` 在当前 VM 中使用 HTTP/1.1 服务，handler 直接作为函数调用；负责解析、连接、超时和响应，不创建具名 module 或经过 MQ。 |
| `ws.http_server` | 按需加载的独立具名 module，复用 `ws.http`，将声明的路由通过 `module.call_timeout` 转到目标实例。用于需要 HTTP 与业务 VM 分离的应用，不自动取得 `ws.admin`。 |
| `ws.http_debug` | 按需启动的系统管理 module，在自己的 VM 中直接使用 `ws.http` 处理管理请求，提供 React 控制台；不额外创建 HTTP transport module。 |

启动默认 Web 后台：

```sh
WS=$(make -s print-ws-path)
"$WS" --mod http_debug
# 浏览器打开 http://127.0.0.1:32324
# 随应用启动："$WS" --mod http_debug examples/demo/runtime.ws
```

也可在启动任务中通过 `module.load("ws.http_debug", {args={host="127.0.0.1",port=8081}})` 指定监听参数。 `module.load("http_debug")`是同一可信系统单例的短别名，返回`ws.http_debug`；框架默认端口为`32324`，此处显式`8081`与基础HTTP默认`8080`分别设置。真实内置来源自动取得 `ws.admin`，无需重复配置 `admin_modules`。监听成功记录日志名 `http_debug` 的 INFO 日志，包含实际地址、端口和 URL；端口设为 0 时记录实际分配值。

Telnet 和 HTTP Debug 启动时分别自动读取全局 `telnet_debug`、`http_debug` section，按 **默认值 < load args < section** 合并并校验，缺段沿用前两层。可用运行配置的 `conf_files` 或 CLI `--conf FILE` 先预载；普通业务成功 `conf.load/open/reload` 也能提供这些段。读取使用进程缓存，不读磁盘、不走 MQ、不等待未来配置。配置重载后，已运行的后台保持当前监听和凭证；重启才按原 args 与最新 section 重新合并。

页面提供实例搜索、状态与 MQ 查看、生命周期控制、默认关闭的 CPU / 内存统计及有界历史曲线、日志等级/输出/滚动/临时屏蔽/配置管理、指定业务 VM 的多行 WS 执行和诊断 JSON 导出。 Module总览右侧第4张“CPU / 内存采集”卡和列表上方都提供“开启采集/停止采集”，控制当前进程全部module；CPU需至少两个有效样本。错误显示持久弹窗，保留操作/目标/错误码等详情，直到点击关闭按钮或Escape；轮询和成功操作不会清除，可复制详情。队列最多32项、重复轮询错误合并，不自动重试POST。启动仅适用于无待处理重启的已关闭或失败单例；现有实例可以直接重启，保留名称、编号及原启动参数。后台自身的生命周期操作在页面中禁用。

重启请求接纳后在后台准备代码，旧 READY VM 在准备期间继续服务；`restart_pending` 表示准备、切换或新 VM 初始化尚未结束。重复重启被拒绝，停止可取消尚未提交的准备。准备错误通过独立的 `restart_error` 展示，保留旧 VM 与 incarnation；提交后重新初始化，旧状态与协程不保留。可信运行配置可按定义通过 `restart_sources` 指定 `project_root` / `build_root` 自动检查编译 WS；未配置时加载最新已发布构建代。页面不接收源码路径，最终 READY/FAILED 需继续查询状态。

Module 可导出 `shutdown(reason)`（`stop` / `restart`）处理退出清理，并用定义/首次加载的 `shutdown_export`、`shutdown_timeout_ms` 调整名称与预算（默认 5000ms）。重启先等待旧回调，再完整关闭旧 VM 和原生资源，最后执行新实例 `init`。回调错误或超时会写 `ws.module` 错误日志，强制旧关后继续启动；`shutdown_error` 独立保留关闭诊断，新实例 READY 不清除它。回调可等待协程，结束后剩余旧任务会取消；没有回调的普通停止保持已有排空行为。

HTTP后台实际请求/执行/日志操作或观测到的生命周期失败写`http_debug` ERROR结构化日志，含安全method/route/phase/code/target/世代及status/uncertain，不写原始错误、凭证、源码、args或业务输出；生命周期观察去重有界，日志失败不改变原响应或脚本结果。纯浏览器失败仅console.error安全metadata，不能据此保证服务端日志。

默认仅监听本机，不要求 token；非 loopback 监听必须配置至少 16 字节 token，使用额外访问域名时显式设置 `allowed_hosts`。页面与 API 同源，令牌仅保存在当前页面内存中。执行直接影响目标 VM，错误和超时不会回滚已发生的修改；页面不会自动重试 POST 操作。

热更新页面只展示真实能力状态并预留接口；当前没有保留状态与旧协程的完整代码热更新引擎。Web 尚未接入函数级在线采集，可继续使用已有 `ws monitor`。离线 React 资源随 WS module 构建代发布，运行时无需 Node.js 或 CDN。前端修改后显式执行：

```sh
npm --prefix modules/ws/http_debug/web ci --no-audit --no-fund
make web-debug
make check-web-debug test-web-debug
make native
```

普通 `make` / `make native` 只验证已提交预构建资源与源码的哈希并编译打包；不会安装 npm 依赖或重新构建 React。完整选项、API 和边界见 [Web Debug 说明](modules/ws/http_debug/README.md) 与 [API 手册](docs/api/index.html)。

## 网络与 ByteBuf

网络 API 为 `ws.net`，缓冲 API 为 `ws.bytebuf`。`accept/connect/read/write/recvfrom/sendto` 等操作等待时挂起当前框架任务；同一 worker 继续处理其他任务。socket 只属于创建它的 module，ByteBuf 可以通过 `module.call/send` 在同进程的 VM 间共享不可变快照。

切片、拼接、MQ 传递和网络发送共享底层存储；字符串转换、内核 I/O 和共享源后续修改的 COW 仍可能复制。原生池、VM 保留内存、视图/pin、socket 与待发送字节均有硬上限。接收、切片、拼接和 MQ 导入缓冲只读，需要修改时先 `copy()`。

```sh
WS=$(make -s print-ws-path)
python3 tools/build_examples.py --only network
"$WS" examples/network/runtime.ws
```

完整例子见 [examples/network](examples/network/README.md)，资源与生命周期方案见 [NIO 设计](docs/design/ws_nio_design.md)，参数和默认值见 [API 手册](docs/api/index.html)。本地已验证 macOS kqueue；Linux epoll 由新增的双平台 CI 覆盖，当前工作环境尚未执行 Linux 测试。

## 应用目录与配置

完整示例见 [examples/demo/runtime.ws](examples/demo/runtime.ws)。`source_root` 相对配置文件目录解释；普通服务直接从WS源码根自动准备内部缓存，不要求预构建。`entry_script` 使用原 `.ws` 身份，通过真实 map 定位生成实现。`ws check/build` 可用于提前验证，运行不依赖其输出。

```text
app/
  runtime.ws
  modules/
    config/package.wd     return { module = "config" }
    config/main.ws
    room/package.wd       return { module = "room" }
    room/main.ws
    common/package.wd     return { public = true }
    common/math.ws
```

```ws
-- app/runtime.ws：可信控制面配置，与业务VM分开编译/执行
return {
    source_root = "modules",
    call_timeout_ms = 5000,
    max_instances = 256,
    modules = {
        config = {
            instance_mode = "singleton",
            entry_script = "config/main.ws",
            auto_restart = true,
            restart = { min_delay_ms = 20, max_delay_ms = 1000, max_attempts = 5 },
        },
        room = {
            instance_mode = "multiple",
            entry_script = "room/main.ws",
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

`package.wd` 是受限字面量声明，不执行 Lua 代码。首轮解析支持字符串 module 或 `public=true` 二选一、普通单/双引号及行注释；转义字符串和长注释尚未支持。子目录声明完整覆盖父声明，无归属拒绝加载。公共代码不能继承调用方身份来导入其私有文件。

## 业务 API速查（Lua兼容片段）

以下零散片段保留Lua兼容写法，未逐条独立严格WS类型检查；它们不是可直接执行的完整入口。副作用调用放在init/消息处理任务中；可构建运行的WS版本见[全部示例](examples/README.md)。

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
module.restart("room#17")                 -- 接纳异步重启；保留编号/原参数，随后查询 pending 与状态
module.fail("reason")                     -- 按单例监督策略处理
module.stats()                            -- 消息/RPC数量、实例数和未释放 Call 数
```

RPC 参数/结果采用受限数据编码，保留中间及末尾 nil、整数/浮点和二进制字符串。跨 VM 仅允许 ByteBuf 作为 userdata 例外，经原生快照共享；拒绝函数、协程、其他 userdata、元表及循环；同 VM 的普通函数调用不经过编码，spawn_child 也保留本地对象身份。等待操作只能在框架任务中执行，并在投递前检查当前是否允许 yield。普通用户 coroutine 可用于局部计算；框架任务的 coroutine 不允许业务直接 resume/close。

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

`ws.conf` 同时支持 YAML 和 INI，按扩展名自动选择：`.yaml/.yml` 不区分大小写，其余文件名使用 INI。YAML 适合嵌套对象和数组，INI 适合简单键值。两者都是纯数据，不执行 Lua；相对路径以可信`runtime.ws`（兼容`runtime.lua`）所在目录为准。配置每次 reload 都从当前磁盘读取，可以发现编辑器原子替换后的文件。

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

其他 module 在任务中用 `shared.open("app_config"):get("server","port")` 直接读最新值，不通过 `module.call`，也不复制整棵配置。旧 SharedSnapshot/SharedView 保持原版本。命名分段在共享数据中使用调用时传入的分段名作为键。可运行示例见 [examples/config/runtime.ws](examples/config/runtime.ws)。

`cfg:reload()` 返回 `changed,version`，失败返回 `nil,error`。只有完整读盘、解析、类型转换、全局缓存准备及 shared CAS 发布成功后，才同步提交所有绑定对象、本地快照、全局分段与共享版本；这些检查失败保留上一份成功配置。对象的根与可复用嵌套 table 保持身份。每次重载从首次 `conf.load` 开始时的默认值构造结果，因此删除文件中的字段会恢复原默认值；重新调用 `conf.load` 则使用对象当前值作为新的默认值。字节未变不产生新版本，`cfg:reload(true)` 可强制重新解析环境并发布。外层管理脚本仍可能在整笔提交后被执行预算中断，不能根据脚本报错推断配置未更新。

所有业务 `conf.load/open` 和成功提交的 `reload` 都将文件分段保留在进程缓存中。其他 module 可用自己的默认值直接读取，无需 MQ 或再次读文件：

```ws
local conf = require("ws.conf")
return {init=function()
    local options: {string:any} = {port=2323, max_clients=4}
    local ok, err, version = conf.load_section("telnet_debug", options)
    assert(ok, err)
    print(options.port, version)
end}
```

段名不区分大小写；同名段选择最近成功接受的整个段，缺省字段沿用读取者默认值。源文件的新版本删除段后回退到其他文件保留的段；关闭句柄或停止发布 module 不删除缓存。读取结果是当前 VM 的快照，重新调用才读取新配置。`conf.parse` 不发布缓存。

`runtime.ws` 的 `conf_files={"app.ini","local.yaml"}` 或可重复的 `--conf FILE` 可在任何 module 启动前预载。先读取 `conf_files`，再按 CLI 顺序读取；相对路径以运行配置目录为准，无配置文件时使用 cwd：

```sh
WS=$(make -s print-ws-path)
"$WS" --conf app.ini --mod telnet_debug
```

Telnet 每次启动/重启按 **默认值 < 原 load args < 全局 telnet_debug 段** 合并并校验。重载配置不会切换当前监听和 token，下一次重启才应用；`help` 列出用途与语法，`help COMMAND` 查看详细参数和示例。

`cfg:status()` 查看状态，`cfg:unwatch()` 停止监控，`cfg:close()` 关闭本地句柄；传入对象及已发布 shared 保留最后成功值。默认每秒轮询一次，一个文件使用一个 module 子任务，不创建 OS 线程。显式设置 `--max-steps` 时，监控也受该预算约束；停止监控或 module 排空时，等待任务在最多 100ms 的分段唤醒后退出，实际读盘仍按完整轮询间隔执行。

`conf.parse`/`conf.open` 保留显式 `defaults`、`types`、`required`、`validate` 等高级选项；`parse` 默认 INI，可传 `{format="yaml"}`，`open` 按扩展名选择，也可显式指定格式。INI 未提供目标类型时保持原有字符串解析行为，YAML 按标量类型解析。完整参数、变量展开、YAML 子集与错误行为见 [配置 API](docs/api/index.html#system-conf)。

## 日志

`ws.log` 在各 VM 共用一份宿主配置，默认以 info 等级写入 stderr。日志名是逻辑分类，空字符串或 nil 使用默认名 default；文件路径另行配置。设置与写入请放在 init、dispatch 等任务中，源码加载/prepare 阶段禁止调用。

可直接运行 [examples/logging/runtime.ws](examples/logging/runtime.ws)：在仓库根目录执行 `build/<platform>/bin/ws examples/logging/runtime.ws`，终端可见默认日志，审计日志写入 `build/logging-example.log`。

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
    -- 缺失的 logs/ 目录会自动创建；不指定独立目标的名字继续使用默认 stderr。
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

## 日志控制与配置重载

[日志控制样例](examples/log_controls/README.md) 演示 YAML/INI、洪泛摘要、临时屏蔽和运行开关。洪泛保护默认关闭，按需启用；位置按日志名、源码文件、行号和等级划分，过滤在对象展开之前完成。

```lua
local log = require "ws.log"
-- 在 init/dispatch 等任务中调用
log.configure {rate_limit={enabled=true,rate=100,burst=200,summary_interval_ms=10000}}
local mute_id = log.mute({name="network",level="warn"},30000)
log.set_name_enabled("audit",true)
log.set_level("debug")
log.unmute(mute_id)
log.reset() -- 清除运行时覆盖，恢复 [log] 基线；临时屏蔽单独管理
```

启动配置通过 `conf_files={"settings.yaml"}` 或 CLI `--conf settings.yaml` 统一预载。YAML 使用 `log:` 映射，INI 使用 `[log]`。顺序为统一配置预载 → 日志读取 `[log]` → 其他运行时内容与 module 初始化；段缺失用内置默认，非法日志配置在业务执行前终止启动。日志不单独读盘或监听文件，已移除 `logging`、`--log-config` 和 `--log-watch-ms`。管理后台的重载基线只重新读取已接受缓存，需要先通过 `ws.conf` 提交新的文件代。

日志运行时控制使用业务 `ws.log` API 或 Web/Telnet 管理后台；配置文件由 `ws.conf` 统一接受，日志只在启动或显式重载时读取已接受的 `[log]`，无需管理 socket。

全部日志写文件可在 `[log]` 中设置 `output={type="file",filename="logs/service/service.log",interval="day",max_bytes=104857600,max_files=100,max_age_days=14}`。缺失目录自动创建，按本地日期及大小分卷，按数量/年龄清理数字归档；配置文件的 YAML/INI 完整示例见日志 API 页首。 要同时输出到终端，再独立设置 `console={enabled=true,stream="stderr"}`；默认关闭附加终端，关闭它不会改变文件路由。



## 编辑器识别与多进程WS调试

仓库的 `.luarc.json` 引用 [stubs/](stubs/README.md)，为 `ws.module/log/conf/shared/test` 提供补全和参数说明；EmmyLua 可把此目录作为外部库。声明由 API 文档数据生成，不加入生产加载路径。新增 API 后执行 `make docs stubs`，检查使用 `make check-docs check-stubs`。

[统一VSCode插件说明](extensions/ws-language/README.md) 和 [可运行调试样例](examples/debugging/README.md) 给出安装步骤。先执行 `make examples vscode-extension`，在 VSCode 从本地 VSIX 安装插件，然后执行 **WS: Start Debug Listener**。将输出面板中的 socket 路径用于多个终端：

```sh
WS=$(make -s print-ws-path)
"$WS" --debug-connect SOCKET --debug-wait examples/debugging/runtime.ws
"$WS" --debug-connect SOCKET --debug-wait examples/debugging/runtime.ws
```

各 PID 为独立会话，暂停一个不影响其他进程。当前单 worker 在断点时暂停该进程全部业务任务，并冻结 RPC/sleep/restart 的逻辑计时；管理请求仍可响应。支持无条件行断点、暂停/继续、单步、调用栈、局部变量/upvalue/全局变量和捕获源码。变量只读，未提供任意表达式执行；条件断点、日志断点及变量修改尚未支持。调试与性能采集互斥。分离外部attach会恢复业务且不杀进程；统一插件launch会话拥有其子进程，停止时先SIGTERM再按期限SIGKILL。未启用调试时不安装 LINE hook。

## 异常诊断

Lua 初始化、任务执行和协程关闭的错误位于保护边界。未处理任务错误输出 module、incarnation、task 和可用源码栈；被调用方处理器错误仍可由 `pcall(module.call,...)` 捕获。GC finalizer 和新增 close 错误会被报告，普通业务 `warn` 不会误判为 finalizer 失败。故障测试逐个拒绝 Lua 增长分配，核验无 panic 且 Lua 内存回收。

SIGSEGV、原生内存破坏等无法安全继续的错误，CLI尽力写入最小 `WS_FATAL` 诊断后保留原信号终止行为，由外部 supervisor 重启。不会把进程损坏当成可恢复 Lua 错误；SIGKILL 和系统 OOM killer 没有进程内拦截能力。已有 sanitizer/宿主信号 handler 保留。

## 测试与来源

`ws test` 让业务测试直接运行在真实框架中，不需要另装 Lua。默认每条 case 一个进程，unit 测试以被测 module 的身份访问私有源码，integration 测试通过真实 RPC 与 fixture 协作。示例见 [examples/testing](examples/testing/ws.tests.ws)，完整参数见 [测试 API](docs/api/index.html#system-testing)。

测试统一命名 `*.test.ws`，通过 `ws test --project DIR` 自动发现并构建到源码根 `.ws-test/current`。`--module NAME` 和 `--path PATH` 可重复；前者按 `package.wd` 的 module 名选择，后者按文件或目录选择，同时提供时取交集。没有配置也能跑 unit 测试，不启动生产 entry/init；integration 通过可选 `ws.tests.ws` 配置补充 runtime 和 fixture。

保留 `test.suite/case` API。普通 table 导出的测试助手可以被其他测试 `require "helper.test"` 引用，自动发现会跳过其空用例列表；module 私有边界继续有效。普通源码即使在测试构建中也不能引用测试文件或 `ws.test`。WS 编译与回退加载器在生产中拒绝 `*.test.ws`、`*.test.lua`，同时保留旧 `*_test.ws`、`*_test.lua` 禁令；配置标准加载入口及缓存/preload同样执行限制。业务 VM 的原生 Lua 加载及缓存不受这些检查约束。

默认没有测试时显示 `[no tests]` 并成功；显式 `--filter` 没有匹配仍返回2。可运行的正反样例见 [examples/test_loading](examples/test_loading/README.md)。

`*.gen.ws` 只由显式 `ws gen --project DIR` 发现执行，普通 build/run/test 不触发。生成器使用独立严格工具环境、文件I/O与进程预算，先检查全部选中工具，再按 module 和路径排序执行；失败停止后续工具，已写文件不承诺回滚。参见 [生成器样例](examples/generation/README.md)。

```sh
WS=$(make -s print-ws-path)
"$WS" test --project examples/testing/modules --module app
"$WS" gen --project examples/generation/modules --list --json
"$WS" gen --project examples/generation/modules
```

**报告默认不生成。** `ws test`、`ws bench` 只输出终端结果；显式添加 `--report-dir DIR` 才写入 `DIR/index.html`、`DIR/summary.json` 及按需的 case/profile 产物，不额外创建 run-id 子目录。隔离使用的临时配置目录在运行结束后回收。

```sh
WS=$(make -s print-ws-path)
"$WS" test --project examples/testing/modules --config examples/testing/ws.tests.ws
"$WS" test --project examples/testing/modules --config examples/testing/ws.tests.ws --list
"$WS" test --project examples/testing/modules --config examples/testing/ws.tests.ws --filter '*::计算金额'

# 显式生成离线报告
"$WS" test --project examples/testing/modules --config examples/testing/ws.tests.ws --report-dir build/test-report

# 基准：每个独立 repetition 内预热、重复测量，默认不写文件
"$WS" bench --project examples/testing/modules --config examples/testing/ws.tests.ws
"$WS" bench --project examples/testing/modules --config examples/testing/ws.tests.ws --report-dir build/bench-report

# 诊断轮与正常性能基线分开；选择一种采集模式
"$WS" test --project examples/testing/modules --config examples/testing/ws.tests.ws --profile lua-samples --report-dir build/flame-report
"$WS" test --project examples/testing/modules --config examples/testing/ws.tests.ws --profile calls --report-dir build/calls-report
```

Lua 火焰图使用指令样本，不能当作完整 CPU 栈采样；函数耗时曲线来自详细调用事件，可切换逐次调用及 1 秒窗口 mean/P50/P95。elapsed、on-worker 和可用的 thread CPU 分开显示，尾调用替换/不完整调用不混入完整调用曲线。采集/导出有固定容量，超限标记 PARTIAL；需要完整结果时加 `--require-complete-profile`。P99 要求每窗口至少 1000 个完整调用，当前导出上限 256 条达不到该门槛，因此不画该曲线，不用少量样本制造尾延迟结论。完整分配/GC 分析和原生 CPU 栈采样仍待扩展。

测试清单支持 `seed`（默认 1，范围 0..2147483647），启动每个测试 VM 时初始化 `math.randomseed`，报告记录环境、场景和数据摘要。无 profiler 的基准结果可用 `ws report` 做保守对比；至少需要各 3 次独立 repetition，缺元数据、数据不同或噪声过大时返回证据不足，不当作通过。

```sh
WS=$(make -s print-ws-path)
# 先显式保存两组相同场景/环境的数据；此处只选择 micro 场景
"$WS" bench --project examples/testing/modules --config examples/testing/ws.tests.ws --filter 'app/*::bench::*' --report-dir build/bench-baseline
# 修改被测业务代码后，保持输入、运行环境和参数一致
"$WS" bench --project examples/testing/modules --config examples/testing/ws.tests.ws --filter 'app/*::bench::*' --report-dir build/bench-current

# 默认只读并输出终端比较，不生成新文件
"$WS" report build/bench-current --baseline build/bench-baseline
# 显式生成比较报告；双门槛目前只支持 micro ns/op
"$WS" report build/bench-current --baseline build/bench-baseline \
  --max-regression-percent 5 --min-regression-ns 100 --report-dir build/bench-compare
```

未配置双门槛只说明结果可比较，不宣称性能达标；确认回归返回 1，格式/基础设施错误返回 2，环境或样本不足返回 3。比较 ws/Lua 实现升级时显式使用 `--compare-variable runtime`；默认 `code` 要求相同 ws 二进制与 ABI。RPC 吞吐可展示比较，但不能套用 ns/op 门禁。

生产 runtime 与测试 executor、普通 loader 与 mock loader 分别编译，普通业务执行不创建测试宿主、CaseContext 或测试 guard，生产 require 路径没有 override 查询。未启用 admin socket 或调试时不安装在线控制 hook；通用诊断空检查仍存在，不宣称所有诊断代码零开销。需要在线采集时显式启用本地控制：

```sh
WS=$(make -s print-ws-path)
# 终端一：正常业务运行，显式启用本地 Unix socket
"$WS" --admin-socket /tmp/ws-app.sock examples/monitoring/runtime.ws

# 终端二：默认只显示终端采集结果
"$WS" monitor --socket /tmp/ws-app.sock --duration-ms 1000
# 按单次观测时长筛慢函数，未指定 profile 时自动选择 calls
"$WS" monitor --socket /tmp/ws-app.sock --slow-ms 10 --duration-ms 1000
# 显式保存报告，阈值只停止采集，不终止业务
"$WS" monitor --socket /tmp/ws-app.sock --profile calls --duration-ms 1000 \
  --max-cpu-percent 90 --max-rss-mb 512 --max-profile-mb 16 --report-dir build/online-profile
```

admin socket 为 0600，拒绝覆盖已有路径。启用后增加 COUNT 安全点和控制轮询开销；长 Lua 循环能在安全点处理请求，任意不可返回的 C 调用或原生阻塞期间无法响应采集启动/停止。慢函数输出将完整调用最大时长与尚未完成的观测窗口分开，累计多次调用不等于单次慢调用。CPU 阈值以进程总 CPU、单核满载 100% 计；RSS 是进程当前驻留内存；collector 内存上限与控制 Lua/响应缓冲分别计算。RSS/profile 内存告警停采时先释放 collector，再返回带 `snapshot_omitted_for_memory=true` 的小 PARTIAL 结果，优先减少服务内存占用。详细范围见 [诊断 API](docs/api/index.html#system-diagnostics)。

后续完整目标和当前落地边界见 [ws 测试框架设计](ws_test_framework_design.md)、[ws 性能工具设计](ws_performance_tools_design.md)。

- [tests/test_runtime.py](tests/test_runtime.py)：独立进程黑盒验收，覆盖通信、队列、加载边界、共享数据、监督与错误路径。
- [tests/test_shared.c](tests/test_shared.c)：跨 VM、并发 publish/acquire、快照回收、预算、世代和 Lua 分配失败注入。
- [tests/test_log.py](tests/test_log.py)、[tests/test_log.c](tests/test_log.c)：日志筛选、上下文、输出路由、文件滚动与保留、I/O 失败、并发完整行和 Lua 分配失败清理。
- [tests/test_loader.c](tests/test_loader.c)：目录继承、来源鉴权、缓存、软链接、声明解析和底层捕获重用。
- [tests/test_testing.py](tests/test_testing.py)：真实 owner 测试、mock 权限、sticky 断言、fixture、watchdog、后台错误/泄漏、可选报告与 benchmark。
- [tests/test_hot_model.lua](tests/test_hot_model.lua)：热更新语义模型。手工 FunctionID/依赖/Cell 是实验输入；不表示业务源码已能热更。
- [vendor/lua/upstream.lock](vendor/lua/upstream.lock)：官方源码/测试归档 SHA-256 与逐文件清单。
- [patches/lua/series.json](patches/lua/series.json)：四项上游修复的顺序、来源提交与补丁哈希；官方 [5.5.1 bug 记录](https://www.lua.org/bugs.html#5.5.1)。
- [patches/lua/local-series.json](patches/lua/local-series.json)：WS 本地修复单独锁定；当前修复永久/瞬时 OOM 下格式化错误对象与错误码，回归见 [tests/test_lua_oom.c](tests/test_lua_oom.c)。构建不修改官方 vendor，也未声称该补丁已获上游采纳。

`tools/prepare_lua.py` 从干净 vendor 重建生成树，核验源码、测试和补丁；构建清单与独立版本字段在 `build/build-info.json`。业务装载和共享数据只使用 Lua 公开 C API；当前没有受管理对象/调用帧/GC 扩展补丁。

官方 public suite 在一次性副本中以 `_soft=true; _port=true` 运行，不改 vendor。尚未运行官方 internal/C 测试；macOS 缺少 `/dev/full`，仅该设备的 flush 测试块被显式报告跳过，其余适用 public tests 执行。上游测试不是我们的完整热更新验收替代品。

## 当前边界与接下来的工程

loader的源码捕获仍按实例隔离，限制64MiB总源码、4MiB单文件、16384项和64层；普通WS模块的编译代码缓存可跨实例/进程复用，业务VM状态不共享。运行期 require 可选择封存集合中的源码；自动静态依赖分析、运行时身份 sidecar 和细粒度多版本绑定待 M2/M3。原生共享配置仍是一份当前数据，不受源码捕获策略影响。

当前单 worker、内存 MQ、lua 一种协议，已提供同进程 TCP/UDP NIO，尚无 DNS/TLS、跨进程路由、持久队列、显式取消/ReplyToken、周期 timer 和完整维护 CLI。路由采用等权重、固定流量衰减窗口及可计量队列/任务压力，未实现业务权重和所有可调指标。停止是排空；实例名保留，尚无 remove/编号回收入口。重启预算目前按实例累计次数，滑动时间窗口和监督拓扑仍待实现。

共享统计已有版本、原生字节和 lease 数量；逐 Task/对象的完整持有链诊断、跨进程共享、多发布者和增量结构共享待扩展。当前测试覆盖共享/配置/日志接口和生产运行时 Lua 初始化与任务边界的 OOM 清理；宿主原生 malloc 的全部失败位置仍未穷举。

下一阶段按 [内核设计 M2–M4](lua_runtime_architecture.md#16-实施顺序与退出条件) 实现受管理函数、自动身份、真实 Cell/EnvironmentView/FrameBinding、源码批次 prepare/commit、引用迁移及回收观测。实验模型继续作为行为回归，不能用导出表替换或 VM 重启宣称完整热更新已经实现。

WS编译器核心位于 [src/compiler/core](src/compiler/core)，使用私有 `ws.compiler.core.*` 命名空间。它从Teal提交 `28b9e8148adf3aaec029c753c96034adcfd86c6b` 正式fork，保留MIT许可证和逐文件原始来源记录；当前Lua核心源码由本项目直接维护，不需要安装Teal或保留`vendor/teal`。来源版本与当前核心版本分别记录，迁移不会因此宣称为从零实现或改变既有类型语义。构建身份包含当前核心源码，未来修改核心会生成不同的编译器/产物身份。
