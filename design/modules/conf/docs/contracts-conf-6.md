# 配置解析与全局分段缓存：共享发布与重载

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ConfigFile:reload` — 重读文件并原子提交本地对象、全局section缓存和已绑定shared版本。（implemented）
- `ConfigFile:publish` — 将已接受配置原子发布为一个 shared 数据集。（implemented）

---

## ConfigFile:reload

实现状态：**implemented**；契约来源：`docs/api/data/conf.json`，条目 `conf-file-reload`。

### 名称

ConfigFile:reload

### 完整签名

file:reload([force]) -> changed, version | nil, error

### 分类

共享发布与重载

### 用途

重读文件并原子提交本地对象、全局section缓存和已绑定shared版本。

### 行为与约束

- 先核对本句柄全局来源世代，落后则CONF_SOURCE_STALE，即使磁盘字节相同。未过期且force=false、文件字节未变时返回false及原shared版本；不parse、展开、发布，不提升全局来源优先级或版本。
- 文件变化或force=true时重新解析/冻结变量、转换、required/validate，准备全局来源整代和本地对象补丁，再对已有shared绑定执行CAS。所有可失败检查成功后才统一提交缓存、File和业务对象；未绑定shared时也必须提交全局段。
- 读盘、语法/校验、全局来源版本、缓存额度、shared CAS或对象绑定失败均保留原File/obj/cache/shared，不产生部分接受；错误经nil,error返回。
- conf.load句柄每次从首次加载前保存的默认值构造候选；删除文件配置项会恢复初始默认值。原有根与可复用嵌套table保持身份，数组按整组结果更新。普通配置解析、校验、CAS和提交前准备失败保留全部旧状态；外部预算中断发生在完整提交之后时不回滚已提交结果。
- 同一来源被其它File句柄成功接受新一代后，旧句柄reload返回CONF_SOURCE_STALE，不能用旧规则/默认值反向覆盖较新的全局来源；force不绕过世代校验。重新open/load获得当前来源身份后再管理。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

lualib/ws/conf.lua

### 参数

#### force

##### 名称

force

##### 类型

boolean

##### 必填

false

##### 行为与约束

true 时即使字节相同也重新解析并发布，可用于刷新环境变量或校验逻辑；成功会产生新版本。

##### 默认值

false

### 返回值

#### changed

##### 名称

changed

##### 类型

boolean | nil

##### 行为与约束

true 为新内容/强制重载已提交；false 为字节未变；nil 为失败。

#### version / error

##### 名称

version / error

##### 类型

integer | nil | string

##### 行为与约束

成功第二返回值为已绑定数据集版本，未绑定为 nil；失败第二返回值为错误字符串。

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

#### CONF_PARSE

##### 错误码/代码

CONF_PARSE

##### 行为与约束

key=value、点路径、值转换或目标结构存在错误。返回 nil,error，不返回半成品。

#### CONF_VARIABLE

##### 错误码/代码

CONF_VARIABLE

##### 行为与约束

${name} 引用未定义变量。

#### CONF_LIMIT

##### 错误码/代码

CONF_LIMIT

##### 行为与约束

文本、展开量、数据节点或递归深度超过限制。

#### CONF_VALIDATE

##### 错误码/代码

CONF_VALIDATE

##### 行为与约束

validate 返回 false 或校验函数抛错/尝试 yield。

#### CONF_CLOSED

##### 错误码/代码

CONF_CLOSED

##### 行为与约束

文件句柄已经关闭，不能继续读取、发布或重载。

#### CONF_IO / CONF_SOURCE_CHANGED

##### 错误码/代码

CONF_IO / CONF_SOURCE_CHANGED

##### 行为与约束

文件读取失败或捕获不一致，保留上一份成功数据。

#### CONF_BUSY

##### 错误码/代码

CONF_BUSY

##### 行为与约束

验证回调等路径可重入调用变更操作。

#### shared 发布错误

##### 错误码/代码

shared 发布错误

##### 行为与约束

CAS、世代、纯数据或原生预算校验失败，旧 shared 数据不变。

#### CONF_SECTION

##### 错误码/代码

CONF_SECTION

##### 行为与约束

非法/歧义的分段结构；正常未绑定命名段在Runtime业务文件路径接受并保留，不因此报未登记。无registry兼容工厂仍沿旧未登记段规则。

#### CONF_REQUIRED

##### 错误码/代码

CONF_REQUIRED

##### 行为与约束

required 点路径缺失，包括 validate 修改后缺失；返回 nil,error。

#### CONF_YAML

##### 错误码/代码

CONF_YAML

##### 行为与约束

YAML 语法或配置结构错误，保留旧值。

#### CONF_BINDING

##### 错误码/代码

CONF_BINDING

##### 行为与约束

conf.load 的目标表结构或分段绑定出现冲突；拒绝重载并保留对象与共享数据旧值。

#### Lua 内存错误

##### 错误码/代码

Lua 内存错误

##### 行为与约束

受保护操作内通常返回nil,error，保护边界外仍可能抛错；事务不留下绑定对象、已接受快照与shared版本的部分提交。完整提交后发生的外层错误不撤销已提交结果。

#### CONF_SOURCE_STALE

##### 错误码/代码

CONF_SOURCE_STALE

##### 行为与约束

该File记录的全局来源世代已被其它句柄更新，拒绝reload并保留obj/File/global cache/shared旧值；force不能绕过。

#### CONF_MEMORY / CONF_LIMIT / CONF_VERSION_EXHAUSTED

##### 错误码/代码

CONF_MEMORY / CONF_LIMIT / CONF_VERSION_EXHAUSTED

##### 行为与约束

全局缓存分配、固定来源/段数/control/wire预算或提交版本耗尽，当前接受失败；对象、File、缓存及已有shared保持旧值。

### 限制与注意

- 不 yield；配置数据更新不属于业务 Lua 源码热更新，不替换 module VM、函数或 require 缓存。
- 字节未变的非强制reload不刷新冻结环境/变量或全局优先级；force=true成功才重新提交。仍不能绕过同源旧handle的stale检查。
- 有界可信提交/回滚才暂停GC与Lua hooks，退出恢复精确hook倒计数；读取、解析及用户校验不暂停。外部admin/script预算hook恢复后可能在整笔事务已完成后报错，不能依据外层脚本或pcall失败断言reload没有副作用。

### 具体示例

#### Lua兼容片段：手动重新加载并处理失败

##### 标题

Lua兼容片段：手动重新加载并处理失败

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- cfg 已打开并 publish 到 app_config
local changed, version_or_error = cfg:reload()
if changed == nil then
    -- 旧配置仍然有效，记录错误后可稍后重试。
    print("reload failed", version_or_error)
elseif changed then
    print("new shared version", version_or_error)
end
```

