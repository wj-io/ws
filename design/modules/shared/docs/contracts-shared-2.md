# 原生共享只读数据：数据集发布

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `WriterHandle:publish` — 验证并构建整棵新树，以版本比较后一次切换当前根。（implemented）
- `WriterHandle:version` — 读取当前有效写句柄对应数据集的最新版本号。（implemented）
- `shared.writer` — 取得当前实际发布者的写句柄。（implemented）

---

## WriterHandle:publish

实现状态：**implemented**；契约来源：`docs/api/data/shared.json`，条目 `shared-writer-publish`。

### 名称

WriterHandle:publish

### 完整签名

writer:publish(plain_table, expected_data_version) -> data_version

### 分类

数据集发布

### 用途

验证并构建整棵新树，以版本比较后一次切换当前根。

### 行为与约束

- 只支持整份发布。先在锁外验证/转换候选，切换处再次核验发布者世代和 expected_data_version；失败不改变当前根。成功返回新的 DataVersion。
- 根必须是无元表普通 table。键仅 string/integer；值仅 boolean、integer、有限 float、字节字符串和嵌套无元表 table。nil 表示键不存在；拒绝 function、thread、userdata、循环、非有限数字及其他键类型。
- 深度上限 64、值节点上限 1000000；重复出现的同一子表按树展开，不保留别名身份。max_bytes 还须容纳当前版本、候选、仍被持有的旧版本及读 Lease。

### 实现状态

implemented

### 适用语言/范围

Lua

### 参数

#### plain_table

##### 名称

plain_table

##### 类型

table

##### 必填

true

##### 行为与约束

本次完整数据。当前实现不会把 SharedView 当输入表；若需要新版本，应由发布者构建普通 Lua table。

#### expected_data_version

##### 名称

expected_data_version

##### 类型

integer

##### 必填

true

##### 行为与约束

预期当前版本，必须为非负整数；首次发布用 0，之后通常先 writer:version() 获取基线。

### 返回值

#### data_version

##### 名称

data_version

##### 类型

integer

##### 行为与约束

成功提交的新版本，等于本次核验当前版本 + 1。

### 失败方式

#### DATA_VERSION_CONFLICT

##### 错误码/代码

DATA_VERSION_CONFLICT

##### 行为与约束

预期版本为负数，或发布前/最终切换处当前版本与预期不一致。

#### INVALID_SHARED_VALUE

##### 错误码/代码

INVALID_SHARED_VALUE

##### 行为与约束

根/键/值/元表/循环/深度/节点数不符合格式。

#### SHARED_BUDGET_EXCEEDED

##### 错误码/代码

SHARED_BUDGET_EXCEEDED

##### 行为与约束

原生候选或共享总预算不足。

#### SHARED_OUT_OF_MEMORY

##### 错误码/代码

SHARED_OUT_OF_MEMORY

##### 行为与约束

原生分配或 Lua 栈不足。

#### STALE_WRITER

##### 错误码/代码

STALE_WRITER

##### 行为与约束

写资格已撤销或实例世代过期。

#### STALE_DATASET

##### 错误码/代码

STALE_DATASET

##### 行为与约束

数据集身份过期。

#### DATA_VERSION_EXHAUSTED

##### 错误码/代码

DATA_VERSION_EXHAUSTED

##### 行为与约束

版本已达到 LUA_MAXINTEGER，拒绝溢出。

#### PREPARE_EFFECT_FORBIDDEN

##### 错误码/代码

PREPARE_EFFECT_FORBIDDEN

##### 行为与约束

在源码加载/准备阶段或运行环境禁止访问时抛出；请在 init、dispatch 或其他普通任务中使用。

### 限制与注意

- 发布后的原始 Lua 输入表仍归发布者；之后修改它不会改变已发布数据。
- 发布操作同步构建整树，可能占用所属 worker；适合读多写少配置，不等于原地可写共享 table。
- 共享数据与代码热更是两个事务；旧代码的 latest 读取也可能看到新数据。

### 具体示例

#### Lua兼容片段：发布与显式处理冲突

##### 标题

Lua兼容片段：发布与显式处理冲突

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- 在 init 或 dispatch 等普通任务中执行
local shared = require "ws.shared"
local writer = shared.writer("global_config")
local baseline = writer:version()
local ok, version_or_error = pcall(function()
    return writer:publish({limits = {online = 12000, rooms = 2400}}, baseline)
end)
if not ok then
    error("configuration was not published: " .. tostring(version_or_error))
