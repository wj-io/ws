# HTTP/Web 系统管理后台：Web 调试管理

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `GET /api/v1/meta` — 读取无需认证的连接元信息。（implemented）
- `ws.http_debug` — 启动 React Web 调试后台。（implemented）
- `GET /api/v1/state` — 读取模块列表、统计状态和引擎能力。（implemented）
- `POST /api/v1/stats` — 显式开启或关闭统计。（implemented）
- `POST /api/v1/log/configure-file` — 读取并应用日志配置文件。（implemented）
- `POST /api/v1/modules/load` — 加载具名扩展module。（implemented）
- `POST /api/v1/cpu` — 在有界间隔内采样CPU。（implemented）
- `GET /api/v1/capabilities; POST /api/v1/hot-update` — 查看真实能力并预留热更新引擎入口。（implemented）
- `POST /api/v1/modules/start|stop|restart` — 管理精确实例生命周期。（implemented）

---

## GET /api/v1/meta

实现状态：**implemented**；契约来源：`docs/api/data/http_debug.json`，条目 `http-debug-meta`。

### 名称

GET /api/v1/meta

### 完整签名

GET /api/v1/meta -> {ok,data}

### 分类

Web 调试管理

### 用途

读取无需认证的连接元信息。

### 实现状态

implemented

### 适用语言/范围

HTTP

### 行为与约束

- 基于 ws.http 基础组件；真实内置 ws.http_debug 的可信来源取得 ws.admin。请求通过本VM私有HTTP回调处理，不开放可伪造的 MQ http_request 接口。
- JSON API 使用 {ok:true,data:...} 或 {ok:false,error:{code,message}}；所有私有请求携带 X-WS-Debug-Request: 1，配置 token 后携带 Authorization: Bearer TOKEN。只允许同源 Origin 和已允许的 Host。

### 参数



### 返回值

#### data.auth_required

##### 名称

data.auth_required

##### 类型

boolean

##### 行为与约束

是否配置了访问令牌。

#### data.version

##### 名称

data.version

##### 类型

string

##### 行为与约束

真实运行版本。

#### data.capabilities

##### 名称

data.capabilities

##### 类型

table

##### 行为与约束

与 capabilities 一致。

### 失败方式

#### 400 / 401 / 403 / 404 / 405 / 415 / 501 / 507

##### 错误码/代码

400 / 401 / 403 / 404 / 405 / 415 / 501 / 507

##### 行为与约束

参数错误、未认证、来源/Host/Origin被拒、资源不存在、方法错误、JSON格式要求、能力未实现或响应预算超限；请求侧网络超时不保证取消已发生的业务操作。

### 限制与注意

- meta 和静态资源公开；仍验证 Host/Origin，不返回token或业务列表。

### 具体示例

#### 读取无需认证的连接元信息。

##### 标题

读取无需认证的连接元信息。

##### 适用语言/范围

text

##### 错误码/代码

```text
GET /api/v1/meta
```

### 实现来源

modules/ws/http_debug/main.ws

### 源码溯源

