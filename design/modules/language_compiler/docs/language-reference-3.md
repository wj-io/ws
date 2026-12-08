> 来源 docs/language/data/language.json；保留全部字段与规则。

- 内置WS来源是当前二进制旁../modules/ws/telnet_debug/current的真实部署代，不是嵌入二进制的文本，业务module_paths.ws不能替换它。CLI别名与重复项复用同一单例；配置不能使用保留系统名声明业务module。无配置时配置基目录为调用cwd，不捕获cwd为业务源码。
- 管理脚本的运行权限来自精确目标VM，不继承管理实例权限。WS目标使用原入口owner和相对导入锚点；没有WS入口的C module仅允许内置API和catalog类库。直接exec可单行或以.end提交多行，不需要脚本文件或admin_script_root配置；execfile保留为可选兼容入口。
- 内部ws-admin-dynamic-0.1 profile不向普通check/build开放。保留WS词法、类型标注和默认初始化；未知目标global及项目require结果保守为动态，已知SDK参数类型/数量和显式类型冲突仍检查。不能把这称为production完整类型保证或严格非空。
- 脚本通过内存封存编译，不执行编译期import、不读取当前磁盘业务实现、不发布generation。运行时建立managed Task，允许module.call/sleep/NIO按框架规则等待；不自动访问已有函数的local/upvalue。
- 原始WS字节、Lua哈希、行与binding映射作为独立附件保留到VM关闭；保存到全局的新闭包后续仍可正确映射。附件每VM有64条/4MiB上限，不覆盖原业务capture。
- 统计默认关闭，执行脚本时才启用该次预算和临时allocator包装。只有stats on才开启额外CPU计时与按需内存指标；这两个开关与管理权限分开。
- HTTP工作台的options.echo_print默认true，print同时作为有界页面output和尽力回显到WS进程stdout；设false仅关闭stdout回显。原生admin.exec/exec_file默认false，不能因Web默认值改变所有管理调用。回显只使用捕获预算内的新print字节，不额外输出返回值、不经过ws.log路由，stdout满/关闭/错误不改变脚本捕获或成功状态。
- Web提交可携带顶层expected_incarnation正安全整数；原生入口原子校验并绑定目标VM世代，避免同名重启后执行到新VM。换代返回HTTP409/ADMIN_INSTANCE_CHANGED且uncertain=false；NO_INSTANCE/MODULE_NOT_READY/INSTANCE_ACTION_BUSY同样明确本次未执行。浏览器全部module模式为每个快照目标分别设置预期世代。

#### 具体示例

### 终端输入，不是普通业务build入口

#### 标题

终端输入，不是普通业务build入口

#### 适用语言/范围

text

#### 错误码/代码

```text
exec room#7 -- local m=require("ws.module"); print(m.self()); return 6*7
stats on
cpu 500
stats off
```

#### 限制与注意

- 执行失败不回滚业务状态、MQ和外部副作用。预算是协作边界，不能强抢阻塞C或恶意非yieldable清理循环；不是资源沙箱。

### 独立C能力库与声明发布

#### id

framework-native-capabilities

#### 标题

独立C能力库与声明发布

#### section

框架规则

#### 实现状态

implemented

#### 用途

ws.net/ws.bytebuf/ws.wcp使用独立wsio动态库，编译器与编辑器读取同一可信catalog。

#### 行为与约束

- ws.net、ws.bytebuf和ws.wcp的声明由clib/wsio/extension.json登记的wsio-v1宿主适配器授权，仅server/test环境可执行导入；仅类型声明不会装载或初始化原生库。SDK索引记录provider、版本、ABI和能力身份，VSIX只含声明与索引。
- check/build、SDK生成及编辑器不dlopen原生库。服务启动时加载bin/ws相邻lib/libwsio.so（Linux）或libwsio.dylib（macOS），校验描述符、精确版本、能力表尺寸、公开结构布局与函数指针；缺失或不兼容会失败。
- 框架能力库、VM内lualib静态类库与具有MQ身份的C/WS module分别维护。当前通用扩展入口支持版本化纯C能力表；第三方WS API工厂和调度器插件仍待实现，不能只写.wd或manifest伪造运行时实现。

#### 具体示例

### 构建并发布独立能力包

#### 标题

构建并发布独立能力包

#### 适用语言/范围

sh

#### 错误码/代码

```sh
BUILD_DIR=$(make -s print-build-dir)
make -C clib/wsio
make framework-extensions
# "$BUILD_DIR/extensions/native/wsio/" 内包含库、头文件、SDK和API数据
```

#### 限制与注意

- 所有module继续通过现有ws.net/ws.bytebuf/ws.wcp API使用；跨VM共享pin与COW规则保留。
- 已接受的库驻留到进程退出，原生升级需重启；不等于WS业务代码已实现完整热更新。

