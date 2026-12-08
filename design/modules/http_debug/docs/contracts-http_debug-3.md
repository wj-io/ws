# HTTP/Web 系统管理后台：启动与日志

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `http_debug 失败ERROR日志` — 以脱敏结构化日志记录管理请求、执行结果及观测到的生命周期失败。（implemented）

---

## http_debug 失败ERROR日志

实现状态：**implemented**；契约来源：`docs/api/data/http_debug.json`，条目 `http-debug-error-log`。

### 名称

http_debug 失败ERROR日志

### 完整签名

log.error("http_debug", "event", "operation_failed", ...)

### 分类

启动与日志

### 用途

以脱敏结构化日志记录管理请求、执行结果及观测到的生命周期失败。

### 实现状态

implemented

### 适用语言/范围

日志记录

### 实现来源

modules/ws/http_debug/main.ws

### 行为与约束

- HTTP后台实际失败通过日志名http_debug的ERROR记录event=operation_failed，覆盖HTTP请求拒绝/异常、WS执行结果失败、日志操作结果失败、响应编码超限、MQ伪调用拒绝，以及后续状态查询观察到的module/restart/shutdown错误；HTTP200也可能包含执行或观察失败。记录只包含固定方法/路由/阶段/安全错误码、合法目标和世代、status/uncertain及常量summary，不复制原始错误、headers/query/body/token/source/args或业务输出/返回值。
- 生命周期错误按精确实例、incarnation、阶段和错误是否存在去重；同世代同阶段错误持续存在不反复输出，消失后重现可再记。观察缓存最多1024项，每次/state清除已消失实例；后台准备请求接纳成功不当场伪记失败，后续观察实际状态。
- HTTP module中的日志调用受保护且best effort，遵守既有筛选/目的地；日志抛错、nil,error或被过滤不改变原HTTP/脚本结果，也不print、不递归日志或重执行业务。WS没有公开安全stderr接口，此层不宣称有stderr兜底；框架module.load自己的ws.module日志边界另行处理。
- 这是后台对既有ws.log的内部调用，不是新增HTTP端点、公开日志上报接口或返回字段。HTTP错误响应、脚本副作用及uncertain语义保持原约定，ERROR记录不代表事务已回滚。

### 参数

#### event

##### 名称

event

##### 类型

string

##### 必填

true

##### 行为与约束

固定operation_failed。

#### method

##### 名称

method

##### 类型

string

##### 必填

true

##### 行为与约束

GET/HEAD/POST/PUT/DELETE/OPTIONS/PATCH/CONNECT/TRACE之一；其它HTTP方法统一OTHER，伪MQ调用为MQ。

#### route

##### 名称

route

##### 类型

string

##### 必填

true

##### 行为与约束

仅当前固定API/静态资源白名单路径；未知<unmatched>，MQ<mq>，不记录query。

#### phase

##### 名称

phase

##### 类型

string

##### 必填

true

##### 行为与约束

request/execution/response/log/module/restart/shutdown/mq/observation，表示失败所在或观测到的阶段。

#### code

##### 名称

code

##### 类型

string

##### 必填

true

##### 行为与约束

固定HTTP错误码或EXECUTION_FAILED、RESPONSE_LIMIT、LOG_OPERATION_FAILED、MODULE_FAILED、RESTART_FAILED、SHUTDOWN_FAILED、ADMIN_FORBIDDEN、DIAGNOSTIC_OBSERVATION_FAILED；不从原始错误文本提取任意内容。

#### status

##### 名称

status

##### 类型

integer

##### 必填

true

##### 行为与约束

对应HTTP状态码；HTTP200内的执行结果/日志操作失败和生命周期状态观察也记200。MQ拒绝按映射错误状态记录。

#### uncertain

##### 名称

uncertain

##### 类型

boolean

##### 必填

true

##### 行为与约束

保持原HTTP不确定结果语义；false不意味着失败脚本已产生的副作用被回滚。

#### target

##### 名称

target

##### 类型

string|nil

##### 必填

false

##### 行为与约束

仅安全实例/name语法且1..127字节时记录；加载多例可加#id，非法目标不原样写入。

##### 默认值

无安全目标时nil

#### incarnation

##### 名称

incarnation

##### 类型

integer|nil

##### 必填

false

##### 行为与约束

已知实际VM世代的正安全整数1..9007199254740991。

##### 默认值

未知时nil

#### expected_incarnation

##### 名称

expected_incarnation

##### 类型

integer|nil

##### 必填

false

##### 行为与约束

仅请求中有效的正安全整数1..9007199254740991；不代表目标当前世代。

##### 默认值

未提供/非法时nil

#### summary

##### 名称

summary

##### 类型

string

##### 必填

true

##### 行为与约束

固定HTTP debug operation failed; inspect the response or module state，不包含原始异常或业务诊断。

### 返回值



### 失败方式



### 限制与注意

- 未知路径可包含敏感内容，只记<unmatched>；日志不记录未经筛选的URL、query或浏览器提供的任意字符串。真实HTTP方法不在白名单时记OTHER，伪MQ管理调用记MQ/<mq>。
- 正常轮询成功、统计关闭、配置缺段/no-op不因此产生失败日志；状态查询看到真实历史关闭错误仍可能记录一次SHUTDOWN_FAILED。日志内容是否最终可见取决于现有等级、屏蔽、限流与输出配置。
- 成功响应的诊断观察自身失败时（例如观测OOM），记录status=200、code=DIAGNOSTIC_OBSERVATION_FAILED、phase=observation，summary仍为常量；不写捕获的原始错误、不改变原HTTP业务响应，也不重试观察或业务。

### 具体示例

#### 失败记录内容示意：脚本结果失败但HTTP响应成功

##### 标题

失败记录内容示意：脚本结果失败但HTTP响应成功

##### 适用语言/范围

text

##### 错误码/代码

```text
日志名: http_debug
等级: ERROR
event: operation_failed
method: POST
route: /api/v1/exec
phase: execution
code: EXECUTION_FAILED
status: 200
uncertain: false
target: app
incarnation: 7
expected_incarnation: 7
summary: HTTP debug operation failed; inspect the response or module state

# 不包含脚本/print/返回值/原始错误；脚本失败仍可能已有副作用。
```

### 源码溯源

- `modules/ws/http_debug/main.ws`；SHA-256 `4e5cba5d33deace994b61afd2de1669d7696153b6724eac214df5da655f340d2`；[实现归属](http://127.0.0.1:8770/p/ws/?node=http_debug)。


