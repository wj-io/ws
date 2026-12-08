# 框架内部 C 接口：Shared / Lua 绑定

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws_shared_push_api` — 向当前 Lua 栈压入 ws.shared API table。（internal）
- `ws_shared_set_guard` — 为独立 Lua state 安装访问阶段检查器。（internal）

---

## ws_shared_push_api

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-shared-push-api`。

### 名称

ws_shared_push_api

### 完整签名

int ws_shared_push_api(lua_State *L, WsSharedRegistry *registry, const char *instance_name, uint64_t incarnation)

### 分类

Shared / Lua 绑定

### 用途

向当前 Lua 栈压入 ws.shared API table。

### 行为与约束

- 创建/复用该 state 的只读 userdata 元表，构建带宿主实际身份的 open/writer/info 闭包。返回的模块 table 本身位于当前 VM，不是共享树副本。

### 实现状态

internal

### 适用语言/范围

C

### 参数

#### L

##### 名称

L

##### 类型

lua_State *

##### 必填

true

##### 行为与约束

由当前 owner 线程访问的 Lua state/线程。涉及 Lua 分配或抛错的调用必须处于 lua_pcall、lua_resume 等受保护边界内。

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

当前 VM 的精确实例名，字符串会复制进上下文 userdata。

#### incarnation

##### 名称

incarnation

##### 类型

uint64_t

##### 必填

true

##### 行为与约束

当前 VM 的真实运行世代；取得 writer 时与 attach 状态核验。

### 返回值

#### result_count

##### 名称

result_count

##### 类型

int

##### 行为与约束

成功为 1，栈净增一个 API table。

### 失败方式

#### Lua error / LUA_ERRMEM

##### 错误码/代码

Lua error / LUA_ERRMEM

##### 行为与约束

Lua API 可能因内存不足等原因抛出；宿主须设置保护调用边界，不能让异常跳过外语栈或 native 所有权清理。

### 限制与注意

- Registry 必须比该 state 内全部 API 闭包/视图活得更久。
- 该函数只绑定身份，不会自动 attach 或定义数据集；需外层按生命周期管理。

### 具体示例

#### 受控 native require 回调

##### 标题

受控 native require 回调

##### 适用语言/范围

c

##### 错误码/代码

```c
static int native_require(lua_State *L, const char *name, void *context) {
    Host *host = context; /* contains registry/name/incarnation */
    if (strcmp(name, "ws.shared") == 0)
        return ws_shared_push_api(L, host->registry, host->name, host->incarnation);
    return 0;
}
```

### 实现来源

src/shared/shared.c

### 源码溯源

- `src/shared/shared.c`；SHA-256 `814d4eb8b54182aee5336634e12f4de5fd23c9ad24924f9b9b2d29972c5f7d9a`；[实现归属](http://127.0.0.1:8770/p/ws/?node=shared)。


---

## ws_shared_set_guard

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-shared-set-guard`。

### 名称

ws_shared_set_guard

### 完整签名

void ws_shared_set_guard(lua_State *L, WsSharedGuardFn guard, void *context)

### 分类

Shared / Lua 绑定

### 用途

为独立 Lua state 安装访问阶段检查器。

### 行为与约束

- 检查器存于该 state 的 registry，所有 coroutine 共享同一检查器。再次设置替换旧记录；guard=NULL 表示允许访问。

### 实现状态

internal

### 适用语言/范围

C

### 参数

#### L

##### 名称

L

##### 类型

lua_State *

##### 必填

true

##### 行为与约束

由当前 owner 线程访问的 Lua state/线程。涉及 Lua 分配或抛错的调用必须处于 lua_pcall、lua_resume 等受保护边界内。

#### guard

##### 名称

guard

##### 类型

WsSharedGuardFn | NULL

##### 必填

true

##### 行为与约束

允许/禁止共享 live 操作的纯宿主谓词。NULL 取消阶段限制。

#### context

##### 名称

context

##### 类型

void *

##### 必填

true

##### 行为与约束

传入 guard 的上下文；须在使用期间保持有效。

### 返回值



### 失败方式

#### Lua error / LUA_ERRMEM

##### 错误码/代码

Lua error / LUA_ERRMEM

##### 行为与约束

Lua API 可能因内存不足等原因抛出；宿主须设置保护调用边界，不能让异常跳过外语栈或 native 所有权清理。

### 限制与注意

- 设置会创建 Lua userdata，因此也应在受保护边界内执行。
- 清理 close/__gc 永远不被 guard 阻止；公开访问被拒时抛 PREPARE_EFFECT_FORBIDDEN。

### 具体示例

#### 绑定阶段标志

##### 标题

绑定阶段标志

##### 适用语言/范围

c

##### 错误码/代码

```c
static int allow_access(void *context) {
    const int *loading = context;
    return !*loading;
}
/* inside protected setup, with owner.loading alive for the VM lifetime: */
ws_shared_set_guard(L, allow_access, &owner.loading);
```

### 实现来源

src/shared/shared.c

### 源码溯源

- `src/shared/shared.c`；SHA-256 `814d4eb8b54182aee5336634e12f4de5fd23c9ad24924f9b9b2d29972c5f7d9a`；[实现归属](http://127.0.0.1:8770/p/ws/?node=shared)。