### 本机与双系统构建

#### id

language-build-targets

#### 标题

本机与双系统构建

#### section

构建与发布

#### 实现状态

implemented

#### 用途

默认make等同make build，生成本机完整开发产物；make native只更新原生，make all编排macOS与Linux目标。

#### 行为与约束

- 默认make等同make build，完整构建本机开发产物；显式make native只更新本机原生产物。make all请求macOS+Linux，make macos/make linux可单独选择系统。Linux默认arm64，也可通过LINUX_ARCH=x86_64或all选择。
- make build等同native stubs docs vscode-extension：一次生成ws、独立动态库与具名module、SDK/编辑器声明、API与WS语言离线HTML，以及WS Language和兼容WS Lua Debug两个VSIX。默认make使用同一入口，原生编译保持增量行为；本机完整构建不启动Linux容器。
- all/macos/linux使用固定目标目录，拒绝命令行或环境显式BUILD；默认make、build/native、测试与清理仍支持精确BUILD覆盖，make build BUILD=build/custom-native将本机原生产物和VSIX输出到该目录，不追加平台名。SDK、声明和HTML继续更新仓库约定的统一目录。
- WS编译/SDK声明与原生二进制不是同一目标：各系统的ws、独立能力库、具名原生module、VSIX与发布包在build/<target-platform>；共享build/examples仅保存WS/Lua文本产物。
- macOS需要本机工具链及Apple SDK；当前Linux主机无远程Mac builder，all/macos请求明确失败。Linux目标由已启动的Podman/Docker在Debian bookworm容器中执行native，不将macOS二进制改名为Linux产物。
- 首次builder镜像准备可能联网拉基础镜像和系统工具；项目源码不fetch，实际源码构建使用network none与UID:GID映射。编排器不自动启停VM。
- MACOS_/LINUX_工具链变量分开，BUILD_JOBS默认4。--plan仅展示JSON，不是编译成功；实际产物需通过格式、CPU和平台标记验证，任一目标失败整体非零。清理生成物不删除容器镜像/引擎缓存。

#### 具体示例

### 一次生成本机完整开发产物

#### 标题

一次生成本机完整开发产物

#### 适用语言/范围

sh

#### 错误码/代码

```sh
make -j4
# 等价命令：make -j4 build
WS_VERSION=$(make -s print-version)
BUILD_DIR=$(make -s print-build-dir)
WS=$(make -s print-ws-path)
"$WS" --version
# API: docs/api/index.html；语言手册: docs/language/index.html
# VSIX: "$BUILD_DIR/extensions/ws-language-$WS_VERSION.vsix"
# 兼容插件: "$BUILD_DIR/extensions/ws-lua-debug-$WS_VERSION.vsix"
# 精确覆盖本机构建目录：
make -j4 build BUILD=build/custom-native
```

### 本机开发与双系统构建

#### 标题

本机开发与双系统构建

#### 适用语言/范围

sh

#### 错误码/代码

```sh
make native # 只更新本机原生产物
# 用户先准备并启动容器引擎
make all LINUX_ARCH=arm64 CONTAINER_ENGINE=podman BUILD_JOBS=4
python3 tools/build_all.py --target all --linux-arch arm64 --plan
```

#### 限制与注意

- 原生CI分别在macOS与Linux runner执行native/test，不要求Linux runner拥有Apple SDK；单Mac的双系统编排另行验证。

### 源码导航、函数定义与引用

#### id

editor-code-navigation

#### 标题

源码导航、函数定义与引用

#### section

编辑器与调试

#### 实现状态

implemented

#### 用途

在项目源码和SDK中跳转定义、搜索符号、查看文档及函数参数，读取当前编辑内容。

#### 行为与约束

- F12、Ctrl/Cmd+点击及右键“查看定义”定位静态可确定的函数、变量、参数、类型与字段；同文件普通局部函数、record、表导出和静态require导入成员均可参与导航。通过Outline或Ctrl/Cmd+Shift+O查看文件符号，通过Ctrl/Cmd+T搜索工作区符号。
- 悬停显示WS签名及相邻EmmyLua文档注释；函数调用内提供参数提示，Ctrl/Cmd+Shift+Space可手动触发。局部名称和可确定的记录/表/导入成员提供补全；查找引用及文档高亮按已解析声明绑定识别同名符号。
- 索引解析当前打开文档的未保存内容，并随编辑更新；磁盘文件由工作区索引读取。该过程只读，不执行require、业务代码或生成指令。编译器诊断仍按保存后的磁盘内容检查，导航结果不是编译成功证明。
- 跨文件解析遵守wsLanguage.projectRoot和最近package.wd归属。同module的私有源码可互引，public代码不能反向引用private；多个不同候选路径同时存在时保留歧义，不能任选同名文件。普通业务不能借导航导入*.test.ws或*.gen.ws。
- 项目.ws实现与.wd声明按类型导入/值导入规则选择；package.wd只作为归属元数据。SDK与登记类库继续使用实际发布声明，查找符号不表示当前profile或目标VM已获得运行权限。
- 仓库包含多个独立源码项目。使用导航示例时将wsLanguage.projectRoot设为examples/ws_language/modules，打开client/navigation_demo.ws；默认工作区根不能替代该示例实际编译根。

