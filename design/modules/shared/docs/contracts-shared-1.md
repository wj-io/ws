# 原生共享只读数据：监控与统计

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `shared.info` — 查询数据集版本、原生内存和读取租约统计。（implemented）

---

## shared.info

实现状态：**implemented**；契约来源：`docs/api/data/shared.json`，条目 `shared-info`。

### 名称

shared.info

### 完整签名

shared.info(data_name) -> SharedInfo

### 分类

监控与统计

### 用途

查询数据集版本、原生内存和读取租约统计。

### 行为与约束

- 返回一次加锁采集的本地 Lua table；该 table 是统计值副本，修改它不会修改共享数据。可在首次发布前查询，此时版本、当前字节和当前节点数为 0。
- allocated_bytes 覆盖当前树、构建中候选、仍保留的旧树与原生 Lease；不代表进程 RSS，不包含发布者输入 Lua table 或各 VM 的 Lua userdata/string 全部成本。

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

#### info.dataset_epoch

##### 名称

info.dataset_epoch

##### 类型

integer

##### 行为与约束

数据集身份世代；与数据版本及代码 PublicationID 分开。

#### info.current_version

##### 名称

info.current_version

##### 类型

integer

##### 行为与约束

最新已发布 DataVersion，未首次发布时为 0。

#### info.current_bytes

##### 名称

info.current_bytes

##### 类型

integer

##### 行为与约束

当前原生版本的字节，包括版本头和 arena 分配开销。

#### info.allocated_bytes

##### 名称

info.allocated_bytes

##### 类型

integer

##### 行为与约束

该数据集当前已预留/尚未实际返还的原生字节总数。

#### info.live_versions

##### 名称

info.live_versions

##### 类型

integer

##### 行为与约束

尚未实际释放的已发布版本数量，不包含尚未提交候选。

#### info.leases

##### 名称

info.leases

##### 类型

integer

##### 行为与约束

尚未释放的原生读取 Lease 数；关闭后但包装对象未 GC 的 Lease 也可暂留。

#### info.current_nodes

##### 名称

info.current_nodes

##### 类型

integer

##### 行为与约束

当前原生树的节点数，未发布为 0。

#### info.writer_epoch

##### 名称

info.writer_epoch

##### 类型

integer

##### 行为与约束

写资格世代，attach/revoke 等会改变它。

#### info.publisher_active

##### 名称

info.publisher_active

##### 类型

boolean

##### 行为与约束

是否存在当前有效的发布者资格。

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

- Lua info 不返回 publisher_incarnation；该字段仅在 C WsSharedStats 中提供。
- 不要用 allocated_bytes 减少或请求 GC 代替确认所有旧代码/整个进程内存已释放。

### 具体示例

#### Lua兼容片段：查看保留版本

##### 标题

Lua兼容片段：查看保留版本

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- 在 init 或 dispatch 等普通任务中执行
local shared = require "ws.shared"
local info = shared.info("global_config")
print(info.current_version, info.live_versions)
print(info.current_bytes, info.allocated_bytes, info.leases)
```

### 实现来源

src/shared/shared.c

### 源码溯源

- `src/shared/shared.c`；SHA-256 `814d4eb8b54182aee5336634e12f4de5fd23c9ad24924f9b9b2d29972c5f7d9a`；[实现归属](http://127.0.0.1:8770/p/ws/?node=shared)。


