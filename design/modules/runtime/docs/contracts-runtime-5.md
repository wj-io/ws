# 进程入口与启动配置：源码加载

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `package.wd` — 给目录及继承该声明的子目录指定代码归属。（implemented）
- `require` — Lua 原生 require，附带提供框架 API 与捕获代码的 WS 回退搜索器。（implemented）

---

## package.wd

实现状态：**implemented**；契约来源：`docs/api/data/runtime.json`，条目 `loader-package`。

### 名称

package.wd

### 完整签名

return { module = "name" } | return { public = true }

### 分类

源码加载

### 用途

给目录及继承该声明的子目录指定代码归属。

### 行为与约束

- 从真实目标目录向 source_root 查找最近的 package.wd；子目录自己的声明完整覆盖父声明。没有声明不自动公开。module 字段是定义名，不是 room#17 这样的实例名。
- 声明是受限 Lua 字面量格式，框架不执行其中的任意 Lua 代码；元数据本身不能作为普通业务脚本 require。源码软链接按真实文件归属判断，不能用别名目录扩大访问。
- 保留名称package.wd不是一般.wd类型声明；不能值导入、类型导入或执行。旧package.lua必须迁移，同目录不能保留两份元数据。Lua兼容源码目录也统一使用package.wd。

### 实现状态

implemented

### 适用语言/范围

Lua

### 参数

#### module

##### 名称

module

##### 类型

string

##### 必填

false

##### 行为与约束

私有归属定义名；必须与 public=true 恰好选择一个。同定义的多个实例可加载，但对象状态分别独立；运行时定义名遵循 ASCII 命名规则。

#### public

##### 名称

public

##### 类型

true

##### 必填

false

##### 行为与约束

必须与 module 恰好选择一个；该声明实际覆盖范围内的脚本均可被其他 module 装载，不会把 Lua 表自动变成共享数据。

### 返回值

#### declaration

##### 名称

declaration

##### 类型

受限字面量 table

##### 行为与约束

归属元数据，不是普通可执行 Lua 模块的返回值。

### 失败方式

#### INVALID_PACKAGE_DECLARATION

##### 错误码/代码

INVALID_PACKAGE_DECLARATION

##### 行为与约束

module/public 同时存在、两者都无、字段/语法不支持或 public 不为 true 等。

#### UNCLASSIFIED_SOURCE

##### 错误码/代码

UNCLASSIFIED_SOURCE

##### 行为与约束

目标没有有效归属声明。

#### PACKAGE_METADATA_RENAMED

##### 错误码/代码

PACKAGE_METADATA_RENAMED

##### 行为与约束

仍存在旧package.lua；请迁移为package.wd，不能当作普通脚本执行。

### 限制与注意

- 首轮字段名仅支持 module/public 标识符；可使用普通单/双引号字符串、行注释、逗号或分号分隔及末尾分隔符。module 名称不能含空白、#、/、反斜杠或转义；字符串转义、长注释、require、函数和任意执行语句不支持。目录声明变化不会即时改变已运行实例的捕获内容。
- 首轮实例创建会扫描并校验整个 source_root 内的声明；其他目录的无效 package.wd 也可能导致本次源码捕获失败。

### 具体示例

#### 受限元数据：私有目录声明：modules/order/package.wd

##### 标题

受限元数据：私有目录声明：modules/order/package.wd

##### 适用语言/范围

text

##### 错误码/代码

```text
return { module = "order" }
```

#### 受限元数据：公共目录声明：modules/shared/package.wd

##### 标题

受限元数据：公共目录声明：modules/shared/package.wd

##### 适用语言/范围

text

##### 错误码/代码

```text
return { public = true }
```

### 实现来源

src/loader/loader.c

### 源码溯源

