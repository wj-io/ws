# 热更新语义实验模型：body 上下文

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `Context:cell` — 访问当前函数明确声明的捕获 Cell。（experimental）
- `Context:script` — 读取本段已捕获的脚本导出。（experimental）
- `Context:call` — 在当前固定段内调用函数，字符串形式沿用当前环境。（experimental）

---

## Context:cell

实现状态：**experimental**；契约来源：`docs/api/data/model.json`，条目 `model-context-cell`。

仅内部语义实验；不作为 ws 业务生产 API。

### 名称

Context:cell

### 完整签名

ctx:cell(cell_id) -> Cell

### 分类

body 上下文

### 用途

访问当前函数明确声明的捕获 Cell。

### 行为与约束

- 只允许读取当前实现 captures 中列出的 CellID，并从当前引用绑定的环境取得真实 Cell。
- 同一环境的多个函数得到同一个 Cell 对象，修改 value 对共享该存储的函数可见；本方法不复制业务状态。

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

在当前实现 captures 数组中声明的 CellID。

### 返回值

#### cell

##### 名称

cell

##### 类型

Cell

##### 行为与约束

真实模型 Cell 包装表，使用 cell.value 读取或写入状态。

### 失败方式

#### STALE_CONTEXT

##### 错误码/代码

STALE_CONTEXT

##### 行为与约束

ctx 已离开当前活动 body/段。

#### UNDECLARED_CAPTURE

##### 错误码/代码

UNDECLARED_CAPTURE

##### 行为与约束

当前实现未声明该 CellID。

#### UNKNOWN_CELL

##### 错误码/代码

UNKNOWN_CELL

##### 行为与约束

环境缺少该 Cell。

### 限制与注意

- 仅为 M0 可执行语义模型；在仓库根目录通过 make build/<platform>/tools/lua 构建工具，再用 build/<platform>/tools/lua your_model_example.lua 执行。示例显式设置 package.path，不是在 ws 业务 VM 中 require。
- FunctionID、ScriptID、CellID、依赖与捕获关系均由实验输入手工提供；此接口不执行源码捕获、自动身份分析或原生 VM 热更新。

### 具体示例

#### Lua兼容片段：修改共享捕获状态

##### 标题

Lua兼容片段：修改共享捕获状态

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
local run = realm:ref("increment")
assert(run(2) == 2 and run(3) == 5)
```

### 实现来源

lualib/ws/hot_model.lua

### aliases

- ctx:cell

### 源码溯源

- `lualib/ws/hot_model.lua`；SHA-256 `3680095f20f25da512e3e98d2865580052d48886aa45b5185ad974667d2255e4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=model)。


---

## Context:script

实现状态：**experimental**；契约来源：`docs/api/data/model.json`，条目 `model-context-script`。

仅内部语义实验；不作为 ws 业务生产 API。

### 名称

Context:script

### 完整签名

ctx:script(script_id) -> ModelScriptRef

### 分类

body 上下文

### 用途

读取本段已捕获的脚本导出。

### 行为与约束

- 函数描述的 imports 需要列出该 ScriptID；模型在入口捕获其导出和必要函数依赖。
- 返回的是稳定脚本引用。其字段在当前旧段解析为原来的导出，而不会临时从最新脚本目录重新取值。

### 实现状态

experimental

### 适用语言/范围

Lua

### 参数

#### script_id

##### 名称

script_id

##### 类型

string

##### 必填

true

##### 行为与约束

已在 imports 中声明并由本段捕获的 ScriptID。

### 返回值

#### script

##### 名称

script

##### 类型

ModelScriptRef

##### 行为与约束

段内可用的模型脚本引用。

### 失败方式

#### STALE_CONTEXT

##### 错误码/代码

STALE_CONTEXT

##### 行为与约束

ctx 不再属于当前有效 body/段。

#### VERSION_CONFLICT

##### 错误码/代码

VERSION_CONFLICT

##### 行为与约束

本段未声明或未捕获该脚本。

### 限制与注意