### 源码溯源

- `lualib/ws/conf.lua`；SHA-256 `bf8d1f52c2a557f6d75d58a170f31179e219c77b1b6176a57d3b52010b9c4755`；[实现归属](http://127.0.0.1:8770/p/ws/?node=conf)。


---

## ConfigFile:publish

实现状态：**implemented**；契约来源：`docs/api/data/conf.json`，条目 `conf-file-publish`。

### 名称

ConfigFile:publish

### 完整签名

file:publish(data_name) -> version | nil, error

### 分类

共享发布与重载

### 用途

将已接受配置原子发布为一个 shared 数据集。

### 行为与约束

- 数据集必须预先登记在 runtime.lua 的 shared 中，publisher 必须是当前实际 module 实例名。配置模块取得当前实例的 WriterHandle，按 shared CAS 规则发布纯数据树。
- 一个文件对象绑定一个数据集。首次发布取得现有版本，后续发布/重载使用该对象最后成功发布的版本作为 expected，防止覆盖同一实例中其他写句柄的更新。
- 发布成功后其他 VM 的 SharedHandle 下一次 get 可读到新版本；已有 SharedSnapshot/SharedView 保持原版本。发布失败不改变本地已接受数据，也不替换 shared 当前版本。
- conf.load 句柄发布其完整已接受配置：根对象字段直接位于根，命名分段以调用时传入的 section 名为键。直接修改业务 obj 不会自动改变发布内容。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

lualib/ws/conf.lua

### 参数

#### data_name

##### 名称

data_name

##### 类型

string

##### 必填

true

##### 行为与约束

shared 启动配置中的数据集名称，不是 module 路由名。

### 返回值

#### version

##### 名称

version

##### 类型

integer | nil

##### 行为与约束

成功提交的新 DataVersion。

#### error

##### 名称

error

##### 类型

string | nil

##### 行为与约束

失败诊断；常见为 publisher、CAS 或 shared 容量错误。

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

#### CONF_BOUND

##### 错误码/代码

CONF_BOUND

##### 行为与约束

同一文件对象已经绑定其他数据集。

#### CONF_BUSY

##### 错误码/代码

CONF_BUSY

##### 行为与约束

对象正执行另一项变更，拒绝可重入发布。

#### shared 发布错误

##### 错误码/代码

shared 发布错误

##### 行为与约束

NO_SHARED_DATA、NOT_DATA_PUBLISHER、STALE_WRITER、DATA_VERSION_CONFLICT、SHARED_BUDGET_EXCEEDED 等由共享数据层返回。

### 限制与注意

- 同步完成，不 yield；成功表示 shared 原子提交已完成。发布者 VM 中的解析数据仍是本地副本，跨 VM 读取共享的是原生不可变树。
- shared 预算包括当前版本、构建候选和仍被读者持有的历史版本；容量不足时保留旧配置。
- 同一发布者另一个 WriterHandle 已更新数据时，本对象的旧 expected 会持续冲突；应先协调写入归属，再显式重新 open/publish 建立新基线，不会自动以最新版本覆盖他人更新。
- 全局section缓存已在load/open/已提交reload时接受；publish只控制显式shared数据集，不把全局缓存改成shared绑定，也不改变全局段优先级。

### 具体示例

#### Lua兼容片段：具名发布者和其他 VM 直接读取

##### 标题

Lua兼容片段：具名发布者和其他 VM 直接读取

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- runtime.lua:
-- shared={app_config={publisher="config",max_bytes=16777216}}
local conf = require "ws.conf"
return {init=function()
    local cfg, err = conf.open("app.conf", {types={["server.port"]="integer"}})
    assert(cfg, err)
    local version, publish_err = cfg:publish("app_config")
    assert(version, publish_err)
end}
-- 另一个 module 的任务中：
-- local shared=require "ws.shared"
-- local live=shared.open("app_config")
-- local port, version=live:get("server","port")
```

### 源码溯源

- `lualib/ws/conf.lua`；SHA-256 `bf8d1f52c2a557f6d75d58a170f31179e219c77b1b6176a57d3b52010b9c4755`；[实现归属](http://127.0.0.1:8770/p/ws/?node=conf)。


