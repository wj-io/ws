# 进程入口与启动配置：命令行

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws --help` — 显示用法及当前运行模型。（implemented）
- `ws` — 运行单worker、多独立VM的框架进程，可按需启动内置系统module。（implemented）
- `ws --version` — 查询 ws、Lua 基线、补丁和构建身份。（implemented）

---

## ws --help

实现状态：**implemented**；契约来源：`docs/api/data/runtime.json`，条目 `cli-help`。

### 名称

ws --help

### aliases

- ws -h

### 完整签名

ws --help | ws -h

### 分类

命令行

### 用途

显示用法及当前运行模型。

### 行为与约束

- 帮助选项单独使用，不再跟配置文件或其他参数。

### 实现状态

implemented

### 适用语言/范围

Shell

### 参数

#### --help / -h

##### 名称

--help / -h

##### 类型

flag

##### 必填

true

##### 行为与约束

两种等价帮助选项，二选一。

### 返回值

#### stdout / exit_code

##### 名称

stdout / exit_code

##### 类型

text / integer

##### 行为与约束

stdout 输出 Usage: ws；成功退出码 0。

### 失败方式

#### exit_code=2

##### 错误码/代码

exit_code=2

##### 行为与约束

与其他参数组合时不匹配单独帮助用法。

### 限制与注意



### 具体示例

#### 查询帮助

##### 标题

查询帮助

##### 适用语言/范围

sh

##### 错误码/代码

```sh
WS=$(make -s print-ws-path)
"$WS" --help
"$WS" -h
```

### 实现来源

src/main.c

### 源码溯源

- `src/main.c`；SHA-256 `e58d61e7d8f704d42afba9d400ada531a9c5a8cec7ca6311bc7a15331c418134`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime)。


---

## ws

实现状态：**implemented**；契约来源：`docs/api/data/runtime.json`，条目 `cli-run`。

### 名称

ws

### 完整签名

ws [--mod SYSTEM_MODULE ...] [--conf FILE ...] [--debug-signal USR1|USR2] [--no-signal-debug] [--max-steps N] [CONFIG.ws|CONFIG.lua]

### 分类

命令行

### 用途

运行单worker、多独立VM的框架进程，可按需启动内置系统module。

### 行为与约束

- Lua 5.5.1已静态链接到ws，不需要系统Lua解释器。配置文件通过独立控制state执行，然后创建业务实例；指定--mod时可省略配置文件，直接启动所选内置系统module。I/O能力仍依赖部署中的lib/libwsio动态库。
- 任务、MQ和等待资源全部耗尽后退出；存在监听accept等网络等待时继续调度，可常驻提供管理终端。默认不限制累计调度轮次；只有显式设置--max-steps才限制整个Runtime的调度轮次（含空闲等待轮次），不限制单个Lua/C调用CPU时间，也不能抢占长循环。
- 生产配置文件自身的文件名或 realpath 后的真实文件名以 .test.ws/.test.lua或旧_test.ws/_test.lua 结尾时，在执行配置之前拒绝；区分大小写。ws test/bench 使用独立测试执行路径。
- 配置控制 state 的正常 require、loadfile、dofile 文件加载也检查请求与真实文件名的 .test.ws/.test.lua 及旧 _test.ws/_test.lua 后缀；标准 Lua 文件搜索器按 package.path 解析后、编译前检查。配置 require ws.test 在 package.loaded/package.preload 查询前抛 TEST_MODE_REQUIRED。
- 配置路径也拒绝.gen.ws/.gen.lua，require以.test或.gen结尾的保留角色名在查询缓存/preload前拒绝。生成工具只通过ws gen运行。
- --mod只选择内置系统catalog中的module，不是任意源码路径、require名或目录module别名；接受telnet_debug、http_debug、http_server、mysql、redis及对应ws.全名。默认不启动，显式请求后使用该系统module默认启动参数。
- 启动前先验证全部--mod名称，别名及重复项去重，只为每个请求名称启动一次；http_server/ws.mysql/ws.redis为多例定义，此处仍只启动一个实例。系统WS module来自当前二进制旁../modules/ws/<系统目录>/current的真实部署代；系统原生module来自../modules/c/<系统目录>/module.dylib或module.so，与业务源码隔离。
- 无CONFIG时使用内存中的空业务定义和启动列表；配置基目录为调用cwd，不捕获cwd为业务源码根。日志配置等相对配置路径与默认execfile根据此定位，系统module单独捕获自己的真实构建代。
- 显式请求的系统module初始化失败时进程非零退出，即使其他应用任务仍在运行，也不把未成功启动的管理终端报告为成功。
- CONFIG.conf_files先于CLI --conf预载，所有接受在module VM创建前完成；后接受的文件同名段整段优先。预载即注册open/close，不保留业务File或启动watch；需要持续更新时由业务File:reload/watch重新管理。
- 未显式args或全局配置段覆盖时，内置Telnet默认监听127.0.0.1:32323，HTTP Debug默认127.0.0.1:32324；预载telnet_debug/http_debug段可分别覆盖。
- 普通服务运行默认登记 SIGUSR1 的按需调试触发器；仅登记信号，不预加载 debug module、不创建调试端口或配置 watcher。可用 --debug-signal USR2 改选，或 --no-signal-debug 关闭。check/build/run/gen/test/bench/report 子命令不因此启用此服务信号入口。
- 普通source_root是WS项目目录；CLI --cache-dir及root cache设置管理内部代码缓存，见源码准备与代码缓存。无需部署生成Lua。

### 实现状态

implemented

### 适用语言/范围

Shell

### 参数

#### CONFIG.ws / CONFIG.lua

##### 名称

CONFIG.ws / CONFIG.lua

##### 类型

文件路径

##### 必填

false

##### 行为与约束

可信运行配置。WS单文件通过隔离ws-config-0.1编译后执行，Lua保留文本兼容；文件名及真实目标不得使用测试/生成角色后缀。最多一个配置；有配置时其目录决定相对配置路径。

##### 默认值

指定至少一个--mod时可省略；否则必填

#### --max-steps N

##### 名称

--max-steps N

##### 类型

正整数

##### 必填

false

##### 默认值

不限制

##### 行为与约束

仅显式设置时限制整个Runtime的累计调度轮次（含空闲等待轮次）；必须非零且能被 unsigned long long 表示。超限报告 STEP_BUDGET_EXCEEDED 并返回失败。

#### --mod NAME

##### 名称

--mod NAME

##### 类型

string（可重复）

##### 必填

false

##### 默认值

不加载系统module

##### 行为与约束

启动内置系统module，接受telnet_debug、http_debug、http_server、mysql、redis或对应ws.全名。总计最多128项；只使用默认参数。定制参数请在managed任务内module.load；HTTP基础组件ws.http无需--mod。

#### --conf FILE

##### 名称

--conf FILE

##### 类型

string（可重复）

##### 必填

false

##### 默认值

不追加预载文件

##### 行为与约束

最多128个配置数据路径，在CONFIG.conf_files之后按CLI出现顺序接受至全局缓存，模块创建前完成。相对CONFIG真实目录；无CONFIG时cwd。扩展名选择YAML/INI，失败启动非零，不自动watch；仍需CONFIG或至少一个--mod。

#### --debug-signal NAME

##### 名称

--debug-signal NAME

##### 类型

string

##### 必填

false

##### 默认值

USR1

##### 行为与约束

选择服务进程的按需调试触发信号，仅 USR1/SIGUSR1 或 USR2/SIGUSR2；收到后在调度边界读取初始 cwd/debug.conf。详见信号调试入口。

#### --no-signal-debug

##### 名称

--no-signal-debug

##### 类型

flag

##### 必填

false

##### 默认值

不指定：默认开启

##### 行为与约束

完全关闭本功能，不安装/占用信号处理器，也不因信号读取 debug.conf；原信号处置仍生效，默认 SIGUSR1/SIGUSR2 可能终止进程。

#### --cache-dir DIR

##### 名称

--cache-dir DIR

##### 类型

path

##### 必填

false

##### 行为与约束

覆盖运行时私有代码缓存目录，路径相对cwd；优先于配置cache.directory和WS_CACHE_DIR，默认OS用户缓存。源码目录不要求可写。

### 返回值

#### exit_code

##### 名称

exit_code

##### 类型

integer

##### 行为与约束

0：运行完成且没有记录进程级错误；1：配置、启动或调度等运行错误；2：命令行参数错误。被业务 pcall 捕获的 RPC 错误本身不会自动使进程失败。

### 失败方式

#### STEP_BUDGET_EXCEEDED

##### 错误码/代码

STEP_BUDGET_EXCEEDED

##### 行为与约束

显式设置的调度轮次预算耗尽。

#### NO_PROGRESS

##### 错误码/代码

NO_PROGRESS

##### 行为与约束

存在待处理工作但没有可运行任务、未来期限或可领取的消费者。

#### INVALID_CONFIG

##### 错误码/代码

INVALID_CONFIG

##### 行为与约束

配置类型、取值、目录等不符合当前实现；Lua 加载/执行错误也会通过 stderr 报告。

#### Lua 配置/加载错误

##### 错误码/代码

Lua 配置/加载错误

##### 行为与约束

配置不是 table、必需字段类型错误、配置或入口脚本抛错等，可能直接报告 Lua 错误文本，不保证带 INVALID_CONFIG 前缀。

#### OUT_OF_MEMORY

##### 错误码/代码

OUT_OF_MEMORY

##### 行为与约束

无法创建进程级 Registry、Lua state 或其他原生资源。

#### TEST_SOURCE_FORBIDDEN

##### 错误码/代码

TEST_SOURCE_FORBIDDEN

##### 行为与约束

启动配置、module 入口/依赖或配置的正常文件加载目标，其请求/真实文件名以 .test.ws/.test.lua或旧_test.ws/_test.lua 结尾，拒绝执行。loadfile 返回 nil,error；dofile/require 抛错。未处理错误导致配置/启动失败时退出码为1。

#### TEST_MODE_REQUIRED

##### 错误码/代码

TEST_MODE_REQUIRED

##### 行为与约束

生产业务或启动配置 require ws.test；配置中已缓存或预载同名值也不放行。

#### SYSTEM_MODULE_UNKNOWN / INVALID_STARTUP_MODULES

##### 错误码/代码

SYSTEM_MODULE_UNKNOWN / INVALID_STARTUP_MODULES

##### 行为与约束

系统名称不在内置catalog、C嵌入选项缺少数组，或数量超过128。CLI缺少--mod参数或超过128项为参数错误2；有效形式的未知名称属于运行时启动错误1。

#### SYSTEM_MODULE_NOT_BUILT

##### 错误码/代码

SYSTEM_MODULE_NOT_BUILT

##### 行为与约束

二进制相邻的真实系统module构建代缺失或无效；部署需保留对应modules/ws/<系统目录>/current及其代目录。

#### SYSTEM_MODULE_NAME_RESERVED

##### 错误码/代码

SYSTEM_MODULE_NAME_RESERVED

##### 行为与约束

运行配置modules试图声明telnet_debug、ws.telnet_debug、ws.mysql、ws.redis等保留系统名称，拒绝业务冒名。

#### --conf参数错误 / INVALID_CONFIG / CONF_*

##### 错误码/代码

--conf参数错误 / INVALID_CONFIG / CONF_*

##### 行为与约束

缺少参数或CLI超过128项为参数错误2；根列表不为plain稠密数组、无效路径或读取/解析/缓存失败使运行启动失败（1），不启动module。

### 限制与注意

- 所有时长单位均为毫秒，sleep 和 RPC 期限采用单调时钟。
- 默认make/build生成本机ws、独立I/O库、框架module/发布包、SDK/声明、API与语言HTML以及两个VSIX；make native仅生成原生产物；内部tools/lua供构建与测试使用。make all另行编排macOS和Linux。
- 启动配置仍是受信任 Lua，保留 io/load 等能力；正常文件入口检查不是操作系统沙箱，不追踪经 io 读取后交给 load(reader) 的源码来源。
- 业务模块从WS源码自动检查并准备缓存，显式build仅用于可选提前验证；完整WS示例见examples/README.md，运行配置entry_script可引用原.ws并经已验证map定位Lua实现。配置profile保留stdlib/lax，不代表任意可信配置都通过严格业务检查。

### 具体示例

#### 构建并运行完整示例（仓库根目录）

##### 标题

构建并运行完整示例（仓库根目录）

##### 适用语言/范围

sh

##### 错误码/代码

```sh
WS=$(make -s print-ws-path)
make -j4
python3 tools/build_examples.py --only demo
"$WS" examples/demo/runtime.ws
# 输出 ROOM_CONTINUATION_OK 和 DEMO_OK

