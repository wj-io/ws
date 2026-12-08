# 热更新语义实验模型：模型对象操作

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ModelScriptRef[field]` — 按执行上下文读取脚本导出槽。（experimental）
- `Cell.value` — 读取或修改 Cell 当前保存的业务值。（experimental）
- `ModelFunctionRef(...)` — 以普通调用语法执行模型函数引用。（experimental）

---

## ModelScriptRef[field]

实现状态：**experimental**；契约来源：`docs/api/data/model.json`，条目 `model-script-index`。

仅内部语义实验；不作为 ws 业务生产 API。

### 名称

ModelScriptRef[field]

### 完整签名

value = script[export_name]

### 分类

模型对象操作

### 用途

按执行上下文读取脚本导出槽。

### 行为与约束

- 无活动段时使用当前已发布导出；有活动段时只使用该段固定的旧脚本导出，因此新版删除导出后，旧帧第一次访问原导出仍可成立。
- 函数槽返回 ModelFunctionRef，状态槽返回该槽保存的值。存在脚本但没有该字段时返回 nil。
- 状态导出 {cell = "id"} 在新槽首次成功提交时捕获默认环境该 Cell 的当前值；后续同名同 Cell 的状态槽沿用原值。

### 实现状态

experimental

### 适用语言/范围

Lua

### 参数

#### script

##### 名称

script

##### 类型

ModelScriptRef

##### 必填

true

##### 行为与约束

realm:script 或 ctx:script 返回的脚本引用。

#### export_name

##### 名称

export_name

##### 类型

any

##### 必填

true

##### 行为与约束

通常为非空字符串导出名；不存在的字段得到 nil。

### 返回值

#### value

##### 名称

value

##### 类型

ModelFunctionRef | any | nil

##### 行为与约束

导出函数引用、已捕获的状态值或缺失时的 nil。

### 失败方式

#### NO_SCRIPT

##### 错误码/代码

NO_SCRIPT

##### 行为与约束

当前所选目录没有该 ScriptID。

#### VERSION_CONFLICT

##### 错误码/代码

VERSION_CONFLICT

##### 行为与约束

活动段未捕获这个脚本。

#### READ_ONLY_SCRIPT_REF

##### 错误码/代码

READ_ONLY_SCRIPT_REF

##### 行为与约束

通过普通字段赋值修改脚本引用。

### 限制与注意

- 只读由普通表元方法实现；这是语义模型，不是可防止 rawset 绕过的安全容器。
- 仅为 M0 可执行语义模型；在仓库根目录通过 make build/<platform>/tools/lua 构建工具，再用 build/<platform>/tools/lua your_model_example.lua 执行。示例显式设置 package.path，不是在 ws 业务 VM 中 require。
- FunctionID、ScriptID、CellID、依赖与捕获关系均由实验输入手工提供；此接口不执行源码捕获、自动身份分析或原生 VM 热更新。

### 具体示例

#### Lua兼容片段：状态导出保存的是当时的值

##### 标题

Lua兼容片段：状态导出保存的是当时的值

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
publish({cells = {state = {version = 1}}, scripts = {cfg = {value = {cell = "state"}}}})
local script = realm:script("cfg")
local original = script.value
realm:cell("state").value = {version = 2}
assert(script.value == original and script.value.version == 1)
assert(script.missing == nil)
```

### 实现来源

lualib/ws/hot_model.lua

### 源码溯源

