# 热更新语义实验模型：批次发布

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `Realm:plan` — 检查活引用环境并产生带世代的提交计划。（experimental）
- `Realm:commit` — 核验基线、引用世代和环境后发布整个模型批次。（experimental）
- `Realm:prepare` — 验证并封存一个模型批次，不执行候选 body。（experimental）
- `Realm:abort` — 中止未提交的候选并释放准备图。（experimental）

---

## Realm:plan

实现状态：**experimental**；契约来源：`docs/api/data/model.json`，条目 `model-plan`。

仅内部语义实验；不作为 ws 业务生产 API。

### 名称

Realm:plan

### 完整签名

realm:plan(prepared) -> Plan

### 分类

批次发布

### 用途

检查活引用环境并产生带世代的提交计划。

### 行为与约束

- 要求准备项属于本 Realm、状态仍为 PREPARED，且准备基线仍是当前发布号。
- 检查仍存活函数引用对应环境能否提供候选实现需要的捕获；新 Cell 仅可自动补入默认环境，不能凭空补入工厂私有环境。
- 计划记录当前 reference_generation。生成计划后创建新环境或新的函数引用，会使此计划过期，必须重新 plan。

### 实现状态

experimental

### 适用语言/范围

Lua

### 参数

#### prepared

##### 名称

prepared

##### 类型

PreparedBatch

##### 必填

true

##### 行为与约束

由本 Realm prepare 返回且尚未 abort/commit 的准备项。

### 返回值

#### plan

##### 名称

plan

##### 类型

Plan

##### 行为与约束

不透明的 PLANNED 提交句柄；同一 PreparedBatch 可重新 plan 以更新前置世代。

### 失败方式

#### FOREIGN_PREPARED

##### 错误码/代码

FOREIGN_PREPARED

##### 行为与约束

准备句柄无效或来自其他 Realm。

#### PREPARED_CONSUMED

##### 错误码/代码

PREPARED_CONSUMED

##### 行为与约束

准备项已提交或已中止。

#### STALE_PLAN

##### 错误码/代码

STALE_PLAN

##### 行为与约束

准备项的发布基线已经变化。

#### INCOMPATIBLE_ENVIRONMENT

##### 错误码/代码

INCOMPATIBLE_ENVIRONMENT

##### 行为与约束

活引用环境无法提供新实现所需捕获。

### 限制与注意

- 仅为 M0 可执行语义模型；在仓库根目录通过 make build/<platform>/tools/lua 构建工具，再用 build/<platform>/tools/lua your_model_example.lua 执行。示例显式设置 package.path，不是在 ws 业务 VM 中 require。
- FunctionID、ScriptID、CellID、依赖与捕获关系均由实验输入手工提供；此接口不执行源码捕获、自动身份分析或原生 VM 热更新。

### 具体示例

#### Lua兼容片段：在创建引用后重新生成计划

##### 标题

Lua兼容片段：在创建引用后重新生成计划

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
local p = realm:prepare({functions = {f = {body = function(_, x) return x + 2 end}}}, 1)
local f = realm:ref("f")
local plan = realm:plan(p) -- 引用已创建，再记录本次世代
assert(realm:commit(plan, 1) == 2)
assert(f(40) == 42)
```

### 实现来源

lualib/ws/hot_model.lua

### aliases

- realm:plan

### 源码溯源

- `lualib/ws/hot_model.lua`；SHA-256 `3680095f20f25da512e3e98d2865580052d48886aa45b5185ad974667d2255e4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=model)。


---

## Realm:commit

实现状态：**experimental**；契约来源：`docs/api/data/model.json`，条目 `model-commit`。

仅内部语义实验；不作为 ws 业务生产 API。

### 名称

Realm:commit

### 完整签名

realm:commit(plan, expected_publication) -> integer

### 分类

批次发布

### 用途

核验基线、引用世代和环境后发布整个模型批次。

### 行为与约束

