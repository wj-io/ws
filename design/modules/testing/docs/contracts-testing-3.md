# 业务测试与 benchmark：用例声明

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `test.suite` — 声明具名的正确性测试和基准测试。（implemented）
- `test.case` — 构造一条测试，函数在真实 managed task 中执行。（implemented）

---

## test.suite

实现状态：**implemented**；契约来源：`docs/api/data/testing.json`，条目 `test-suite`。

### 名称

test.suite

### 完整签名

test.suite(spec) → Suite

### 分类

用例声明

### 用途

声明具名的正确性测试和基准测试。

### 行为与约束

- 只注册描述对象，不运行 case/hook。顶层可 require ws.* 取得API引用，但不能启动watcher、发消息或执行测试体。业务依赖尽量放 before_each，使 mock 在首次导入前安装。
- cases 和 benchmarks 至少一个非空，每项必须由 test.case/test.bench 构造。同类名称在一个suite内唯一；数组须连续，最多10000项。suite name 最多512字节，无NUL。没有 before_all/after_all。

### 参数

#### spec

##### 名称

spec

##### 类型

plain table

##### 必填

true

##### 行为与约束

suite 描述表；必须提供 name，且 cases/benchmarks 至少一个非空，未知字段使声明失败。

#### spec.name

##### 名称

spec.name

##### 类型

string

##### 必填

true

##### 行为与约束

非空名称，≤512字节，无NUL。

#### spec.cases

##### 名称

spec.cases

##### 类型

Case[]

##### 必填

false

##### 行为与约束

正确性 case 数组；与 benchmarks 至少有一个非空，每项由 test.case 构造。

##### 默认值

空

#### spec.benchmarks

##### 名称

spec.benchmarks

##### 类型

Benchmark[]

##### 必填

false

##### 行为与约束

benchmark 数组；与 cases 至少有一个非空，每项由 test.bench 构造。

##### 默认值

空

#### spec.before_each

##### 名称

spec.before_each

##### 类型

function(t)

##### 必填

false

##### 行为与约束

每case/repetition一次，允许真实ws API yield。

##### 默认值

无

#### spec.after_each

##### 名称

spec.after_each

##### 类型

function(t)

##### 必填

false

##### 行为与约束

即使before部分失败也尝试执行；之后执行已登记defer。

##### 默认值

无

### 返回值

#### suite

##### 名称

suite

##### 类型

Suite

##### 行为与约束

返回该文件供执行器收集的声明对象。

### 失败方式

#### TEST_ARGUMENT

##### 错误码/代码

TEST_ARGUMENT

##### 行为与约束

参数类型、范围、数组结构或上下文状态错误时抛 Lua 错误。

#### 测试断言

##### 错误码/代码

测试断言

##### 行为与约束

断言先记录原生 sticky 失败，再抛私有错误标记；业务 pcall 吞掉错误也不会恢复通过。

### 限制与注意

- before_each失败时after_each必须容忍尚未完成的初始化。每case/repetition都有独立t上下文。
- 测试executor与mock loader单独编译；生产loader不含override registry或每次require的override查询。
- 通过 ws test/bench 的专用加载器导入 ws.test；生产保留此名称，即使存在业务 ws/test.lua 也会抛 TEST_MODE_REQUIRED。WS测试统一使用*.test.ws（生成*.test.lua）；Lua兼容测试使用*.test.lua，生产继续阻止旧*_test.lua。

### 具体示例

#### Lua兼容片段：业务测试文件

##### 标题

Lua兼容片段：业务测试文件

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local test = require "ws.test"
return test.suite {name="示例", cases={
    test.case("检查结果", function(t)
        t:eq(2+3, 5)
    end),
}}
```

### 实现状态

implemented

### 实现来源

lualib/ws/test.lua

### 适用语言/范围

Lua

### 源码溯源

- `lualib/ws/test.lua`；SHA-256 `c2cab12b336a056df63c7e301f1f8dc746f2f884c8662bda925c82ca381c1a7e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=testing)。


---

## test.case

实现状态：**implemented**；契约来源：`docs/api/data/testing.json`，条目 `test-case`。

### 名称

test.case

### 完整签名

test.case(name, fn [, options]) → Case

### 分类

用例声明

### 用途

构造一条测试，函数在真实 managed task 中执行。

### 行为与约束

- name 必须非空、≤512字节且无NUL；suite内case名称唯一。fn接收t，允许调用真实call/sleep/shared/conf/log。同步返回不代表通过，后台异常、sticky断言和资源清理仍须检查。

### 参数

#### name

##### 名称

name

##### 类型

string

##### 必填

true

##### 行为与约束

非空用例名，≤512 字节且无 NUL；报告和 --filter 使用它组成完整 ID。

#### fn

##### 名称

fn

##### 类型

function(t)

##### 必填

true

##### 行为与约束

function(t) 执行体；在真实 managed task 中运行，可使用框架 API 与 t:* 断言。

#### options

##### 名称

options

##### 类型

plain table

##### 必填

false

##### 行为与约束

只允许 timeout_ms 和 skip 的选项表；出现未知字段时声明失败。

##### 默认值

{}

#### options.timeout_ms

##### 名称

options.timeout_ms

##### 类型

integer

##### 必填

false

##### 行为与约束

1..3600000ms，单case执行预算，可再被CLI覆盖。

##### 默认值

清单默认

#### options.skip

##### 名称

options.skip

##### 类型

string

##### 必填

false

##### 行为与约束

非空跳过原因，≤1024字节，无NUL；不执行该case的hooks/body。

##### 默认值

不跳过

### 返回值

#### case

##### 名称

case

##### 类型

Case

##### 行为与约束

供suite.cases登记的描述对象。

### 失败方式

#### TEST_ARGUMENT

##### 错误码/代码

TEST_ARGUMENT

##### 行为与约束

参数类型、范围、数组结构或上下文状态错误时抛 Lua 错误。

#### 测试断言

##### 错误码/代码

测试断言

##### 行为与约束

断言先记录原生 sticky 失败，再抛私有错误标记；业务 pcall 吞掉错误也不会恢复通过。

### 限制与注意

- t 仅在所属用例/repetition 的准备、执行、清理期间有效；允许在 t 上保存本次测试的业务状态。
- 基于真实 ws VM/调度器运行；只在测试执行器提供，生产 require "ws.test" 抛 TEST_MODE_REQUIRED。

### 具体示例

#### Lua兼容片段：业务测试文件

##### 标题

Lua兼容片段：业务测试文件

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local test = require "ws.test"
return test.suite {name="示例", cases={
    test.case("检查结果", function(t)
        t:truthy(true)
    end),
}}
```

### 实现状态

implemented

### 实现来源

lualib/ws/test.lua

### 适用语言/范围

Lua

### 源码溯源

- `lualib/ws/test.lua`；SHA-256 `c2cab12b336a056df63c7e301f1f8dc746f2f884c8662bda925c82ca381c1a7e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=testing)。


