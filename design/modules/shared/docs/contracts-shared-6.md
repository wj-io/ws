# 原生共享只读数据：只读视图

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `pairs(SharedView)` — 遍历该固定视图的键和值。（implemented）
- `#SharedView` — 取得连续数组视图的元素数。（implemented）
- `SharedView 索引` — 在视图固定版本中读取一个字段。（implemented）

---

## pairs(SharedView)

实现状态：**implemented**；契约来源：`docs/api/data/shared.json`，条目 `shared-view-pairs`。

### 名称

pairs(SharedView)

### 完整签名

pairs(view) -> iterator, nil, nil

### 分类

只读视图

### 用途

遍历该固定视图的键和值。

### 行为与约束

- 迭代器自行保有同一 Lease。父包装对象被 GC 后仍可迭代；显式关闭快照后，下次迭代抛 CLOSED_VIEW。
- 当前实现先按整数键升序，再按字符串键的字节序遍历。值为嵌套表时仍返回只读视图，不生成整棵 Lua table 副本。

### 实现状态

implemented

### 适用语言/范围

Lua

### 参数

#### view

##### 名称

view

##### 类型

SharedView

##### 必填

true

##### 行为与约束

待遍历的固定版本只读视图；遍历期间使用该快照，不受后续发布影响。

### 返回值

#### iterator

##### 名称

iterator

##### 类型

function

##### 行为与约束

C 迭代闭包；每次返回 key,value，结束时无返回值。

#### state

##### 名称

state

##### 类型

nil

##### 行为与约束

内部迭代状态由闭包持有。

#### initial_key

##### 名称

initial_key

##### 类型

nil

##### 行为与约束

标准 pairs 协议初值。

### 失败方式

#### CLOSED_VIEW

##### 错误码/代码

CLOSED_VIEW

##### 行为与约束

该快照/视图的 SharedReadLease 已显式关闭。

#### PREPARE_EFFECT_FORBIDDEN

##### 错误码/代码

PREPARE_EFFECT_FORBIDDEN

##### 行为与约束

在源码加载/准备阶段或运行环境禁止访问时抛出；请在 init、dispatch 或其他普通任务中使用。

### 限制与注意

- 使用 pairs 而非 next(view)；后者要求普通 Lua table。
- 迭代器不会自动切换到后来发布的版本。

### 具体示例

#### Lua兼容片段：遍历固定根

##### 标题

Lua兼容片段：遍历固定根

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- 在 init 或 dispatch 等普通任务中执行
local shared = require "ws.shared"
local snapshot <close> = shared.open("global_config"):snapshot()
for key, value in pairs(snapshot:root()) do
    print(key, value)
end
```

### 实现来源

src/shared/shared.c

### 源码溯源

- `src/shared/shared.c`；SHA-256 `814d4eb8b54182aee5336634e12f4de5fd23c9ad24924f9b9b2d29972c5f7d9a`；[实现归属](http://127.0.0.1:8770/p/ws/?node=shared)。


---

## #SharedView

实现状态：**implemented**；契约来源：`docs/api/data/shared.json`，条目 `shared-view-length`。

### 名称

#SharedView

### 完整签名

#view -> integer

### 分类

只读视图

### 用途

取得连续数组视图的元素数。

### 行为与约束

- 仅当该表所有键恰为连续正整数 1..n 时可用。空表是长度 0 的连续数组；包含字符串键、空洞、0 或负整数键的映射会拒绝 #。
- 该长度属于视图固定版本，不会随后续发布自动更新。

### 实现状态

implemented

### 适用语言/范围

Lua

### 参数

#### view

##### 名称

view

##### 类型

SharedView

##### 必填

true

##### 行为与约束

根或子树中的连续数组视图；仅当键恰为 1..n 时返回 n，映射、空洞或非正整数键拒绝 #。

### 返回值

#### length

##### 名称

length

##### 类型

integer

##### 行为与约束

连续数组的元素数量。

### 失败方式

#### CLOSED_VIEW

##### 错误码/代码

CLOSED_VIEW

##### 行为与约束

该快照/视图的 SharedReadLease 已显式关闭。

#### PREPARE_EFFECT_FORBIDDEN

##### 错误码/代码

PREPARE_EFFECT_FORBIDDEN

##### 行为与约束

在源码加载/准备阶段或运行环境禁止访问时抛出；请在 init、dispatch 或其他普通任务中使用。

#### SHARED_NOT_ARRAY

##### 错误码/代码

SHARED_NOT_ARRAY

##### 行为与约束

视图是映射或非连续数组，不能使用 #。

### 限制与注意

- 不要用 # 统计一般映射；可通过 pairs 自行计数。

### 具体示例

#### Lua兼容片段：读取数组长度

##### 标题

Lua兼容片段：读取数组长度

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- 在 init 或 dispatch 等普通任务中执行
local shared = require "ws.shared"
-- 假设发布内容含 {servers = {"a", "b"}}
local snapshot <close> = shared.open("global_config"):snapshot()
local servers = snapshot:get("servers")
print(#servers)
for key, value in pairs(servers) do print(key, value) end
```