#### 具体示例

### 本地函数和跨文件导入成员

#### 标题

本地函数和跨文件导入成员

#### 适用语言/范围

ws

#### expect

pass

#### 错误码/代码

```ws
local helper = require("helper")

--- 调用公共helper；可从helper.greet跳转到定义。
---@return string @问候语。
local function run(): string
   return helper.greet("Ada")
end

return {run=run}
```

#### files

##### helper.ws

--- 为名称生成问候语。
---@param name string @用于显示的名称。
---@return string @问候语。
local function greet(name: string): string
   return "Hello, " .. name
end

return {greet=greet}

### 选择示例的真实项目根

#### 标题

选择示例的真实项目根

#### 适用语言/范围

json

#### 错误码/代码

```json
{"wsLanguage.projectRoot":"examples/ws_language/modules"}
```

### 显式编译检查导航示例

#### 标题

显式编译检查导航示例

#### 适用语言/范围

sh

#### 错误码/代码

```sh
WS=$(make -s print-ws-path)
"$WS" check --project examples/ws_language/modules client/navigation_demo.ws
```

#### 限制与注意

- 工作区符号搜索可发现文件中的定义，但不会改变当前文件的导入权限。
- 动态表键、复杂元表和无法确定的运行时赋值保持未知；当前不提供重命名、调用层次结构或完整语义LSP，不宣称与EmmyLua所有功能等价。
- 调试器读取运行VM捕获的版本；编辑器代码导航读取正在编辑的源码，两者描述的是各自明确的版本。

#### sources

- https://github.com/EmmyLua/VSCode-EmmyLua

### 安装全局ws命令

#### id

language-installed-command

#### 标题

安装全局ws命令

#### section

构建与发布

#### 实现状态

implemented

#### 用途

make install仅部署本机运行时到用户前缀，安装后可通过PATH使用同一ws工具链。

#### 行为与约束

- 在仓库执行make install，先完成本机native构建，再把ws、运行库及C/WS具名module安装到默认$(HOME)/.local前缀。入口为~/.local/bin/ws，运行时位于~/.local/share/ws。默认make/build仍只生成开发产物，不执行安装。
- 编译器和框架SDK已嵌入可执行文件，安装后的ws check/build/run/test等命令无需依赖源码仓库中的外置SDK。外置声明、stubs、HTML和VSIX不随运行时安装；WS项目、配置与cwd由应用自身指定。
- 用户版本入口统一为PREFIX/share/ws/releases/<VERSION>，不追加平台或哈希；它相对链接到内部隐藏的../.builds/<digest>不可变快照，current相对链接到releases/<VERSION>。PREFIX/bin/ws链接到share/ws/launcher，由launcher固定物理快照的绝对路径后exec其中的bin/ws，保持参数、cwd和进程信号。
- 安装前校验源码VERSION、构建信息与二进制一致性，平台和内容身份保留在清单中，内容摘要也用于内部隐藏快照目录。同版本重装可原子更新版本入口并切换current，旧快照继续保留；此前受管理的长目录名安装也不自动删除。只更新安全的受管理安装，不覆盖未知内容。默认安装不链接回源码/build，清理项目生成物不影响默认安装。
- PREFIX可改为其它安装前缀，BUILD仍按本机精确目录覆盖。安装器不修改shell配置；如PREFIX/bin不在PATH，按提示加入该目录，VSCode也应继承相同PATH或显式配置wsLanguage.compilerPath。

#### 具体示例

### 默认安装与编译器版本查询

#### 标题

默认安装与编译器版本查询

#### 适用语言/范围

sh

#### 错误码/代码

```sh
make install
export PATH="$HOME/.local/bin:$PATH"
ws --version
ws check --version --json
```

### 为另一个前缀安装运行时

#### 标题

为另一个前缀安装运行时

#### 适用语言/范围

sh

#### 错误码/代码

```sh
make install PREFIX="$HOME/tools/ws" BUILD=build/custom-native
"$HOME/tools/ws/bin/ws" --version
```

#### 限制与注意

- 安装不重启已有业务进程，也不执行运行中代码热更新。
- 完整安装参数和错误行为见API手册的make install条目。

#### sources



### 后台源码重启与原启动参数

#### id

language-module-restart

#### 标题

后台源码重启与原启动参数

#### section

运行时与部署

#### 实现状态

implemented

#### 用途

