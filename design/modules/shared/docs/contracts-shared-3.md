# 原生共享只读数据：数据集访问

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `shared.open` — 取得可反复读取最新版本的只读句柄。（implemented）

---

## shared.open

实现状态：**implemented**；契约来源：`docs/api/data/shared.json`，条目 `shared-open`。

### 名称

shared.open

### 完整签名

shared.open(data_name) -> SharedHandle

### 分类

数据集访问

### 用途

取得可反复读取最新版本的只读句柄。

### 行为与约束

- 仅绑定数据集身份，不复制整棵数据树，也不固定某个数据版本。该调用允许数据集尚未首次发布，实际 get/snapshot 时才检查是否就绪。
- 所有业务 module 都能读取已配置数据集；句柄不具有写入口，不能经跨 VM 消息 codec 发送。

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

#### handle

##### 名称

handle

##### 类型

SharedHandle userdata

##### 行为与约束

本 VM 的只读访问句柄；保存它不会阻止旧数据版本回收。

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

### 限制与注意

- 句柄与普通 Lua table 不同；请使用 handle:get 或 handle:snapshot。
- 无需 module.call 或 MQ，也不需要每 VM 完整复制数据。

### 具体示例

#### Lua兼容片段：取得句柄并读取

##### 标题

Lua兼容片段：取得句柄并读取

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- runtime.lua 需要配置：
-- shared = {global_config = {publisher = "config", max_bytes = 1048576}}
-- 在 init 或 dispatch 等普通任务中执行
local shared = require "ws.shared"
local config = shared.open("global_config")
local value, version = config:get("limits", "online")
print(value, version)
```

### 实现来源

src/shared/shared.c

### 源码溯源

- `src/shared/shared.c`；SHA-256 `814d4eb8b54182aee5336634e12f4de5fd23c9ad24924f9b9b2d29972c5f7d9a`；[实现归属](http://127.0.0.1:8770/p/ws/?node=shared)。