- 所有前置条件检查通过后，加入新 Cells，生成状态导出槽，替换目标函数/脚本目录并递增发布号。
- 同一函数 body 对象及 deps/imports/captures 均未变化时重用实现描述；更新函数默认实现不改写已有段捕获的旧实现。
- 新状态槽在 commit 时读取其保存 Cell 的当时 value；已有同名同 Cell 状态槽继续保持原来捕获的值。
- 成功消费 Plan 与 PreparedBatch 并解除其候选图引用；重复提交被拒绝，不能通过 abort 撤销已提交结果。

### 实现状态

experimental

### 适用语言/范围

Lua

### 参数

#### plan

##### 名称

plan

##### 类型

Plan

##### 必填

true

##### 行为与约束

本 Realm 的未消费 PLANNED 计划。

#### expected_publication

##### 名称

expected_publication

##### 类型

integer

##### 必填

true

##### 行为与约束

当前预期发布号，须同时与当前 Realm 和计划基线一致。

### 返回值

#### publication

##### 名称

publication

##### 类型

integer

##### 行为与约束

成功后新的发布号。

### 失败方式

#### FOREIGN_PLAN

##### 错误码/代码

FOREIGN_PLAN

##### 行为与约束

计划无效或来自其他 Realm。

#### PLAN_CONSUMED

##### 错误码/代码

PLAN_CONSUMED

##### 行为与约束

计划已经被成功消费。

#### VERSION_CONFLICT

##### 错误码/代码

VERSION_CONFLICT

##### 行为与约束

当前发布号与 expected_publication 或计划基线不一致。

#### STALE_PLAN

##### 错误码/代码

STALE_PLAN

##### 行为与约束

引用集合已变化，或关联准备项基线已变化。

#### PREPARED_CONSUMED

##### 错误码/代码

PREPARED_CONSUMED

##### 行为与约束

关联准备项已被中止/消费。

#### INCOMPATIBLE_ENVIRONMENT

##### 错误码/代码

INCOMPATIBLE_ENVIRONMENT

##### 行为与约束

环境重验失败。

### 限制与注意

- 模型提交是普通 Lua 数据结构操作，不证明正式 VM commit 的无分配、异常/finalizer 安全或跨 VM 原子性。
- 仅为 M0 可执行语义模型；在仓库根目录通过 make build/<platform>/tools/lua 构建工具，再用 build/<platform>/tools/lua your_model_example.lua 执行。示例显式设置 package.path，不是在 ws 业务 VM 中 require。
- FunctionID、ScriptID、CellID、依赖与捕获关系均由实验输入手工提供；此接口不执行源码捕获、自动身份分析或原生 VM 热更新。

### 具体示例

#### Lua兼容片段：提交后保留已有 Cell 身份

##### 标题

Lua兼容片段：提交后保留已有 Cell 身份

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
cell.value = 10
local p = realm:prepare({cells = {count = 999}}, 1)
local version = realm:commit(realm:plan(p), 1)
assert(version == 2 and realm:cell("count") == cell and cell.value == 10)
```

### 实现来源

lualib/ws/hot_model.lua

### aliases

- realm:commit

### 源码溯源

- `lualib/ws/hot_model.lua`；SHA-256 `3680095f20f25da512e3e98d2865580052d48886aa45b5185ad974667d2255e4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=model)。


---

## Realm:prepare

实现状态：**experimental**；契约来源：`docs/api/data/model.json`，条目 `model-prepare`。

仅内部语义实验；不作为 ws 业务生产 API。

### 名称

Realm:prepare

### 完整签名

realm:prepare(batch, expected_publication) -> PreparedBatch

### 分类

批次发布

### 用途

验证并封存一个模型批次，不执行候选 body。

### 行为与约束

- 从当前函数/脚本目录复制索引，应用本批变更，验证所有目标依赖、导入和导出，成功后返回 PREPARED 句柄；任一验证失败时线上目录和 Cell 不变。
- 已有 Cell 的初始化值不会覆盖业务状态；仅新 Cell 在 commit 成功时加入默认环境。输入字面量和描述数组在 prepare 时复制，事后改输入不会混入候选。
- 脚本更新是完整导出表替换；function_id=false 删除函数，script_id=false 删除脚本。删除后目标目录仍必须通过所有依赖检查。
- body 仅保存为宿主给定的函数值，不在 prepare 中调用。隐式 Lua upvalue 不由此模型迁移，业务依赖和状态应通过 ctx 明确访问。