### 实现来源

src/shared/shared.c

### 源码溯源

- `src/shared/shared.c`；SHA-256 `814d4eb8b54182aee5336634e12f4de5fd23c9ad24924f9b9b2d29972c5f7d9a`；[实现归属](http://127.0.0.1:8770/p/ws/?node=shared)。


---

## SharedView 索引

实现状态：**implemented**；契约来源：`docs/api/data/shared.json`，条目 `shared-view-index`。

### 名称

SharedView 索引

### 完整签名

view[key] / view.field -> value

### 分类

只读视图

### 用途

在视图固定版本中读取一个字段。

### 行为与约束

- string/integer 键按不可变树查询。缺失返回 nil；子表返回同一 Lease 的 SharedView。索引不会刷新到最新根。
- 所有层级只读；赋值触发 SHARED_READ_ONLY。rawset 和 table.insert 等要求普通 table 的函数不支持该 userdata。

### 实现状态

implemented

### 适用语言/范围

Lua

### 参数

#### view

##### 名称

view

##### 类型

SharedView

##### 必填

true

##### 行为与约束

由 handle:get、snapshot:get/root 或其他 SharedView 取得。

#### key

##### 名称

key

##### 类型

string | integer

##### 必填

true

##### 行为与约束

字段键；点语法等价于字符串键。

### 返回值

#### value

##### 名称

value

##### 类型

nil | boolean | integer | number | string | SharedView

##### 行为与约束

该固定版本字段的本地标量或只读子视图。

### 失败方式

#### CLOSED_VIEW

##### 错误码/代码

CLOSED_VIEW

##### 行为与约束

该快照/视图的 SharedReadLease 已显式关闭。

#### PREPARE_EFFECT_FORBIDDEN

##### 错误码/代码

PREPARE_EFFECT_FORBIDDEN

##### 行为与约束

在源码加载/准备阶段或运行环境禁止访问时抛出；请在 init、dispatch 或其他普通任务中使用。

#### INVALID_SHARED_KEY

##### 错误码/代码

INVALID_SHARED_KEY

##### 行为与约束

键不是 string/integer。

#### SHARED_READ_ONLY

##### 错误码/代码

SHARED_READ_ONLY

##### 行为与约束

尝试赋值或其他经 __newindex 的写操作。

### 限制与注意

- 不同索引产生的 userdata 不承诺按数据内容相等；不要用 Lua table/对象身份比较代替版本和值判断。

### 具体示例

#### Lua兼容片段：只读嵌套字段

##### 标题

Lua兼容片段：只读嵌套字段

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- 在 init 或 dispatch 等普通任务中执行
local shared = require "ws.shared"
local snapshot <close> = shared.open("global_config"):snapshot()
local limits = snapshot:root().limits
print(limits.online)
assert(limits["missing"] == nil)
assert(not pcall(function() limits.online = 1 end))
```

### 实现来源

src/shared/shared.c

### 源码溯源

- `src/shared/shared.c`；SHA-256 `814d4eb8b54182aee5336634e12f4de5fd23c9ad24924f9b9b2d29972c5f7d9a`；[实现归属](http://127.0.0.1:8770/p/ws/?node=shared)。


