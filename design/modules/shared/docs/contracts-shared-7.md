# 原生共享只读数据：最新读取

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `SharedHandle:get` — 一次获取当前根，在同一版本中解析整条路径。（implemented）

---

## SharedHandle:get

实现状态：**implemented**；契约来源：`docs/api/data/shared.json`，条目 `shared-handle-get`。

### 名称

SharedHandle:get

### 完整签名

handle:get(key, ...) -> value, data_version

### 分类

最新读取

### 用途

一次获取当前根，在同一版本中解析整条路径。

### 行为与约束

- 每次调用安全 acquire 当前根一次，不会在逐级路径查询中混入另一版本。publish 返回之后才开始的最新读取会取得该版本或之后的版本；与发布重叠的读取可取得完整旧版。
- 路径不存在或中途遇到标量时返回 nil；仍会返回本次 acquire 的版本。缺失键不使用默认值参数。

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

标量直接返回本地值，子树返回固定该版的只读 SharedView。

#### data_version

##### 名称

data_version

##### 类型

integer

##### 行为与约束

本次读取选中的数据版本，缺失路径也返回版本。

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

#### INVALID_SHARED_KEY

##### 错误码/代码

INVALID_SHARED_KEY

##### 行为与约束

路径参数不是 string/integer。

### 限制与注意

- 两次独立 get 可以跨版本；跨字段一致性应使用 snapshot。
- 返回子树时该视图自行保活旧版本；再次索引它仍读旧版。想刷新请重新从 handle 调用 get。
- 返回普通 Lua 字符串时会创建或复用当前 VM 的内部字符串，不承诺字节串零复制。

### 具体示例

#### Lua兼容片段：最新标量与固定子树

##### 标题

Lua兼容片段：最新标量与固定子树

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- 在 init 或 dispatch 等普通任务中执行
local shared = require "ws.shared"
local config = shared.open("global_config")
local online, version = config:get("limits", "online")
local limits = config:get("limits") -- SharedView，固定本次读取版本
local missing, same_read_version = config:get("not_present")
assert(missing == nil)
print(online, version, limits.online, same_read_version)
```

### 实现来源

src/shared/shared.c

### 源码溯源

- `src/shared/shared.c`；SHA-256 `814d4eb8b54182aee5336634e12f4de5fd23c9ad24924f9b9b2d29972c5f7d9a`；[实现归属](http://127.0.0.1:8770/p/ws/?node=shared)。