运行中直接请求精确实例重启：先准备新来源，成功后新VM按原参数初始化；状态与旧协程不保留。

#### 完整签名

module.restart(instance_name) → instance_name（仅接纳）；restart_sources[定义名]={project_root,build_root?}

#### 行为与约束

- 可对READY、STARTING、QUIESCING、CLOSED或FAILED实例直接restart，无需先stop；LOADING/原生closing拒绝。每Runtime最多一个后台源码准备任务，同实例重复RESTART_PENDING，其它准备占位RESTART_BUSY。当前实例可在底层API中请求自身重启，由调度器安全边界提交；Web后台仍保护自身，不开放页面自停/自重启。
- 接纳后restart_pending=true，旧READY在准备期间继续处理业务，state/incarnation仍为旧值。后台只捕获和检查/编译候选，不执行入口；失败清pending、记录最多2047字节restart_error并保留旧VM。成功才安全关闭旧VM与旧任务/MQ/RPC/net，创建新VM和新incarnation，以保存的原实例startup_args重新init，name/#id保持。
- restart_sources只在可信启动配置中按定义名登记，最多128项，project_root必需、build_root可选，启动时按配置目录保存绝对选择路径，后台准备时解析真实项目根；缺省输出project_root/.ws-restart/<定义名>。只编译原entry_script普通.ws（普通目录WS为main.ws），server生产profile，独立缓存并按报告build_id固定代，不覆盖共享生产output。拒系统catalog保留名、c.及已知native定义，不能借配置替换内置管理代码或C库。
- 重启缓存按真实路径隔离：不同定义不能共用同一真实build_root，缓存根不能等于或包含进程初始source_root/各Definition.source_root，不能位于内置系统catalog内部或包含其目录；项目输入/输出所有权继续由编译器检查。隔离冲突在后台以RESTART_CACHE_CONFLICT报告，不可解析的缓存路径或末级符号链接以RESTART_CACHE_PATH报告，旧VM保留，不改配置或已有发布current。
- 普通WS入口从保存的原source_root或源码catalog重新准备最新代码；显式编译目录继续刷新已发布代。不从WSMP1/display路径、manifest中的原始根或HTTP请求推导额外读取权限。编译和loader继续检查package.wd的module/public边界，不读取别的VM堆，不继承管理调用者权限。
- pending覆盖自动退避、后台准备、切换和新init的STARTING；进入READY或FAILED后结束，成功清错。新init失败已关闭旧VM，不承诺回滚初始化副作用；stop取消未提交准备会立即清pending并记录RESTART_CANCELLED，后台编译只丢结果而不能强制中断。
- auto_restart仍遵守原退避/次数，但同样使用新来源。C动态库保持驻留，只重建原生实例；WS测试框架保持原捕获身份及profile限制。共享数据最后发布值不因重启隐式清空。完整保状态热更新继续未实现，不将重启、重新init或取消旧协程描述为热更新。
- 入口可提供shutdown(reason)关闭回调，默认导出名shutdown，可用shutdown_export更改。shutdown_timeout_ms默认5000ms、范围1..60000；字段来自定义或首次module.load，不能后续改写定义。候选准备成功才在旧VM/旧源码捕获中执行回调，旧VM完整关闭后新init才开始。
- 回调在QUIESCING中是独立managed task，可以sleep/call其它module，不能继续接纳新业务。正常回调完成后取消剩余旧任务并清理全部资源；回调报错/超时同样强制关闭并继续新init。shutdown_pending表示回调未结束；shutdown_error保留上一关闭错误，下一次关闭开始清空，新READY仍可保留警告。没有shutdown的普通stop继续兼容排空；fatal/OOM/初始化失败/进程销毁不调用不可靠业务回调。
- 相关失败都以日志名ws.module的error级记录，包含精确module、编号、旧/新incarnation和阶段；遵守日志配置，日志自身失败有stderr兜底。callback返回值忽略；纯Lua执行和协程等待受回调预算限制，阻塞C调用与finalizer不能安全抢占。

#### 参数

### instance_name

#### 名称

instance_name

#### 类型

string

#### 必填

true

#### 行为与约束

精确实例名，不按裸组负载均衡；多例使用#id。返回名称仅表示接纳，不等待编译/初始化完成。

### restart_sources

#### 名称

restart_sources

#### 类型

可信配置map

#### 必填

false

#### 默认值

{}（刷新已发布来源）

#### 行为与约束

最多128个定义名→project_root/build_root映射，不是restart或HTTP参数；project_root存在，build_root缺省项目/.ws-restart/定义名。

### status.restart_pending / restart_error

#### 名称

status.restart_pending / restart_error

#### 类型

boolean / string|nil

#### 必填

false

#### 默认值

false / nil

#### 行为与约束