- `lualib/ws/hot_model.lua`；SHA-256 `3680095f20f25da512e3e98d2865580052d48886aa45b5185ad974667d2255e4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=model)。


---

## Cell.value

实现状态：**experimental**；契约来源：`docs/api/data/model.json`，条目 `model-cell-value`。

仅内部语义实验；不作为 ws 业务生产 API。

### 名称

Cell.value

### 完整签名

cell.value = value; value = cell.value

### 分类

模型对象操作

### 用途

读取或修改 Cell 当前保存的业务值。

### 行为与约束

- Cell 是包含 value 字段的普通 Lua 表。业务赋值保留 Cell 自身身份，并可使所有共享它的函数看到新值。
- 运行期间 value 可保存任意普通 Lua 值，包括模型函数引用；仅初始化输入受纯字面量限制。更新某个函数的默认实现，不会覆盖业务主动把 Cell 从引用 H 改成引用 G 的赋值。
- 已有状态导出槽捕获的是导出时的 value；随后重新赋值 Cell.value 不会把该导出槽改为实时 getter。

### 实现状态

experimental

### 适用语言/范围

Lua

### 参数

#### cell

##### 名称

cell

##### 类型

Cell

##### 必填

true

##### 行为与约束

由 realm:cell 或 ctx:cell 返回的模型存储对象。

#### value

##### 名称

value

##### 类型

any

##### 必填

true

##### 行为与约束

赋给 value 的业务值；写入 nil 表示当前值为 nil。

### 返回值

#### value

##### 名称

value

##### 类型

any

##### 行为与约束

读取时返回当前保存的值，不自动克隆表或模型引用。

### 失败方式



### 限制与注意

- 这是实验模型的普通表字段，不是受管理 VM UpVal 的原生 API。不要依赖 rawset 或修改 Cell 的其他字段来模拟正式运行时能力。
- 仅为 M0 可执行语义模型；在仓库根目录通过 make build/<platform>/tools/lua 构建工具，再用 build/<platform>/tools/lua your_model_example.lua 执行。示例显式设置 package.path，不是在 ws 业务 VM 中 require。
- FunctionID、ScriptID、CellID、依赖与捕获关系均由实验输入手工提供；此接口不执行源码捕获、自动身份分析或原生 VM 热更新。

### 具体示例

#### Lua兼容片段：共享对象内容与重新赋值分开

##### 标题

Lua兼容片段：共享对象内容与重新赋值分开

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
publish({cells = {state = {count = 1}}})
local cell = realm:cell("state")
local original = cell.value
cell.value.count = 2
assert(original.count == 2)
cell.value = {count = 3}
assert(cell.value ~= original and original.count == 2)
```

### 实现来源

lualib/ws/hot_model.lua

### 源码溯源

- `lualib/ws/hot_model.lua`；SHA-256 `3680095f20f25da512e3e98d2865580052d48886aa45b5185ad974667d2255e4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=model)。


---

## ModelFunctionRef(...)

实现状态：**experimental**；契约来源：`docs/api/data/model.json`，条目 `model-reference-call`。

仅内部语义实验；不作为 ws 业务生产 API。

### 名称

ModelFunctionRef(...)

### 完整签名

reference(...) -> ...

### 分类

模型对象操作

### 用途

以普通调用语法执行模型函数引用。

### 行为与约束

- 该 __call 操作转发到所属 Realm:call；当前 coroutine 没有执行段时创建新段，有段时沿用该段固定的依赖组合。
- 真实 coroutine.yield 保留已有帧和段，恢复后仍调用其原来固定的旧依赖；它不会自动成为迁移检查点。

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

由 realm:ref 或脚本函数导出获得的引用。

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

原样传给 body(ctx, ...)，保留 Lua 多返回值和 nil 位置。

### 返回值

#### ...

##### 名称

...

##### 类型

any

##### 行为与约束

body 的多返回值。

### 失败方式

#### VERSION_CONFLICT

##### 错误码/代码

VERSION_CONFLICT

##### 行为与约束

缺少当前实现或调用了本段没有声明并捕获的函数依赖。

#### INCOMPATIBLE_ENVIRONMENT

##### 错误码/代码

INCOMPATIBLE_ENVIRONMENT

##### 行为与约束

所选实现要求的捕获 Cell 不存在。

#### 业务错误

##### 错误码/代码

业务错误

##### 行为与约束

body 抛出的错误原样传播。

### 限制与注意

- 使用 realm:entry(reference, ...) 可明确建立独立新段，不沿用外层旧段。
- 仅为 M0 可执行语义模型；在仓库根目录通过 make build/<platform>/tools/lua 构建工具，再用 build/<platform>/tools/lua your_model_example.lua 执行。示例显式设置 package.path，不是在 ws 业务 VM 中 require。
- FunctionID、ScriptID、CellID、依赖与捕获关系均由实验输入手工提供；此接口不执行源码捕获、自动身份分析或原生 VM 热更新。

### 具体示例

#### Lua兼容片段：普通调用语法

##### 标题

Lua兼容片段：普通调用语法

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
assert(f(41) == 42)
```

### 实现来源

lualib/ws/hot_model.lua

### 源码溯源

- `lualib/ws/hot_model.lua`；SHA-256 `3680095f20f25da512e3e98d2865580052d48886aa45b5185ad974667d2255e4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=model)。