# 指定调度轮次上限
"$WS" --max-steps 100000 examples/demo/runtime.ws
```

#### 独立管理终端或随应用启动

##### 标题

独立管理终端或随应用启动

##### 适用语言/范围

sh

##### 错误码/代码

```sh
WS=$(make -s print-ws-path)
"$WS" --mod telnet_debug
# 无覆盖时，另一终端连接：telnet 127.0.0.1 32323
# 或随应用配置启动：
"$WS" --mod telnet_debug examples/demo/runtime.ws
```

#### 独立Web调试后台

##### 标题

独立Web调试后台

##### 适用语言/范围

sh

##### 错误码/代码

```sh
WS=$(make -s print-ws-path)
"$WS" --mod http_debug
# 默认浏览器地址 http://127.0.0.1:32324；统计默认关闭。
```

#### 先预载全局段再启动Telnet（可重复--conf）

##### 标题

先预载全局段再启动Telnet（可重复--conf）

##### 适用语言/范围

sh

##### 错误码/代码

```sh
WS=$(make -s print-ws-path)
"$WS" --conf app.ini --conf local.yaml --mod telnet_debug
# 有CONFIG时：先CONFIG.conf_files，再按--conf顺序覆盖整段。
```

### 实现来源

src/main.c

### 源码溯源

- `src/main.c`；SHA-256 `e58d61e7d8f704d42afba9d400ada531a9c5a8cec7ca6311bc7a15331c418134`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime)。


---

## ws --version

实现状态：**implemented**；契约来源：`docs/api/data/runtime.json`，条目 `cli-version`。

### 名称

ws --version

### 完整签名

ws --version

### 分类

命令行

### 用途

查询 ws、Lua 基线、补丁和构建身份。

### 行为与约束

- 与配置文件分开使用。版本信息区分运行时版本、LuaBase、PatchSetID（上游修复）、LocalPatchSetID（WS 本地修复）、PatchSummary、VMBuildID、VM_ABI、HostABI 和 CompilerABI。当前 ManagedVM=false，HotReload=experimental-model-only。
- WS发布版本与编译器language_version、SDK/发布包ws_version及插件版本一致；LuaBase、core_version和ABI仍保留各自实际版本。文本版本输出展示WS自维护编译器核心，不再列出Teal来源版本或提交；来源追踪仍保留在编译器JSON元数据及core/ORIGIN.json中。

### 实现状态

implemented

### 适用语言/范围

Shell

### 参数

#### --version

##### 名称

--version

##### 类型

flag

##### 必填

true

##### 行为与约束

单独输出版本，不创建业务 module。

### 返回值

#### stdout

##### 名称

stdout

##### 类型

text

##### 行为与约束

首行为 ws <VERSION>，VERSION来自仓库根统一版本文件并在构建时嵌入；后续逐行列出实际构建字段。

#### exit_code

##### 名称

exit_code

##### 类型

integer

##### 行为与约束

正常为 0。

### 失败方式



### 限制与注意

- 实验模型能力不等于业务 VM 已支持完整热更新。
- 当前基线为 Lua 5.5.1 + 4 项上游修复 + 1 项独立锁定的 WS 本地 OOM 修复；VM_ABI=lua55-ws-runtime-v1，HostABI=ws-native-sdk-v1。官方 vendor 保持不变，本地修复不冒充已提交或已采纳的上游补丁。

### 具体示例

#### 核对部署版本

##### 标题

核对部署版本

##### 适用语言/范围

sh

##### 错误码/代码

```sh
WS=$(make -s print-ws-path)
"$WS" --version
# LuaBase=5.5.1
# ManagedVM=false
```

### 实现来源

src/runtime.c

### 源码溯源

- `src/runtime.c`；SHA-256 `b703391525cdf163a20e110808c5229cec9cafed13e8ee80ed949017ede1e58e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime)。


