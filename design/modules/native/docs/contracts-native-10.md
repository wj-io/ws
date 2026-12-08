# 框架内部 C 接口：Shared / 诊断

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws_shared_stats` — 以 C 值结构查询一次数据集统计。（internal）

---

## ws_shared_stats

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-shared-stats`。

### 名称

ws_shared_stats

### 完整签名

int ws_shared_stats(WsSharedRegistry *registry, const char *data_name, WsSharedStats *out)

### 分类

Shared / 诊断

### 用途

以 C 值结构查询一次数据集统计。

### 行为与约束

- 在 mutex 下拷贝 WsSharedStats；不进入 Lua，不创建 Lease，不固定任何版本。

### 实现状态

internal

### 适用语言/范围

C

### 参数

#### registry

##### 名称

registry

##### 类型

WsSharedRegistry *

##### 必填

true

##### 行为与约束

仍有效的原生共享注册表；其寿命必须覆盖绑定它的全部 Lua state 和原生租约。

#### data_name

##### 名称

data_name

##### 类型

const char *

##### 必填

true

##### 行为与约束

待查询的已定义数据名。

#### out

##### 名称

out

##### 类型

WsSharedStats *

##### 必填

true

##### 行为与约束

成功时写入完整结构的调用方存储。

### 返回值

#### found

##### 名称

found

##### 类型

int

##### 行为与约束

1 为成功；registry/name/out 为 NULL 或名称不存在返回 0，失败时不保证修改 out。

### 失败方式



### 限制与注意

- 该 C 函数含 publisher_incarnation；Lua shared.info 返回其中的公开子集。

### 具体示例

#### 仅在成功时读字段

##### 标题

仅在成功时读字段

##### 适用语言/范围

c

##### 错误码/代码

```c
WsSharedStats stats;
if (!ws_shared_stats(registry, "global_config", &stats)) return 1;
printf("publisher incarnation=%llu active=%d\n",
       (unsigned long long)stats.publisher_incarnation, stats.publisher_active);
```

### 实现来源

src/shared/shared.c

### 源码溯源

- `src/shared/shared.c`；SHA-256 `814d4eb8b54182aee5336634e12f4de5fd23c9ad24924f9b9b2d29972c5f7d9a`；[实现归属](http://127.0.0.1:8770/p/ws/?node=shared)。