### 实现状态

experimental

### 适用语言/范围

Lua

### 参数

#### batch

##### 名称

batch

##### 类型

table

##### 必填

true

##### 行为与约束

无 metatable 的批次，只允许 functions、scripts、cells 三个字段。

#### batch.cells

##### 名称

batch.cells

##### 类型

table<string, literal>

##### 必填

false

##### 默认值

{}

##### 行为与约束

CellID 到初始化纯数据。新 Cell 进入默认环境；已存在 Cell 的初始值仍验证但不覆盖状态。

#### batch.functions

##### 名称

batch.functions

##### 类型

table<string, descriptor | false>

##### 必填

false

##### 默认值

{}

##### 行为与约束

FunctionID 到函数描述；false 表示删除该 FunctionID。

#### batch.functions[id].body

##### 名称

batch.functions[id].body

##### 类型

function(ctx, ...)

##### 必填

true

##### 行为与约束

每个非删除函数描述必填的宿主 Lua 函数。prepare 不执行它。

#### batch.functions[id].deps

##### 名称

batch.functions[id].deps

##### 类型

string[]

##### 必填

false

##### 默认值

{}

##### 行为与约束

密集、无重复 FunctionID 数组，声明本函数可能直接调用的模型函数。

#### batch.functions[id].imports

##### 名称

batch.functions[id].imports

##### 类型

string[]

##### 必填

false

##### 默认值

{}

##### 行为与约束

密集、无重复 ScriptID 数组，声明可能访问的脚本导出。

#### batch.functions[id].captures

##### 名称

batch.functions[id].captures

##### 类型

string[]

##### 必填

false

##### 默认值

{}

##### 行为与约束

密集、无重复 CellID 数组；CellID 必须已有或由本批 cells 声明。

#### batch.scripts

##### 名称

batch.scripts

##### 类型

table<string, exports | false>

##### 必填

false

##### 默认值

{}

##### 行为与约束

ScriptID 到完整导出表，false 表示删除脚本。导出名必须为非空字符串。

#### batch.scripts[name][export]

##### 名称

batch.scripts[name][export]

##### 类型

string | {cell=string}

##### 必填

true

##### 行为与约束

字符串表示函数导出 FunctionID；{cell=CellID} 表示在新槽提交时捕获默认环境 Cell.value。

#### expected_publication

##### 名称

expected_publication

##### 类型

integer

##### 必填

true

##### 行为与约束

必须等于当前 realm:publication()，初始值为 0。

### 返回值

#### prepared

##### 名称

prepared

##### 类型

PreparedBatch

##### 行为与约束

归属本 Realm 的不透明准备句柄，可传给 plan 或 abort。尚未提交时持有候选图。

### 失败方式

#### VERSION_CONFLICT

##### 错误码/代码

VERSION_CONFLICT

##### 行为与约束

预期 prepare 基线不是当前发布号。

#### INVALID_MODEL_INPUT

##### 错误码/代码

INVALID_MODEL_INPUT

##### 行为与约束

结构、ID、数组、字段或字面量不合法。

#### PREPARE_EFFECT_FORBIDDEN

##### 错误码/代码

PREPARE_EFFECT_FORBIDDEN

##### 行为与约束

初始化值含不可接受的非纯数据对象。

#### UNKNOWN_CELL

##### 错误码/代码

UNKNOWN_CELL

##### 行为与约束

捕获或状态导出引用未知 CellID。

#### UNRESOLVED_DEPENDENCY

##### 错误码/代码

UNRESOLVED_DEPENDENCY

##### 行为与约束

目标目录缺少声明的函数依赖。

#### UNRESOLVED_IMPORT

##### 错误码/代码

UNRESOLVED_IMPORT

##### 行为与约束

目标目录缺少声明的脚本。

#### UNRESOLVED_EXPORT

##### 错误码/代码

UNRESOLVED_EXPORT

##### 行为与约束

脚本函数导出指向不存在的函数。

### 限制与注意

