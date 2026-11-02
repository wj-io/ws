# WS Language

面向 `.ws`、`.wd` 的 VSCode 扩展，包含 WS 语言工具和 WS 调试器，安装一个 VSIX 即可。WS 使用自维护的编译器核心（源于 Teal 的 MIT fork），编译成 Lua 5.5 源码，由 ws 运行时执行；编译时不依赖 Teal 安装、tl 命令或其 vendor 目录。

首版提供语法高亮、括号/注释/缩进、类型声明片段、编译器诊断，以及离线 `ws.*` SDK 的导入补全、悬停和跳转声明。成员提示支持文件开头的简单写法 `local module = require("ws.module")`，遇到别名重赋值、遮蔽或复杂用法时停止推断，由编译器作出最终判断。这是直接调用 ws 编译器的编辑器插件，尚未提供完整 LSP、任意局部变量类型推导、重命名或所有用户代码的符号跳转。

`.ws` 保存实现代码，`.wd` 仅描述接口与类型，不生成可执行实现；两者使用相同的 WS 语法与编辑器语言标识。`WS: Check Current File` 可以检查纯 `.wd` 声明，`WS: Build Project` 编译项目中的实现。声明 C 接口同样不能只写 `.wd`：还必须实现 C binding，并由 WS 运行时注册对应接口。底层 C loader 有供宿主提供原生实现的解析接点，当前 CLI/业务 SDK 没有通用外库装载配置；声明本身不会使一个 C 库变成可加载模块。

## 安装与配置

在仓库中生成 SDK，然后打包本地 VSIX：

```sh
python3 tools/build_ws_language_sdk.py
python3 tools/package_ws_language.py
```

在 VSCode 的扩展面板中选择“从 VSIX 安装”，选择 `build/extensions/ws-language-0.1.0.vsix`。打包工具不下载 npm 依赖，不自动安装或发布。

打开项目文件夹，并在可信工作区设置 ws 可执行文件：

```json
{
  "wsLanguage.compilerPath": "/absolute/path/to/wslua/build/bin/ws",
  "wsLanguage.projectRoot": ".",
  "wsLanguage.checkOnSave": true
}
```

