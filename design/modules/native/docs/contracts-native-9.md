# 框架内部 C 接口：Loader / 绑定

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws_loader_install` — 建立 VM 私有捕获缓存，接入原生 Lua require 或安装工具用受控 require。（internal）
- `ws_loader_set_native` — 登记受控 require 的原生库解析器。（internal）

---

## ws_loader_install

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-loader-install`。

### 名称

ws_loader_install

### 完整签名

void ws_loader_install(lua_State *L, WsLoader *loader)

### 分类

Loader / 绑定

### 用途

建立 VM 私有捕获缓存，接入原生 Lua require 或安装工具用受控 require。

### 行为与约束

- 首次安装在 registry 中以 loader 身份建立私有缓存，重复安装保留缓存。普通服务 VM 存在 package.searchers 时，在其末尾追加 WS searcher，保留原生 require、package.loaded/preload、文件和 C 搜索器；同一 VM 重复安装不追加重复项。工具 VM 或没有 package.searchers 的 state 则直接安装受控 require。栈净变化为 0。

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

#### loader

##### 名称

loader

##### 类型

WsLoader *

##### 必填

true

##### 行为与约束

有效的源码捕获对象；调用线程负责其生命周期，不能在 Lua 闭包仍引用它时释放。

### 返回值



### 失败方式

#### Lua error / LUA_ERRMEM

##### 错误码/代码

Lua error / LUA_ERRMEM

##### 行为与约束

Lua API 可能因内存不足等原因抛出；宿主须设置保护调用边界，不能让异常跳过外语栈或 native 所有权清理。

### 限制与注意

- 业务 VM 开放完整 Lua 标准库，原生 Lua 搜索器优先；原生装载的来源、路径、动态库、测试隔离及缓存均由调用方负责，不受 WS 捕获约束。
- loader 及注册 resolver 的上下文必须活到所属 VM 关闭之后。可在旧 state 关闭后，把同一不可变捕获安装到新 state。
- 只有进入 WS 回退加载器的请求才执行生产 ws.test 保留、源码归属和测试/生成后缀检查；原生 package.loaded/preload/文件加载可优先命中，不属于这些保证。

### 具体示例

#### 受保护地装载

##### 标题

受保护地装载

##### 适用语言/范围

c

##### 错误码/代码

```c
static int setup(lua_State *L) {
    WsLoader *loader = lua_touserdata(L, 1);
    ws_loader_install(L, loader);
    return 0;
}
lua_pushcfunction(L, setup);
lua_pushlightuserdata(L, loader);
if (lua_pcall(L, 1, 0, 0) != LUA_OK) { /* inspect error at -1 */ }
```

### 实现来源

src/loader/loader.c

### 源码溯源

- `src/loader/loader.c`；SHA-256 `ed86559a6722af6d7b8fe727ad393da3473fe3ae3027daeca8a5a831a051f360`；[实现归属](http://127.0.0.1:8770/p/ws/?node=loader_provenance)。


---

## ws_loader_set_native

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-loader-set-native`。

### 名称

ws_loader_set_native

### 完整签名

void ws_loader_set_native(WsLoader *loader, WsNativeRequire resolver, void *context)

### 分类

Loader / 绑定

### 用途

登记受控 require 的原生库解析器。

### 行为与约束

- 设置 resolver/context 指针，不复制或引用计数上下文，也不立即调用解析器。resolver=NULL 表示不处理原生库。

### 实现状态

internal

### 适用语言/范围

C

### 参数

#### loader

##### 名称

loader

##### 类型

WsLoader *

##### 必填

true

##### 行为与约束

有效的源码捕获对象；调用线程负责其生命周期，不能在 Lua 闭包仍引用它时释放。

#### resolver

##### 名称

resolver

##### 类型

WsNativeRequire | NULL

##### 必填

true

##### 行为与约束

满足单值栈合同的受信任解析回调。

#### context

##### 名称

context

##### 类型

void *

##### 必填

true

##### 行为与约束

回调上下文；有效期必须覆盖所有可能的 require 调用。

### 返回值



### 失败方式



### 限制与注意

- loader 的 callback/context 是可变字段，不应在另一个线程 require 时并发替换。
- 在正常 module 运行时由外层保留 ws.* 名称，避免普通源码冒充框架库。
- 生产 controlled require 在调用 resolver 之前固定拒绝 ws.test，错误 TEST_MODE_REQUIRED；该保留名也不会进入文件回退。
- 独立ws对外动态module走版本化WsNativeModuleV1与module.load/native_library；本resolver仍是内部宿主require接点，不能绕过跨module MQ或把任意C库变成公共require。

### 具体示例

#### 绑定原生回调

##### 标题

绑定原生回调

##### 适用语言/范围

c

##### 错误码/代码

```c
ws_loader_set_native(loader, native_library, host_context);
/* inside protected VM initialization: */
ws_loader_install(L, loader);
```

### 实现来源

src/loader/loader.c

### 源码溯源

- `src/loader/loader.c`；SHA-256 `ed86559a6722af6d7b8fe727ad393da3473fe3ae3027daeca8a5a831a051f360`；[实现归属](http://127.0.0.1:8770/p/ws/?node=loader_provenance)。