以module.status/admin.status查询；失败文本最多2047字节。结合state及incarnation判断完成，原READY不表示已切换。

### shutdown_export / shutdown_timeout_ms

#### 名称

shutdown_export / shutdown_timeout_ms

#### 类型

string / integer 1..60000

#### 必填

false

#### 默认值

shutdown / 5000ms

#### 行为与约束

定义或首次load的关闭函数名与等待预算；回调接收stop/restart。

### status.shutdown_pending / shutdown_error

#### 名称

status.shutdown_pending / shutdown_error

#### 类型

boolean / string|nil

#### 必填

false

#### 默认值

false / nil

#### 行为与约束

关闭回调状态与最多2047字节独立诊断；成功新READY不清掉上一关闭警告。

#### 失败方式

### RESTART_PENDING / RESTART_BUSY / MODULE_BUSY

#### 错误码/代码

RESTART_PENDING / RESTART_BUSY / MODULE_BUSY

#### 行为与约束

重启尚未结束、准备槽占用或目标正LOADING/closing，登记失败。

### restart_error

#### 错误码/代码

restart_error

#### 行为与约束

异步来源/编译/新init错误或RESTART_CANCELLED；准备失败保留旧VM，新init失败不能回滚旧状态。

### restart_error=RESTART_CACHE_CONFLICT

#### 错误码/代码

restart_error=RESTART_CACHE_CONFLICT

#### 行为与约束

重启缓存真实路径与其它定义缓存、初始发布来源或项目输入冲突，后台准备失败并保留旧VM；不是修改启动配置或已完成代码切换。

### SHUTDOWN_TIMEOUT / shutdown callback error

#### 错误码/代码

SHUTDOWN_TIMEOUT / shutdown callback error

#### 行为与约束

写shutdown_error和ws.module日志，强制关闭旧VM及资源后仍启动新实例；不让新init与旧关闭重叠。

#### 具体示例

### WS：向已运行实例提交重启

#### 标题

WS：向已运行实例提交重启

#### 适用语言/范围

ws

#### 错误码/代码

```ws
local m=require("ws.module")
local type T=require("ws.types")
return {init=function()
 local name=m.restart("room#17")
 local info=m.status(name)
 if info is T.WsModuleStatus then print(info.restart_pending,info.restart_error) end
end}
```

#### expect

pass

### 可信runtime.ws配置片段：原项目可重新编译

#### 标题

可信runtime.ws配置片段：原项目可重新编译

#### 适用语言/范围

text

#### 错误码/代码

```text
restart_sources={
 room={project_root="modules",build_root="../../build/restart/room"},
}
-- 插入runtime.ws根table；原定义entry_script="room/main.ws"。
-- 不提供映射时先ws build发布，再restart刷新原current。
```

### WS：旧VM的异步关闭清理

#### 标题

WS：旧VM的异步关闭清理

#### 适用语言/范围

ws

#### expect

pass

#### 错误码/代码

```ws
local m=require("ws.module")
local log=require("ws.log")
local function shutdown(reason:string)
 log.info("app","shutdown_reason",reason)
 m.sleep(10) -- 可等待清理，受shutdown_timeout_ms预算约束
end
return {shutdown=shutdown}
```

#### 限制与注意

- 每实例实际启动参数由框架保存；业务对Lua参数table的修改及磁盘配置修改不会自动成为重启参数。
- 源码刷新仅作用于指定实例，其它VM继续使用自己的不可变capture；准备/编译失败不先中断仍READY的业务。

#### sources

- ../api/index.html#module-restart
- ../api/index.html#config-restart-sources

### HTTP 组件与 React 调试后台

#### id

language-http-debug

#### 标题

HTTP 组件与 React 调试后台

#### section

运行时与部署

#### 实现状态

implemented

#### 用途

业务使用同VM HTTP组件；管理界面覆盖实例、日志、统计和按精确世代的单/全部VM执行WS代码。

#### 行为与约束