- 这里的 batch 不是正式 hot.prepare 的源码 change_set；没有磁盘快照、编译器、自动身份 sidecar 或原生 VM 短提交。
- 仅为 M0 可执行语义模型；在仓库根目录通过 make build/<platform>/tools/lua 构建工具，再用 build/<platform>/tools/lua your_model_example.lua 执行。示例显式设置 package.path，不是在 ws 业务 VM 中 require。
- FunctionID、ScriptID、CellID、依赖与捕获关系均由实验输入手工提供；此接口不执行源码捕获、自动身份分析或原生 VM 热更新。

### 具体示例

#### Lua兼容片段：准备、计划、提交一个计数器

##### 标题

Lua兼容片段：准备、计划、提交一个计数器

##### 适用语言/范围

lua

##### 错误码/代码

```lua
package.path = "lualib/?.lua;" .. package.path
local hot = require "ws.hot_model"
local realm = hot.new()
local batch = {
    cells = {count = 0},
    functions = {run = {
        captures = {"count"},
        body = function(ctx)
            local cell = ctx:cell("count")
            cell.value = cell.value + 1
            return cell.value
        end,
    }},
    scripts = {main = {run = "run"}},
}
local prepared = realm:prepare(batch, 0)
assert(realm:publication() == 0)
local plan = realm:plan(prepared)
assert(realm:commit(plan, 0) == 1)
assert(realm:script("main").run() == 1)
```

### 实现来源

lualib/ws/hot_model.lua

### aliases

- realm:prepare

### 源码溯源

- `lualib/ws/hot_model.lua`；SHA-256 `3680095f20f25da512e3e98d2865580052d48886aa45b5185ad974667d2255e4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=model)。


---

## Realm:abort

实现状态：**experimental**；契约来源：`docs/api/data/model.json`，条目 `model-abort`。

仅内部语义实验；不作为 ws 业务生产 API。

### 名称

Realm:abort

### 完整签名

realm:abort(prepared) -> boolean

### 分类

批次发布

### 用途

中止未提交的候选并释放准备图。

### 行为与约束

- 将 PREPARED 项标记为 ABORTED，清除候选函数、脚本、Cells 和新实现等引用。
- 同一已中止句柄重复 abort 返回 false；已经成功提交的准备项不能中止，也不会回退当前发布。

### 实现状态

experimental

### 适用语言/范围

Lua

### 参数

#### prepared

##### 名称

prepared

##### 类型

PreparedBatch

##### 必填

true

##### 行为与约束

本 Realm 的准备句柄。

### 返回值

#### changed

##### 名称

changed

##### 类型

boolean

##### 行为与约束

首次中止为 true；之前已经 ABORTED 为 false。

### 失败方式

#### FOREIGN_PREPARED

##### 错误码/代码

FOREIGN_PREPARED

##### 行为与约束

句柄无效或来自其他 Realm。

#### PREPARED_CONSUMED

##### 错误码/代码

PREPARED_CONSUMED

##### 行为与约束

准备项已经 COMMITTED，不能撤销。

### 限制与注意

- 仅为 M0 可执行语义模型；在仓库根目录通过 make build/<platform>/tools/lua 构建工具，再用 build/<platform>/tools/lua your_model_example.lua 执行。示例显式设置 package.path，不是在 ws 业务 VM 中 require。
- FunctionID、ScriptID、CellID、依赖与捕获关系均由实验输入手工提供；此接口不执行源码捕获、自动身份分析或原生 VM 热更新。

### 具体示例

#### Lua兼容片段：幂等中止不改变当前版本

##### 标题

Lua兼容片段：幂等中止不改变当前版本

##### 适用语言/范围

lua

##### 错误码/代码

```lua
package.path = "lualib/?.lua;" .. package.path
local hot = require "ws.hot_model"
local realm = hot.new()
local p = realm:prepare({cells = {unused = 1}}, 0)
assert(realm:abort(p) == true)
assert(realm:abort(p) == false)
assert(realm:publication() == 0)
```

### 实现来源

lualib/ws/hot_model.lua

### aliases

- realm:abort

### 源码溯源

- `lualib/ws/hot_model.lua`；SHA-256 `3680095f20f25da512e3e98d2865580052d48886aa45b5185ad974667d2255e4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=model)。