- 仅为 M0 可执行语义模型；在仓库根目录通过 make build/<platform>/tools/lua 构建工具，再用 build/<platform>/tools/lua your_model_example.lua 执行。示例显式设置 package.path，不是在 ws 业务 VM 中 require。
- FunctionID、ScriptID、CellID、依赖与捕获关系均由实验输入手工提供；此接口不执行源码捕获、自动身份分析或原生 VM 热更新。

### 具体示例

#### Lua兼容片段：通过 imports 使用脚本函数

##### 标题

Lua兼容片段：通过 imports 使用脚本函数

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
    functions = {
        value = {body = function() return 42 end},
        run = {imports = {"lib"}, body = function(ctx)
            return ctx:script("lib").answer()
        end},
    },
    scripts = {lib = {answer = "value"}},
})
assert(realm:ref("run")() == 42)
```

### 实现来源

lualib/ws/hot_model.lua

### aliases

- ctx:script

### 源码溯源

- `lualib/ws/hot_model.lua`；SHA-256 `3680095f20f25da512e3e98d2865580052d48886aa45b5185ad974667d2255e4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=model)。


---

## Context:call

实现状态：**experimental**；契约来源：`docs/api/data/model.json`，条目 `model-context-call`。

仅内部语义实验；不作为 ws 业务生产 API。

### 名称

Context:call

### 完整签名

ctx:call(function_id_or_reference, ...) -> ...

### 分类

body 上下文

### 用途

在当前固定段内调用函数，字符串形式沿用当前环境。

### 行为与约束

- ctx 由模型传给 body 的第一个参数，不可由业务自行构造。
- 传 FunctionID 字符串时，模型在当前 body 的环境中取得对应引用；传 ModelFunctionRef 时保留该引用自己所属的环境。
- 目标必须存在于当前段捕获的依赖闭包。函数的 deps 字段用于声明这种直接依赖。

### 实现状态

experimental

### 适用语言/范围

Lua

### 参数

#### function_id_or_reference

##### 名称

function_id_or_reference

##### 类型

string | ModelFunctionRef

##### 必填

true

##### 行为与约束

FunctionID 或本 Realm 的函数引用。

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

转交被调用 body 的参数。

### 返回值

#### ...

##### 名称

...

##### 类型

any

##### 行为与约束

目标 body 的多返回值。

### 失败方式

#### STALE_CONTEXT

##### 错误码/代码

STALE_CONTEXT

##### 行为与约束

ctx 已经离开其 body，或不在它所属的当前执行段使用。

#### FOREIGN_REFERENCE

##### 错误码/代码

FOREIGN_REFERENCE

##### 行为与约束

引用来自其他 Realm。

#### VERSION_CONFLICT

##### 错误码/代码

VERSION_CONFLICT

##### 行为与约束

依赖没有被当前段捕获。

#### INCOMPATIBLE_ENVIRONMENT

##### 错误码/代码

INCOMPATIBLE_ENVIRONMENT

##### 行为与约束

目标环境缺少捕获 Cell。

### 限制与注意

- ctx 可跨同一 body 的真实 yield 保持有效；不能保存给无关的独立事件或另一个 coroutine 使用。
- 仅为 M0 可执行语义模型；在仓库根目录通过 make build/<platform>/tools/lua 构建工具，再用 build/<platform>/tools/lua your_model_example.lua 执行。示例显式设置 package.path，不是在 ws 业务 VM 中 require。
- FunctionID、ScriptID、CellID、依赖与捕获关系均由实验输入手工提供；此接口不执行源码捕获、自动身份分析或原生 VM 热更新。

### 具体示例

#### Lua兼容片段：显式声明并调用依赖

##### 标题

Lua兼容片段：显式声明并调用依赖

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
    twice = {body = function(_, x) return x * 2 end},
    run = {deps = {"twice"}, body = function(ctx, x)
        return ctx:call("twice", x) + 1
    end},
}})
assert(realm:ref("run")(20) == 41)
```

### 实现来源

lualib/ws/hot_model.lua

### aliases

- ctx:call

### 源码溯源

- `lualib/ws/hot_model.lua`；SHA-256 `3680095f20f25da512e3e98d2865580052d48886aa45b5185ad974667d2255e4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=model)。


