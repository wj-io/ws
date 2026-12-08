# 框架内部 C 接口：类型 / Shared

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `WsSharedGuardFn` — 宿主提供的共享数据访问阶段检查回调。（internal）
- `WsSharedStats` — 共享数据集的原生统计值结构。（internal）
- `WsSharedRegistry` — 不透明的进程原生共享数据容器。（internal）

---

## WsSharedGuardFn

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-type-shared-guard`。

### 名称

WsSharedGuardFn

### 完整签名

typedef int (*WsSharedGuardFn)(void *context);

### 分类

类型 / Shared

### 用途

宿主提供的共享数据访问阶段检查回调。

### 行为与约束

- 每次受保护的共享公开操作会同步调用该回调。非 0 允许访问，0 拒绝为 PREPARE_EFFECT_FORBIDDEN；close/GC 清理不受阻。

### 实现状态

internal

### 适用语言/范围

C

### 参数

#### context

##### 名称

context

##### 类型

void *

##### 必填

true

##### 行为与约束

由 ws_shared_set_guard 保存并原样传回的宿主上下文，可为 NULL。

### 返回值

#### allowed

##### 名称

allowed

##### 类型

int

##### 行为与约束

非 0 允许；0 拒绝当前共享读写/视图操作。

### 失败方式



### 限制与注意

- 回调不能调用 Lua、分配内存、yield 或执行用户回调；只能读取宿主已维护的阶段状态。
- context 不能先于 state 或 guard 替换而失效。

### 具体示例

#### 加载阶段禁止访问

##### 标题

加载阶段禁止访问

##### 适用语言/范围

c

##### 错误码/代码

```c
typedef struct { int loading; int closing; } Owner;
static int allow_shared(void *context) {
    const Owner *owner = context;
    return !owner->loading && !owner->closing;
}
/* inside a protected Lua C function: */
ws_shared_set_guard(L, allow_shared, owner);
```

### 实现来源

src/shared/shared.h

### 源码溯源

- `src/shared/shared.h`；SHA-256 `75f6c9b72c9147d8900e0364fae599378184aec953deff4a3560eeab777a6c65`；[实现归属](http://127.0.0.1:8770/p/ws/?node=shared)。


---

## WsSharedStats

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-type-shared-stats`。

### 名称

WsSharedStats

### 完整签名

typedef struct WsSharedStats { ... } WsSharedStats;

### 分类

类型 / Shared

### 用途

共享数据集的原生统计值结构。

### 行为与约束

- ws_shared_stats 在 Registry mutex 下填充一次一致的统计快照；结构本身不持有版本引用，也不使数据保活。

### 实现状态

internal

### 适用语言/范围

C

### 参数

#### dataset_epoch

##### 名称

dataset_epoch

##### 类型

uint64_t

##### 必填

true

##### 行为与约束

数据集身份世代。

#### current_version

##### 名称

current_version

##### 类型

uint64_t

##### 必填

true

##### 行为与约束

当前 DataVersion；未发布为 0。

#### writer_epoch

##### 名称

writer_epoch

##### 类型

uint64_t

##### 必填

true

##### 行为与约束

写资格世代。

#### publisher_incarnation

##### 名称

publisher_incarnation

##### 类型

uint64_t

##### 必填

true

##### 行为与约束

最近 attach 的发布者运行世代；Lua shared.info 不暴露此字段。

#### current_bytes

##### 名称

current_bytes

##### 类型

size_t

##### 必填

true

##### 行为与约束

当前版本原生字节，含版本头/arena 开销。

#### allocated_bytes

##### 名称

allocated_bytes

##### 类型

size_t

##### 必填

true

##### 行为与约束

当前、候选、保留旧版本与 Lease 已计费字节；不等于进程 RSS 或所有 Lua 堆成本。

#### live_versions

##### 名称

live_versions

##### 类型

size_t

##### 必填

true

##### 行为与约束

尚未实际释放的已发布版本数，不含未提交候选。

#### leases

##### 名称

leases

##### 类型

size_t

##### 必填

true

##### 行为与约束

尚未释放的原生读取 Lease 数。

#### current_nodes

##### 名称

current_nodes

##### 类型

size_t

##### 必填

true

##### 行为与约束

当前树值节点数，未发布为 0。

#### publisher_active

##### 名称

publisher_active

##### 类型

int

##### 必填

true

##### 行为与约束

1 表示当前发布资格有效，0 表示未激活/已撤销。

### 返回值



### 失败方式



### 限制与注意

- 字段应只在 ws_shared_stats 返回 1 后读取；不要直接修改后期待反映到 Registry。

### 具体示例

#### 读取统计

##### 标题

读取统计

##### 适用语言/范围

c

##### 错误码/代码

```c
WsSharedStats stats;
if (ws_shared_stats(registry, "global_config", &stats)) {
    printf("version=%llu bytes=%zu\n",
           (unsigned long long)stats.current_version, stats.allocated_bytes);
}
```

### 实现来源

src/shared/shared.h

### 源码溯源

- `src/shared/shared.h`；SHA-256 `75f6c9b72c9147d8900e0364fae599378184aec953deff4a3560eeab777a6c65`；[实现归属](http://127.0.0.1:8770/p/ws/?node=shared)。


---

## WsSharedRegistry

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-type-shared-registry`。

### 名称

WsSharedRegistry

### 完整签名

typedef struct WsSharedRegistry WsSharedRegistry;

### 分类

类型 / Shared

### 用途

不透明的进程原生共享数据容器。

### 行为与约束

- 类型内部维护命名数据集、互斥同步、当前不可变树、版本引用和容量。业务 VM 只保存本地 userdata，不拥有底层数据集内存。

### 实现状态

internal

### 适用语言/范围

C

### 参数



### 返回值

#### handle

##### 名称

handle

##### 类型

WsSharedRegistry *

##### 行为与约束

由 ws_shared_create 返回；必须通过 ws_shared_destroy 释放。

### 失败方式



### 限制与注意

- 不能按值复制、读取内部字段或与另一进程共享裸指针。
- 原生共享树与 Lua state 的 GC 对象分开；先关闭所有使用它的 state，再销毁 Registry。

### 具体示例

#### 寿命顺序

##### 标题

寿命顺序

##### 适用语言/范围

c

##### 错误码/代码

```c
WsSharedRegistry *registry = ws_shared_create();
if (!registry) return 1;
/* create/bind/run Lua states here */
/* lua_close(each_state); */
ws_shared_destroy(registry);
```

### 实现来源

src/shared/shared.h

### 源码溯源

- `src/shared/shared.h`；SHA-256 `75f6c9b72c9147d8900e0364fae599378184aec953deff4a3560eeab777a6c65`；[实现归属](http://127.0.0.1:8770/p/ws/?node=shared)。


