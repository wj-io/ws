# 热更新语义实验模型：回调与迁移

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `Callback:migrate` — 让固定回调重新捕获当前入口依赖。（experimental）
- `Callback:release` — 释放回调保存的入口引用和固定依赖。（experimental）
- `Callback:fire` — 将回调作为独立执行段触发。（experimental）
- `Realm:callback` — 登记独立入口或显式固定版本回调。（experimental）

---

## Callback:migrate

实现状态：**experimental**；契约来源：`docs/api/data/model.json`，条目 `model-callback-migrate`。

仅内部语义实验；不作为 ws 业务生产 API。

### 名称

Callback:migrate

### 完整签名

callback:migrate()

### 分类

回调与迁移

### 用途

让固定回调重新捕获当前入口依赖。

### 行为与约束

- fixed 模式用当前目录捕获新的 Lease，后续 fire 随之进入新组合，旧 Lease 不再因该回调被保留。
- independent 模式本来每次选当前版本，调用 migrate 是无返回值的空操作。
- 本方法不是任意活动帧/PC 转换；它也不证明业务语义兼容，真实捕获是否存在仍由执行路径核验。

### 实现状态

experimental

### 适用语言/范围

Lua

### 参数



### 返回值



### 失败方式

#### CALLBACK_RELEASED

##### 错误码/代码

CALLBACK_RELEASED

##### 行为与约束

回调已释放或无效。

#### VERSION_CONFLICT

##### 错误码/代码

VERSION_CONFLICT

##### 行为与约束

当前入口或依赖已经删除，无法重新捕获。

### 限制与注意

- 仅为 M0 可执行语义模型；在仓库根目录通过 make build/<platform>/tools/lua 构建工具，再用 build/<platform>/tools/lua your_model_example.lua 执行。示例显式设置 package.path，不是在 ws 业务 VM 中 require。
- FunctionID、ScriptID、CellID、依赖与捕获关系均由实验输入手工提供；此接口不执行源码捕获、自动身份分析或原生 VM 热更新。

### 具体示例

#### Lua兼容片段：迁移后固定回调开始使用新版

##### 标题

Lua兼容片段：迁移后固定回调开始使用新版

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
local event = realm:callback(realm:ref("f"), "fixed")
publish({functions = {f = {body = function(_, x) return x + 100 end}}})
assert(event:fire(1) == 2)
event:migrate()
assert(event:fire(1) == 101)
```

### 实现来源

lualib/ws/hot_model.lua

### aliases

- callback:migrate

### 源码溯源

- `lualib/ws/hot_model.lua`；SHA-256 `3680095f20f25da512e3e98d2865580052d48886aa45b5185ad974667d2255e4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=model)。


---

## Callback:release

实现状态：**experimental**；契约来源：`docs/api/data/model.json`，条目 `model-callback-release`。

仅内部语义实验；不作为 ws 业务生产 API。

### 名称

Callback:release

### 完整签名

callback:release() -> boolean

### 分类

回调与迁移

### 用途

释放回调保存的入口引用和固定依赖。

### 行为与约束

- 首次释放清除回调 reference 与 Lease，后续 fire/migrate 失败；重复 release 返回 false。
- 释放只是解除本订阅的持有关系。如果仍有活动旧段、其他固定回调或未消费准备项，相关实现仍不能回收。

### 实现状态

experimental

### 适用语言/范围

Lua

### 参数



### 返回值

#### changed

##### 名称

changed

##### 类型

boolean

##### 行为与约束

首次释放为 true；已经释放或无效回调为 false。

### 失败方式



### 限制与注意

- 仅为 M0 可执行语义模型；在仓库根目录通过 make build/<platform>/tools/lua 构建工具，再用 build/<platform>/tools/lua your_model_example.lua 执行。示例显式设置 package.path，不是在 ws 业务 VM 中 require。
- FunctionID、ScriptID、CellID、依赖与捕获关系均由实验输入手工提供；此接口不执行源码捕获、自动身份分析或原生 VM 热更新。

### 具体示例

#### Lua兼容片段：释放后拒绝触发

##### 标题

Lua兼容片段：释放后拒绝触发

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
local event = realm:callback(realm:ref("f"), "fixed")
assert(event:release() == true)
assert(event:release() == false)
local ok, err = pcall(function() return event:fire(1) end)
assert(not ok and tostring(err):find("CALLBACK_RELEASED", 1, true))
```

### 实现来源

lualib/ws/hot_model.lua

### aliases

- callback:release

### 源码溯源

- `lualib/ws/hot_model.lua`；SHA-256 `3680095f20f25da512e3e98d2865580052d48886aa45b5185ad974667d2255e4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=model)。


---

## Callback:fire

实现状态：**experimental**；契约来源：`docs/api/data/model.json`，条目 `model-callback-fire`。

仅内部语义实验；不作为 ws 业务生产 API。

### 名称

Callback:fire

### 完整签名

callback:fire(...) -> ...

### 分类

回调与迁移

### 用途

将回调作为独立执行段触发。

