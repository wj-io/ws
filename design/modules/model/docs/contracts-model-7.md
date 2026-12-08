# 热更新语义实验模型：调用与执行段

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `Realm:call` — 执行引用，普通嵌套调用沿用当前段。（experimental）
- `Realm:entry` — 无条件建立当前版本的独立入口段。（experimental）

---

## Realm:call

实现状态：**experimental**；契约来源：`docs/api/data/model.json`，条目 `model-call`。

仅内部语义实验；不作为 ws 业务生产 API。

### 名称

Realm:call

### 完整签名

realm:call(reference, ...) -> ...

### 分类

调用与执行段

### 用途

执行引用，普通嵌套调用沿用当前段。

### 行为与约束

- 当前 coroutine 已有模型段时直接沿用其 Lease；没有段时先捕获入口的显式依赖传递闭包，再进入一个新段。
- 不同 coroutine 的模型上下文独立。传递闭包涵盖 deps、imports 及导出函数，即使某依赖在 yield 前没有真正执行，也会为旧段保留。
- 正常返回、异常和关闭挂起 coroutine 的清理路径都会解除本次帧/段持有。

### 实现状态

experimental

### 适用语言/范围

Lua

### 参数

#### reference

##### 名称

reference

##### 类型

ModelFunctionRef

##### 必填

true

##### 行为与约束

必须属于本 Realm。

#### ...

##### 名称

...

##### 类型

any

##### 必填

false

##### 默认值

无参数

##### 行为与约束

传给函数 body 的可变参数。

### 返回值

#### ...

##### 名称

...

##### 类型

any

##### 行为与约束

body 原样返回的多个 Lua 值。

### 失败方式

#### FOREIGN_REFERENCE

##### 错误码/代码

FOREIGN_REFERENCE

##### 行为与约束

传入值不是本 Realm 的有效模型函数引用。

#### VERSION_CONFLICT

##### 错误码/代码

VERSION_CONFLICT

##### 行为与约束

当前目录缺实现，或活动段缺少已声明的可调用依赖。

#### INCOMPATIBLE_ENVIRONMENT

##### 错误码/代码

INCOMPATIBLE_ENVIRONMENT

##### 行为与约束

所需 Cell 在环境中不存在。

#### 业务错误

##### 错误码/代码

业务错误

##### 行为与约束

body 原始错误继续向调用方抛出。

### 限制与注意

- 仅为 M0 可执行语义模型；在仓库根目录通过 make build/<platform>/tools/lua 构建工具，再用 build/<platform>/tools/lua your_model_example.lua 执行。示例显式设置 package.path，不是在 ws 业务 VM 中 require。
- FunctionID、ScriptID、CellID、依赖与捕获关系均由实验输入手工提供；此接口不执行源码捕获、自动身份分析或原生 VM 热更新。

### 具体示例

#### Lua兼容片段：显式执行稳定引用

##### 标题

Lua兼容片段：显式执行稳定引用

##### 适用语言/范围

lua

##### 错误码/代码

```lua
package.path = "lualib/?.lua;" .. package.path
local hot = require "ws.hot_model"
local realm = hot.new()
local function publish(batch)
    local p = realm:prepare(batch, realm:publication())
    return realm:commit(realm:plan(p), realm:publication())
end
publish({functions = {
    f = {body = function(_, x) return x + 1 end},
}})
local f = realm:ref("f")
assert(realm:call(f, 41) == 42)
```

### 实现来源

lualib/ws/hot_model.lua

### aliases

- realm:call

### 源码溯源

- `lualib/ws/hot_model.lua`；SHA-256 `3680095f20f25da512e3e98d2865580052d48886aa45b5185ad974667d2255e4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=model)。


---

## Realm:entry

实现状态：**experimental**；契约来源：`docs/api/data/model.json`，条目 `model-entry`。

仅内部语义实验；不作为 ws 业务生产 API。

### 名称

Realm:entry

### 完整签名

realm:entry(reference, ...) -> ...

### 分类

调用与执行段

### 用途

无条件建立当前版本的独立入口段。

### 行为与约束

- 即使调用方正处在旧段中，也重新从当前已发布目录捕获该入口依赖，作为独立事件执行。
- 入口返回或抛错后恢复原来的外层段；独立事件和真实旧栈 continuation 因此可以同时拥有不同的代码组合。

### 实现状态

experimental

### 适用语言/范围

Lua

### 参数

#### reference

##### 名称

reference

##### 类型

ModelFunctionRef

##### 必填

true

##### 行为与约束

本 Realm 的入口引用。

#### ...

##### 名称

...

##### 类型

any

##### 必填

false

##### 默认值

无参数

##### 行为与约束

原样转交 body 的参数。

### 返回值

#### ...

##### 名称

...

##### 类型

any

##### 行为与约束

独立入口 body 的多返回值。

### 失败方式

#### FOREIGN_REFERENCE

##### 错误码/代码

FOREIGN_REFERENCE

##### 行为与约束

引用不属于本 Realm。

#### VERSION_CONFLICT

##### 错误码/代码

VERSION_CONFLICT

##### 行为与约束

入口当前实现或其依赖缺失。

#### INCOMPATIBLE_ENVIRONMENT

##### 错误码/代码

INCOMPATIBLE_ENVIRONMENT

##### 行为与约束

入口环境缺少捕获。

#### 业务错误

##### 错误码/代码

业务错误

##### 行为与约束

body 原始错误传播。

### 限制与注意

- 仅为 M0 可执行语义模型；在仓库根目录通过 make build/<platform>/tools/lua 构建工具，再用 build/<platform>/tools/lua your_model_example.lua 执行。示例显式设置 package.path，不是在 ws 业务 VM 中 require。
- FunctionID、ScriptID、CellID、依赖与捕获关系均由实验输入手工提供；此接口不执行源码捕获、自动身份分析或原生 VM 热更新。

### 具体示例

#### Lua兼容片段：独立事件与旧 continuation 分开

##### 标题

Lua兼容片段：独立事件与旧 continuation 分开

##### 适用语言/范围

lua

##### 错误码/代码

```lua
package.path = "lualib/?.lua;" .. package.path
local hot = require "ws.hot_model"
local realm = hot.new()
local function publish(batch)
    local p = realm:prepare(batch, realm:publication())
    return realm:commit(realm:plan(p), realm:publication())
end
local f
publish({functions = {
    run = {deps = {"f"}, body = function(ctx)
        coroutine.yield("waiting")
        return realm:entry(f), ctx:call("f")
    end},
    f = {body = function() return "old" end},
}})
f = realm:ref("f")
local old = coroutine.create(function() return realm:ref("run")() end)
assert(select(2, coroutine.resume(old)) == "waiting")
publish({functions = {f = {body = function() return "new" end}}})
local ok, independent, continued = coroutine.resume(old)
assert(ok and independent == "new" and continued == "old")
```

### 实现来源

lualib/ws/hot_model.lua

### aliases

- realm:entry

### 源码溯源

- `lualib/ws/hot_model.lua`；SHA-256 `3680095f20f25da512e3e98d2865580052d48886aa45b5185ad974667d2255e4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=model)。