- `src/loader/loader.c`；SHA-256 `ed86559a6722af6d7b8fe727ad393da3473fe3ae3027daeca8a5a831a051f360`；[实现归属](http://127.0.0.1:8770/p/ws/?node=loader_provenance)。


---

## require

实现状态：**implemented**；契约来源：`docs/api/data/runtime.json`，条目 `loader-require`。

### 名称

require

### 完整签名

require(import_name) → export[, loader_data]

### 分类

源码加载

### 用途

Lua 原生 require，附带提供框架 API 与捕获代码的 WS 回退搜索器。

### 行为与约束

- 保留 Lua 原生 require：先查询本 VM 的 package.loaded，再遍历可修改的 package.searchers；原生 preload、Lua 文件与 C 动态库搜索优先。全部原生搜索未命中后，由追加的 WS searcher 提供框架原生 API、登记类库和捕获源码。下列路径、归属及测试隔离检查只适用于 WS 回退路径。原生加载不受框架限制，也不自动编译 WS、记录失败日志或生成 WS 来源身份。

### 实现状态

implemented

### 适用语言/范围

Lua

### 参数

#### import_name

##### 名称

import_name

##### 类型

string

##### 必填

true

##### 行为与约束

原生加载名遵循 Lua 及当前 package.searchers 的约定；WS 回退路径要求非空、不含 NUL 的点分隔导入名，候选来自归属目录和捕获根的 name.lua/name/init.lua，拒绝歧义及越界。

### 返回值

#### export

##### 名称

export

##### 类型

Lua value

##### 行为与约束

脚本的第一个返回值，或固定 runtime API table；脚本无返回值或返回 nil 时缓存 true。同一 VM 内相同源码使用缓存。普通公共代码在各 VM 分别装载，不能借此共享状态。

#### loader_data

##### 名称

loader_data

##### 类型

Lua value|nil

##### 行为与约束

Lua 原生 require 首次成功加载时可额外返回所选 searcher 的 loader data；WS searcher 为 :ws:。缓存命中通常只返回已缓存的 export。

### 失败方式

#### IMPORT_NOT_ALLOWED

##### 错误码/代码

IMPORT_NOT_ALLOWED

##### 行为与约束

目标是其他 module 的私有代码，或 public 代码试图借调用方身份装载私有代码。

#### INVALID_IMPORT_NAME

##### 错误码/代码

INVALID_IMPORT_NAME

##### 行为与约束

非法名称或 NUL。

#### SOURCE_MISSING

##### 错误码/代码

SOURCE_MISSING

##### 行为与约束

封存集合中找不到目标。

#### AMBIGUOUS_SOURCE_PATH

##### 错误码/代码

AMBIGUOUS_SOURCE_PATH

##### 行为与约束

多个候选源造成歧义，或当前解析无法唯一选定。

#### PACKAGE_METADATA_NOT_SCRIPT

##### 错误码/代码

PACKAGE_METADATA_NOT_SCRIPT

##### 行为与约束

目标是目录声明 package.wd，不能作为普通脚本 require。

#### UNCLASSIFIED_SOURCE

##### 错误码/代码

UNCLASSIFIED_SOURCE

##### 行为与约束

目标没有有效 module/public 归属声明。

#### CIRCULAR_REQUIRE

##### 错误码/代码

CIRCULAR_REQUIRE

##### 行为与约束

同一条加载链递归 require 尚未完成装载的脚本。

#### Lua 编译/执行错误

##### 错误码/代码

Lua 编译/执行错误

##### 行为与约束

目标文本源码存在语法错误或顶层执行抛错；不接受二进制 chunk。

#### TEST_SOURCE_FORBIDDEN

##### 错误码/代码

TEST_SOURCE_FORBIDDEN

##### 行为与约束

生产测试目标、普通调用者引用测试目标，或其请求/真实路径别名命中测试角色。

#### TEST_MODE_REQUIRED

##### 错误码/代码

TEST_MODE_REQUIRED

##### 行为与约束

WS 回退路径中的生产 ws.test 请求或普通测试调用者请求被拒绝；原生搜索/缓存不受此规则约束。

#### GEN_SOURCE_FORBIDDEN

##### 错误码/代码

GEN_SOURCE_FORBIDDEN

##### 行为与约束

服务/测试加载器试图执行生成工具，或工具之间互相导入。

### 限制与注意

- 具体 loader 错误也会包含路径、声明解析、循环装载或 Lua 编译错误；加载时只能执行当前支持的受控文本代码，不支持二进制 chunk。
- 业务 VM 开放 io/os/package/debug/load/loadfile/dofile/string.dump。require 使用原生 Lua 缓存与搜索器，原生搜索未命中才进入 WS 回退加载器；本功能的捕获、归属、文本及测试隔离规则只描述 WS 路径，原生 Lua 路径由调用方负责。原生操作不自动 yield，不保证框架预算、版本捕获或失败日志。
- 封存集合创建期还可能因 SOURCE_CHANGED、SOURCE_LIMIT、SOURCE_OUTSIDE_ROOT、SOURCE_PATH_CYCLE、SOURCE_PATH_TOO_LONG 或 INVALID_PACKAGE_DECLARATION 失败；这些发生在创建实例/源码快照时，不是在运行期重新读盘。
- ws.conf 的应用配置是单独的 YAML/INI 数据文件，load/open/reload 会在运行阶段读取当前磁盘内容；这不改变业务 Lua 源码从封存集合加载的规则。
- 测试文件仍可能被源码捕获读取，只有加载执行被禁止；源码根中存在它们不会单独导致捕获失败。此后缀规则不覆盖 tests.lua、test_foo.lua 等其他名称，也不分析普通 Lua 源码中的测试内容。

### 具体示例

#### Lua兼容片段：内部代码与公共代码

##### 标题

Lua兼容片段：内部代码与公共代码

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- 位于 order 归属目录的入口文件
local module = require "ws.module"
local rules = require "rules"          -- order/rules.lua
local money = require "shared.money"   -- public 目录
return {dispatch=function(command, value) return rules.apply(money.round(value)) end}
-- require "inventory.private" 会拒绝跨 module 私有引用
```

### 实现来源

src/loader/loader.c

### 源码溯源

- `src/loader/loader.c`；SHA-256 `ed86559a6722af6d7b8fe727ad393da3473fe3ae3027daeca8a5a831a051f360`；[实现归属](http://127.0.0.1:8770/p/ws/?node=loader_provenance)。