### 行为与约束

- independent 模式重新捕获当前实现；fixed 模式使用登记或上次迁移时保留的 Lease。
- 两种模式都会进入独立段，返回后恢复原外层执行段。它们与继续旧 coroutine 栈的 continuation 语义不同。
- 回调已经 release 后不能再次 fire。

### 实现状态

experimental

### 适用语言/范围

Lua

### 参数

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

原样传给入口 body 的参数。

### 返回值

#### ...

##### 名称

...

##### 类型

any

##### 行为与约束

入口 body 的多返回值。

### 失败方式

#### CALLBACK_RELEASED

##### 错误码/代码

CALLBACK_RELEASED

##### 行为与约束

回调已经释放或对象无效。

#### VERSION_CONFLICT

##### 错误码/代码

VERSION_CONFLICT

##### 行为与约束

入口当前实现或固定依赖不可解析。

#### INCOMPATIBLE_ENVIRONMENT

##### 错误码/代码

INCOMPATIBLE_ENVIRONMENT

##### 行为与约束

入口环境缺捕获。

#### 业务错误

##### 错误码/代码

业务错误

##### 行为与约束

入口 body 原始异常传播。

### 限制与注意

- 仅为 M0 可执行语义模型；在仓库根目录通过 make build/<platform>/tools/lua 构建工具，再用 build/<platform>/tools/lua your_model_example.lua 执行。示例显式设置 package.path，不是在 ws 业务 VM 中 require。
- FunctionID、ScriptID、CellID、依赖与捕获关系均由实验输入手工提供；此接口不执行源码捕获、自动身份分析或原生 VM 热更新。

### 具体示例

#### Lua兼容片段：触发并得到多返回值

##### 标题

Lua兼容片段：触发并得到多返回值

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
local event = realm:callback(realm:ref("f"))
assert(event:fire(41) == 42)
```

### 实现来源

lualib/ws/hot_model.lua

### aliases

- callback:fire

### 源码溯源

- `lualib/ws/hot_model.lua`；SHA-256 `3680095f20f25da512e3e98d2865580052d48886aa45b5185ad974667d2255e4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=model)。


---

## Realm:callback

实现状态：**experimental**；契约来源：`docs/api/data/model.json`，条目 `model-callback`。

仅内部语义实验；不作为 ws 业务生产 API。

### 名称

Realm:callback

### 完整签名

realm:callback(reference [, mode]) -> Callback

### 分类

回调与迁移

### 用途

登记独立入口或显式固定版本回调。

### 行为与约束

- independent 回调每次 fire 都从当前目录捕获入口依赖，不因订阅创建时间永久固定旧代码。
- fixed 回调在登记时捕获一组 Lease。后续 fire 使用固定实现，直到 migrate 重新捕获当前组合或 release 释放订阅。
- 回调保存引用及必要的固定 Lease，属于诊断中可见的真实保留原因；它不绑定某个 OS 线程或业务 module 地址。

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

#### mode

##### 名称

mode

##### 类型

"independent" | "fixed"

##### 必填

false

##### 默认值

"independent"

##### 行为与约束

回调版本选择：independent 每次 fire 从当前目录重新捕获入口依赖；fixed 固定登记时的 Lease，直到 migrate/release。

### 返回值

#### callback

##### 名称

callback

##### 类型

Callback

##### 行为与约束

支持 fire、migrate、release 的模型回调对象。

### 失败方式

#### FOREIGN_REFERENCE

##### 错误码/代码

FOREIGN_REFERENCE

##### 行为与约束

引用无效或来自其他 Realm。

#### INVALID_CALLBACK_MODE

##### 错误码/代码

INVALID_CALLBACK_MODE

##### 行为与约束

mode 不是 independent/fixed。

#### VERSION_CONFLICT

##### 错误码/代码

VERSION_CONFLICT

##### 行为与约束

fixed 登记时当前入口或依赖缺失。

### 限制与注意

- 仅为 M0 可执行语义模型；在仓库根目录通过 make build/<platform>/tools/lua 构建工具，再用 build/<platform>/tools/lua your_model_example.lua 执行。示例显式设置 package.path，不是在 ws 业务 VM 中 require。
- FunctionID、ScriptID、CellID、依赖与捕获关系均由实验输入手工提供；此接口不执行源码捕获、自动身份分析或原生 VM 热更新。

### 具体示例

#### Lua兼容片段：独立回调使用最新版本，固定回调继续旧版

##### 标题

Lua兼容片段：独立回调使用最新版本，固定回调继续旧版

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
local independent = realm:callback(f)
local fixed = realm:callback(f, "fixed")
publish({functions = {f = {body = function(_, x) return x + 10 end}}})
assert(independent:fire(1) == 11)
assert(fixed:fire(1) == 2)
```

### 实现来源

lualib/ws/hot_model.lua

### aliases

- realm:callback

### 源码溯源

- `lualib/ws/hot_model.lua`；SHA-256 `3680095f20f25da512e3e98d2865580052d48886aa45b5185ad974667d2255e4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=model)。


