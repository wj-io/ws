# Profiler、monitor 与离线报告：内部Lua工具

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `report_tools.compare` — 计算有元数据校验的中位数/范围对比。（internal）
- `report_tools.decode` — 严格解析有界UTF-8 JSON数据。（internal）
- `report_tools.validate` — 验证报告schema和有界结果记录。（internal）

---

## report_tools.compare

实现状态：**internal**；契约来源：`docs/api/data/diagnostics.json`，条目 `report-tools-compare`。

### 名称

report_tools.compare

### 完整签名

report_tools.compare(current, baseline [, options]) → comparison

### 分类

内部Lua工具

### 用途

计算有元数据校验的中位数/范围对比。

### 行为与约束

- 按ID分组独立repetitions，默认要求至少3次；环境、场景、数据不一致会INCONCLUSIVE。显式micro双阈值门禁与噪声范围保守检查。

### 参数

#### current/baseline

##### 名称

current/baseline

##### 类型

table

##### 必填

true

##### 行为与约束

已decode的报告。

#### options.variable

##### 名称

options.variable

##### 类型

"code" | "runtime"

##### 必填

false

##### 行为与约束

被比较变量。

##### 默认值

code

#### options.gate

##### 名称

options.gate

##### 类型

boolean

##### 必填

false

##### 行为与约束

是否使用双门槛，true需传两个非负预算。

##### 默认值

false

#### options.max_regression_percent/min_regression_ns

##### 名称

options.max_regression_percent/min_regression_ns

##### 类型

finite number

##### 必填

false

##### 行为与约束

相对百分比/绝对ns预算，CLI先校验。

##### 默认值

0

### 返回值

#### comparison

##### 名称

comparison

##### 类型

table

##### 行为与约束

status/items/warnings/variable/gate/exit_code。

### 失败方式

#### REPORT_SCHEMA

##### 错误码/代码

REPORT_SCHEMA

##### 行为与约束

输入报告无效。

### 限制与注意

- 无gate的COMPARABLE不是性能通过；原失败优先ERROR。

### 具体示例

#### Lua兼容片段：内部对比

##### 标题

Lua兼容片段：内部对比

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local result=tools.compare(now,old,{variable="code",gate=false})
```

### 实现状态

internal

### 实现来源

src/diagnostics/report_tools.lua

### 适用语言/范围

Lua

### 源码溯源

- `src/diagnostics/report_tools.lua`；SHA-256 `d2780e05ca4154cb3f6e002f89514f86c0bb1c1399f67f16d7331bb87f8bd2fa`；[实现归属](http://127.0.0.1:8770/p/ws/?node=diagnostics)。


---

## report_tools.decode

实现状态：**internal**；契约来源：`docs/api/data/diagnostics.json`，条目 `report-tools-decode`。

### 名称

report_tools.decode

### 完整签名

report_tools.decode(input) → data

### 分类

内部Lua工具

### 用途

严格解析有界UTF-8 JSON数据。

### 行为与约束

- 可信嵌入实现，无load/eval。保留null和空数组/对象类型；以私有元数据供writer区分，不执行输入元方法。

### 参数

#### input

##### 名称

input

##### 类型

string

##### 必填

true

##### 行为与约束

≤16MiB UTF-8 JSON，深度≤48、节点≤1M、字符串≤4MiB。

### 返回值

#### data

##### 名称

data

##### 类型

JSON value

##### 行为与约束

严格解析结果，包含内部null/数组标识。

### 失败方式

#### REPORT_JSON

##### 错误码/代码

REPORT_JSON

##### 行为与约束

重复key、非法语法/UTF-8/转义/数值或超限。

### 限制与注意

- 仅离线报告CLI使用，不通过ws.*暴露给业务。

### 具体示例

#### Lua兼容片段：内部解析

##### 标题

Lua兼容片段：内部解析

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local value = tools.decode([[{"schema_version":1,"results":[]} ]])
```

### 实现状态

internal

### 实现来源

src/diagnostics/report_tools.lua

### 适用语言/范围

Lua

### 源码溯源

- `src/diagnostics/report_tools.lua`；SHA-256 `d2780e05ca4154cb3f6e002f89514f86c0bb1c1399f67f16d7331bb87f8bd2fa`；[实现归属](http://127.0.0.1:8770/p/ws/?node=diagnostics)。


---

## report_tools.validate

实现状态：**internal**；契约来源：`docs/api/data/diagnostics.json`，条目 `report-tools-validate`。

### 名称

report_tools.validate

### 完整签名

report_tools.validate(summary) → has_failed_results

### 分类

内部Lua工具

### 用途

验证报告schema和有界结果记录。

### 行为与约束

- 要求schema_version=1、results数组≤10000，各项有受限ID和已知status；扫描原测试失败。benchmark分组同时检查独立repeat、同场景、正数测量和错误计数。

### 参数

#### summary

##### 名称

summary

##### 类型

table

##### 必填

true

##### 行为与约束

decode后的报告数据。

### 返回值

#### has_failed_results

##### 名称

has_failed_results

##### 类型

boolean

##### 行为与约束

是否含非PASS/SKIP/MEASURED结果；无基线时决定原测试失败退出码。

### 失败方式

#### REPORT_SCHEMA

##### 错误码/代码

REPORT_SCHEMA

##### 行为与约束

不符合受支持报告结构。

### 限制与注意

- 不是对任意不可信Lua table的安全执行器。

### 具体示例

#### Lua兼容片段：内部验证

##### 标题

Lua兼容片段：内部验证

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local failed = tools.validate(summary)
```

### 实现状态

internal

### 实现来源

src/diagnostics/report_tools.lua

### 适用语言/范围

Lua

### 源码溯源

- `src/diagnostics/report_tools.lua`；SHA-256 `d2780e05ca4154cb3f6e002f89514f86c0bb1c1399f67f16d7331bb87f8bd2fa`；[实现归属](http://127.0.0.1:8770/p/ws/?node=diagnostics)。