- ws --mod http_debug在没有已接受http_debug段时可按默认值启动http://127.0.0.1:32324；也可module.load("ws.http_debug",{args={port=8081}})。全局段高于显式args。启动日志输出实际端口，默认统计关闭。
- ws.http是基础类库组件，http.listen(options,handler)在当前module VM内监听并直接调用handler，无强制MQ跳转；可创建多个listener。ws.http_server仅是可选的多例MQ适配module，将固定路由转发到其他业务module。
- React资源离线封存在module构建代；默认make不运行npm或访问网络。修改前端后执行make web-debug更新受哈希验证的dist及assets.ws；运行环境不需要Node。
- JSON类库require("json")注册为真实lualib；编译器/SDK/VSIX自动包含json.wd，不以声明代替运行实现。
- ws.http_debug直接用ws.http基础组件在自己的VM处理HTTP，私有回调不对MQ开放；可信系统来源自动获得ws.admin，不授予其他业务module权限。
- WS工作台可选择单个精确实例或“全部 module（当前 READY 实例）”。全部执行在点击时封存已加载列表的name/incarnation/state快照，包含系统、C、单例及多例的每个实例；只对READY目标各发送一次原有/exec或/exec-file请求，非READY列为跳过，不提供新的bulk HTTP端点。
- 单/全部模式都将快照incarnation作为请求顶层expected_incarnation传入原生执行入口。世代不匹配时HTTP409/ADMIN_INSTANCE_CHANGED且error.uncertain=false，目标不存在、不就绪或生命周期忙也明确未执行；不会在Web层仅预查后执行到同名新VM。
- HTTP options.echo_print默认true，工作台“同时将 print 输出到进程终端”默认勾选；有界print捕获仍在页面显示，并尽力写WS进程stdout。设false只关闭终端回显。原生admin.exec默认false；回显不额外输出返回值、不经过ws.log，stdout错误/满/关闭不影响捕获或脚本结果。多个VM的终端输出可能交错，页面按目标分别展示。
- 全部执行最多4并发，单目标失败继续其它目标。时间、指令和内存仍是每VM独立预算；批次文本输出总预算1MiB。N为快照READY数，每目标max_output_bytes=min(用户设定,max(1024,floor(1048576/N)))；N=0不发请求。当前实例列表最多1000项。页面保留的output/values/error文本也总计限1MiB，按UTF-8边界截断，逐实例显示结果/错误/跳过/未知。
- 点击“停止调度”、离开工作台或卸载页面只停止未开始目标并结束浏览器等待；在途目标标为结果未知，服务器任务和副作用可能继续，不回滚已完成目标。所有POST均不自动重试，整批不是事务或跨module一致性快照。
- Module页面允许直接重启运行中实例；请求仅接纳后台准备，准备时旧READY继续工作，结合restart_pending/restart_error和incarnation追踪切换。失败准备保留旧VM，成功后按原实例args新建VM；新init失败无法回滚。页面start按钮仍限单例；module.start支持已登记多例并可指定精确名称，当前后台不能通过页面自停/自重启。
- 完整热更新仍未实现，hot-update接口返回501，不用重启冒充热更新。Web 已支持通过 ws.admin.profile 对精确实例进行100..1000000ms的WS/Lua指令栈采样；到时在安全点自动停采并卸载hook，不采集时不安装采样hook。指令样本火焰图不是等时间CPU采样；默认同时通过调用hook提供函数CPU时间、实际调用进入与完整返回次数，function_metrics=false可仅指令采样。函数CPU来自线程时钟并包含采集开销，挂起经过时间不等于IO时间；长C调用可延迟停止。
- 每次init先建立host=127.0.0.1、port=32324、max_clients=32、allowed_hosts空数组、token=nil的默认值，复制原load args，再用conf.load_section("http_debug",对象)读取当前Runtime全局段，最后严格configured校验并bind；优先级为默认值 < load args < [http_debug]。CLI --mod没有module参数，但同样读取全局段。
- 只有CONF_SECTION_NOT_FOUND可忽略并沿用默认值/原args；其它读取错误、未知字段、非法类型/范围或Host/token安全检查失败均拒绝启动。仅init读取一次，文件reload或后续缓存更新不会在线修改监听地址、端口、token或allowed_hosts；对已READY单例重复load不重新初始化。restart保留最初原args并重新读取最新缓存；段不存在时回到原args/default，若其它文件仍有同名段则按缓存整段回退规则选择。
- 启动根conf_files和可重复--conf在任何module前预载，根列表先于CLI列表；相对CONFIG目录，无CONFIG时cwd。业务conf.load/open及已提交File:reload也会发布全局来源，须在本module init前成功接受。读段本身无文件I/O、MQ或yield，返回本VM快照；所有module可读取缓存字段，包括token，不提供秘密隔离。
- 应用也可module.load("http_debug")，归一为同一可信ws.http_debug单例并返回全名；http_server/telnet_debug同样只按真实系统catalog归一。普通业务未知短名仍报INVALID_EXTENSION_NAME。
- Module总览右侧第4张“CPU / 内存采集”卡提供显眼的“开启采集/停止采集”文字按钮，列表上方也有同功能引导条。按钮切换当前进程全部module的资源统计；默认关闭，打开页面不自动开启。未开启先显示引导，开启后CPU须至少两个有效样本才能形成区间，隐藏页面只暂停浏览器轮询，不自动关闭已开启统计。
- 前端实际操作、请求与执行失败进入持久错误弹窗，显示操作、可用目标实例、错误code/message、HTTP状态与uncertain；这些是页面诊断信息，不是新增HTTP错误返回字段。轮询、成功操作、登录成功、页面切换或定时器都不清除；只通过“关闭错误”×、“关闭此错误（下一项）”或Escape关闭当前项，点遮罩不关闭，并可复制错误详情。未知结果/脚本失败仍提示副作用可能发生，POST不自动重试。

