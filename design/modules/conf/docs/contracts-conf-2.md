# 配置解析与全局分段缓存：本地配置读取

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ConfigFile:values` — 取得完整本地配置的独立副本。（implemented）
- `ConfigFile:get` — 读取最后一次成功接受的本地配置值。（implemented）

---

## ConfigFile:values

实现状态：**implemented**；契约来源：`docs/api/data/conf.json`，条目 `conf-file-values`。

### 名称

ConfigFile:values

### 完整签名

file:values() -> table | nil, error

### 分类

本地配置读取

### 用途

取得完整本地配置的独立副本。

### 行为与约束

- 复制最后一次成功接受的完整数据，不读取文件。适合发布者进行检查或导出；修改返回值不会改变文件对象，也不会写入 shared。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

lualib/ws/conf.lua

### 参数



### 返回值

#### values

##### 名称

values

##### 类型

plain table

##### 行为与约束

调用 VM 拥有的深复制结果。

#### error

##### 名称

error

##### 类型

string | nil

##### 行为与约束

关闭时返回 nil,CONF_CLOSED。

### 失败方式

#### PREPARE_EFFECT_FORBIDDEN

##### 错误码/代码

PREPARE_EFFECT_FORBIDDEN

##### 行为与约束

源码加载/prepare、VM 关闭或运行器正在退出时，生命周期 guard 禁止配置访问；require 本身可放在文件顶部。请在 init、dispatch 或其他运行任务中使用。close 作为本地清理不执行该检查。

#### CONF_ARGUMENT

##### 错误码/代码

CONF_ARGUMENT

##### 行为与约束

参数、选项、类型名或对象身份无效时抛 Lua 错误。其他已识别的加载/解析/发布失败采用 nil,error 返回。

#### CONF_CLOSED

##### 错误码/代码

CONF_CLOSED

##### 行为与约束

文件句柄已经关闭，不能继续读取、发布或重载。

### 限制与注意

- 不 yield；复制成本与结果大小相关，受配置数据节点/深度限制。面向其他 module 的高频查询请用 shared.open。
- conf.load 绑定多个对象时，返回根对象字段与以调用时 section 原名为键的分段数据；直接修改绑定对象不会更改此已接受快照。

### 具体示例

#### Lua兼容片段：检查本地快照

##### 标题

Lua兼容片段：检查本地快照

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- cfg 已打开
local copy = cfg:values()
copy.debug = "only this copy"
assert(cfg:get("debug") ~= "only this copy")
```

### 源码溯源

- `lualib/ws/conf.lua`；SHA-256 `bf8d1f52c2a557f6d75d58a170f31179e219c77b1b6176a57d3b52010b9c4755`；[实现归属](http://127.0.0.1:8770/p/ws/?node=conf)。


---

## ConfigFile:get

实现状态：**implemented**；契约来源：`docs/api/data/conf.json`，条目 `conf-file-get`。

### 名称

ConfigFile:get

### 完整签名

file:get(path1, ...) -> value | nil, error

### 分类

本地配置读取

### 用途

读取最后一次成功接受的本地配置值。

### 行为与约束

- 依次按路径段读取当前本地数据，路径缺失得到 nil；table 结果做有界深复制，不返回可更改内部已接受数据的引用。
- 这里只读本文件对象的本地快照，不重新读盘，也不自动从 shared 获取其他发布者的更新。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

lualib/ws/conf.lua

### 参数

#### path1, ...

##### 名称

path1, ...

##### 类型

string | positive integer...

##### 必填

false

##### 行为与约束

逐层键；字符串用于配置键，整数用于数组索引。使用 file:get("server","port")，不把单个含点字符串自动拆分。

##### 默认值

无路径时返回根值的副本

### 返回值

#### value

##### 名称

value

##### 类型

plain data

##### 行为与约束

标量原值，table 为独立副本；缺失为 nil。

#### error

##### 名称

error

##### 类型

string | nil

##### 行为与约束

关闭时第二返回值为 CONF_CLOSED；路径缺失正常返回 nil，不附错误。

### 失败方式

#### PREPARE_EFFECT_FORBIDDEN

##### 错误码/代码

PREPARE_EFFECT_FORBIDDEN

##### 行为与约束

源码加载/prepare、VM 关闭或运行器正在退出时，生命周期 guard 禁止配置访问；require 本身可放在文件顶部。请在 init、dispatch 或其他运行任务中使用。close 作为本地清理不执行该检查。

#### CONF_ARGUMENT

##### 错误码/代码

CONF_ARGUMENT

##### 行为与约束

参数、选项、类型名或对象身份无效时抛 Lua 错误。其他已识别的加载/解析/发布失败采用 nil,error 返回。

#### CONF_CLOSED

##### 错误码/代码

CONF_CLOSED

##### 行为与约束

文件句柄已经关闭，不能继续读取、发布或重载。

### 限制与注意

- 不 yield、不经过 MQ；复制仅发生在拥有 ConfigFile 的 VM。其他 VM 应使用 shared 只读句柄以避免整树复制。
- conf.load 的绑定对象可直接通过 obj.a.b.c 读取；get 主要用于独立句柄快照或临时副本，不是绑定对象的必经访问入口。

### 具体示例

#### Lua兼容片段：安全读取数组与子树

##### 标题

Lua兼容片段：安全读取数组与子树

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- cfg 是在 init 中成功打开的 ConfigFile
local port = cfg:get("server", "port")
local database = cfg:get("database")
if database then database.host = "local-only" end
-- 不会修改 cfg 内部配置或 shared 已发布版本。
```

### 源码溯源

- `lualib/ws/conf.lua`；SHA-256 `bf8d1f52c2a557f6d75d58a170f31179e219c77b1b6176a57d3b52010b9c4755`；[实现归属](http://127.0.0.1:8770/p/ws/?node=conf)。


