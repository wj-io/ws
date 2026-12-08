# 框架内部 C 接口：Shared / 定义

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws_shared_define` — 登记单发布者数据集及原生容量上限。（internal）

---

## ws_shared_define

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-shared-define`。

### 名称

ws_shared_define

### 完整签名

int ws_shared_define(WsSharedRegistry *registry, const char *data_name, const char *publisher_name, size_t max_bytes, char *error, size_t error_capacity)

### 分类

Shared / 定义

### 用途

登记单发布者数据集及原生容量上限。

### 行为与约束

- 复制数据名和发布者名，分配新 DatasetEpoch；开始时尚无 current 数据且发布者不活跃。重复数据名拒绝，不覆盖现有数据。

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

非空 NUL 结尾数据集名，调用后原字符串可释放。

#### publisher_name

##### 名称

publisher_name

##### 类型

const char *

##### 必填

true

##### 行为与约束

非空精确实例名，如 config 或 config#17；该 C 层函数只存储名称，路由定义合法性由外层验证。

#### max_bytes

##### 名称

max_bytes

##### 类型

size_t

##### 必填

true

##### 行为与约束

正数原生预算，覆盖树、候选、旧版本和 Lease，不只当前数据。

#### error

##### 名称

error

##### 类型

char *

##### 必填

true

##### 行为与约束

失败诊断的调用方缓冲区；建议至少 192 字节。capacity 为 0 时可不提供存储。

#### error_capacity

##### 名称

error_capacity

##### 类型

size_t

##### 必填

true

##### 行为与约束

error 缓冲容量，包含末尾 NUL 的空间；0 时不写诊断。

### 返回值

#### ok

##### 名称

ok

##### 类型

int

##### 行为与约束

1 成功；0 失败并尽可能写 error。

### 失败方式

#### INVALID_SHARED_DEFINITION

##### 错误码/代码

INVALID_SHARED_DEFINITION

##### 行为与约束

空对象/名称或 max_bytes=0。

#### SHARED_DATA_CONFLICT

##### 错误码/代码

SHARED_DATA_CONFLICT

##### 行为与约束

数据名已经登记。

#### SHARED_OUT_OF_MEMORY

##### 错误码/代码

SHARED_OUT_OF_MEMORY

##### 行为与约束

元数据或名称复制分配失败。

### 限制与注意

- 成功不保证清空 error 缓冲；只在返回 0 后把其内容当诊断。
- 外层应禁止把裸多例组名当写者，并在实例启动后调用 attach。

### 具体示例

#### 定义配置数据

##### 标题

定义配置数据

##### 适用语言/范围

c

##### 错误码/代码

```c
char error[192];
if (!ws_shared_define(registry, "global_config", "config", 1024*1024,
                      error, sizeof error)) {
    fprintf(stderr, "%s\n", error);
    return 1;
}
ws_shared_attach(registry, "config", 1);
```

### 实现来源

src/shared/shared.c

### 源码溯源

- `src/shared/shared.c`；SHA-256 `814d4eb8b54182aee5336634e12f4de5fd23c9ad24924f9b9b2d29972c5f7d9a`；[实现归属](http://127.0.0.1:8770/p/ws/?node=shared)。


