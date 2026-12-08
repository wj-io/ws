# 原生共享只读数据：一致快照

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `SharedHandle:snapshot` — 固定取得时的数据版本，供多个字段或跨等待保持一致读取。（implemented）
- `SharedSnapshot:root` — 取得快照的根只读视图。（implemented）
- `SharedSnapshot:get` — 在快照固定版本中解析路径。（implemented）
- `SharedSnapshot:version` — 返回快照已固定的数据版本。（implemented）

---

## SharedHandle:snapshot

实现状态：**implemented**；契约来源：`docs/api/data/shared.json`，条目 `shared-handle-snapshot`。

### 名称

SharedHandle:snapshot

### 完整签名

handle:snapshot() -> SharedSnapshot

### 分类

一致快照

### 用途

固定取得时的数据版本，供多个字段或跨等待保持一致读取。

### 行为与约束

- 快照保活一个原生不可变版本，不会复制整棵树。该快照的 get/root 与全部子视图均使用同一个 SharedReadLease。
- 缓存 SharedHandle 本身不会固定版本；创建 SharedSnapshot 才会持有版本。快照可以保存在本 VM 的局部变量中跨 module.call 或 sleep 使用。

### 实现状态

implemented

### 适用语言/范围

Lua

### 参数



### 返回值

#### snapshot

##### 名称

snapshot

##### 类型

SharedSnapshot userdata

##### 行为与约束

固定版本的只读快照，提供 get/root/version/close，并支持 Lua <close>。

### 失败方式

#### SHARED_NOT_READY

##### 错误码/代码

SHARED_NOT_READY

##### 行为与约束

数据集已登记但尚未首次成功 publish。

#### SHARED_BUDGET_EXCEEDED

##### 错误码/代码

SHARED_BUDGET_EXCEEDED

##### 行为与约束

无法为读取租约预留容量；当前树、候选、旧版本及租约共享预算。

#### SHARED_OUT_OF_MEMORY

##### 错误码/代码

SHARED_OUT_OF_MEMORY

##### 行为与约束

原生内存或 Lua 栈不足。

#### STALE_DATASET

##### 错误码/代码

STALE_DATASET

##### 行为与约束

句柄的数据集世代已失效。

#### PREPARE_EFFECT_FORBIDDEN

##### 错误码/代码

PREPARE_EFFECT_FORBIDDEN

##### 行为与约束

在源码加载/准备阶段或运行环境禁止访问时抛出；请在 init、dispatch 或其他普通任务中使用。

### 限制与注意

- 不显式 close 时由 GC 释放各包装对象的引用；仍存活的子视图可继续保活版本。
- 显式 close 或作用域 <close> 将关闭整条 Lease，使派生视图一并失效。

### 具体示例

#### Lua兼容片段：一次读取多个字段

##### 标题

Lua兼容片段：一次读取多个字段

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- 在 init 或 dispatch 等普通任务中执行
local shared = require "ws.shared"
local config = shared.open("global_config")
do
    local snapshot <close> = config:snapshot()
    local online = snapshot:get("limits", "online")
    local rooms = snapshot:get("limits", "rooms")
    print(snapshot:version(), online, rooms)
end
```

### 实现来源

src/shared/shared.c

### 源码溯源

- `src/shared/shared.c`；SHA-256 `814d4eb8b54182aee5336634e12f4de5fd23c9ad24924f9b9b2d29972c5f7d9a`；[实现归属](http://127.0.0.1:8770/p/ws/?node=shared)。


---

## SharedSnapshot:root

实现状态：**implemented**；契约来源：`docs/api/data/shared.json`，条目 `shared-snapshot-root`。

### 名称

SharedSnapshot:root

### 完整签名

snapshot:root() -> SharedView

### 分类

一致快照

### 用途

取得快照的根只读视图。

### 行为与约束

- 根视图不复制数据，保存同一个 Lease。可通过 root.field 或 root[key] 继续得到标量或子视图。
- 普通 GC 释放父快照时，仍存活根/子视图保持有效；显式 snapshot:close() 则连同它们一起失效。

### 实现状态

implemented

### 适用语言/范围

Lua

### 参数



### 返回值

#### root

##### 名称

root

##### 类型

SharedView userdata

##### 行为与约束

快照固定版本的整棵根的只读视图。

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

- root 不是普通 table，不能使用 rawget/next/table.insert 等普通 table 操作；遍历使用 pairs。

### 具体示例

#### Lua兼容片段：访问与方法同名的数据键

##### 标题

Lua兼容片段：访问与方法同名的数据键

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- 在 init 或 dispatch 等普通任务中执行
local shared = require "ws.shared"
local config = shared.open("global_config")
local snapshot <close> = config:snapshot()
local root = snapshot:root()
print(root.limits.online)
print(root["close"]) -- 若配置包含 close 字段，可正常读取该数据键
```

