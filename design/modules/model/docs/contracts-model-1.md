# 热更新语义实验模型：模型与环境

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `Realm:cell` — 取得指定环境中的真实 Cell 存储对象。（experimental）
- `hot_model.new` — 创建一个独立的实验 Realm。（experimental）
- `Realm:publication` — 读取当前模型发布号。（experimental）
- `Realm:new_environment` — 为一个工厂实例创建独立的 Cell 环境。（experimental）

---

## Realm:cell

实现状态：**experimental**；契约来源：`docs/api/data/model.json`，条目 `model-cell`。

仅内部语义实验；不作为 ws 业务生产 API。

### 名称

Realm:cell

### 完整签名

realm:cell(cell_id [, environment]) -> Cell

### 分类

模型与环境

### 用途

取得指定环境中的真实 Cell 存储对象。

### 行为与约束

- 返回已存在的 Cell 包装表，业务状态存放于其 value 字段；多次查找同一环境同一 CellID 返回相同对象。
- 此方法不创建缺失的 Cell，也不要求调用方正处在模型 body 内。它适合实验宿主设置状态或断言对象身份。
- 模型业务 body 应使用 ctx:cell，额外遵守 captures 声明；Realm:cell 本身不是权限安全边界。

### 实现状态

experimental

### 适用语言/范围

Lua

### 参数

#### cell_id

##### 名称

cell_id

##### 类型

string

##### 必填

true

##### 行为与约束

非空 CellID。默认环境中的 Cells 来自已成功提交的 batch.cells。

#### environment

##### 名称

environment

##### 类型

Environment

##### 必填

false

##### 默认值

默认环境

##### 行为与约束

本 Realm 的环境；不提供时使用默认环境。

### 返回值

#### cell

##### 名称

cell

##### 类型

Cell

##### 行为与约束

普通模型表，包含可读写 value 字段。取得的是存储对象，不是当前值的副本。

### 失败方式

#### UNKNOWN_CELL

##### 错误码/代码

UNKNOWN_CELL

##### 行为与约束

该环境没有对应 CellID。

#### FOREIGN_ENVIRONMENT

##### 错误码/代码

FOREIGN_ENVIRONMENT

##### 行为与约束

环境无效或来自其他 Realm。

#### INVALID_MODEL_INPUT

##### 错误码/代码

INVALID_MODEL_INPUT

##### 行为与约束

CellID 不是非空字符串。

### 限制与注意

- 仅为 M0 可执行语义模型；在仓库根目录通过 make build/<platform>/tools/lua 构建工具，再用 build/<platform>/tools/lua your_model_example.lua 执行。示例显式设置 package.path，不是在 ws 业务 VM 中 require。
- FunctionID、ScriptID、CellID、依赖与捕获关系均由实验输入手工提供；此接口不执行源码捕获、自动身份分析或原生 VM 热更新。

### 具体示例

#### Lua兼容片段：状态保持同一个 Cell

##### 标题

Lua兼容片段：状态保持同一个 Cell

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
publish({
    cells = {count = 0},
    functions = {increment = {
        captures = {"count"},
        body = function(ctx, step)
            local cell = ctx:cell("count")
            cell.value = cell.value + (step or 1)
            return cell.value
        end,
    }},
})
local cell = realm:cell("count")
cell.value = 40
assert(realm:ref("increment")(2) == 42)
assert(rawequal(cell, realm:cell("count")))
```

### 实现来源

lualib/ws/hot_model.lua

### aliases

- realm:cell

### 源码溯源

- `lualib/ws/hot_model.lua`；SHA-256 `3680095f20f25da512e3e98d2865580052d48886aa45b5185ad974667d2255e4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=model)。


---

## hot_model.new

实现状态：**experimental**；契约来源：`docs/api/data/model.json`，条目 `model-new`。

仅内部语义实验；不作为 ws 业务生产 API。

### 名称

hot_model.new

### 完整签名

hot_model.new() -> Realm

### 分类

模型与环境

### 用途

创建一个独立的实验 Realm。

### 行为与约束

- 创建空函数目录、空脚本目录、默认环境和按 coroutine 隔离的执行段栈；初始 PublicationID 为 0。
- Realm 是普通 Lua 模型对象，不创建独立 lua_State、worker 或业务 module。多个模型 Realm 可在同一个测试解释器中并存。

### 实现状态

experimental

### 适用语言/范围

Lua

### 参数



### 返回值

#### realm

##### 名称

realm

##### 类型

Realm

##### 行为与约束

模型实例。后续 prepared、plan、reference、environment 和 callback 都归属该 Realm。

### 失败方式



### 限制与注意

- 别名 hot 来自 local hot = require "ws.hot_model"；模块名在代码文件中为 ws.hot_model。
- 此函数没有业务初始化参数，也不会自动加载任何业务源码。
- 仅为 M0 可执行语义模型；在仓库根目录通过 make build/<platform>/tools/lua 构建工具，再用 build/<platform>/tools/lua your_model_example.lua 执行。示例显式设置 package.path，不是在 ws 业务 VM 中 require。
- FunctionID、ScriptID、CellID、依赖与捕获关系均由实验输入手工提供；此接口不执行源码捕获、自动身份分析或原生 VM 热更新。

### 具体示例

#### Lua兼容片段：创建空 Realm

##### 标题

Lua兼容片段：创建空 Realm

##### 适用语言/范围

lua

##### 错误码/代码

```lua
package.path = "lualib/?.lua;" .. package.path
local hot = require "ws.hot_model"
local realm = hot.new()
assert(realm:publication() == 0)
```

