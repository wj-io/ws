# Telnet 系统管理终端：内置系统module

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws.telnet_debug` — 按需启动内置Telnet管理终端。（implemented）

---

## ws.telnet_debug

实现状态：**implemented**；契约来源：`docs/api/data/telnet_debug.json`，条目 `telnet-debug-load`。

### 实现状态

implemented

### 适用语言/范围

WS

### 实现来源

modules/ws/telnet_debug/main.ws

### 返回值

#### instance_name

##### 名称

instance_name

##### 类型

string

##### 行为与约束

module.load在READY后返回精确单例名ws.telnet_debug。CLI在监听任务存续时持续运行，直至等待资源耗尽或发生退出错误。

### 失败方式

#### SYSTEM_MODULE_NOT_BUILT / SYSTEM_MODULE_MODE_CONFLICT

##### 错误码/代码

SYSTEM_MODULE_NOT_BUILT / SYSTEM_MODULE_MODE_CONFLICT

##### 行为与约束

系统部署代无效或请求多例；调用失败，不从业务搜索根放行替代。

#### MODULE_START_FAILED / NET_* / 启动参数错误

##### 错误码/代码

MODULE_START_FAILED / NET_* / 启动参数错误

##### 行为与约束

启动参数、绑定或监听失败按实际Lua/网络错误报告；module.load抛错。通过--mod请求的终端启动失败使进程非零退出。

### 限制与注意

- root conf_files与CLI --conf在任何module前预载，可供CLI --mod telnet_debug立即读取；不自动watch。优先级按字段overlay，选中的全局段本身按文件整段最近提交优先，不拼接其它文件段。
- module.load加载或READY等待失败（含可捕获错误与TIMEOUT）记录ws.module ERROR，operation=module.load、phase=load、target及安全code；不输出参数、原始错误或token，异常/超时语义保持。

### 名称

ws.telnet_debug

### 完整签名

module.load("ws.telnet_debug"[, {args=options}]) -> "ws.telnet_debug"

### 分类

内置系统module

### 用途

按需启动内置Telnet管理终端。

### 行为与约束

- 实现位于modules/ws/telnet_debug，使用独立VM、MQ与socket。module.load等待其READY；也可使用ws --mod telnet_debug [CONFIG.ws]从CLI以默认参数加载，无需应用先编写加载代码。
- module.load只能在managed启动任务或消息处理器等允许等待的位置调用，可能yield至目标READY；不得在require源码准备、普通coroutine或关闭阶段调用。本条options专指外层load选项的args；instance_mode、auto_restart及timeout_ms等外层字段遵循module.load通用契约，系统终端只支持singleton。
- 框架仅对真实内置来源自动授予ws.admin，不要求admin_modules重复授权，也不按名称信任业务代码。统计默认关闭；仅加载终端不会启动CPU计时或额外持续采样。默认监听127.0.0.1:32323，module.load的args可配置端口和资源预算。
- init先绑定监听器，再建立accept子任务并返回；连接在独立managed任务中处理，输入、命令、输出串行。module.stop会关闭监听和会话socket并进入排空。
- 这是高权限运维入口，支持修改日志和在业务VM执行代码。非loopback监听须显式设置口令，Telnet仍是明文协议；通过本机端口或已有安全隧道访问。
- 真实部署路径为BINDIR/../modules/ws/telnet_debug/current，WS源码未嵌入二进制；必须保留其完整构建代。业务module_paths.ws不影响这个固定系统根。仅支持singleton；CLI别名/重复项去重，不重复初始化。
- 无配置启动时配置基目录为调用cwd，业务source_root为空而不捕获cwd；终端只捕获自身真实构建代。监听成功后通过ws.log写日志名telnet_debug的INFO记录，message="telnet_debug listening"，host与port为实际绑定地址；端口0记录系统分配值，不输出口令。日志遵守现有等级、过滤和输出路由，绑定失败不写成功记录。
- 实例状态同时显示shutdown_pending和shutdown_error。前者表示旧VM关闭回调执行中，不能重复启动/重启；后者为独立历史关闭警告，回调失败/超时后强制旧关，新实例仍可成功READY。相关失败均由ws.module错误日志记录。
- 启动选项优先级为内置默认值 < module.load args < Runtime全局[telnet_debug]段。init先按默认/原args构造对象，再load_section覆盖并进行完整端口/token/预算校验；缺段沿用前两层，非法配置使启动失败。所有module可读取该全局段，包括token，不提供秘密隔离。
- 仅init读取全局段；文件reload或缓存切换不会直接改变已运行listener/token。显式restart用保留的原args重新合并当前最新全局段，按正常后台重启/关闭边界生效；不是热更新监听参数。
- module.load("telnet_debug")是同一真实系统catalog项的短别名，在查找/创建前归一为ws.telnet_debug，和全名复用同一单例并返回canonical名称。可信来源校验不放宽，未知短业务名仍拒绝。

### 参数

#### options

##### 名称

options

##### 类型

table|nil

##### 必填

false

##### 行为与约束

module.load外层args中的终端选项，省略使用默认值；init之后还会被全局[telnet_debug]段覆盖。CLI --mod不传args但同样读取全局段；最终字段按下列类型/范围校验，未知/非法值启动失败。

##### 默认值

{}

#### options.host

##### 名称

options.host

##### 类型

string|nil

##### 必填

false

##### 行为与约束

数字IP；默认只监听本机。非loopback地址必须提供至少16字节token；loopback包括127.*及::1的等价完整写法。

##### 默认值

127.0.0.1

#### options.port

##### 名称

options.port

##### 类型

integer|nil

##### 必填

false

##### 行为与约束

0..65535；0由系统分配空闲端口，可通过status查询。

##### 默认值

32323

#### options.token

##### 名称

options.token

##### 类型

string|nil

##### 必填

false

##### 行为与约束

可选登录口令；显式配置不得为空，最长4096字节；非loopback至少16字节。配置后所有连接都需auth。Telnet明文传输，不记录口令。

##### 默认值

nil

#### options.max_clients

##### 名称

options.max_clients

##### 类型

integer|nil

##### 必填

false

##### 行为与约束

并行终端会话上限，1..64。

##### 默认值

4

#### options.idle_timeout_ms

##### 名称

options.idle_timeout_ms

##### 类型

integer|nil

##### 必填

false

##### 行为与约束

一次等待输入的超时，毫秒，1..3600000。

##### 默认值

300000

#### options.write_timeout_ms

##### 名称

options.write_timeout_ms

##### 类型

integer|nil

##### 必填

false

##### 行为与约束

每次最多4096字节写入的超时，毫秒，1..60000；不是整个大响应的总墙钟上限。

##### 默认值

5000

#### options.max_line_bytes

##### 名称

options.max_line_bytes

##### 类型

integer|nil

##### 必填

false

##### 行为与约束

单个输入行字节上限，1..65536。

##### 默认值

8192

#### options.max_output_bytes

##### 名称

options.max_output_bytes

##### 类型

integer|nil

##### 必填

false

##### 行为与约束

单命令终端展示编码后的字节上限，1024..1048576，含截断标记；同时传给管理脚本的输出预算。脚本执行另有时间、指令及内存预算。

##### 默认值

65536

### 具体示例

#### 无需配置文件，默认参数启动

##### 标题

无需配置文件，默认参数启动

##### 适用语言/范围

sh

##### 错误码/代码

```sh
make -j4 native
WS=$(make -s print-ws-path)
"$WS" --mod telnet_debug
# 另一终端：telnet 127.0.0.1 32323
```

#### 在应用启动任务内设置端口

##### 标题

在应用启动任务内设置端口

##### 适用语言/范围

ws

##### 错误码/代码

```ws
local module=require("ws.module")
return {init=function()
 local name=module.load("ws.telnet_debug", {args={host="127.0.0.1",port=2323}})
 print(module.call(name,"lua","status"))
end}
-- 真实内置module无需admin_modules配置。
```

#### 构建并运行现有显式加载示例

##### 标题

构建并运行现有显式加载示例

##### 适用语言/范围

sh

##### 错误码/代码

```sh
make -j4 native
WS=$(make -s print-ws-path)
python3 tools/build_examples.py --only telnet_debug
"$WS" examples/telnet_debug/runtime.ws
# 应用app的init通过module.load加载终端；另一终端连接后可执行exec app。
```

#### 预载最高优先级全局Telnet配置

##### 标题

预载最高优先级全局Telnet配置

##### 适用语言/范围

sh

##### 错误码/代码

```sh
WS=$(make -s print-ws-path)
"$WS" --conf app.ini --mod telnet_debug
# app.ini内容示例：
# [telnet_debug]
# host=127.0.0.1
# port=2324
# max_clients=4
# token="a-visible-token-at-least-16-bytes"
# 全局段覆盖默认值/load args；修改后需成功reload并restart才改监听。
```

#### WS：使用系统短别名加载终端

##### 标题

WS：使用系统短别名加载终端

##### 适用语言/范围

ws

##### 错误码/代码

```ws
local module=require("ws.module")
return {init=function()
 local name=module.load("telnet_debug",{args={port=0}})
 assert(name=="ws.telnet_debug")
 print(module.call(name,"lua","status"))
end}
```

### 源码溯源

- `modules/ws/telnet_debug/main.ws`；SHA-256 `04771fa475bc19067e023eda255e8fa904a380c1373bb621e0266366b277f8de`；[实现归属](http://127.0.0.1:8770/p/ws/?node=telnet_debug)。


