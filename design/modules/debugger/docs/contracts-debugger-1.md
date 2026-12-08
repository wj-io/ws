# WS/Lua 调试与 DAP：IDE 集成

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `VSCode: WS Debug Listener` — 一个VSCode监听入口接纳多个独立ws会话。（implemented）
- `VSCode: WS语言命令与配置` — 同一插件提供.ws/.wd高亮、保存检查、构建和离线SDK提示。（implemented）
- `wsLanguage.defaultExecutable` — 为仓库调试配置选择本机平台的WS二进制路径。（implemented）
- `VSCode: WS launch` — 在统一WS Language插件中预构建业务并启动一个由该会话拥有的WS进程。（implemented）

---

## VSCode: WS Debug Listener

实现状态：**implemented**；契约来源：`docs/api/data/debugger.json`，条目 `vscode-debug-listener`。

### 名称

VSCode: WS Debug Listener

### 完整签名

WS: Start Debug Listener / WS: Stop Debug Listener; type="ws", request="attach"

### 分类

IDE 集成

### 用途

一个VSCode监听入口接纳多个独立ws会话。

### 行为与约束

- 安装一个WS Language VSIX即可使用语言工具与调试；在可信本机POSIX工作区启动权限0600监听，每个外部ws连接创建一个独立attach会话。
- Stop Debug Listener关闭监听和当前连接，外部进程恢复运行；不会自动杀死或重启这些进程。WS launch会话的子进程所有权另见launch条目。
- VSCode需1.85+，不支持Windows命名管道、远程TCP或任意evaluate/赋值。可选旧WS Lua Debug/type=ws-lua保留兼容，并与WS扩展在同一宿主共享监听。

### 参数

#### wsLanguage.debugSocketPath

##### 名称

wsLanguage.debugSocketPath

##### 类型

string

##### 必填

false

##### 默认值

空：兼容旧wsLuaDebug.socketPath，再复用宿主监听或默认UID socket

##### 行为与约束

本机绝对Unix socket路径，最多103个UTF-8字节；不能覆盖已有路径。切换配置前先停止监听。

#### type

##### 名称

type

##### 类型

"ws"

##### 必填

true

##### 行为与约束

统一WS调试器；旧ws-lua仅兼容入口。

#### request

##### 名称

request

##### 类型

"attach"

##### 必填

true

##### 行为与约束

启动共享监听，由外部ws主动连接；不spawn进程。

#### name

##### 名称

name

##### 类型

string

##### 必填

false

##### 默认值

WS: Listen for processes

##### 行为与约束

会话配置显示名；各连接独立生成PID会话名。

### 返回值

#### 调试会话

##### 名称

调试会话

##### 类型

VSCode DebugSession

##### 行为与约束

每个连接独立会话；Stop Listener关闭全部会话，单会话disconnect只影响该进程。

### 失败方式

#### 已有路径/无权限/非法路径

##### 错误码/代码

已有路径/无权限/非法路径

##### 行为与约束

监听启动失败并显示错误，不删除已有文件。

#### 握手或容量超限

##### 错误码/代码

握手或容量超限

##### 行为与约束

握手最大8KiB、10秒超时；最多32个连接/会话，超限关闭该连接。

### 限制与注意

- make vscode-extension生成统一ws-language-<VERSION>.vsix及可选兼容Lua扩展，不需安装两个插件才能调试WS。
- 新旧扩展共享宿主监听，新连接优先WS类型，已有Lua会话不变；socket不同不会静默替换。
- 源码来自所属VM的不可变WS快照，暂停变量只读；业务stdout/stderr不挤入DAP协议。

### 具体示例

#### 接受多个独立进程

##### 标题

接受多个独立进程

##### 适用语言/范围

json

##### 错误码/代码

```json
{"version":"0.2.0","configurations":[{"type":"ws","request":"attach","name":"WS: Listen for processes"}]}
```

#### 构建和连接

##### 标题

构建和连接

##### 适用语言/范围

sh

##### 错误码/代码

```sh
WS=$(make -s print-ws-path)
python3 tools/build_examples.py --only debugging
"$WS" --debug-connect SOCKET --debug-wait examples/debugging/runtime.ws
```

### 实现状态

implemented

### 实现来源

extensions/ws-language/package.json

### 适用语言/范围

VSCode

### 源码溯源