### 实现来源

lualib/ws/hot_model.lua

### aliases

- hot.new

### 源码溯源

- `lualib/ws/hot_model.lua`；SHA-256 `3680095f20f25da512e3e98d2865580052d48886aa45b5185ad974667d2255e4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=model)。


---

## Realm:publication

实现状态：**experimental**；契约来源：`docs/api/data/model.json`，条目 `model-publication`。

仅内部语义实验；不作为 ws 业务生产 API。

### 名称

Realm:publication

### 完整签名

realm:publication() -> integer

### 分类

模型与环境

### 用途

读取当前模型发布号。

### 行为与约束

- 新 Realm 的发布号为 0；每次成功 commit 都将其加 1，包括没有实现变化的空批次。
- prepare、plan、abort、业务 Cell 写入和调用本身均不推进此发布号。它与 ws 中尚待实现的正式 PublicationID 接口分开。

### 实现状态

experimental

### 适用语言/范围

Lua

### 参数



### 返回值

#### publication

##### 名称

publication

##### 类型

integer

##### 行为与约束

当前发布序号，用于 prepare/commit 的预期基线。

### 失败方式

#### INVALID_REALM

##### 错误码/代码

INVALID_REALM

##### 行为与约束

接收者不是模型创建的有效 Realm。

### 限制与注意

- 仅为 M0 可执行语义模型；在仓库根目录通过 make build/<platform>/tools/lua 构建工具，再用 build/<platform>/tools/lua your_model_example.lua 执行。示例显式设置 package.path，不是在 ws 业务 VM 中 require。
- FunctionID、ScriptID、CellID、依赖与捕获关系均由实验输入手工提供；此接口不执行源码捕获、自动身份分析或原生 VM 热更新。

### 具体示例

#### Lua兼容片段：读取提交后的版本

##### 标题

Lua兼容片段：读取提交后的版本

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
assert(realm:publication() == 1)
```

### 实现来源

lualib/ws/hot_model.lua

### aliases

- realm:publication

### 源码溯源

- `lualib/ws/hot_model.lua`；SHA-256 `3680095f20f25da512e3e98d2865580052d48886aa45b5185ad974667d2255e4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=model)。


---

## Realm:new_environment

实现状态：**experimental**；契约来源：`docs/api/data/model.json`，条目 `model-new-environment`。

仅内部语义实验；不作为 ws 业务生产 API。

### 名称

Realm:new_environment

### 完整签名

realm:new_environment(initializers) -> Environment

### 分类

模型与环境

### 用途

为一个工厂实例创建独立的 Cell 环境。

### 行为与约束

- initializers 的每个字符串键成为该环境的 CellID，值经纯字面量复制后放入真实的 Cell.value 存储。
- 不同环境中即使 CellID 和当前值相同，Cell 对象也不会合并；同一环境下多个引用可共享同一个 Cell。
- 创建环境会改变引用集合世代，已经生成的计划随后提交会因 STALE_PLAN 被拒绝。

### 实现状态

experimental

### 适用语言/范围

Lua

### 参数

#### initializers

##### 名称

initializers

##### 类型

table<string, literal>

##### 必填

true

##### 行为与约束

无 metatable 的表。键为非空 CellID；值限 nil/布尔/字符串/有限数值及无环普通表，嵌套键限字符串或整数。空表合法。

### 返回值

#### environment

##### 名称

environment

##### 类型

Environment

##### 行为与约束

不透明模型环境；传给 realm:ref(id, environment) 或 realm:cell(id, environment)。

### 失败方式

#### INVALID_MODEL_INPUT

##### 错误码/代码

INVALID_MODEL_INPUT

##### 行为与约束

初始化表、CellID、数值、键或循环不合法。

#### PREPARE_EFFECT_FORBIDDEN

##### 错误码/代码

PREPARE_EFFECT_FORBIDDEN

##### 行为与约束

初始化中出现函数、userdata、thread 或带元表的对象。

### 限制与注意

- 此环境不会自动继承默认环境的 Cells；工厂需要的全部捕获应在 initializers 中提供。
- 捕获名仍须在 prepare 的 batch.cells 中声明过，才能编译成该模型函数描述。
- 仅为 M0 可执行语义模型；在仓库根目录通过 make build/<platform>/tools/lua 构建工具，再用 build/<platform>/tools/lua your_model_example.lua 执行。示例显式设置 package.path，不是在 ws 业务 VM 中 require。
- FunctionID、ScriptID、CellID、依赖与捕获关系均由实验输入手工提供；此接口不执行源码捕获、自动身份分析或原生 VM 热更新。

### 具体示例

#### Lua兼容片段：两个工厂计数器互不混合

##### 标题

Lua兼容片段：两个工厂计数器互不混合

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
publish({
    cells = {count = 0},
    functions = {increment = {
        captures = {"count"},
        body = function(ctx, step)
            local cell = ctx:cell("count")
            cell.value = cell.value + (step or 1)
            return cell.value
        end,
    }},
})
local first = realm:new_environment({count = 100})
local second = realm:new_environment({count = 100})
local a = realm:ref("increment", first)
local b = realm:ref("increment", second)
assert(a(1) == 101 and a(1) == 102 and b(1) == 101)
assert(realm:cell("count", first) ~= realm:cell("count", second))
```

### 实现来源

lualib/ws/hot_model.lua

### aliases

- realm:new_environment

### 源码溯源

- `lualib/ws/hot_model.lua`；SHA-256 `3680095f20f25da512e3e98d2865580052d48886aa45b5185ad974667d2255e4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=model)。