#### 完整签名

ws --mod http_debug [CONFIG.ws]；ws.http.listen(options,handler) → 本VM handler；WS工作台 → 每实例带expected_incarnation的POST

#### 参数

### expected_incarnation

#### 名称

expected_incarnation

#### 类型

integer|nil

#### 必填

false

#### 默认值

HTTP省略时按原生入口绑定的当前世代

#### 行为与约束

/exec与/exec-file请求body的顶层可选字段，1..9007199254740991；工作台单/全部执行均携带目标快照世代，由原生入口原子校验。

### options.echo_print

#### 名称

options.echo_print

#### 类型

boolean

#### 必填

false

#### 默认值

HTTP true；原生admin接口 false

#### 行为与约束

同时回显预算内安全print至进程stdout；false仍返回页面output，不改变日志配置，不额外输出返回值。

### 全部module并发/文本总额

#### 名称

全部module并发/文本总额

#### 类型

UI固定限制

#### 必填

false

#### 默认值

4 / 1048576字节

#### 行为与约束

按点击时READY数量分配每实例输出预算，非READY跳过，逐实例结果显示；不是可发送给服务端的bulk参数。

#### 失败方式

### HTTP409 / ADMIN_INSTANCE_CHANGED / NO_INSTANCE / MODULE_NOT_READY / INSTANCE_ACTION_BUSY

#### 错误码/代码

HTTP409 / ADMIN_INSTANCE_CHANGED / NO_INSTANCE / MODULE_NOT_READY / INSTANCE_ACTION_BUSY

#### 行为与约束

目标世代或生命周期前提不符，uncertain=false，明确本次脚本未执行；批次继续其它目标。

### 超时 / 结果未知 / 停止调度

#### 错误码/代码

超时 / 结果未知 / 停止调度

#### 行为与约束

已提交的脚本可能继续并产生副作用，停止浏览器等待不等于服务器取消；POST不自动重试。

#### 限制与注意

- 执行编辑器提交的是源码，直接在选定module VM中执行；系统/C目标保持自身权限，没有WS入口的C module只能导入内置API与登记类库。错误与超时不回滚已发生的副作用。
- 远程bind必须配置至少16字节token；默认回环可不配置，Host/Origin与自定义请求头仍须通过。
- Web统计曲线最多保存120点，CPU基线跨统计代或VM世代时失效；停止、重启与热更新分别描述。
- allowed_hosts要求plain稠密字符串数组，每项1..255字节、最多32项。空默认数组下，INI单项allowed_hosts=debug.example.test或空值不能自动推断为数组，会在配置转换阶段失败；逗号分隔多项可用，已有非空args数组时单项也可按默认元素类型转换。为保持用法一致，推荐YAML显式sequence，即使只有一项也用列表；YAML allowed_hosts: []可清空来自args的列表。
- token始终应显式写为字符串：INI token="000123"保留前导零；无原args.token时未加引号的纯数字会自动推为number并被严格校验拒绝，YAML也建议加引号。YAML null沿conf既有语义删除合并键，随后configured回到框架该字段默认值，而不是回原args：host/port恢复127.0.0.1/32324，token无、allowed_hosts空数组；最终非回环强token安全检查仍适用。
- 错误队列最多32项，重复轮询错误合并计数，超过容量明确显示计数提示而非无限保存详情；Tab在弹窗内循环焦点。纯浏览器失败仅向console.error写固定安全metadata，没有额外服务端上报端点或服务端日志保证。
- HTTP后台实际失败通过日志名http_debug的ERROR记录event=operation_failed，覆盖HTTP请求拒绝/异常、WS执行结果失败、日志操作结果失败、响应编码超限、MQ伪调用拒绝，以及后续状态查询观察到的module/restart/shutdown错误；HTTP200也可能包含执行或观察失败。记录只包含固定方法/路由/阶段/安全错误码、合法目标和世代、status/uncertain及常量summary，不复制原始错误、headers/query/body/token/source/args或业务输出/返回值。
- 生命周期错误按精确实例、incarnation、阶段和错误是否存在去重；同世代同阶段错误持续存在不反复输出，消失后重现可再记。观察缓存最多1024项，每次/state清除已消失实例；后台准备请求接纳成功不当场伪记失败，后续观察实际状态。
- HTTP module中的日志调用受保护且best effort，遵守既有筛选/目的地；日志抛错、nil,error或被过滤不改变原HTTP/脚本结果，也不print、不递归日志或重执行业务。WS没有公开安全stderr接口，此层不宣称有stderr兜底；框架module.load自己的ws.module日志边界另行处理。

#### 具体示例

### 启动后按需加载Web后台