- `extensions/ws-language/package.json`；SHA-256 `ff1b5f144ecacc9c9543959688c8f63829b826bfbec48624d2a54e12b70158fb`；[实现归属](http://127.0.0.1:8770/p/ws/?node=ide)。


---

## VSCode: WS语言命令与配置

实现状态：**implemented**；契约来源：`docs/api/data/debugger.json`，条目 `vscode-ws-language-tools`。

### 名称

VSCode: WS语言命令与配置

### 完整签名

wsLanguage.check / wsLanguage.build; wsLanguage.* settings

### 分类

IDE 集成

### 用途

同一插件提供.ws/.wd高亮、保存检查、构建和离线SDK提示。

### 行为与约束

- Check Current File先保存当前本地WS实现/声明，再调用ws check --json；Build Project保存工作区文件后调用ws build --json。没有工作区、保存失败、编译器不可用或不受信任时报告错误。
- 检查已保存磁盘内容，编辑时取消过期子进程和旧诊断；保存事件按debounce合并。每个请求有外层进程超时，与编译器内部Lua预算不同。无需额外安装Teal LSP或系统tl。
- SDK提示支持简单文件级local别名require，复杂赋值/遮蔽时停止推断，由真实编译器判定；不是完整LSP，不承诺任意用户符号推导、重命名或完整语义跳转。

### 参数

#### wsLanguage.compilerPath

##### 名称

wsLanguage.compilerPath

##### 类型

string

##### 必填

false

##### 默认值

"ws"

##### 行为与约束

WS executable name on PATH, or absolute/workspace-relative executable path. Used for compilation and default debug launch. Arguments are never interpreted by a shell.

#### wsLanguage.debugSocketPath

##### 名称

wsLanguage.debugSocketPath

##### 类型

string

##### 必填

false

##### 默认值

""

##### 行为与约束

Absolute local Unix socket path, at most 103 UTF-8 bytes. Empty honors wsLuaDebug.socketPath, then reuses this host's listener or the default ws-lua-debug UID path. Shared with the optional Lua compatibility extension; stop before changing it.

#### wsLanguage.buildOutput

##### 名称

wsLanguage.buildOutput

##### 类型

string

##### 必填

false

##### 默认值

""

##### 行为与约束

Build output directory. Empty uses the compiler default .ws-build inside the project; relative paths resolve from projectRoot.

#### wsLanguage.profile

##### 名称

wsLanguage.profile

##### 类型

string

##### 必填

false

##### 默认值

"server"

##### 行为与约束

Compiler capability profile. test explicitly passes --test and allows test-only sources and ws.test; production builds should use server. 仅允许server, test。

#### wsLanguage.projectRoot

##### 名称

wsLanguage.projectRoot

##### 类型

string

##### 必填

false

##### 默认值

""

##### 行为与约束

Directory passed to ws --project. Empty uses the file's workspace folder; relative paths are resolved inside that folder.

#### wsLanguage.checkOnSave

##### 名称

wsLanguage.checkOnSave

##### 类型

boolean

##### 必填

false

##### 默认值

true

##### 行为与约束

Check a saved local .ws implementation or .wd declaration using the WS compiler.

#### wsLanguage.debounceMs

##### 名称

wsLanguage.debounceMs

##### 类型

integer

##### 必填

false

##### 默认值

500

##### 行为与约束

Delay in milliseconds before automatic saved-file checks; rapid saves are coalesced. 范围100..10000毫秒。

#### wsLanguage.timeoutMs

##### 名称

wsLanguage.timeoutMs

##### 类型

integer

##### 必填

false

##### 默认值

30000

##### 行为与约束

Terminate compiler requests that exceed this duration in milliseconds. 范围1000..300000毫秒。

### 返回值

#### diagnostics/build output

##### 名称

diagnostics/build output

##### 类型

VSCode diagnostics/output

##### 行为与约束

消费schema_version=1 JSON，UTF-8字节列转换为编辑器UTF-16；SDK虚拟路径映射到包内.wd，成功build显示output_directory。

### 失败方式

#### 请求取消/超时

##### 错误码/代码

请求取消/超时

##### 行为与约束

终止对应编译子进程，过期结果不覆盖新编辑状态。

#### 不受信任/虚拟工作区

##### 错误码/代码

不受信任/虚拟工作区

##### 行为与约束

不启动可执行编译器；不把工作区配置当作任意shell命令。

#### 编译器JSON无效/退出失败

##### 错误码/代码

编译器JSON无效/退出失败

##### 行为与约束

显示调用错误或源码诊断，不伪造成功。

### 限制与注意

- compilerPath只表示文件名/路径，不接受附带参数、~或shell/环境展开。
- 仅test profile显式传--test；文件名本身不会自动授予测试API权限。
- 安装统一ws-language VSIX即可包含调试；旧Lua兼容扩展为可选。
- 示例中的build/macos-arm64为macOS arm64本机路径；其它平台或显式BUILD请按make -s print-build-dir查询值替换。

### 具体示例

#### 设置项目编译器

##### 标题

设置项目编译器

##### 适用语言/范围

json

##### 错误码/代码

```json
{"wsLanguage.compilerPath":"/absolute/path/to/build/macos-arm64/bin/ws","wsLanguage.projectRoot":"examples/demo/modules","wsLanguage.buildOutput":"../../../build/examples/demo","wsLanguage.profile":"server","wsLanguage.checkOnSave":true}
```

#### 生成插件

##### 标题

生成插件

##### 适用语言/范围

sh

##### 错误码/代码

```sh
WS_VERSION=$(make -s print-version)
BUILD_DIR=$(make -s print-build-dir)
make vscode-extension
# Install "$BUILD_DIR/extensions/ws-language-$WS_VERSION.vsix"
```

### 实现状态

implemented

### 适用语言/范围

VSCode

### 实现来源

extensions/ws-language/package.json

### 源码溯源

- `extensions/ws-language/package.json`；SHA-256 `ff1b5f144ecacc9c9543959688c8f63829b826bfbec48624d2a54e12b70158fb`；[实现归属](http://127.0.0.1:8770/p/ws/?node=ide)。


---

## wsLanguage.defaultExecutable

实现状态：**implemented**；契约来源：`docs/api/data/debugger.json`，条目 `vscode-native-executable`。

### 名称

wsLanguage.defaultExecutable

### 完整签名

${command:wsLanguage.defaultExecutable} -> absolute ws path

### 分类

IDE 集成

### 用途

为仓库调试配置选择本机平台的WS二进制路径。

### 实现状态

implemented

### 适用语言/范围

VSCode

### 实现来源

extensions/ws-language/controller.js

### 行为与约束

- 按扩展宿主的os.platform()/os.arch()将darwin规范为macos、x64/amd64规范为x86_64、aarch64规范为arm64，返回工作区build/<host-platform>/bin/ws。仓库F5与launch片段使用此命令变量。
- 命令只计算字符串，不运行Make或子进程，不检查文件是否存在，也不查找旧build目录。BUILD自定义时应在wsExecutable/编译器设置中显式填写make -s print-ws-path BUILD=...返回的路径，覆盖值不再拼接平台。
- VSCode命令变量收到的是原始launch配置。多根工作区使用wsProgram中的${workspaceFolder:名称}或绝对路径确定根；仍有歧义时拒绝选择，应显式设置wsExecutable。手动调用且没有launch对象时优先当前文件工作区，再使用首个工作区。
- compilerPath默认仍为PATH中的ws；本命令不改变显式compilerPath或wsExecutable。标准VSCode变量由VSCode替换，插件不执行shell展开。

### 参数

#### launch configuration

##### 名称

launch configuration

##### 类型

object|nil

##### 必填

false

##### 默认值

VSCode传入原始launch对象

##### 行为与约束

可含wsProgram，用于判断本地工作区；多根场景建议使用带名称的workspaceFolder变量。

### 返回值

#### path

##### 名称

path

##### 类型

string

##### 行为与约束

本机平台在所选工作区下的绝对ws路径；arm64和x86_64的macOS/Linux宿主可自动选择。

### 失败方式

#### workspace selection error

##### 错误码/代码

workspace selection error

##### 行为与约束

未信任、虚拟/缺失本地工作区、多根launch歧义时拒绝。

#### unsupported automatic host

##### 错误码/代码

unsupported automatic host

##### 行为与约束

其它OS/CPU组合需设置显式可执行文件路径；不会猜测或执行其它平台二进制。

### 具体示例

#### 本机平台launch

##### 标题

本机平台launch

##### 适用语言/范围

json

##### 错误码/代码

```json
{"type":"ws","request":"launch","name":"WS","wsExecutable":"${command:wsLanguage.defaultExecutable}","wsProgram":"${workspaceFolder}/runtime.ws"}
```

### 限制与注意

- 变量计算规则见VSCode官方variables reference；它不提供Make BUILD状态的自动推断。

### 源码溯源

- `extensions/ws-language/controller.js`；SHA-256 `dffef7a063a2d6e2a9a2362d9535171b6b29d0b66f78b0628989ff36c4dcaf8d`；[实现归属](http://127.0.0.1:8770/p/ws/?node=ide)。


---

## VSCode: WS launch

实现状态：**implemented**；契约来源：`docs/api/data/debugger.json`，条目 `vscode-ws-launch`。

### 名称

VSCode: WS launch

### 完整签名

{type:"ws", request:"launch", wsProgram, wsExecutable?, cwd?, project?, buildBeforeLaunch?, buildOutput?}

### 分类

IDE 集成

### 用途

在统一WS Language插件中预构建业务并启动一个由该会话拥有的WS进程。

### 行为与约束

- wsProgram是可信运行配置.ws（兼容.lua），由运行时控制面编译/执行；project仅指定业务源码构建根，不替换配置或改写source_root。设置project默认预构建，构建失败不启动业务。
- 一个launch只产生一个真实调试会话，不额外创建第二个attach。插件使用参数数组和shell:false启动进程，自动连接本机监听；运行时DAP的launch握手与attach具有相同连接配置作用。
- 停止或分离launch会话会终止本会话拥有的子进程：先SIGTERM，1秒后未退出则SIGKILL；等待连接最多10秒，失败也终止。外部attach无此所有权，分离只恢复并断开。

### 参数

#### type

##### 名称

type

##### 类型

"ws"

##### 必填

true

##### 行为与约束

统一WS调试器标识。

#### request

##### 名称

request

##### 类型

"launch"

##### 必填

true

##### 行为与约束

由插件启动并拥有一个进程。

#### wsProgram

##### 名称

wsProgram

##### 类型

string

##### 必填

true

##### 行为与约束

可信runtime.ws或兼容.lua，相对路径基于工作区；无工作区须用绝对路径。支持VSCode正常变量替换。

#### wsExecutable

##### 名称

wsExecutable

##### 类型

string

##### 必填

false

##### 默认值

wsLanguage.compilerPath

##### 行为与约束

可执行文件名/路径；显式相对路径基于cwd，设置来源相对路径基于project。无shell展开，不接收拼接命令。

#### cwd

##### 名称

cwd

##### 类型

string

##### 必填

false

##### 默认值

wsProgram所在目录

##### 行为与约束

子进程工作目录；相对值基于工作区目录。影响业务相对日志输出等进程路径。

#### project

##### 名称

project

##### 类型

string

##### 必填

false

##### 默认值

未指定

##### 行为与约束

业务编译源码根，相对值基于工作区；指定后默认先构建。

#### buildBeforeLaunch

##### 名称

buildBeforeLaunch

##### 类型

boolean

##### 必填

false

##### 默认值

有project时true，否则false

##### 行为与约束

显式true但无project时使用wsLanguage.projectRoot或工作区根；采用当前server/test profile与插件请求超时。

#### buildOutput

##### 名称

buildOutput

##### 类型

string

##### 必填

false

##### 默认值

wsLanguage.buildOutput或project/.ws-build

##### 行为与约束

预构建输出根，相对值基于project。运行配置source_root必须指向其current，不自动修改配置。

### 返回值

#### debug session / child process

##### 名称

debug session / child process

##### 类型

VSCode DebugSession / OS process

##### 行为与约束

一个独立会话和其拥有的子进程；launch stdout/stderr合计最多显示2MiB，截断明确标记，业务初始化是否完成由应用输出/状态判断。

### 失败方式

#### 工作区/配置无效

##### 错误码/代码

工作区/配置无效

##### 行为与约束

未信任、路径/字段无效或不可执行文件时不启动。

#### 预构建失败/超时

##### 错误码/代码

预构建失败/超时

##### 行为与约束

取消过期请求并拒绝启动；不把旧产物当本次构建成功。

#### 连接超时/业务退出

##### 错误码/代码

连接超时/业务退出

##### 行为与约束

记录退出/诊断并结束对应会话；不影响其他进程调试。

### 限制与注意

- 断点/栈使用ws-source-map-v1映射到原.ws，source请求返回VM捕获版本，变量只读。没有任意evaluate、赋值、异常断点或完整列级映射。
- 示例先用统一构建脚本生成约定目录，再launch；自定义project/buildOutput时保持运行配置与产物对应。

### 具体示例

#### 启动已构建的WS示例

##### 标题

启动已构建的WS示例

##### 适用语言/范围

json

##### 错误码/代码

```json
{"version":"0.2.0","configurations":[{"type":"ws","request":"launch","name":"WS example","wsExecutable":"${command:wsLanguage.defaultExecutable}","wsProgram":"${workspaceFolder}/examples/debugging/runtime.ws","cwd":"${workspaceFolder}","project":"${workspaceFolder}/examples/debugging/modules","buildOutput":"${workspaceFolder}/build/examples/debugging"}]}
```

#### 准备全部示例

##### 标题

准备全部示例

##### 适用语言/范围

sh

##### 错误码/代码

```sh
WS_VERSION=$(make -s print-version)
BUILD_DIR=$(make -s print-build-dir)
make examples
# Install "$BUILD_DIR/extensions/ws-language-$WS_VERSION.vsix", then launch the WS configuration.
```

### 实现状态

implemented

### 适用语言/范围

VSCode

### 实现来源

extensions/ws-language/package.json

### 源码溯源

- `extensions/ws-language/package.json`；SHA-256 `ff1b5f144ecacc9c9543959688c8f63829b826bfbec48624d2a54e12b70158fb`；[实现归属](http://127.0.0.1:8770/p/ws/?node=ide)。


