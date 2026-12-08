# 业务测试与 benchmark：断言与辅助

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `t:eq` — 使用raw equality比较值；不调用__eq。（implemented）
- `t:fail` — 显式记录sticky断言失败并抛错。（implemented）
- `t:truthy` — 按Lua真值检查，只有false/nil失败。（implemented）
- `t:eventually` — 在单调时间预算内轮询不yield的状态谓词。（implemented）
- `t:mock_import` — unit setup首次导入前替换当前VM内可访问的源码依赖。（implemented）
- `t:defer` — 登记LIFO清理，单条清理失败不会阻止其余项。（implemented）
- `t:skip` — 动态跳过当前执行体，仍清理；不会覆盖此前的失败。（implemented）
- `t:deep_eq` — 原始数据深比较，支持环；不触发__index/__eq等元方法。（implemented）
- `t:raises` — 检查普通业务异常，可指定字面子串；不消除已有测试失败。（implemented）
- `t:write_file` — 原子替换case临时配置目录中的文件。（implemented）

---

## t:eq

实现状态：**implemented**；契约来源：`docs/api/data/testing.json`，条目 `test-context-eq`。

### 名称

t:eq

### 完整签名

t:eq(actual, expected [, message])

### 分类

断言与辅助

### 用途

使用raw equality比较值；不调用__eq。

### 行为与约束

- 使用raw equality比较值；不调用__eq。
- 正常返回表示该操作成功；断言方法失败记录到原生CaseContext，pcall捕获也不会使case通过。

### 参数

#### actual

##### 名称

actual

##### 类型

any

##### 必填

true

##### 行为与约束

实际值。

#### expected

##### 名称

expected

##### 类型

any

##### 必填

true

##### 行为与约束

预期值；table/userdata/function按身份比较。

#### message

##### 名称

message

##### 类型

any

##### 必填

false

##### 行为与约束

附加诊断，使用有界原始渲染。

##### 默认值

无

### 返回值

#### result

##### 名称

result

##### 类型

boolean | nil

##### 行为与约束

eq/deep_eq/truthy/eventually成功返回true；raises返回原始业务error；defer/write_file/mock_import等不承诺有意义返回值。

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
        t:eq(2+3,5)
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

## t:fail

实现状态：**implemented**；契约来源：`docs/api/data/testing.json`，条目 `test-context-fail`。

### 名称

t:fail

### 完整签名

t:fail(message)

### 分类

断言与辅助

### 用途

显式记录sticky断言失败并抛错。

### 行为与约束

- 显式记录sticky断言失败并抛错。
- 正常返回表示该操作成功；断言方法失败记录到原生CaseContext，pcall捕获也不会使case通过。

### 参数

#### message

##### 名称

message

##### 类型

any

##### 必填

false

##### 行为与约束

有界原始错误诊断；省略时使用默认说明。

##### 默认值

explicit test failure

### 返回值

#### result

##### 名称

result

##### 类型

boolean | nil

##### 行为与约束

eq/deep_eq/truthy/eventually成功返回true；raises返回原始业务error；defer/write_file/mock_import等不承诺有意义返回值。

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
        t:fail("业务状态不符合预期")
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

## t:truthy

实现状态：**implemented**；契约来源：`docs/api/data/testing.json`，条目 `test-context-truthy`。

### 名称

t:truthy

### 完整签名

t:truthy(value [, message])

### 分类

断言与辅助

### 用途

按Lua真值检查，只有false/nil失败。

### 行为与约束

- 按Lua真值检查，只有false/nil失败。
- 正常返回表示该操作成功；断言方法失败记录到原生CaseContext，pcall捕获也不会使case通过。

### 参数

#### value

##### 名称

value

##### 类型

any

##### 必填

true

##### 行为与约束

被检查值，0和空字符串在Lua中为真。

#### message

##### 名称

message

##### 类型

any

##### 必填

false

##### 行为与约束

失败诊断。

##### 默认值

默认诊断

### 返回值

#### result

##### 名称

result

##### 类型

boolean | nil

##### 行为与约束

eq/deep_eq/truthy/eventually成功返回true；raises返回原始业务error；defer/write_file/mock_import等不承诺有意义返回值。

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
        t:truthy(0)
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

## t:eventually

实现状态：**implemented**；契约来源：`docs/api/data/testing.json`，条目 `test-context-eventually`。

### 名称

t:eventually

### 完整签名

t:eventually(predicate [, options])

### 分类

断言与辅助

### 用途

在单调时间预算内轮询不yield的状态谓词。

### 行为与约束

- 在单调时间预算内轮询不yield的状态谓词。
- 正常返回表示该操作成功；断言方法失败记录到原生CaseContext，pcall捕获也不会使case通过。

### 参数

#### predicate

##### 名称

predicate

##### 类型

function() → boolean[,detail]

##### 必填

true

##### 行为与约束

立即求值；true成功，false/nil继续，异常直接失败。禁止call/sleep等等待。

#### options

##### 名称

options

##### 类型

plain table

##### 必填

false

##### 行为与约束

