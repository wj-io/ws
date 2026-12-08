# 框架内部 C 接口：Loader

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws_loader_source_path` — 把当前捕获源码的内部 chunk 标记映射为相对文件名。（internal）
- `ws_loader_mock_import` — 鉴权后登记当前VM的canonical import替身。（internal）
- `ws_loader_fingerprint` — 计算当前不可变源码捕获的确定性指纹。（internal）
- `ws_loader_source_owner` — 查询捕获源码的私有owner，用于测试计划校验。（internal）

---

## ws_loader_source_path

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-loader-source-path`。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/loader/loader.h

### 名称

ws_loader_source_path

### 完整签名

const char *ws_loader_source_path(const WsLoader *loader, const char *source_tag);

### 分类

Loader

### 用途

把当前捕获源码的内部 chunk 标记映射为相对文件名。

### 行为与约束

- 精确查找 loader 封存源码使用的完整 source_tag，返回其源码根相对路径。日志回调可使用 lua_getinfo 取得调用帧 source，再通过此函数去掉 loader 内部来源标记。
- 不重新读盘、不解析业务自定义的近似路径、不改变调用方的访问权限。返回字符串由 loader 拥有。
- 静态嵌入库返回精确@lualib/...执行chunk标记，而不是普通项目相对路径；将其继续传给display/source查询API，以免项目同名路径遮蔽库的原始WS映射。该标记不授予导入权限。

### 参数

#### loader

##### 名称

loader

##### 类型

const WsLoader *

##### 必填

true

##### 行为与约束

当前 VM 所属且仍有效的 loader。

#### source_tag

##### 名称

source_tag

##### 类型

const char *

##### 必填

true

##### 行为与约束

lua_Debug.source 提供的原始完整来源标记。

### 返回值

#### relative_path

##### 名称

relative_path

##### 类型

const char * | NULL

##### 行为与约束

匹配时为借用的源码根相对路径；标记未知或参数为空返回 NULL。

### 失败方式



### 限制与注意

- 返回地址只在 loader 销毁前有效；调用方不得 free、修改或跨 loader 复用为授权凭据。
- 嵌入库与项目同名展示路径仍保持各自精确来源；不要自行去掉库标记后再查当前磁盘。

### 具体示例

#### 读取真实日志文件位置

##### 标题

读取真实日志文件位置

##### 适用语言/范围

c

##### 错误码/代码

```c
lua_Debug frame;
const char *file = NULL;
if (lua_getstack(L, 1, &frame) && lua_getinfo(L, "Sl", &frame))
    file = ws_loader_source_path(loader, frame.source);
if (!file) file = "<unknown>";
```

### 源码溯源