`compilerPath` 接受 PATH 中的可执行文件名或可执行文件路径，不接受附加命令行参数。相对路径含 `/` 或 `\` 时基于项目根解析。插件直接传递参数数组，使用 `shell: false`，不会进行 `${...}`、`~`、shell 或环境变量展开。未信任工作区和虚拟工作区不会启动编译器。必须使用支持 `ws check --json` 的本项目 ws，普通 Lua、Teal 的 `tl` 不能替代。

## 命令与设置

| 命令 | 行为 |
| --- | --- |
| `wsLanguage.check` / WS: Check Current File | 保存当前本地 `.ws` 实现或 `.wd` 声明，再执行 `ws check --json --project DIR FILE`。没有本地工作区、保存失败或编译器不可用时报告错误。 |
| `wsLanguage.build` / WS: Build Project | 保存工作区文件后执行 `ws build --json --project DIR [--out DIR]`。没有编辑器且存在多个工作区文件夹时先选择目标。构建日志和 Lua 输出目录显示在 WS Language 输出面板。 |
| `wsLanguage.startDebugListener` / WS: Start Debug Listener | 启动本机监听入口；多个独立 ws 通过 `--debug-connect` 主动连接，各自创建 `type: "ws"` 调试会话。返回 socket 路径。 |
| `wsLanguage.stopDebugListener` / WS: Stop Debug Listener | 停止当前扩展宿主的共享监听、取消待完成的调试预构建，并终止本扩展 launch 拥有的进程；独立连接的进程只分离调试、恢复运行。 |
| `wsLanguage.runCurrentGenerator` / WS: Run Current Generator | 保存源码后执行当前 `.ws` 文件的 `--ws:gen` 指令，或无指令的旧式 `*.gen.ws` 工具。 |
| `wsLanguage.runGenerator` / WS: Select and Run Generator | 先通过 `ws gen --list --json` 发现任务，按文件聚合数量供选择，再执行所选文件的全部生成任务。 |
| `wsLanguage.stopGenerator` / WS: Stop Generation | 取消当前发现或执行请求；CLI 会终止并回收正在执行的工具进程，后续工具不执行。 |

| 设置 | 类型 / 默认值 | 说明 |
| --- | --- | --- |
| `wsLanguage.compilerPath` | string / `ws` | ws 可执行文件名或路径，机器或工作区可覆盖。 |
| `wsLanguage.debugSocketPath` | string / `""` | 本机 Unix socket 绝对路径，最多 103 个 UTF-8 字节。空值先采用旧 `wsLuaDebug.socketPath`，再复用当前宿主监听或默认临时 UID 路径。已有路径不替换，修改后先停止再启动监听。仅支持 macOS/Linux。 |
| `wsLanguage.projectRoot` | string / `""` | 编译项目根；空值使用当前文件所属的工作区文件夹，相对路径基于该文件夹。检查文件必须位于项目根内。 |
| `wsLanguage.buildOutput` | string / `""` | Lua 输出目录；空值使用编译器默认的项目 `.ws-build`；相对值基于项目根。完整构建通过 `current` 指向一代产物。 |
| `wsLanguage.profile` | `server` / `test` / `script`，默认 `server` | `test` 传 `--test`；`script` 传 `--script`，严格检查带类型 I/O 的独立脚本。不会根据缺少包声明自动把业务文件当 script。`*.gen.ws` 保存默认使用 `--gen`，显式 script 可覆盖。 |
| `wsLanguage.generatorTimeoutMs` | integer / `30000` | 每个生成器执行阶段的墙钟时间预算，单位毫秒，范围 100–3600000。只影响显式生成命令。 |
| `wsLanguage.generatorMemoryMb` | integer / `128` | 无指令的旧式 `*.gen.ws` 自动脚本的 Lua heap 配额，单位 MiB，范围 16–1024；不限制外部命令的内存或进程 RSS。`ws run` 命令有自己的资源参数。 |
| `wsLanguage.checkOnSave` | boolean / `true` | 打开已保存的本地 `.ws` / `.wd` 文件或保存文件后自动检查。 |
| `wsLanguage.debounceMs` | integer / `500` | 自动检查延迟，单位毫秒，范围 100–10000；合并连续保存。 |
| `wsLanguage.timeoutMs` | integer / `30000` | 编译器运行时限，单位毫秒，范围 1000–300000。超时终止编译器。 |

插件检查磁盘文件。编辑未保存内容时会取消该项目的旧检查并清除可能过期的诊断；保存后才重新检查，不写临时业务源码，也不以旧磁盘内容冒充编辑中内容的诊断。每个项目只保留最新一次请求的结果。项目源码通过 `package.wd` 声明归属；测试实现采用 `*.test.ws` 并继续使用 suite/case。离线声明仅供编辑器使用，不加入生产加载路径；`ws.test` 等测试接口仍受编译器和运行时权限约束。

编译器 stdout 上限 2 MiB，stderr 上限 128 KiB；超过限制或 JSON 协议错误时停止请求，在输出面板给出原因。JSON 使用 `schema_version: 1`，位置为从 1 开始的 UTF-8 字节列；插件转换为 VSCode 的 UTF-16 字符位置。类型错误显示在“问题”面板；调用失败不会伪装成源码类型错误。

编译器的 `@sdk/ws/*.wd` 虚拟诊断路径映射到扩展中随包发布的真实 SDK 声明。开发源码目录可回退到仓库的 `language/sdk`。只接受 SDK 内的安全相对路径；拒绝 `..`、绝对路径、反斜杠和符号链接逃逸。声明缺失或路径不合法时报告工具错误，不创建项目下虚假的 `@sdk` 文件诊断。

## 生成器工具

生成命令使用精确的 Lua 注释拼写 `--ws:gen`，允许行首空格/tab 缩进，前缀后须为空格/tab或行末。字符串、长字符串、普通 `--` 注释和长注释内的伪指令均忽略。旧的 `//ws:gen` 不支持。只有显式 `ws gen` 或 Run Generator 才执行命令；保存、普通 build/run/test 和调试预构建不会运行这些注释。

```ws
--ws:gen ws run $WSFILE
-- schema.gen.ws：显式命令的工作目录是本源文件所在目录。
local file = assert(io.open("generated.ws", "w"))
file:write("return {answer=42}\n")
file:close()
```

CLI 支持显式选择与参数：

```sh
ws gen --project app/modules --list --json
ws gen --project app/modules --module catalog --check --json
ws gen --project app/modules --path catalog/main.ws -- "a single argument"
```

普通 `.ws`、测试 `.test.ws` 和工具 `.gen.ws` 中都可写指令；扫描测试文件只执行其显式命令，不执行测试本体。无 `package.wd` 的指令文件也可使用：module 为空、public=false，包目录退回源目录；无效或旧包声明仍报错。无指令的旧式 `.gen.ws` 保留自动执行方式，仍要求包声明；有指令就只执行指令，避免自身重复执行。若明确的当前 `ws run` 命令目标对应同次选择的旧式 `.gen.ws` 自动任务，也抑制该自动任务；不分析 shell，不合并用户写出的多条显式指令。

重复 module、重复 path 各自取并集，两类条件取交集；`--path` 支持普通 `.ws` 文件。任务按 module、项目相对路径、行号排序，首个失败后停止。公共包显示为 `@public`，真实 scope 看 JSON `public`，必要时用路径区分同名私有 module。`--list` 与 `--check` 均先完成指令分词/展开/校验，不执行命令，不要求未生成的业务代码编译通过。只有旧式自动脚本需要先全部严格编译到内部 `.ws-gen`；`--check` 因此可能更新该缓存。

指令按空格/tab 分词，双引号须位于 token 开头且结束后跟空白或行末，支持 Go 字符串转义（例如 `\\`、`\"`、`\n`、`\xNN`、三位八进制及 `\u`/`\U`）。单引号、管道、重定向、反引号和通配符没有特殊含义。分词后单次展开 `$NAME` / `${NAME}`（字母、数字、下划线），未设置为空字符串；不二次分词或递归展开。孤立 `$` 保留。`-- ARGS` 原样追加到每条指令 argv 末尾，不再次展开。空命令、NUL、坏转义或坏引号在执行任何任务前报错。

默认直接 `execvp(argv)`，没有隐式 shell；需要 shell 必须显式写 `sh -c "..."`。首个 argv 精确为 `ws` 时替换为当前 WS 二进制绝对路径，不要求 PATH 中存在 ws。指令 cwd 是源文件所在目录，提供 `WSFILE`（basename）、`WSLINE`（从1开始）、`WSMODULE`（真实 module，无声明/public为空）、`WSPACKAGE`（最近包声明所在绝对目录，无声明为源目录）、`WSROOT`（项目绝对目录）、`DOLLAR`（字面量 `$`）。这是 WS 的明确子集，不提供 Go generate 的 `-command` 别名等扩展。

旧式自动脚本的 cwd 仍为包目录，`arg[0]` 为项目相对入口，`arg[1]` 起为 CLI 参数；`WS_GEN_PROJECT`、`WS_GEN_MODULE`、`WS_GEN_ENTRY` 保持原义。其严格 gen 环境可以导入本包/public 普通 helper，不提供测试、其他 gen 入口、业务 `ws.*` native、`os.execute`、`io.popen`、动态加载或 debug。指令调用的独立 `ws run` 使用严格 script profile；`ws run` 保留调用 cwd，不是服务配置启动命令。

任务 stdout/stderr 每流最多保留 64 KiB，全部合计最多 512 KiB；持续排空并标记截断。墙钟超时/取消会终止任务进程组并回收 leader，结束后清理同组后台子进程；主动脱离进程组不属于 OS 沙箱保证。Lua heap 配额仅适用于旧式自动脚本，任意外部命令不承诺此内存限制。JSON stdout 仅包含一份报告：`entries.kind` 为 `script`/`directive`，`line` 为指令行（自动脚本为0），`argv` 为展开后的指令参数（自动脚本为空数组）；`compile` 保留旧式脚本的编译报告。

发现最多扫描1024个 `.ws` 文件、总32MiB、单文件4MiB、目录深度64/目录项65536；忽略隐藏目录、build和vendor。最多128个选择任务，每条原指令/展开后 argv 最多64KiB、128项，全部 argv 最多512KiB。显示日志不是二进制数据传输接口。

生成器具有文件 I/O，属于用户显式运行的工具，不是文件系统沙箱。首版不回滚工具已经写出的文件；推荐先写临时文件再 rename。生成失败后普通构建不会自动继续。VSCode 同时只允许一个生成请求；Stop Generation 可停止它。编译检查继续使用独立的编译器预算，不受工具 Lua heap 配额替代。

## WS 调试

使用 `type: "ws"`，语言标识为 `ws`。断点、调用栈、步进、locals/upvalues、变量和原始源码请求直接使用运行时返回的 DAP 数据；插件不通过更改扩展名推测源码位置。`sourceReference` 读取 VM 捕获的对应版本内容，运行期间修改磁盘文件不会替换暂停帧的源码。源码映射的精度、辅助代码和不可映射位置以运行时报告为准，不承诺完整列级映射、恢复已擦除类型或任意表达式执行。

以下 `.vscode/launch.json` 启动一个由当前调试会话拥有的 ws 进程：

```json
{
  "version": "0.2.0",
  "configurations": [{
    "type": "ws",
    "request": "launch",
    "name": "WS: app",
    "wsExecutable": "${workspaceFolder}/build/bin/ws",
    "wsProgram": "${workspaceFolder}/app/runtime.ws",
    "project": "${workspaceFolder}/app/modules",
    "buildOutput": "${workspaceFolder}/build/app"
  }]
}
```

`wsProgram` 是受信任的运行配置，由运行时编译/执行。例如 `app/runtime.ws` 可以包含：

```ws
return {
   source_root = "../build/app/current",
   modules = {app = {entry_script = "app/main.ws"}},
   start = {{name = "app"}},
}
```

`project` 只指定业务编译根。插件不会修改运行配置；`buildOutput/current` 必须与配置的 `source_root` 指向同一代产物。没有业务预构建需求时，省略 `project` 并设 `buildBeforeLaunch: false`。启动前先保存文件，预构建失败时不启动业务进程。所有进程使用参数数组、`shell: false`，不接受拼接的启动命令。

| launch 字段 | 类型 / 默认值 | 说明 |
| --- | --- | --- |
| `wsProgram` | string / 必填 | 可信运行配置 `.ws`，兼容 `.lua`；相对路径基于工作区目录。无工作区时必须使用绝对路径。 |
| `wsExecutable` | string / `wsLanguage.compilerPath` | ws 可执行文件名或路径；显式相对路径基于 `cwd`，设置中的编译器相对路径基于 `project`。支持 VSCode 常规变量替换，不进行 shell 展开。 |
| `cwd` | string / 运行配置所在目录 | 子进程工作目录；相对值基于工作区目录。 |
| `project` | string / 未指定 | 业务源码根；相对值基于工作区目录。设置此项后默认先构建。 |
| `buildBeforeLaunch` | boolean / 有 `project` 时为 `true`，否则 `false` | 显式 `true` 且无 `project` 时使用 `wsLanguage.projectRoot` 或工作区根。使用当前 `wsLanguage.profile` 和编译超时设置。 |
| `buildOutput` | string / `wsLanguage.buildOutput` 或项目 `.ws-build` | 预构建输出根，相对值基于 `project`；不改变运行配置。 |

一个 launch 对应一个真实调试会话，不会再创建第二个 attach 会话。停止/分离该会话会终止其拥有的子进程：先 `SIGTERM`，1 秒后仍未退出则 `SIGKILL`。等待连接超时 10 秒也会结束该子进程。单次 launch 最多显示 2 MiB stdout/stderr，之后明确标记截断。调试输出位于 WS Debug 面板。预构建日志只表示编译结果，不表示业务已经完成初始化。

如需进程独立存活，选择 `request: "attach"` 或执行 Start Debug Listener，再从终端启动任意多个进程：

```sh
ws --debug-connect SOCKET --debug-wait app/runtime.ws
```

每个连接产生独立会话，暂停、继续或断开一个不会改变其他进程的调试状态。分离外部进程只关闭调试连接并恢复暂停任务，插件不终止这些进程。旧 WS Lua Debug 扩展和 `type: "ws-lua"` 可继续使用；两扩展在同一个扩展宿主共享一条监听，新连接优先使用 WS 会话，已有 Lua 会话保持原类型。不同 socket 配置不会偷偷替换已有监听，而是要求先停止再切换。不需要额外安装旧扩展来调试 WS。

## 来源与验证

高亮语法继承 [Teal 官方 VSCode 插件](https://github.com/teal-language/vscode-teal) 的 `585ee8a44539e8fe2d63314b7cfcc15c6512a69e`，保留 `LICENSE.teal` 和原 token scope，并增加 WS 指令规则。上游插件的工作区检查机制是参考依据；实际编译器为 `src/compiler/core` 的 WS 自维护核心，通过 `ws.compiler.core.*` 命名空间工作。编译器 fork 的来源与版本单独记录，高亮语法许可来源不代表运行时仍加载上游编译器。扩展只使用 ws JSON/DAP 协议，不依赖上游 Teal LSP 或 `tl`。高亮来源锁定见 `UPSTREAM.json`。

```sh
node --test tests/test_ws_language_vscode.js
WS_LANGUAGE_INTEGRATION=1 WS_BINARY=build/bin/ws node --test tests/test_ws_language_vscode.js
WS_DEBUG_WS_INTEGRATION=1 WS_BINARY=build/bin/ws node --test tests/test_vscode_debug.js
```

第一条运行无需 VSCode/网络的 mock 测试；第二条额外验证真实 ws 编译器 JSON 对接；第三条通过真实本机 socket 验证 WS 断点、单步、变量、捕获源码和多进程会话，需要支持 WS 源映射的 ws 二进制。
