# 框架内部 C 接口：Shared / 生命周期

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws_shared_destroy` — 释放 Registry、当前版本、数据集名称和同步资源。（internal）
- `ws_shared_create` — 创建空共享数据 Registry 并初始化 mutex。（internal）

---

## ws_shared_destroy

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-shared-destroy`。

### 名称

ws_shared_destroy

### 完整签名

void ws_shared_destroy(WsSharedRegistry *registry)

### 分类

Shared / 生命周期

### 用途

释放 Registry、当前版本、数据集名称和同步资源。

### 行为与约束

- 必须在全部使用 Registry 的 Lua state 已关闭、租约及构建候选已经释放后调用。函数会断言不存在残留 Lease 和未释放字节；它不是可返回 BUSY 的安全停机请求。

### 实现状态

internal

### 适用语言/范围

C

### 参数

#### registry

##### 名称

registry

##### 类型

WsSharedRegistry * | NULL

##### 必填

true

##### 行为与约束

欲销毁对象；NULL 是无操作。

### 返回值



### 失败方式



### 限制与注意

- 销毁期间不能再有并发读者/发布者。
- 不得仅凭 Incarnation/epoch 失效就先释放仍被 userdata 指向的对象。

### 具体示例

#### 先关 VM 再关共享存储

##### 标题

先关 VM 再关共享存储

##### 适用语言/范围

c

##### 错误码/代码

```c
lua_close(reader);
lua_close(publisher);
ws_shared_destroy(registry);
```

### 实现来源

src/shared/shared.c

### 源码溯源

- `src/shared/shared.c`；SHA-256 `814d4eb8b54182aee5336634e12f4de5fd23c9ad24924f9b9b2d29972c5f7d9a`；[实现归属](http://127.0.0.1:8770/p/ws/?node=shared)。


---

## ws_shared_create

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-shared-create`。

### 名称

ws_shared_create

### 完整签名

WsSharedRegistry *ws_shared_create(void)

### 分类

Shared / 生命周期

### 用途

创建空共享数据 Registry 并初始化 mutex。

### 行为与约束

- 尚不登记数据集或发布者；随后由 ws_shared_define 定义命名数据，再按实例生命周期 attach/revoke。

### 实现状态

internal

### 适用语言/范围

C

### 参数



### 返回值

#### registry

##### 名称

registry

##### 类型

WsSharedRegistry * | NULL

##### 行为与约束

成功返回新对象；malloc 或 pthread_mutex_init 失败返回 NULL。

### 失败方式

#### NULL

##### 错误码/代码

NULL

##### 行为与约束

内存或 mutex 初始化失败；此函数不提供错误文本。

### 限制与注意

- 无 Lua 栈操作；调用方必须检查 NULL。

### 具体示例

#### 创建并清理

##### 标题

创建并清理

##### 适用语言/范围

c

##### 错误码/代码

```c
WsSharedRegistry *registry = ws_shared_create();
if (!registry) return 1;
ws_shared_destroy(registry);
```

### 实现来源

src/shared/shared.c

### 源码溯源

- `src/shared/shared.c`；SHA-256 `814d4eb8b54182aee5336634e12f4de5fd23c9ad24924f9b9b2d29972c5f7d9a`；[实现归属](http://127.0.0.1:8770/p/ws/?node=shared)。