end
print("published", version_or_error)
```

### 实现来源

src/shared/shared.c

### 源码溯源

- `src/shared/shared.c`；SHA-256 `814d4eb8b54182aee5336634e12f4de5fd23c9ad24924f9b9b2d29972c5f7d9a`；[实现归属](http://127.0.0.1:8770/p/ws/?node=shared)。


---

## WriterHandle:version

实现状态：**implemented**；契约来源：`docs/api/data/shared.json`，条目 `shared-writer-version`。

### 名称

WriterHandle:version

### 完整签名

writer:version() -> data_version

### 分类

数据集发布

### 用途

读取当前有效写句柄对应数据集的最新版本号。

### 行为与约束

- 首次成功发布前返回 0，随后每次成功发布递增。它不是代码 PublicationID，也不是 module Incarnation。
- 该查询会核验写资格；版本查询与之后 publish 并非一个事务，publish 仍必须传 expected_data_version 并处理冲突。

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

当前已发布 DataVersion；未发布为 0。

### 失败方式

#### STALE_WRITER

##### 错误码/代码

STALE_WRITER

##### 行为与约束

写资格失效或实例已重启。

#### STALE_DATASET

##### 错误码/代码

STALE_DATASET

##### 行为与约束

数据集身份过期。

#### PREPARE_EFFECT_FORBIDDEN

##### 错误码/代码

PREPARE_EFFECT_FORBIDDEN

##### 行为与约束

在源码加载/准备阶段或运行环境禁止访问时抛出；请在 init、dispatch 或其他普通任务中使用。

### 限制与注意

- 不要在冲突时无条件重试旧的整份配置覆盖新版；应重读并决定如何重建候选。

### 具体示例

#### Lua兼容片段：读取基线

##### 标题

Lua兼容片段：读取基线

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- 在 init 或 dispatch 等普通任务中执行
local shared = require "ws.shared"
local writer = shared.writer("global_config")
local baseline = writer:version()
print("publish baseline", baseline)
```

### 实现来源

src/shared/shared.c

### 源码溯源

- `src/shared/shared.c`；SHA-256 `814d4eb8b54182aee5336634e12f4de5fd23c9ad24924f9b9b2d29972c5f7d9a`；[实现归属](http://127.0.0.1:8770/p/ws/?node=shared)。


---

## shared.writer

实现状态：**implemented**；契约来源：`docs/api/data/shared.json`，条目 `shared-writer`。

### 名称

shared.writer

### 完整签名

shared.writer(data_name) -> WriterHandle

### 分类

数据集发布

### 用途

取得当前实际发布者的写句柄。

### 行为与约束

- 只有启动配置 publisher 指定的精确实例能取得句柄，例如单例 config 或多例 config#17。当前实例世代必须处于已 attach 且未 revoke 的状态。
- 句柄保存数据集世代、WriterEpoch 和 Incarnation。发布者停止/故障后旧句柄失效；同名新实例必须重新取得句柄。

### 实现状态

implemented

### 适用语言/范围

Lua

### 参数

#### data_name

##### 名称

data_name

##### 类型

string

##### 必填

true

##### 行为与约束

启动配置 shared 中登记的数据集名称；非空且不含 NUL。它是数据名，不是 module 路由名。

### 返回值

#### writer

##### 名称

writer

##### 类型

WriterHandle userdata

##### 行为与约束

只允许该数据集当前发布者使用的写句柄。

### 失败方式

#### NO_SHARED_DATA

##### 错误码/代码

NO_SHARED_DATA

##### 行为与约束

名称为空、含 NUL 或未由启动配置登记。

#### PREPARE_EFFECT_FORBIDDEN

##### 错误码/代码

PREPARE_EFFECT_FORBIDDEN

##### 行为与约束

在源码加载/准备阶段或运行环境禁止访问时抛出；请在 init、dispatch 或其他普通任务中使用。

#### NOT_DATA_PUBLISHER

##### 错误码/代码

NOT_DATA_PUBLISHER

##### 行为与约束

当前 VM 的实际实例名不是配置发布者。

#### STALE_WRITER

##### 错误码/代码

STALE_WRITER

##### 行为与约束

实例未获当前写资格，或令牌因重启/撤销而过期。

### 限制与注意

- 取得写句柄不会清空已有数据，重启发布者仍可查询当前数据版本。
- 不要将当前 module 名称作为参数伪装发布者；实际身份由框架原生绑定。

### 具体示例

#### Lua兼容片段：发布者启动后获取令牌

##### 标题

Lua兼容片段：发布者启动后获取令牌

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- 在 init 或 dispatch 等普通任务中执行
local shared = require "ws.shared"
local writer = shared.writer("global_config")
local current = writer:version()
print("current version", current)
```

### 实现来源

src/shared/shared.c

### 源码溯源

- `src/shared/shared.c`；SHA-256 `814d4eb8b54182aee5336634e12f4de5fd23c9ad24924f9b9b2d29972c5f7d9a`；[实现归属](http://127.0.0.1:8770/p/ws/?node=shared)。