### 实现来源

src/shared/shared.c

### 源码溯源

- `src/shared/shared.c`；SHA-256 `814d4eb8b54182aee5336634e12f4de5fd23c9ad24924f9b9b2d29972c5f7d9a`；[实现归属](http://127.0.0.1:8770/p/ws/?node=shared)。


---

## SharedSnapshot:get

实现状态：**implemented**；契约来源：`docs/api/data/shared.json`，条目 `shared-snapshot-get`。

### 名称

SharedSnapshot:get

### 完整签名

snapshot:get(key, ...) -> value

### 分类

一致快照

### 用途

在快照固定版本中解析路径。

### 行为与约束

- 与 SharedHandle:get 的路径解析规则相同，但永远使用本快照选中的版本，并且只返回一个值。路径缺失/中途遇到标量时返回 nil。
- 省略全部键返回根 SharedView；固定版本号应另调用 snapshot:version()。

### 实现状态

implemented

### 适用语言/范围

Lua

### 参数

#### key, ...

##### 名称

key, ...

##### 类型

string | integer（可变参数）

##### 必填

false

##### 行为与约束

从根逐级查找的键；省略全部键表示整个根。必须是 Lua integer 或字节字符串；1.0 这类 float 不会自动作为整数路径键。

##### 默认值

无参数：根节点

### 返回值

#### value

##### 名称

value

##### 类型

nil | boolean | integer | number | string | SharedView

##### 行为与约束

该固定版本的路径值；子视图与快照共享 Lease。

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

路径包含非 string/integer 参数。

### 限制与注意

- 方法名存在 Snapshot 对象上；配置字段通过 get/root 访问，不会与 root、close 等方法名冲突。

### 具体示例

#### Lua兼容片段：固定读取与缺失值

##### 标题

Lua兼容片段：固定读取与缺失值

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- 在 init 或 dispatch 等普通任务中执行
local shared = require "ws.shared"
local config = shared.open("global_config")
local snapshot <close> = config:snapshot()
print(snapshot:get("limits", "online"))
assert(snapshot:get("not_present") == nil)
local root = snapshot:get() -- 不传路径返回根视图
```

### 实现来源

src/shared/shared.c

### 源码溯源

- `src/shared/shared.c`；SHA-256 `814d4eb8b54182aee5336634e12f4de5fd23c9ad24924f9b9b2d29972c5f7d9a`；[实现归属](http://127.0.0.1:8770/p/ws/?node=shared)。


---

## SharedSnapshot:version

实现状态：**implemented**；契约来源：`docs/api/data/shared.json`，条目 `shared-snapshot-version`。

### 名称

SharedSnapshot:version

### 完整签名

snapshot:version() -> data_version

### 分类

一致快照

### 用途

返回快照已固定的数据版本。

### 行为与约束

- 该值不会因之后 publish 而更新。快照关闭后不能再查询版本；如需长期诊断可在关闭前把数字保存为普通 Lua 值。

### 实现状态

implemented

### 适用语言/范围

Lua

### 参数



### 返回值

#### data_version

##### 名称

data_version

##### 类型

integer

##### 行为与约束

快照 acquire 时选中的 DataVersion。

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



### 具体示例

#### Lua兼容片段：在日志中记录一致版本

##### 标题

Lua兼容片段：在日志中记录一致版本

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- 在 init 或 dispatch 等普通任务中执行
local shared = require "ws.shared"
local config = shared.open("global_config")
local snapshot <close> = config:snapshot()
local version = snapshot:version()
print("configuration version", version, snapshot:get("limits", "online"))
```

### 实现来源

src/shared/shared.c

### 源码溯源

- `src/shared/shared.c`；SHA-256 `814d4eb8b54182aee5336634e12f4de5fd23c9ad24924f9b9b2d29972c5f7d9a`；[实现归属](http://127.0.0.1:8770/p/ws/?node=shared)。


