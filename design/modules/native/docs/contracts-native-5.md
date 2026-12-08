# 框架内部 C 接口：Shared / 发布者世代

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws_shared_revoke` — 撤销精确实例当前世代的写资格并保留数据。（internal）
- `ws_shared_attach` — 为实际实例的新运行世代激活其登记数据集发布权。（internal）

---

## ws_shared_revoke

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-shared-revoke`。

### 名称

ws_shared_revoke

### 完整签名

void ws_shared_revoke(WsSharedRegistry *registry, const char *instance_name, uint64_t incarnation)

### 分类

Shared / 发布者世代

### 用途

撤销精确实例当前世代的写资格并保留数据。

### 行为与约束

- 仅当发布者名、Incarnation 和 active 状态全部匹配时失效并递增 WriterEpoch。旧世代撤销不会伤及已接管的新世代；重复撤销无操作。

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

#### instance_name

##### 名称

instance_name

##### 类型

const char *

##### 必填

true

##### 行为与约束

将停止/失败的精确实例名。

#### incarnation

##### 名称

incarnation

##### 类型

uint64_t

##### 必填

true

##### 行为与约束

被撤销实例的实际运行世代。

### 返回值



### 失败方式



### 限制与注意

- 在关闭发布者 VM 前撤销；已有读者可继续读取最后成功数据。
- 旧 WriterHandle 的 version/publish 后续报 STALE_WRITER。

### 具体示例

#### 停止前撤权

##### 标题

停止前撤权

##### 适用语言/范围

c

##### 错误码/代码

```c
ws_shared_revoke(registry, "config", current_incarnation);
lua_close(publisher);
/* reader VMs may still access the last published data */
```

### 实现来源

src/shared/shared.c

### 源码溯源

- `src/shared/shared.c`；SHA-256 `814d4eb8b54182aee5336634e12f4de5fd23c9ad24924f9b9b2d29972c5f7d9a`；[实现归属](http://127.0.0.1:8770/p/ws/?node=shared)。


---

## ws_shared_attach

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-shared-attach`。

### 名称

ws_shared_attach

### 完整签名

void ws_shared_attach(WsSharedRegistry *registry, const char *instance_name, uint64_t incarnation)

### 分类

Shared / 发布者世代

### 用途

为实际实例的新运行世代激活其登记数据集发布权。

### 行为与约束

- 遍历发布者名匹配的数据集，只在 incarnation 严格大于已记录世代时激活并递增 WriterEpoch。重复同一 active attach 无操作；迟到旧世代或 revoke 后同世代不会重新激活。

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

#### instance_name

##### 名称

instance_name

##### 类型

const char *

##### 必填

true

##### 行为与约束

框架确认的精确实例名，不得来自不受信任的 Lua 声明身份。

#### incarnation

##### 名称

incarnation

##### 类型

uint64_t

##### 必填

true

##### 行为与约束

该名称下单调递增、非 0 的实际运行世代。

### 返回值



### 失败方式



### 限制与注意

- 可激活多个配置为同一精确发布者的数据集；不修改已发布内容。
- 无 Lua 栈操作，Registry 状态以 mutex 同步。

### 具体示例

#### 同名重建换世代

##### 标题

同名重建换世代

##### 适用语言/范围

c

##### 错误码/代码

```c
ws_shared_attach(registry, "config", 8);
/* after failure and old VM closure: */
ws_shared_revoke(registry, "config", 8);
ws_shared_attach(registry, "config", 9);
```

### 实现来源

src/shared/shared.c

### 源码溯源

- `src/shared/shared.c`；SHA-256 `814d4eb8b54182aee5336634e12f4de5fd23c9ad24924f9b9b2d29972c5f7d9a`；[实现归属](http://127.0.0.1:8770/p/ws/?node=shared)。