- `src/loader/loader.h`；SHA-256 `2e8666bee6031f726cdba41c381fc853703f594f861e2a6abf632dfd038507aa`；[实现归属](http://127.0.0.1:8770/p/ws/?node=loader_provenance)。


---

## ws_loader_mock_import

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-loader-mock-import`。

### 名称

ws_loader_mock_import

### 完整签名

int ws_loader_mock_import(lua_State *L, WsLoader *loader, const char *name, int replacement_index, int setup_allowed)

### 分类

Loader

### 用途

鉴权后登记当前VM的canonical import替身。

### 行为与约束

- 先解析真实caller/target并检查现有owner规则，再登记VM私有override。只有可信@builtin/ws/test.lua桥帧可跳过；来源被尾调用抹除时拒绝，不借更远caller权限。
- 不允许替换ws.*、不存在源码、nil值、已经require缓存的源或重复canonical路径。先做来源鉴权，再检查runtime传入的setup_allowed，避免public helper借用owner。

### 参数

#### L

##### 名称

L

##### 类型

lua_State *

##### 必填

true

##### 行为与约束

loader所属VM/线程，必须有Lua错误保护。

#### loader

##### 名称

loader

##### 类型

WsLoader *

##### 必填

true

##### 行为与约束

与当前VM绑定、已install的loader。

#### name

##### 名称

name

##### 类型

const char *

##### 必填

true

##### 行为与约束

普通require字符串。

#### replacement_index

##### 名称

replacement_index

##### 类型

int

##### 必填

true

##### 行为与约束

当前Lua栈上的替代值索引，不得nil。

#### setup_allowed

##### 名称

setup_allowed

##### 类型

int

##### 必填

true

##### 行为与约束

runtime计算的unit setup许可；来源鉴权后再检查，0报TEST_IMPORT_SETUP_REQUIRED。

### 返回值

#### count

##### 名称

count

##### 类型

int

##### 行为与约束

成功0并保持原栈；失败抛Lua错误。

### 失败方式

#### IMPORT_NOT_ALLOWED

##### 错误码/代码

IMPORT_NOT_ALLOWED

##### 行为与约束

caller/target/VM归属不匹配或来源不明。

#### TEST_IMPORT_ALREADY_LOADED / TEST_IMPORT_CONFLICT

##### 错误码/代码

TEST_IMPORT_ALREADY_LOADED / TEST_IMPORT_CONFLICT

##### 行为与约束

已缓存或重复canonical替代。

#### TEST_IMPORT_FORBIDDEN / TEST_IMPORT_ARGUMENT

##### 错误码/代码

TEST_IMPORT_FORBIDDEN / TEST_IMPORT_ARGUMENT

##### 行为与约束

替换原生ws.*或nil值。

### 限制与注意

- 每次require仍先鉴权再访问缓存/override，不允许public脚本借VM owner读取私有内容。
- 仅WS_LOADER_TESTING构建提供；生产loader没有该函数、override字段或lookup分支。

### 具体示例

#### 内部桥

##### 标题

内部桥

##### 适用语言/范围

c

##### 错误码/代码

```c
/* Runtime supplies the unit-setup permission; source auth runs first. */
return ws_loader_mock_import(L, loader, luaL_checkstring(L,1), 2, setup_allowed);
```

### 实现状态

internal

### 实现来源

src/loader/loader.h

### 适用语言/范围

C

### 源码溯源

- `src/loader/loader.h`；SHA-256 `2e8666bee6031f726cdba41c381fc853703f594f861e2a6abf632dfd038507aa`；[实现归属](http://127.0.0.1:8770/p/ws/?node=loader_provenance)。


---

## ws_loader_fingerprint

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-loader-fingerprint`。

### 名称

ws_loader_fingerprint

### 完整签名

uint64_t ws_loader_fingerprint(const WsLoader *loader)

### 分类

Loader

### 用途

计算当前不可变源码捕获的确定性指纹。

### 行为与约束

- FNV-1a覆盖规范路径、相对路径、声明/归属、源码长度和内容，不包含loader地址或当前VM定义。用于同root收集/执行一致性；不是抗碰撞安全摘要。

### 参数

#### loader

##### 名称

loader

##### 类型

const WsLoader *

##### 必填

true

##### 行为与约束

已捕获loader，NULL返回初始hash常量。

### 返回值

#### fingerprint

##### 名称

fingerprint

##### 类型

uint64_t

##### 行为与约束

同一捕获在不同loader/definition中一致；磁盘改变不改变已有loader的值。

### 失败方式



### 限制与注意

- 不能把该hash作为不可信源码的签名或来源认证。

### 具体示例

#### 记录源码捕获

##### 标题

记录源码捕获

##### 适用语言/范围

c

##### 错误码/代码

```c
uint64_t expected = ws_loader_fingerprint(loader);
```

### 实现状态

internal

### 实现来源

src/loader/loader.h

### 适用语言/范围

C

### 源码溯源

- `src/loader/loader.h`；SHA-256 `2e8666bee6031f726cdba41c381fc853703f594f861e2a6abf632dfd038507aa`；[实现归属](http://127.0.0.1:8770/p/ws/?node=loader_provenance)。


---

## ws_loader_source_owner

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-loader-source-owner`。

### 名称

ws_loader_source_owner

### 完整签名

const char *ws_loader_source_owner(const WsLoader *loader, const char *relative_path)

### 分类

Loader

### 用途

查询捕获源码的私有owner，用于测试计划校验。

### 行为与约束

- 只读已捕获元数据，不重读文件、不执行Lua。public、package声明、缺失或无归属路径返回NULL；不据此放宽loader正常caller鉴权。

### 参数

#### loader

##### 名称

loader

##### 类型

const WsLoader *

##### 必填

true

##### 行为与约束

存活loader，借用。

#### relative_path

##### 名称

relative_path

##### 类型

const char *

##### 必填

true

##### 行为与约束

source_root相对源码文件路径。

### 返回值

#### owner

##### 名称

owner

##### 类型

const char * | NULL

##### 行为与约束

借用字符串，loader销毁后失效；不得释放或修改。

### 失败方式

#### NULL result

##### 错误码/代码

NULL result

##### 行为与约束

不是有效私有业务源码。

### 限制与注意

- owner不含多例编号；实例名与定义owner分开。
- 元数据查询允许 *.test.lua 和旧 *_test.lua，不表示生产可执行该文件；测试计划据此选择 owner 后，实际由单独编译的测试加载器执行。

### 具体示例

#### 规划测试身份

##### 标题

规划测试身份

##### 适用语言/范围

c

##### 错误码/代码

```c
const char *owner = ws_loader_source_owner(loader, "app/tests.lua");
```

### 实现状态

internal

### 实现来源

src/loader/loader.h

### 适用语言/范围

C

### 源码溯源

- `src/loader/loader.h`；SHA-256 `2e8666bee6031f726cdba41c381fc853703f594f861e2a6abf632dfd038507aa`；[实现归属](http://127.0.0.1:8770/p/ws/?node=loader_provenance)。