只允许timeout_ms/interval_ms。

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

1..3600000ms，受剩余执行时间约束。

##### 默认值

1000

#### options.interval_ms

##### 名称

options.interval_ms

##### 类型

integer

##### 必填

false

##### 行为与约束

1..3600000ms，失败尝试之间通过真实module.sleep等待。

##### 默认值

10

### 返回值

#### result

##### 名称

result

##### 类型

boolean | nil

##### 行为与约束

eq/deep_eq/truthy/eventually成功返回true；raises返回原始业务error；defer/write_file/mock_import等不承诺有意义返回值。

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
- 不会虚拟时间；native.call_no_yield在同一个managed task中阻止谓词挂起，实际等待用module.sleep。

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
        local attempts=0
        t:eventually(function() attempts=attempts+1;return attempts>=3 end,
          {timeout_ms=100,interval_ms=1})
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

## t:mock_import

实现状态：**implemented**；契约来源：`docs/api/data/testing.json`，条目 `test-context-mock-import`。

### 名称

t:mock_import

### 完整签名

t:mock_import(name, replacement)

### 分类

断言与辅助

### 用途

unit setup首次导入前替换当前VM内可访问的源码依赖。

### 行为与约束

- 只在unit before_each阶段开放。先完成正常caller/target/VM owner鉴权，再按canonical source登记替代；不开放debug/package.loaded，不替换ws.*。
- 已加载时报TEST_IMPORT_ALREADY_LOADED，同一canonical源重复登记报TEST_IMPORT_CONFLICT；public helper和其他owner无法借当前VM取得私有权限。

### 参数

#### name

##### 名称

name

##### 类型

string

##### 必填

true

##### 行为与约束

正常require名称，必须解析到捕获的真实源码。

#### replacement

##### 名称

replacement

##### 类型

any except nil

##### 必填

true

##### 行为与约束

普通require缓存替身，可为table/function/false等；同源身份保持不变。

### 返回值

#### result

##### 名称

result

##### 类型

boolean | nil

##### 行为与约束

eq/deep_eq/truthy/eventually成功返回true；raises返回原始业务error；defer/write_file/mock_import等不承诺有意义返回值。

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

#### TEST_IMPORT_SETUP_REQUIRED

##### 错误码/代码

TEST_IMPORT_SETUP_REQUIRED

##### 行为与约束

当前不是unit setup阶段；先完成来源鉴权后再检查阶段许可。

#### TEST_IMPORT_ALREADY_LOADED / TEST_IMPORT_CONFLICT

##### 错误码/代码

TEST_IMPORT_ALREADY_LOADED / TEST_IMPORT_CONFLICT

##### 行为与约束

已加载或重复canonical override。

#### IMPORT_NOT_ALLOWED / SOURCE_MISSING / TEST_IMPORT_FORBIDDEN

##### 错误码/代码

IMPORT_NOT_ALLOWED / SOURCE_MISSING / TEST_IMPORT_FORBIDDEN

##### 行为与约束

归属、真实源码或原生替换限制。

### 限制与注意

- t 仅在所属用例/repetition 的准备、执行、清理期间有效；允许在 t 上保存本次测试的业务状态。
- 基于真实 ws VM/调度器运行；只在测试执行器提供，生产 require "ws.test" 抛 TEST_MODE_REQUIRED。
- 以普通语句调用t:mock_import；尾调用抹除直接来源时拒绝IMPORT_NOT_ALLOWED，避免借更远caller权限。
- 跨module替身使用测试计划replace和真实fixture VM，不能跨VM传Lua闭包。

### 具体示例

#### Lua兼容片段：业务测试文件

##### 标题

Lua兼容片段：业务测试文件

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local test=require "ws.test"
return test.suite{name="替身",before_each=function(t)
  t:mock_import("repository",{price=12})
end,cases={test.case("读取",function(t)
  t:eq(require("repository").price,12)
end)}}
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

## t:defer

实现状态：**implemented**；契约来源：`docs/api/data/testing.json`，条目 `test-context-defer`。

### 名称

t:defer

### 完整签名

t:defer(fn)

### 分类

断言与辅助

### 用途

登记LIFO清理，单条清理失败不会阻止其余项。

### 行为与约束

- 登记LIFO清理，单条清理失败不会阻止其余项。
- 正常返回表示该操作成功；断言方法失败记录到原生CaseContext，pcall捕获也不会使case通过。

### 参数

#### fn

##### 名称

fn

##### 类型

function(t)

##### 必填

true

##### 行为与约束

清理函数，可使用框架API yield；最多登记1024条。

### 返回值

#### result

##### 名称

result

##### 类型

boolean | nil

##### 行为与约束

eq/deep_eq/truthy/eventually成功返回true；raises返回原始业务error；defer/write_file/mock_import等不承诺有意义返回值。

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
- after_each后按LIFO执行；defer执行期间不能再登记新defer。全部清理共用cleanup预算。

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
        local resource={closed=false}
        t:defer(function() resource.closed=true end)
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

## t:skip