- `modules/ws/http_debug/main.ws`；SHA-256 `4e5cba5d33deace994b61afd2de1669d7696153b6724eac214df5da655f340d2`；[实现归属](http://127.0.0.1:8770/p/ws/?node=http_debug)。


---

## ws.http_debug

实现状态：**implemented**；契约来源：`docs/api/data/http_debug.json`，条目 `http-debug-load`。

### 名称

ws.http_debug

### 完整签名

module.load("ws.http_debug", {args=options}) -> instance_name

### 分类

Web 调试管理

### 用途

启动 React Web 调试后台。

### 实现状态

implemented

### 适用语言/范围

HTTP

### 行为与约束

- 基于 ws.http 基础组件；真实内置 ws.http_debug 的可信来源取得 ws.admin。请求通过本VM私有HTTP回调处理，不开放可伪造的 MQ http_request 接口。
- JSON API 使用 {ok:true,data:...} 或 {ok:false,error:{code,message}}；所有私有请求携带 X-WS-Debug-Request: 1，配置 token 后携带 Authorization: Bearer TOKEN。只允许同源 Origin 和已允许的 Host。
- 实例状态同时显示shutdown_pending和shutdown_error。前者表示旧VM关闭回调执行中，不能重复启动/重启；后者为独立历史关闭警告，回调失败/超时后强制旧关，新实例仍可成功READY。相关失败均由ws.module错误日志记录。
- 每次init先建立host=127.0.0.1、port=32324、max_clients=32、allowed_hosts空数组、token=nil的默认值，复制原load args，再用conf.load_section("http_debug",对象)读取当前Runtime全局段，最后严格configured校验并bind；优先级为默认值 < load args < [http_debug]。CLI --mod没有module参数，但同样读取全局段。
- 只有CONF_SECTION_NOT_FOUND可忽略并沿用默认值/原args；其它读取错误、未知字段、非法类型/范围或Host/token安全检查失败均拒绝启动。仅init读取一次，文件reload或后续缓存更新不会在线修改监听地址、端口、token或allowed_hosts；对已READY单例重复load不重新初始化。restart保留最初原args并重新读取最新缓存；段不存在时回到原args/default，若其它文件仍有同名段则按缓存整段回退规则选择。
- 启动根conf_files和可重复--conf在任何module前预载，根列表先于CLI列表；相对CONFIG目录，无CONFIG时cwd。业务conf.load/open及已提交File:reload也会发布全局来源，须在本module init前成功接受。读段本身无文件I/O、MQ或yield，返回本VM快照；所有module可读取缓存字段，包括token，不提供秘密隔离。
- module.load("http_debug")是同一真实系统catalog项的短别名，和ws.http_debug在查找/创建前原子归一并复用同一单例，返回ws.http_debug；仍校验固定系统来源和模式。未知短业务名不能按此方式加载。

### 参数

#### options.host

##### 名称

options.host

##### 类型

string

##### 必填

false

##### 默认值

127.0.0.1

##### 行为与约束

数字 IP；非回环地址必须配置至少16字节token。

#### options.port

##### 名称

options.port

##### 类型

integer

##### 必填

false

##### 默认值

32324

##### 行为与约束

0..65535，0由系统分配，实际端口通过 INFO 日志与 status 返回。

#### options.token

##### 名称

options.token

##### 类型

string|nil

##### 必填

false

##### 默认值

nil

##### 行为与约束

1..4096字节可见ASCII（不含空格/控制字符）；默认回环无令牌；远程监听至少16字节。不要放入URL或日志。

#### options.max_clients

##### 名称

options.max_clients

##### 类型

integer

##### 必填

false

##### 默认值

32

##### 行为与约束

1..64，传给所属 HTTP server。

#### options.allowed_hosts

##### 名称

options.allowed_hosts

##### 类型

string[]

##### 必填

false

##### 默认值

{}

##### 行为与约束

最多32项的plain稠密字符串数组；每项1..255字节，不含端口，允许字母数字、点、横线、IPv6方括号与冒号。请求端口仍须匹配实际端口。全局段与args均采用同一校验；空默认数组的INI单项文本不是数组，优先YAML sequence。

### 返回值

#### instance_name

##### 名称

instance_name

##### 类型

string

##### 行为与约束

单例ws.http_debug的精确名称；module.load成功表示本次加载/初始化完成。CLI --mod按默认值和预载http_debug段启动；已READY时重复load保留原实例与配置。

### 失败方式

#### 400 / 401 / 403 / 404 / 405 / 415 / 501 / 507

##### 错误码/代码

400 / 401 / 403 / 404 / 405 / 415 / 501 / 507

##### 行为与约束

参数错误、未认证、来源/Host/Origin被拒、资源不存在、方法错误、JSON格式要求、能力未实现或响应预算超限；请求侧网络超时不保证取消已发生的业务操作。

#### CONF_SECTION_NOT_FOUND

##### 错误码/代码

CONF_SECTION_NOT_FOUND

##### 行为与约束

仅init读http_debug段时视为可缺省，继续使用默认值与原load args；其它CONF_*读取错误拒绝初始化。

#### 初始化失败：配置字段/类型/范围/安全校验

##### 错误码/代码

初始化失败：配置字段/类型/范围/安全校验

##### 行为与约束

未知字段、错误标量/数组结构、越界值、非回环却没有至少16字节token或底层bind错误导致启动失败，不返回监听成功。

### 限制与注意

- 统计默认关闭。浏览器资源随构建代封存，不依赖 CDN、Node 服务或当前源码目录。
- HTTP处理器只保存在本VM内，不作为MQ命令导出；业务module构造请求表调用 http_request 会被拒绝。
- 停止/重启后台时本VM的网络资源由框架关闭；不支持通过自己的HTTP接口停止或重启自身。
- 默认端口32324；显式args可覆盖默认值，全局http_debug段拥有最高优先级。--mod仅接受catalog名，不接收该module参数。
- allowed_hosts要求plain稠密字符串数组，每项1..255字节、最多32项。空默认数组下，INI单项allowed_hosts=debug.example.test或空值不能自动推断为数组，会在配置转换阶段失败；逗号分隔多项可用，已有非空args数组时单项也可按默认元素类型转换。为保持用法一致，推荐YAML显式sequence，即使只有一项也用列表；YAML allowed_hosts: []可清空来自args的列表。
- 修改监听/token等配置须经外部管理实例或业务任务发起module.restart("ws.http_debug")，不能从后台自己的HTTP页面重启自身。restart创建新VM并重新合并配置，不是在线变更或保留状态热更新。
- token始终应显式写为字符串：INI token="000123"保留前导零；无原args.token时未加引号的纯数字会自动推为number并被严格校验拒绝，YAML也建议加引号。YAML null沿conf既有语义删除合并键，随后configured回到框架该字段默认值，而不是回原args：host/port恢复127.0.0.1/32324，token无、allowed_hosts空数组；最终非回环强token安全检查仍适用。
- module.load失败及READY等待TIMEOUT由框架记录ws.module ERROR（operation=module.load、phase=load、target、安全code与调用上下文），不记录raw args/原始错误/源码/token，也不改变超时后目标init仍可能继续的语义。
- 前端实际操作、请求与执行失败进入持久错误弹窗，显示操作、可用目标实例、错误code/message、HTTP状态与uncertain；这些是页面诊断信息，不是新增HTTP错误返回字段。轮询、成功操作、登录成功、页面切换或定时器都不清除；只通过“关闭错误”×、“关闭此错误（下一项）”或Escape关闭当前项，点遮罩不关闭，并可复制错误详情。未知结果/脚本失败仍提示副作用可能发生，POST不自动重试。
- 错误队列最多32项，重复轮询错误合并计数，超过容量明确显示计数提示而非无限保存详情；Tab在弹窗内循环焦点。纯浏览器失败仅向console.error写固定安全metadata，没有额外服务端上报端点或服务端日志保证。
- HTTP后台实际失败通过日志名http_debug的ERROR记录event=operation_failed，覆盖HTTP请求拒绝/异常、WS执行结果失败、日志操作结果失败、响应编码超限、MQ伪调用拒绝，以及后续状态查询观察到的module/restart/shutdown错误；HTTP200也可能包含执行或观察失败。记录只包含固定方法/路由/阶段/安全错误码、合法目标和世代、status/uncertain及常量summary，不复制原始错误、headers/query/body/token/source/args或业务输出/返回值。
- HTTP module中的日志调用受保护且best effort，遵守既有筛选/目的地；日志抛错、nil,error或被过滤不改变原HTTP/脚本结果，也不print、不递归日志或重执行业务。WS没有公开安全stderr接口，此层不宣称有stderr兜底；框架module.load自己的ws.module日志边界另行处理。

### 具体示例

#### 启动 React Web 调试后台。

##### 标题

启动 React Web 调试后台。

##### 适用语言/范围

text

##### 错误码/代码

```text
ws --mod http_debug
# 浏览器访问 http://127.0.0.1:32324
```

#### debug.yaml：显式数组，推荐配置方式

##### 标题

debug.yaml：显式数组，推荐配置方式

##### 适用语言/范围

yaml

##### 错误码/代码

```yaml
http_debug:
  host: "127.0.0.1"
  port: 8081
  max_clients: 16
  token: "replace-this-debug-token"
  allowed_hosts:
    - "debug.example.test"
```

#### debug.ini：标量参数，省略空默认数组

##### 标题

debug.ini：标量参数，省略空默认数组

##### 适用语言/范围

ini

##### 错误码/代码

```ini
[http_debug]
host=127.0.0.1
port=8081
max_clients=16
token="replace-this-debug-token"
# 省略allowed_hosts，保持默认空数组；需要列表时优先YAML。
```

#### 预载配置后启动系统Web后台

##### 标题

预载配置后启动系统Web后台

##### 适用语言/范围

sh

##### 错误码/代码

```sh
WS=$(make -s print-ws-path)
"$WS" --conf debug.yaml --mod http_debug
# 浏览器访问 http://127.0.0.1:8081，输入示例令牌。
# 也可改用 --conf debug.ini；两者择一。
```

#### WS运行配置：conf_files在所有module之前接受

##### 标题

WS运行配置：conf_files在所有module之前接受

##### 适用语言/范围

ws

##### 错误码/代码

```ws
-- runtime.ws；debug.yaml位于该配置文件目录。
return {
   conf_files={"debug.yaml"},
   modules={},
   start={},
}
-- 启动：ws --mod http_debug runtime.ws
```

#### WS业务init：先接受配置，再加载Web后台

##### 标题

WS业务init：先接受配置，再加载Web后台

##### 适用语言/范围

ws

##### 错误码/代码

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

### 实现来源

modules/ws/http_debug/main.ws

### 源码溯源

- `modules/ws/http_debug/main.ws`；SHA-256 `4e5cba5d33deace994b61afd2de1669d7696153b6724eac214df5da655f340d2`；[实现归属](http://127.0.0.1:8770/p/ws/?node=http_debug)。


---

## GET /api/v1/state

实现状态：**implemented**；契约来源：`docs/api/data/http_debug.json`，条目 `http-debug-state`。

### 名称

GET /api/v1/state

### 完整签名

GET /api/v1/state -> {ok,data}

### 分类

Web 调试管理

### 用途

读取模块列表、统计状态和引擎能力。

### 实现状态

implemented

### 适用语言/范围

HTTP

### 行为与约束

- 基于 ws.http 基础组件；真实内置 ws.http_debug 的可信来源取得 ws.admin。请求通过本VM私有HTTP回调处理，不开放可伪造的 MQ http_request 接口。
- JSON API 使用 {ok:true,data:...} 或 {ok:false,error:{code,message}}；所有私有请求携带 X-WS-Debug-Request: 1，配置 token 后携带 Authorization: Bearer TOKEN。只允许同源 Origin 和已允许的 Host。

### 参数



### 返回值

#### data.version

##### 名称

data.version

##### 类型

string

##### 行为与约束

读取统一构建VERSION。

#### data.modules

##### 名称

data.modules

##### 类型

WsAdminModuleInfo[]

##### 行为与约束

当前精确实例快照，含CLOSED/FAILED；最多1000实例。restart_pending涵盖自动退避/准备/切换/新init，restart_error为最多2047字节最近失败/取消说明或缺省nil；旧READY准备期间仍继续服务。统计关闭时CPU/heap字段缺省。

#### data.stats

##### 名称

data.stats

##### 类型

WsAdminStatsState

##### 行为与约束

统计开关及generation，默认关闭。

#### data.capabilities

##### 名称

data.capabilities

##### 类型

table

##### 行为与约束

hot_update/profiling支持状态与原因。

#### data.server

##### 名称

data.server

##### 类型

table

##### 行为与约束

host、实际port。

### 失败方式

#### 400 / 401 / 403 / 404 / 405 / 415 / 501 / 507

##### 错误码/代码

400 / 401 / 403 / 404 / 405 / 415 / 501 / 507

##### 行为与约束

参数错误、未认证、来源/Host/Origin被拒、资源不存在、方法错误、JSON格式要求、能力未实现或响应预算超限；请求侧网络超时不保证取消已发生的业务操作。

### 限制与注意

- CPU曲线按同一统计代和incarnation的差值计算；数据缺失显示不可用，不能显示为0。前端历史最多120点，隐藏页面停止轮询。
- 内存分项不是实例RSS；task CPU不涵盖完整进程开销。
- 重启接纳不等于完成：状态页继续展示原READY及pending标记，完成后结合新incarnation、READY/FAILED和restart_error判断结果；失败准备保留旧VM。
- Module总览提供“CPU / 内存采集”卡和列表上方开关引导；默认关闭时可从任一按钮显式开启。CPU需至少两个同统计代/VM世代的有效样本，轮询成功不清除已展示错误弹窗。

### 具体示例

#### 读取模块列表、统计状态和引擎能力。

##### 标题

读取模块列表、统计状态和引擎能力。

##### 适用语言/范围

text

##### 错误码/代码

```text
GET /api/v1/state
X-WS-Debug-Request: 1
```

### 实现来源

modules/ws/http_debug/main.ws

### 源码溯源

- `modules/ws/http_debug/main.ws`；SHA-256 `4e5cba5d33deace994b61afd2de1669d7696153b6724eac214df5da655f340d2`；[实现归属](http://127.0.0.1:8770/p/ws/?node=http_debug)。


---

## POST /api/v1/stats

实现状态：**implemented**；契约来源：`docs/api/data/http_debug.json`，条目 `http-debug-stats`。

### 名称

POST /api/v1/stats

### 完整签名

POST /api/v1/stats {enabled} -> {ok,data}

### 分类

Web 调试管理

### 用途

显式开启或关闭统计。

### 实现状态

implemented

### 适用语言/范围

HTTP

### 行为与约束

- 基于 ws.http 基础组件；真实内置 ws.http_debug 的可信来源取得 ws.admin。请求通过本VM私有HTTP回调处理，不开放可伪造的 MQ http_request 接口。
- JSON API 使用 {ok:true,data:...} 或 {ok:false,error:{code,message}}；所有私有请求携带 X-WS-Debug-Request: 1，配置 token 后携带 Authorization: Bearer TOKEN。只允许同源 Origin 和已允许的 Host。
- Module总览右侧第4张“CPU / 内存采集”卡提供显眼的“开启采集/停止采集”文字按钮，列表上方也有同功能引导条。按钮切换当前进程全部module的资源统计；默认关闭，打开页面不自动开启。未开启先显示引导，开启后CPU须至少两个有效样本才能形成区间，隐藏页面只暂停浏览器轮询，不自动关闭已开启统计。

### 参数

#### enabled

##### 名称

enabled

##### 类型

boolean

##### 必填

true

##### 默认值

无

##### 行为与约束

true开启，false关闭。

### 返回值

#### data

##### 名称

data

##### 类型

WsAdminStatsState

##### 行为与约束

切换后状态；关闭再开启增加generation并重置累计CPU。

### 失败方式

#### 400 / 401 / 403 / 404 / 405 / 415 / 501 / 507

##### 错误码/代码

400 / 401 / 403 / 404 / 405 / 415 / 501 / 507

##### 行为与约束

参数错误、未认证、来源/Host/Origin被拒、资源不存在、方法错误、JSON格式要求、能力未实现或响应预算超限；请求侧网络超时不保证取消已发生的业务操作。

### 限制与注意

- 不因为打开控制台自动开启统计。
- 这是当前Runtime进程的全局统计开关，不是仅选中实例开关，也不启动函数级profiler/火焰图。开启/关闭按钮提交原有POST /api/v1/stats，不新增API。
- 统计关闭或没有有效基线时显示“未采集/等待采样”，不能当作CPU=0；停止采集后不再产生新资源样本。

### 具体示例

#### 显式开启或关闭统计。

##### 标题

显式开启或关闭统计。

##### 适用语言/范围

text

##### 错误码/代码

```text
POST /api/v1/stats
Content-Type: application/json
X-WS-Debug-Request: 1

{"enabled":true}
```

### 实现来源

modules/ws/http_debug/main.ws

### 源码溯源

- `modules/ws/http_debug/main.ws`；SHA-256 `4e5cba5d33deace994b61afd2de1669d7696153b6724eac214df5da655f340d2`；[实现归属](http://127.0.0.1:8770/p/ws/?node=http_debug)。


---

## POST /api/v1/log/configure-file

实现状态：**implemented**；契约来源：`docs/api/data/http_debug.json`，条目 `http-debug-log-file`。

### 名称

POST /api/v1/log/configure-file

### 完整签名

POST /api/v1/log/configure-file {filename}

### 分类

Web 调试管理

### 用途

读取并应用日志配置文件。

### 实现状态

implemented

### 适用语言/范围

HTTP

### 行为与约束

- 基于 ws.http 基础组件；真实内置 ws.http_debug 的可信来源取得 ws.admin。请求通过本VM私有HTTP回调处理，不开放可伪造的 MQ http_request 接口。
- JSON API 使用 {ok:true,data:...} 或 {ok:false,error:{code,message}}；所有私有请求携带 X-WS-Debug-Request: 1，配置 token 后携带 Authorization: Bearer TOKEN。只允许同源 Origin 和已允许的 Host。

### 参数

#### filename

##### 名称

filename

##### 类型

string

##### 必填

true

##### 默认值

无

##### 行为与约束

1..4096字节；.yaml/.yml/.ini，文件至多65536字节；以进程cwd/配置API路径规则读取。

### 返回值

#### data

##### 名称

data

##### 类型

table

##### 行为与约束

admin.log configure原始结果。

### 失败方式

#### 400 / 401 / 403 / 404 / 405 / 415 / 501 / 507

##### 错误码/代码

400 / 401 / 403 / 404 / 405 / 415 / 501 / 507

##### 行为与约束

参数错误、未认证、来源/Host/Origin被拒、资源不存在、方法错误、JSON格式要求、能力未实现或响应预算超限；请求侧网络超时不保证取消已发生的业务操作。

### 限制与注意

- 仅持有管理权限的HTTP后台执行；临时配置句柄在成功或错误时关闭。

### 具体示例

#### 读取并应用日志配置文件。

##### 标题

读取并应用日志配置文件。

##### 适用语言/范围

text

##### 错误码/代码

```text
POST /api/v1/log/configure-file
Content-Type: application/json
X-WS-Debug-Request: 1

{"filename":"logging.yaml"}
```

### 实现来源

modules/ws/http_debug/main.ws

### 源码溯源

- `modules/ws/http_debug/main.ws`；SHA-256 `4e5cba5d33deace994b61afd2de1669d7696153b6724eac214df5da655f340d2`；[实现归属](http://127.0.0.1:8770/p/ws/?node=http_debug)。


---

## POST /api/v1/modules/load

实现状态：**implemented**；契约来源：`docs/api/data/http_debug.json`，条目 `http-debug-module-load`。

### 名称

POST /api/v1/modules/load

### 完整签名

POST /api/v1/modules/load {name,id?,instance_mode?,args?,auto_restart?}

### 分类

Web 调试管理

### 用途

加载具名扩展module。

### 实现状态

implemented

### 适用语言/范围

HTTP

### 行为与约束

- 基于 ws.http 基础组件；真实内置 ws.http_debug 的可信来源取得 ws.admin。请求通过本VM私有HTTP回调处理，不开放可伪造的 MQ http_request 接口。
- JSON API 使用 {ok:true,data:...} 或 {ok:false,error:{code,message}}；所有私有请求携带 X-WS-Debug-Request: 1，配置 token 后携带 Authorization: Bearer TOKEN。只允许同源 Origin 和已允许的 Host。

### 参数

#### name

##### 名称

name

##### 类型

string

##### 必填

true

##### 默认值

无

##### 行为与约束

1..95字节，module.load支持的目录名ws.counter/c.counter，或真实系统catalog短别名telnet_debug/http_debug/http_server；返回canonical ws.精确实例名。未知短业务名仍拒绝。

#### id

##### 名称

id

##### 类型

integer

##### 必填

false

##### 默认值

自动

##### 行为与约束

1..9007199254740991，保证Web可精确表示；仅多例可用。

#### instance_mode

##### 名称

instance_mode

##### 类型

string|nil

##### 必填

false

##### 默认值

目录默认

##### 行为与约束

singleton或multiple；内置http_server固定multiple，http_debug固定singleton。

#### args

##### 名称

args

##### 类型

table|nil

##### 必填

false

##### 默认值

{}

##### 行为与约束

普通可MQ编码的启动参数；不要传JSON null占位。

#### auto_restart

##### 名称

auto_restart

##### 类型

boolean|nil

##### 必填

false

##### 默认值

框架默认

##### 行为与约束

仅单例；首次定义后保持一致。

### 返回值

#### data.name

##### 名称

data.name

##### 类型

string

##### 行为与约束

实际实例名；等待初始化就绪，最长60000ms。

### 失败方式

#### 400 / 401 / 403 / 404 / 405 / 415 / 501 / 507

##### 错误码/代码

400 / 401 / 403 / 404 / 405 / 415 / 501 / 507

##### 行为与约束

参数错误、未认证、来源/Host/Origin被拒、资源不存在、方法错误、JSON格式要求、能力未实现或响应预算超限；请求侧网络超时不保证取消已发生的业务操作。

### 限制与注意

- 严格遵守受控module catalog、目录与模式规则；超时不代表已回滚。
- 操作阶段出错可能带error.uncertain=true；响应JSON编码超限返回507并标结果不确定。先查询状态，不自动重试。
- 系统短别名先原子归一，再执行原有可信catalog来源检查；短名/fullname属于同一定义和实例编号空间。底层module.load每次失败记录ws.module ERROR，不输出load args或原始错误文本。
- 加载失败在页面保留持久错误弹窗，展示操作/目标与code/message/HTTP状态/uncertain；后续轮询或成功操作不会将其瞬间覆盖，只由用户关闭。错误与不确定结果仍需先查询实例状态，不自动重试。

### 具体示例

#### 加载具名扩展module。

##### 标题

加载具名扩展module。

##### 适用语言/范围

text

##### 错误码/代码

```text
POST /api/v1/modules/load
Content-Type: application/json
X-WS-Debug-Request: 1

{"name":"ws.counter"}
```

### 实现来源

modules/ws/http_debug/main.ws

### 源码溯源

- `modules/ws/http_debug/main.ws`；SHA-256 `4e5cba5d33deace994b61afd2de1669d7696153b6724eac214df5da655f340d2`；[实现归属](http://127.0.0.1:8770/p/ws/?node=http_debug)。


---

## POST /api/v1/cpu

实现状态：**implemented**；契约来源：`docs/api/data/http_debug.json`，条目 `http-debug-cpu`。

### 名称

POST /api/v1/cpu

### 完整签名

POST /api/v1/cpu {interval_ms?} -> {ok,data}

### 分类

Web 调试管理

### 用途

在有界间隔内采样CPU。

### 实现状态

implemented

### 适用语言/范围

HTTP

### 行为与约束

- 基于 ws.http 基础组件；真实内置 ws.http_debug 的可信来源取得 ws.admin。请求通过本VM私有HTTP回调处理，不开放可伪造的 MQ http_request 接口。
- JSON API 使用 {ok:true,data:...} 或 {ok:false,error:{code,message}}；所有私有请求携带 X-WS-Debug-Request: 1，配置 token 后携带 Authorization: Bearer TOKEN。只允许同源 Origin 和已允许的 Host。

### 参数

#### interval_ms

##### 名称

interval_ms

##### 类型

integer

##### 必填

false

##### 默认值

200

##### 行为与约束

50..2000毫秒；并发仅接纳一个采样请求。

### 返回值

#### data.modules

##### 名称

data.modules

##### 类型

table[]

##### 行为与约束

实例快照附 cpu_percent，关闭/世代变化/不可用为null。单核完全占用为100。

#### data.stats_generation

##### 名称

data.stats_generation

##### 类型

integer

##### 行为与约束

采样结束统计代。

### 失败方式

#### 400 / 401 / 403 / 404 / 405 / 415 / 501 / 507

##### 错误码/代码

400 / 401 / 403 / 404 / 405 / 415 / 501 / 507

##### 行为与约束

参数错误、未认证、来源/Host/Origin被拒、资源不存在、方法错误、JSON格式要求、能力未实现或响应预算超限；请求侧网络超时不保证取消已发生的业务操作。

### 限制与注意

- 等待期间yield；不自动开启统计；按实际单调时间差计算，已重启实例不复用旧基线。

### 具体示例

#### 在有界间隔内采样CPU。

##### 标题

在有界间隔内采样CPU。

##### 适用语言/范围

text

##### 错误码/代码

```text
POST /api/v1/cpu
X-WS-Debug-Request: 1
Content-Type: application/json

{"interval_ms":200}
```

### 实现来源

modules/ws/http_debug/main.ws

### 源码溯源

- `modules/ws/http_debug/main.ws`；SHA-256 `4e5cba5d33deace994b61afd2de1669d7696153b6724eac214df5da655f340d2`；[实现归属](http://127.0.0.1:8770/p/ws/?node=http_debug)。


---

## GET /api/v1/capabilities; POST /api/v1/hot-update

实现状态：**implemented**；契约来源：`docs/api/data/http_debug.json`，条目 `http-debug-capabilities`。

### 名称

GET /api/v1/capabilities; POST /api/v1/hot-update

### 完整签名

GET /api/v1/capabilities; POST /api/v1/hot-update {instance?}

### 分类

Web 调试管理

### 用途

查看真实能力并预留热更新引擎入口。

### 实现状态

implemented

### 适用语言/范围

HTTP

### 行为与约束

- 基于 ws.http 基础组件；真实内置 ws.http_debug 的可信来源取得 ws.admin。请求通过本VM私有HTTP回调处理，不开放可伪造的 MQ http_request 接口。
- JSON API 使用 {ok:true,data:...} 或 {ok:false,error:{code,message}}；所有私有请求携带 X-WS-Debug-Request: 1，配置 token 后携带 Authorization: Bearer TOKEN。只允许同源 Origin 和已允许的 Host。

### 参数



### 返回值

#### data.hot_update.supported

##### 名称

data.hot_update.supported

##### 类型

boolean

##### 行为与约束

当前false，mode=unavailable，包含reason。

#### data.profiling.supported

##### 名称

data.profiling.supported

##### 类型

boolean

##### 行为与约束

当前true，mode=lua-samples-calls，时长范围min_duration_ms=100/max_duration_ms=1000000；显式开始采集，到时卸载hook。

#### data.profiling.function_metrics

##### 名称

data.profiling.function_metrics

##### 类型

boolean

##### 行为与约束

当前true，支持函数调用计数和线程CPU计时；采集请求可用function_metrics=false关闭函数hook。

### 失败方式

#### 400 / 401 / 403 / 404 / 405 / 415 / 501 / 507

##### 错误码/代码

400 / 401 / 403 / 404 / 405 / 415 / 501 / 507

##### 行为与约束

参数错误、未认证、来源/Host/Origin被拒、资源不存在、方法错误、JSON格式要求、能力未实现或响应预算超限；请求侧网络超时不保证取消已发生的业务操作。

### 限制与注意

- POST hot-update始终501/HOT_UPDATE_UNAVAILABLE，不修改代码或重启目标。未来接入真实引擎时在此接口增加校验/预览/提交协议；目前不宣称已实现。
- ws monitor已有独立按预算采集能力，Web不通过阻塞子进程代调命令。

### 具体示例

#### 查看真实能力并预留热更新引擎入口。

##### 标题

查看真实能力并预留热更新引擎入口。

##### 适用语言/范围

text

##### 错误码/代码

```text
GET /api/v1/capabilities
X-WS-Debug-Request: 1
```

### 实现来源

modules/ws/http_debug/main.ws

### 源码溯源

- `modules/ws/http_debug/main.ws`；SHA-256 `4e5cba5d33deace994b61afd2de1669d7696153b6724eac214df5da655f340d2`；[实现归属](http://127.0.0.1:8770/p/ws/?node=http_debug)。


---

## POST /api/v1/modules/start|stop|restart

实现状态：**implemented**；契约来源：`docs/api/data/http_debug.json`，条目 `http-debug-lifecycle`。

### 名称

POST /api/v1/modules/start|stop|restart

### 完整签名

POST /api/v1/modules/{start|stop|restart} {name, instance_name?}

### 分类

Web 调试管理

### 用途

管理精确实例生命周期。

### 实现状态

implemented

### 适用语言/范围

HTTP

### 行为与约束

- 基于 ws.http 基础组件；真实内置 ws.http_debug 的可信来源取得 ws.admin。请求通过本VM私有HTTP回调处理，不开放可伪造的 MQ http_request 接口。
- JSON API 使用 {ok:true,data:...} 或 {ok:false,error:{code,message}}；所有私有请求携带 X-WS-Debug-Request: 1，配置 token 后携带 Authorization: Bearer TOKEN。只允许同源 Origin 和已允许的 Host。
- restart可直接作用于READY/STARTING/QUIESCING/CLOSED/FAILED的精确实例，无需先stop。后台准备新来源，每Runtime最多一个准备任务；旧READY继续业务，准备失败保留旧VM，错误写status.restart_error。返回accepted=true只是登记成功，需继续轮询restart_pending/state/incarnation。
- 有可信restart_sources[定义名]时，从原WS项目严格生产编译并固定新代；无映射时刷新原source_root/catalog/current中最新已发布代。HTTP只接收实例名称，不能传源码目录、缓存根、入口或新的启动参数；该实例原args和name/#id保留。
- 候选成功才在安全边界关闭旧VM，取消旧任务/MQ/RPC/net并重新init；新Lua状态不保留，旧请求不重放。新init失败无法回滚旧VM和已发生副作用。C实例继续使用驻留库，不以重启换载.so。stop可取消尚未提交的准备，原stop排空语义不变。

### 参数

#### name

##### 名称

name

##### 类型

string

##### 必填

true

##### 默认值

无

##### 行为与约束

1..127字节精确实例名，例如room#7。

#### instance_name

##### 名称

instance_name

##### 类型

string

##### 必填

false

##### 行为与约束

仅start使用：对已登记的多例定义指定全局唯一实例名。此时name是定义名，返回data.name为实际新实例名；冲突不覆盖、不改为restart。省略时保留已有关闭记录的restart兼容行为，其余调用module.start并返回实际名称。

### 返回值

#### data.name

##### 名称

data.name

##### 类型

string

##### 行为与约束

目标名称。

#### data.accepted

##### 名称

data.accepted

##### 类型

boolean

##### 行为与约束

true只表示操作已接纳；restart的源码准备、提交及init可能尚未发生，不能宣布新代码已生效。

#### data.status

##### 名称

data.status

##### 类型

WsModuleStatus|nil

##### 行为与约束

操作后的即时WsModuleStatus快照，含restart_pending/restart_error；restart准备时可仍为旧incarnation的READY。后续轮询state获取最终状态。

### 失败方式

#### 400 / 401 / 403 / 404 / 405 / 415 / 501 / 507

##### 错误码/代码

400 / 401 / 403 / 404 / 405 / 415 / 501 / 507

##### 行为与约束

参数错误、未认证、来源/Host/Origin被拒、资源不存在、方法错误、JSON格式要求、能力未实现或响应预算超限；请求侧网络超时不保证取消已发生的业务操作。

#### 409 / RESTART_PENDING / RESTART_BUSY / MODULE_BUSY

##### 错误码/代码

409 / RESTART_PENDING / RESTART_BUSY / MODULE_BUSY

##### 行为与约束

同实例尚有未完成重启、其它准备占位，或目标LOADING/closing不可接纳；error.uncertain=false，明确本次新重启未接纳，不自动重试POST。异步源码/编译失败另通过status.restart_error报告，不能把已接纳POST伪装成同步失败。

### 限制与注意

- stop/restart属于生命周期操作，不是保留状态热更新；HTTP仍禁止停止或重启当前Web后台自身，以保留当前管理入口。底层module.restart可自重启，不代表该HTTP管理动作开放此操作。
- 页面start按钮仍用于单例；HTTP start可为已登记多例创建具名实例。已保留实例使用restart；多例按精确数字或自定义名称重启。页面允许运行中直接restart，pending时禁用重复提交；QUIESCING也可请求，LOADING/原生closing拒绝。
- stop取消未提交候选时restart_pending立即false、restart_error=RESTART_CANCELLED，后台编译可能继续收尾但结果不会稍后复活实例；新init开始后的副作用无法靠stop回滚。
- 源码/编译失败写有界restart_error，准备失败可仍state=READY且旧incarnation不变；新VM启动失败则FAILED。仅当pending=false、无错误且READY/新世代符合预期时才显示完成。

### 具体示例

#### 直接接纳运行中实例重启，再轮询state观察完成

##### 标题

直接接纳运行中实例重启，再轮询state观察完成

##### 适用语言/范围

text

##### 错误码/代码

```text
POST /api/v1/modules/restart
Content-Type: application/json
X-WS-Debug-Request: 1

{"name":"room#7"}

# accepted=true仅表示接纳。随后GET /api/v1/state，观察该实例
# restart_pending/restart_error/state/incarnation，不需预先stop。
```

### 实现来源

modules/ws/http_debug/main.ws

### 源码溯源

- `modules/ws/http_debug/main.ws`；SHA-256 `4e5cba5d33deace994b61afd2de1669d7696153b6724eac214df5da655f340d2`；[实现归属](http://127.0.0.1:8770/p/ws/?node=http_debug)。


