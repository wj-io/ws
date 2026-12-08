# HTTP/Web 系统管理后台：业务调试扩展

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `HTTP debug business tools` — 业务工具自动表单和声明式页面。（implemented）

---

## HTTP debug business tools

实现状态：**implemented**；契约来源：`docs/api/data/http_debug.json`，条目 `http-debug-tools`。

### 名称

HTTP debug business tools

### 完整签名

GET /api/v1/tools | POST /api/v1/tools/call

### 分类

业务调试扩展

### 用途

业务工具自动表单和声明式页面。

### 行为与约束

- 沿现有HTTP认证、Host/Origin、X-WS-Debug-Request:1和POST application/json检查；只在真实HTTP handler接纳，MQ status不能调用此管理入口。
- Web业务工具页默认生成参数表单和JSON面板，可声明metrics/table/form/json布局；无自定义HTML/JS/CSS注入。只主动点击调用，不自动轮询业务函数；查询结果通过React文本渲染。
- 世代变化HTTP409 uncertain=false，明确未执行。回调/结果失败返回安全DEBUG_EXECUTION_FAILED，HTTP400 uncertain=true；不返回原始业务异常，不自动重试。页面卸载只停止展示，不承诺撤销在途副作用。
- 实际失败继续现有http_debug ERROR白名单边界，原生工具执行失败由ws.debug记录安全摘要；不写参数、业务结果或原始异常。

### 实现状态

implemented

### 适用语言/范围

HTTP

### 参数

#### body.instance

##### 名称

body.instance

##### 类型

string

##### 行为与约束

POST必填精确实例名。

##### 必填

true

#### body.expected_incarnation

##### 名称

body.expected_incarnation

##### 类型

integer

##### 行为与约束

POST必填1..9007199254740991，取自GET目录快照。

##### 必填

true

#### body.tool / body.command

##### 名称

body.tool / body.command

##### 类型

string

##### 行为与约束

POST必填工具/命令名，1..64字节。

##### 必填

true

#### body.args

##### 名称

body.args

##### 类型

object

##### 行为与约束

POST必填参数对象，按注册schema校验。

##### 必填

true

#### body.confirmed

##### 名称

body.confirmed

##### 类型

boolean

##### 行为与约束

默认false；有副作用命令须true。

##### 必填

false

#### body.options

##### 名称

body.options

##### 类型

object

##### 行为与约束

可选沿用exec预算选项，timeout默认1000ms，instructions默认100万，memory默认8MiB，output默认64KiB、HTTP最大512KiB；echo_print强制false，回调print仍使用自身业务输出。

##### 必填

false

### 返回值

#### GET data.providers

##### 名称

GET data.providers

##### 类型

array

##### 行为与约束

实例/世代/工具描述快照，移除handler，所有定义数组明确JSON array。

##### 必填

true

#### POST data.data

##### 名称

POST data.data

##### 类型

any

##### 行为与约束

单个JSON可编码业务结果；nil时字段可能缺失。

##### 必填

true

#### POST data.incarnation

##### 名称

POST data.incarnation

##### 类型

integer

##### 行为与约束

已绑定实例世代。

##### 必填

true

### 失败方式

#### DEBUG_* / ADMIN_*

##### 错误码/代码

DEBUG_* / ADMIN_*

##### 行为与约束

非法定义、参数、权限、预算或生命周期失败抛异常；已接纳执行的失败返回result.ok=false。安全ERROR限流记录，不输出参数或原始异常。

### 限制与注意

- 注册项属于当前VM，关闭自动撤销；不启动调试监听、不自动开启统计。

### 具体示例

#### 调用示意；完整可运行WS见examples/debug_tools

##### 标题

调用示意；完整可运行WS见examples/debug_tools

##### 适用语言/范围

text

##### 错误码/代码

```text
GET /api/v1/tools
POST /api/v1/tools/call
{"instance":"app","expected_incarnation":1,"tool":"cache","command":"stats","args":{}}
```

### 实现来源

modules/ws/http_debug/main.ws

### 源码溯源

- `modules/ws/http_debug/main.ws`；SHA-256 `4e5cba5d33deace994b61afd2de1669d7696153b6724eac214df5da655f340d2`；[实现归属](http://127.0.0.1:8770/p/ws/?node=http_debug)。