实现状态：**implemented**；契约来源：`docs/api/data/testing.json`，条目 `test-context-skip`。

### 名称

t:skip

### 完整签名

t:skip(reason)

### 分类

断言与辅助

### 用途

动态跳过当前执行体，仍清理；不会覆盖此前的失败。

### 行为与约束

- 动态跳过当前执行体，仍清理；不会覆盖此前的失败。
- 正常返回表示该操作成功；断言方法失败记录到原生CaseContext，pcall捕获也不会使case通过。

### 参数

#### reason

##### 名称

reason

##### 类型

string

##### 必填

true

##### 行为与约束

非空、≤1024字节且无NUL的原因。

### 返回值

#### result

##### 名称

result

##### 类型

boolean | nil

##### 行为与约束

eq/deep_eq/truthy/eventually成功返回true；raises返回原始业务error；defer/write_file/mock_import等不承诺有意义返回值。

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
        t:skip("本场景无需执行")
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

## t:deep_eq

实现状态：**implemented**；契约来源：`docs/api/data/testing.json`，条目 `test-context-deep-eq`。

### 名称

t:deep_eq

### 完整签名

t:deep_eq(actual, expected [, message])

### 分类

断言与辅助

### 用途

原始数据深比较，支持环；不触发__index/__eq等元方法。

### 行为与约束

- 原始数据深比较，支持环；不触发__index/__eq等元方法。
- 正常返回表示该操作成功；断言方法失败记录到原生CaseContext，pcall捕获也不会使case通过。

### 参数

#### actual

##### 名称

actual

##### 类型

any

##### 必填

true

##### 行为与约束

实际数据。

#### expected

##### 名称

expected

##### 类型

any

##### 必填

true

##### 行为与约束

预期数据；table键使用原始键身份。

#### message

##### 名称

message

##### 类型

any

##### 必填

false

##### 行为与约束

附加诊断。

##### 默认值

无

### 返回值

#### result

##### 名称

result

##### 类型

boolean | nil

##### 行为与约束

eq/deep_eq/truthy/eventually成功返回true；raises返回原始业务error；defer/write_file/mock_import等不承诺有意义返回值。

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
- 深度预算32、节点预算10000，超限明确失败；不把大型比较无限展开。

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
        t:deep_eq({a={1,2}},{a={1,2}})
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

## t:raises

实现状态：**implemented**；契约来源：`docs/api/data/testing.json`，条目 `test-context-raises`。

### 名称

t:raises

### 完整签名

t:raises(fn [, contains]) → error_value

### 分类

断言与辅助

### 用途

检查普通业务异常，可指定字面子串；不消除已有测试失败。

### 行为与约束

- 检查普通业务异常，可指定字面子串；不消除已有测试失败。
- 正常返回表示该操作成功；断言方法失败记录到原生CaseContext，pcall捕获也不会使case通过。

### 参数

#### fn

##### 名称

fn

##### 类型

function()

##### 必填

true

##### 行为与约束

预期抛普通业务错误的函数，允许正常框架yield。

#### contains

##### 名称

contains

##### 类型

string

##### 必填

false

##### 行为与约束

可选字面子串，不是Lua pattern。

##### 默认值

不限制错误文本

### 返回值

#### result

##### 名称

result

##### 类型

boolean | nil

##### 行为与约束

eq/deep_eq/truthy/eventually成功返回true；raises返回原始业务error；defer/write_file/mock_import等不承诺有意义返回值。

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
- fn内调用t:eq失败不是普通业务错误，私有断言/skip标记继续传播；不能用raises清掉断言失败。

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
        t:raises(function() error("invalid quantity") end,"invalid quantity")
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

## t:write_file

实现状态：**implemented**；契约来源：`docs/api/data/testing.json`，条目 `test-context-write-file`。

### 名称

t:write_file

### 完整签名

t:write_file(relative_path, bytes)

### 分类

断言与辅助

### 用途

原子替换case临时配置目录中的文件。

### 行为与约束

- 原子替换case临时配置目录中的文件。
- 正常返回表示该操作成功；断言方法失败记录到原生CaseContext，pcall捕获也不会使case通过。

### 参数

#### relative_path

##### 名称

relative_path

##### 类型

string

##### 必填

true

##### 行为与约束

相对路径，禁止绝对路径、反斜线、空组件、.、..、NUL与符号链接逃逸。

#### bytes

##### 名称

bytes

##### 类型

string

##### 必填

true

##### 行为与约束

最多4MiB原始数据，允许二进制；父目录按需创建。

### 返回值

#### result

##### 名称

result

##### 类型

boolean | nil

##### 行为与约束

eq/deep_eq/truthy/eventually成功返回true；raises返回原始业务error；defer/write_file/mock_import等不承诺有意义返回值。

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

#### TEST_FILE_PATH_OR_SIZE / TEST_FILE_IO

##### 错误码/代码

TEST_FILE_PATH_OR_SIZE / TEST_FILE_IO

##### 行为与约束

路径、大小、符号链接或文件I/O错误。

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
        t:write_file("config/app.yaml","limit: 20\n")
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