#### 标题

启动后按需加载Web后台

#### 适用语言/范围

ws

#### 错误码/代码

```ws
local m=require("ws.module")
return {init=function()
   m.load("ws.http_debug",{args={host="127.0.0.1",port=8081}})
end}
```

#### expect

pass

### 在全部READY实例执行同一段WS源码（工作台操作，不是业务文件）

#### 标题

在全部READY实例执行同一段WS源码（工作台操作，不是业务文件）

#### 适用语言/范围

text

#### 错误码/代码

```text
WS工作台 → 目标实例：全部 module（当前 READY 实例）
local m=require("ws.module")
print("当前实例",m.self())
return m.self()

保留终端print勾选 → 全部执行
需要停止剩余调度时点击“停止调度”；在途目标显示结果未知。
```

### debug.yaml：HTTP启动参数及显式sequence

#### 标题

debug.yaml：HTTP启动参数及显式sequence

#### 适用语言/范围

yaml

#### 错误码/代码

```yaml
http_debug:
  host: "127.0.0.1"
  port: 8081
  max_clients: 16
  token: "replace-this-debug-token"
  allowed_hosts:
    - "debug.example.test"
```

### debug.ini：不把单项文本误作数组

#### 标题

debug.ini：不把单项文本误作数组

#### 适用语言/范围

ini

#### 错误码/代码

```ini
[http_debug]
host=127.0.0.1
port=8081
max_clients=16
token="replace-this-debug-token"
# 省略allowed_hosts，保持默认空数组；需要列表时优先YAML。
```

### 先预载段再启动Web后台

#### 标题

先预载段再启动Web后台

#### 适用语言/范围

sh

#### 错误码/代码

```sh
WS=$(make -s print-ws-path)
"$WS" --conf debug.yaml --mod http_debug
# 浏览器访问 http://127.0.0.1:8081，输入示例令牌。
# 也可改用 --conf debug.ini；两者择一。
```

### WS运行配置：声明预载文件（随后ws --mod http_debug runtime.ws）

#### 标题

WS运行配置：声明预载文件（随后ws --mod http_debug runtime.ws）

#### 适用语言/范围

ws

#### 错误码/代码

```ws
-- runtime.ws；debug.yaml位于该配置文件目录。
return {
   conf_files={"debug.yaml"},
   modules={},
   start={},
}
-- 启动：ws --mod http_debug runtime.ws
```

#### expect

pass

### WS业务启动任务：全局段覆盖load args

#### 标题

WS业务启动任务：全局段覆盖load args

#### 适用语言/范围

ws

#### 错误码/代码

```ws
local module=require("ws.module")
local conf=require("ws.conf")
return {init=function()
   local defaults: {string:any} = {}
   local ok,err=conf.load("debug.yaml",defaults)
   assert(ok,err)
   -- 文件段port=8081高于本次args.port=8082。
   module.load("ws.http_debug",{args={port=8082}})
end}
```

#### expect

pass

#### sources

- ../../modules/ws/http_debug/main.ws
- ../../modules/ws/http_server/main.ws
- ../../modules/ws/http_debug/web/src/app.jsx

### WCP可靠UDP与ByteBuf

#### id

framework-wcp

#### 标题

WCP可靠UDP与ByteBuf

#### section

框架与SDK

#### 实现状态

implemented

#### 用途

当前VM直接require ws.wcp，使用原生ByteBuf收发完整消息。

#### 行为与约束

- ws.wcp与ws.net同属wsio原生provider，server/test profile可用，检查/编译不加载动态库。需要运行时部署配套libwsio；.wd本身不创建能力。
- listen不yield，connect/accept/recv/reconnect可yield且需要managed Task；send不yield，只表示本地队列接纳。ByteBuf发送保存可读区快照，不消费原reader；接收为完整只读消息，调用者close。
- reliable/control支持分片，按link独立有序并共享拥塞控制；latest/lossy只支持单datagram，允许丢失。显式重连核对原session token和窗口，不自动新建会话或重放业务。
- 未提供加密/消息认证、自动重连、reset flags、任意Lua datagram layer或消息确认receipt。close不等待排空或通知远端；停止/重启原生回收，不能保留Lua状态。
- 完整运行例子在examples/wcp；参数、范围、预算、错误与所有权以API手册WCP部分为准。

#### 具体示例

### 预期成功：编译期检查WCP与ByteBuf签名，不执行网络操作

#### 标题

预期成功：编译期检查WCP与ByteBuf签名，不执行网络操作

#### 适用语言/范围

ws

#### expect

pass

#### 错误码/代码

```ws
local wcp=require("ws.wcp")
local bytebuf=require("ws.bytebuf")
local type T=require("ws.types")
local function send(peer:T.WsWcpSession): boolean
 local payload=bytebuf.from("hello")

```
