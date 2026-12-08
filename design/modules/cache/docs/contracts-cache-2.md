# 源码准备与不可变缓存：源码准备与缓存

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `admin.cache_prune` — 后台清理未使用的代码缓存。（implemented）
- `admin.cache_status` — 查询当前Runtime的缓存位置与清理状态。（implemented）

---

## admin.cache_prune

实现状态：**implemented**；契约来源：`docs/api/data/cache.json`，条目 `admin-cache-prune`。

### 名称

admin.cache_prune

### 完整签名

admin.cache_prune(options?) → result

### 分类

源码准备与缓存

### 用途

后台清理未使用的代码缓存。

### 行为与约束

- 仅管理授权任务可调用；yield等待后台C任务返回，不阻塞调度器执行文件操作。每Runtime最多一个在途清理，忙时CACHE_PRUNE_BUSY；不启常驻线程，不保持空进程存活。
- 等待任务取消/VM关闭不撤销已完成删除；后台任务可继续，Runtime销毁等待回收。不得强删其它进程/本进程正在使用的代码代，进程间flock失败直接跳过。
- 实际失败安全ERROR，清理失败不改变其它业务结果。调用前非法参数/权限失败抛异常，已接纳失败返回ok=false。

### 实现状态

implemented

### 适用语言/范围

WS / Lua兼容

### 实现来源

src/cache/runtime_adapter.inc

### 参数

#### options

##### 名称

options

##### 类型

table|nil

##### 行为与约束

默认沿Runtime cache设置；未知字段拒绝。

##### 必填

false

#### options.max_bytes

##### 名称

options.max_bytes

##### 类型

integer

##### 行为与约束

0..1099511627776字节；默认沿配置。

##### 必填

false

#### options.max_age_days

##### 名称

options.max_age_days

##### 类型

integer

##### 行为与约束

0..36500天，0关闭；默认沿配置。

##### 必填

false

#### options.max_scan

##### 名称

options.max_scan

##### 类型

integer

##### 行为与约束

1..65536；默认沿配置。

##### 必填

false

#### options.max_delete

##### 名称

options.max_delete

##### 类型

integer

##### 行为与约束

0..65536；默认沿配置，0只扫描。

##### 必填

false

#### options.budget_ms

##### 名称

options.budget_ms

##### 类型

integer

##### 行为与约束

1..60000毫秒软预算；默认沿配置。

##### 必填

false

#### options.clear

##### 名称

options.clear

##### 类型

boolean

##### 行为与约束

默认false；true删除所有符合安全条件的未使用条目，仍受数量/时间预算约束。

##### 必填

false

### 返回值

#### result.ok

##### 名称

result.ok

##### 类型

boolean

##### 行为与约束

完成本批且无实际错误为true；锁忙/预算到期仍true。

##### 必填

true

#### result.error

##### 名称

result.error

##### 类型

string|nil

##### 行为与约束

基础设施或部分清理失败安全错误码；进度不回滚。

##### 必填

true

#### result.scanned

##### 名称

result.scanned

##### 类型

integer

##### 行为与约束

扫描数。

##### 必填

true

#### result.deleted

##### 名称

result.deleted

##### 类型

integer

##### 行为与约束

完整删除条目数。

##### 必填

true

#### result.freed_bytes

##### 名称

result.freed_bytes

##### 类型

integer

##### 行为与约束

实际释放文件字节。

##### 必填

true

#### result.skipped_in_use

##### 名称

result.skipped_in_use

##### 类型

integer

##### 行为与约束

使用中跳过数。

##### 必填

true

#### result.failed

##### 名称

result.failed

##### 类型

integer

##### 行为与约束

条目失败计数；接纳/打开失败可能为0。

##### 必填

true

#### result.total_bytes

##### 名称

result.total_bytes

##### 类型

integer

##### 行为与约束

缓存根内完整代码内容的全局账本估计，非实际磁盘占用；锁忙时为0。

##### 必填

true

#### result.more

##### 名称

result.more

##### 类型

boolean

##### 行为与约束

可能仍有待整理内容，可在稍后再次调用；禁止忙循环。

##### 必填

true

### 失败方式

#### CACHE_* / COMPILER_* / OUT_OF_MEMORY

##### 错误码/代码

CACHE_* / COMPILER_* / OUT_OF_MEMORY

##### 行为与约束

实际失败返回NULL/false/非零（C）或抛异常/返回ok=false（管理API）；错误文本有界，资源仍须按所有权释放。

### 限制与注意

- 缓存不是发行物；WS源码、依赖与编译器身份决定代码版本。修改源码不会自动替换正在运行的VM，不等于保留状态热更新。

### 具体示例

#### 使用方式；管理调用只能在管理实例任务中执行

##### 标题

使用方式；管理调用只能在管理实例任务中执行

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local admin=require("ws.admin")
return admin.cache_prune({max_age_days=30,max_scan=128,max_delete=16})
```

### 源码溯源

- `src/cache/runtime_adapter.inc`；SHA-256 `6b7f63e71157fd588728fec1fadded24c217a2f832d960b647205b5e0f372363`；[实现归属](http://127.0.0.1:8770/p/ws/?node=cache)。


---

## admin.cache_status

实现状态：**implemented**；契约来源：`docs/api/data/cache.json`，条目 `admin-cache-status`。

### 名称

admin.cache_status

### 完整签名

admin.cache_status() → status

### 分类

源码准备与缓存

### 用途

查询当前Runtime的缓存位置与清理状态。

### 行为与约束

- 只允许真实管理实例或显式admin_modules授权。同步、不yield、不扫描缓存；不公布完整全局磁盘用量。

### 实现状态

implemented

### 适用语言/范围

WS / Lua兼容

### 实现来源

src/cache/runtime_adapter.inc

### 参数



### 返回值

#### status.directory

##### 名称

status.directory

##### 类型

string

##### 行为与约束

当前规范化私有缓存目录。

##### 必填

true

#### status.schema

##### 名称

status.schema

##### 类型

string

##### 行为与约束

ws-runtime-source-v1。

##### 必填

true

#### status.prune_pending

##### 名称

status.prune_pending

##### 类型

boolean

##### 行为与约束

本Runtime有尚未取回的清理任务。

##### 必填

true

### 失败方式

#### CACHE_* / COMPILER_* / OUT_OF_MEMORY

##### 错误码/代码

CACHE_* / COMPILER_* / OUT_OF_MEMORY

##### 行为与约束

实际失败返回NULL/false/非零（C）或抛异常/返回ok=false（管理API）；错误文本有界，资源仍须按所有权释放。

### 限制与注意

- 缓存不是发行物；WS源码、依赖与编译器身份决定代码版本。修改源码不会自动替换正在运行的VM，不等于保留状态热更新。

### 具体示例

#### 使用方式；管理调用只能在管理实例任务中执行

##### 标题

使用方式；管理调用只能在管理实例任务中执行

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local admin=require("ws.admin");return admin.cache_status()
```

### 源码溯源

- `src/cache/runtime_adapter.inc`；SHA-256 `6b7f63e71157fd588728fec1fadded24c217a2f832d960b647205b5e0f372363`；[实现归属](http://127.0.0.1:8770/p/ws/?node=cache)。


