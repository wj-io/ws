# 热更新语义实验模型：函数与脚本引用

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `Realm:ref` — 取得可调用的稳定函数引用。（experimental）
- `Realm:script` — 取得稳定的模型脚本导出引用。（experimental）

---

## Realm:ref

实现状态：**experimental**；契约来源：`docs/api/data/model.json`，条目 `model-ref`。

仅内部语义实验；不作为 ws 业务生产 API。

### 名称

Realm:ref

### 完整签名

realm:ref(function_id [, environment]) -> ModelFunctionRef

### 分类

函数与脚本引用

### 用途

取得可调用的稳定函数引用。

### 行为与约束

- 同一 Realm、FunctionID、环境的仍存活引用会复用身份。可在更新后继续使用先前保存的引用，让新的独立调用选择当前实现。
- 创建新引用会增加引用集合世代，可能使既有 plan 过期；已缓存引用的重复获取不增加世代。
- 获取引用只登记身份，不保证当前已有这个 FunctionID 的实现；缺失实现会在调用或固定捕获时被拒绝。

### 实现状态

experimental

### 适用语言/范围

Lua

### 参数

#### function_id

##### 名称

function_id

##### 类型

string

##### 必填

true

##### 行为与约束

非空的模型 FunctionID，对应 batch.functions 的键。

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

该 Realm 的环境；不同环境形成不同函数实例。

### 返回值

#### reference

##### 名称

reference

##### 类型

ModelFunctionRef

##### 行为与约束

带 __call 的模型包装表；可 reference(...)，也可传给 realm:call/entry/callback。

### 失败方式

#### INVALID_MODEL_INPUT

##### 错误码/代码

INVALID_MODEL_INPUT

##### 行为与约束

FunctionID 不是非空字符串。

#### FOREIGN_ENVIRONMENT

##### 错误码/代码

FOREIGN_ENVIRONMENT

##### 行为与约束

环境无效或属于其他 Realm。

### 限制与注意

- 包装表不是原生 Lua function；type、C API、debug 和 table-key 兼容性尚未由此模型实现。
- 仅为 M0 可执行语义模型；在仓库根目录通过 make build/<platform>/tools/lua 构建工具，再用 build/<platform>/tools/lua your_model_example.lua 执行。示例显式设置 package.path，不是在 ws 业务 VM 中 require。
- FunctionID、ScriptID、CellID、依赖与捕获关系均由实验输入手工提供；此接口不执行源码捕获、自动身份分析或原生 VM 热更新。

### 具体示例

#### Lua兼容片段：缓存引用在下一次独立调用时选择新版

##### 标题

Lua兼容片段：缓存引用在下一次独立调用时选择新版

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
local cached = realm:ref("f")
assert(cached(2) == 3)
publish({functions = {f = {body = function(_, x) return x + 10 end}}})
assert(cached(2) == 12)
assert(cached == realm:ref("f"))
```

### 实现来源

lualib/ws/hot_model.lua

### aliases

- realm:ref

### 源码溯源

- `lualib/ws/hot_model.lua`；SHA-256 `3680095f20f25da512e3e98d2865580052d48886aa45b5185ad974667d2255e4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=model)。


---

## Realm:script

实现状态：**experimental**；契约来源：`docs/api/data/model.json`，条目 `model-script`。

仅内部语义实验；不作为 ws 业务生产 API。

### 名称

Realm:script

### 完整签名

realm:script(script_id) -> ModelScriptRef

### 分类

函数与脚本引用

### 用途

取得稳定的模型脚本导出引用。

### 行为与约束

- 引用创建本身不加载文件，也不要求当前脚本存在；读取字段时才按当前执行段或当前已发布脚本目录解析。
- 同一 Realm、ScriptID 的仍存活引用复用身份。段内读取必须事先在函数描述 imports 中声明该脚本。
- 脚本函数导出通过 FunctionID 取得默认环境的稳定引用；需要工厂环境传播时，应在 body 中使用 ctx:call(FunctionID, ...)。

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

非空 ScriptID，对应 batch.scripts 的键，不是文件路径或业务 module 地址。

### 返回值

#### script

##### 名称

script

##### 类型

ModelScriptRef

##### 行为与约束

通过 script.field 或 script[key] 读取导出；普通赋值被拒绝。

### 失败方式

#### INVALID_MODEL_INPUT

##### 错误码/代码

INVALID_MODEL_INPUT

##### 行为与约束

ScriptID 不是非空字符串。

### 限制与注意

- 仅为 M0 可执行语义模型；在仓库根目录通过 make build/<platform>/tools/lua 构建工具，再用 build/<platform>/tools/lua your_model_example.lua 执行。示例显式设置 package.path，不是在 ws 业务 VM 中 require。
- FunctionID、ScriptID、CellID、依赖与捕获关系均由实验输入手工提供；此接口不执行源码捕获、自动身份分析或原生 VM 热更新。

### 具体示例

#### Lua兼容片段：缓存脚本引用

##### 标题

Lua兼容片段：缓存脚本引用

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
publish({scripts = {main = {handle = "f"}}})
local script = realm:script("main")
assert(script.handle(41) == 42)
assert(script == realm:script("main"))
```

### 实现来源

lualib/ws/hot_model.lua

### aliases

- realm:script

### 源码溯源

- `lualib/ws/hot_model.lua`；SHA-256 `3680095f20f25da512e3e98d2865580052d48886aa45b5185ad974667d2255e4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=model)。


