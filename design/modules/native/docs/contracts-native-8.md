# 框架内部 C 接口：类型 / Loader

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `WsLoader` — 拥有一份不可变源码与目录声明捕获的不透明对象。（internal）
- `WsNativeRequire` — 受控 require 的宿主原生库解析回调。（internal）

---

## WsLoader

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-type-loader`。

### 名称

WsLoader

### 完整签名

typedef struct WsLoader WsLoader;

### 分类

类型 / Loader

### 用途

拥有一份不可变源码与目录声明捕获的不透明对象。

### 行为与约束

- 它保存 C 字节与真实来源标记，不保存 Lua 对象或旧 state 的 registry 引用。Lua 缓存仅存在于各 state 的私有 registry。

### 实现状态

internal

### 适用语言/范围

C

### 参数



### 返回值

#### loader

##### 名称

loader

##### 类型

WsLoader *

##### 行为与约束

由 ws_loader_create 建立，由 ws_loader_destroy 释放。

### 失败方式



### 限制与注意

- 对象须覆盖所有用它编译/加载的 Lua 代码和 coroutine 的寿命。
- 关闭旧 VM 后可复用同一捕获在新 VM 重编，磁盘编辑不会自动改变它。

### 具体示例

#### 跨 VM 重建复用源码

##### 标题

跨 VM 重建复用源码

##### 适用语言/范围

c

##### 错误码/代码

```c
WsLoader *loader = ws_loader_create(root, "room", error, sizeof error);
/* install and run first state */
lua_close(first);
/* install the same loader into second state, then load entry again */
/* after lua_close(second): */
ws_loader_destroy(loader);
```

### 实现来源

src/loader/loader.h

### 源码溯源

- `src/loader/loader.h`；SHA-256 `2e8666bee6031f726cdba41c381fc853703f594f861e2a6abf632dfd038507aa`；[实现归属](http://127.0.0.1:8770/p/ws/?node=loader_provenance)。


---

## WsNativeRequire

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-type-native-require`。

### 名称

WsNativeRequire

### 完整签名

typedef int (*WsNativeRequire)(lua_State *L, const char *name, void *context);

### 分类

类型 / Loader

### 用途

受控 require 的宿主原生库解析回调。

### 行为与约束

- controlled require 在解析普通源码前调用它，使 ws.module/ws.shared/ws.log 等保留原生入口可以被宿主直接提供。
- 生产 loader 对 ws.test 在调用解析器之前抛 TEST_MODE_REQUIRED；自定义解析器不能为此保留名提供替代库。测试加载器是单独编译的变体。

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

#### name

##### 名称

name

##### 类型

const char *

##### 必填

true

##### 行为与约束

Lua 请求的非 NUL import 名；有效期至少覆盖本次回调。

#### context

##### 名称

context

##### 类型

void *

##### 必填

true

##### 行为与约束

ws_loader_set_native 登记的宿主上下文。

### 返回值

#### found

##### 名称

found

##### 类型

int

##### 行为与约束

0 表示未处理；非 0 表示已处理，且必须恰好压入一个返回值。

### 失败方式

#### NATIVE_LOADER_CONTRACT

##### 错误码/代码

NATIVE_LOADER_CONTRACT

##### 行为与约束

返回已处理但栈顶数量并非调用前 +1。

#### Lua error / LUA_ERRMEM

##### 错误码/代码

Lua error / LUA_ERRMEM

##### 行为与约束

Lua API 可能因内存不足等原因抛出；宿主须设置保护调用边界，不能让异常跳过外语栈或 native 所有权清理。

### 限制与注意

- 未命中时 loader 会恢复原栈顶；命中库的身份与安全能力由受信任宿主负责。
- 不能用它暴露原始 registry/debug/loadlib 等绕过代码归属边界的入口。

### 具体示例

#### 提供一个固定原生入口

##### 标题

提供一个固定原生入口

##### 适用语言/范围

c

##### 错误码/代码

```c
static int native_library(lua_State *L, const char *name, void *context) {
    (void)context;
    if (strcmp(name, "ws.example") != 0) return 0;
    lua_newtable(L);
    lua_pushliteral(L, "example"); lua_setfield(L, -2, "name");
    return 1;
}
```

### 实现来源

src/loader/loader.h

### 源码溯源

- `src/loader/loader.h`；SHA-256 `2e8666bee6031f726cdba41c381fc853703f594f861e2a6abf632dfd038507aa`；[实现归属](http://127.0.0.1:8770/p/ws/?node=loader_provenance)。


