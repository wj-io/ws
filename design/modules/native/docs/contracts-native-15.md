# 框架内部 C 接口：Loader / 装载

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws_loader_load_entry` — 从已捕获集合加载当前 module 的私有入口。（internal）

---

## ws_loader_load_entry

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-loader-load-entry`。

### 名称

ws_loader_load_entry

### 完整签名

int ws_loader_load_entry(lua_State *L, WsLoader *loader, const char *relative_path)

### 分类

Loader / 装载

### 用途

从已捕获集合加载当前 module 的私有入口。

### 行为与约束

- 入口路径相对源码根，必须属于该 loader 的 definition，不能是 package.wd、公共源码或其他 module 私有脚本。先校验许可，再查本 VM 缓存。
- 仅编译文本 Lua；首次执行选取一个返回值并缓存，nil 转为 true。loader 本身不强制导出为 table；ws bootstrap 另要求入口返回普通导出表。
- 通过归属检查后，生产 loader 检查捕获源码的相对路径和 canonical 真实路径的文件名；任一以 .test.lua 或旧 _test.lua 结尾则报 TEST_SOURCE_FORBIDDEN，区分大小写。入口与后续 require 都在查询缓存和编译执行前检查，软链接别名不能绕过。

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

#### relative_path

##### 名称

relative_path

##### 类型

const char *

##### 必填

true

##### 行为与约束

规范相对脚本路径，如 room/main.lua；不允许绝对路径或越根片段。生产入口的请求文件名及真实文件名均不能以 .test.lua 或旧 _test.lua 结尾。

### 返回值

#### status

##### 名称

status

##### 类型

int

##### 行为与约束

成功 LUA_OK；普通装载/编译/执行失败返回相应 Lua 状态。

#### Lua stack

##### 名称

Lua stack

##### 类型

一个值

##### 行为与约束

成功压入一个导出值；返回错误状态时栈顶为错误值/文本。

### 失败方式

#### INVALID_ENTRY_PATH

##### 错误码/代码

INVALID_ENTRY_PATH

##### 行为与约束

入口路径格式非法。

#### SOURCE_MISSING

##### 错误码/代码

SOURCE_MISSING

##### 行为与约束

入口不在封存集合。

#### IMPORT_NOT_ALLOWED

##### 错误码/代码

IMPORT_NOT_ALLOWED

##### 行为与约束

入口/依赖不满足归属与来源边界。

#### LOADER_NOT_INSTALLED

##### 错误码/代码

LOADER_NOT_INSTALLED

##### 行为与约束

没有先安装该 state 的隐藏缓存。

#### CIRCULAR_REQUIRE

##### 错误码/代码

CIRCULAR_REQUIRE

##### 行为与约束

捕获依赖出现正在装载的循环。

#### LUA_ERRSYNTAX / Lua runtime error

##### 错误码/代码

LUA_ERRSYNTAX / Lua runtime error

##### 行为与约束

文本编译或入口/依赖执行失败。

#### Lua error / LUA_ERRMEM

##### 错误码/代码

Lua error / LUA_ERRMEM

##### 行为与约束

Lua API 可能因内存不足等原因抛出；宿主须设置保护调用边界，不能让异常跳过外语栈或 native 所有权清理。

#### TEST_SOURCE_FORBIDDEN

##### 错误码/代码

TEST_SOURCE_FORBIDDEN

##### 行为与约束

生产入口或依赖的请求/真实文件名以 .test.lua 或旧 _test.lua 结尾，拒绝加载；即使同一真实文件已经通过其他名称缓存也不放行。

#### TEST_MODE_REQUIRED

##### 错误码/代码

TEST_MODE_REQUIRED

##### 行为与约束

入口或依赖在生产 loader 中 require ws.test；该名称在原生解析器和文件回退前被拒绝。

### 限制与注意

- 函数内部保护了源码执行，但 Lua 分配等边界仍应由外层 lua_pcall 保护。
- 运行期不会为未捕获文件回读新磁盘；重启同 loader 也不纳入新编辑。

### 具体示例

#### 在受保护 setup 内处理状态

##### 标题

在受保护 setup 内处理状态

##### 适用语言/范围

c

##### 错误码/代码

```c
static int load_entry(lua_State *L) {
    WsLoader *loader = lua_touserdata(L, 1);
    ws_loader_install(L, loader);
    int status = ws_loader_load_entry(L, loader, "room/main.lua");
    if (status != LUA_OK) return lua_error(L);
    return 1; /* export remains on top */
}
```

### 实现来源

src/loader/loader.c

### 源码溯源

- `src/loader/loader.c`；SHA-256 `ed86559a6722af6d7b8fe727ad393da3473fe3ae3027daeca8a5a831a051f360`；[实现归属](http://127.0.0.1:8770/p/ws/?node=loader_provenance)。


