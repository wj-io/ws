# 配置解析与全局分段缓存：全局分段缓存

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `conf.load_section` — 按调用方当前默认对象读取全局已接受分段，并原地overlay。（implemented）
- `GlobalConfigSections` — 以每来源整代和最近成功整段覆盖管理进程配置缓存。（implemented）

---

## conf.load_section

实现状态：**implemented**；契约来源：`docs/api/data/conf.json`，条目 `conf-load-section`。

### 名称

conf.load_section

### 完整签名

conf.load_section(name, obj) -> true, nil, version | false, error

### 分类

全局分段缓存

### 用途

按调用方当前默认对象读取全局已接受分段，并原地overlay。

### 实现状态

implemented

### 适用语言/范围

WS / Lua兼容

### 实现来源

lualib/ws/conf.lua

### 行为与约束

- 读取当前Runtime全局缓存中胜出的整段，不访问文件系统、不经MQ、不yield，也不读取源module的Lua对象。目标必须为当前VM的普通映射table，使用该次调用时已有字段作为默认值；只覆盖文件出现的字段，嵌套映射递归覆盖，数组整体替换。
- 先完整构造/转换候选及对象补丁，全部成功才原地提交；已识别缺段、转换或候选准备失败保持obj。INI按当前默认类型推断转换；YAML仍保留其标签/引号/null语义，null可清除映射字段，非空数组不作分段根。新的未知叶子沿用conf.load的自动转换规则。
- 这是一次snapshot读取，不是live对象绑定：成功后其它文件或reload更新缓存不会自动修改obj，再调用才读取新段；再次调用仍以obj当前内容为默认，不恢复最初默认值。
- 胜出文件整段优先，未出现字段只取当前obj默认值，不从其它文件同段补齐。变量是接受文件时冻结结果，读取时不重新查ENV或宿主环境；ENV只用于展开，不能作为缓存段读取。
- 所有module都能读取全局接受的业务段，包括token等字段；不得将该接口描述为按module秘密隔离。跨VM只复制defaults/结果的有限纯数据，返回表属于当前VM，不共享原始业务对象指针。

### 参数

#### name

##### 名称

name

##### 类型

string

##### 必填

true

##### 行为与约束

非空、无NUL且无首尾空白，最长4194304字节，匹配不区分大小写；不是文件/module名或点路径。ENV不提供读取，返回CONF_SECTION_NOT_FOUND。

#### obj

##### 名称

obj

##### 类型

plain table

##### 必填

true

##### 行为与约束

调用时的默认值和接收对象；无metatable、无环/重复子表引用，分段根为映射。规则同conf.load对象，成功原地更新，失败不改。

### 返回值

#### ok

##### 名称

ok

##### 类型

boolean

##### 行为与约束

true为本次snapshot候选已原地提交；已识别缺段/转换/配置预算失败返回false,error且obj未改。外部脚本预算中断可能晚于完整提交，参见事务限制。

#### error

##### 名称

error

##### 类型

string|nil

##### 行为与约束

成功nil；失败带CONF_*等稳定前缀的诊断。生命周期禁止或保护外内存错误仍可能抛错。

#### version

##### 名称

version

##### 类型

integer|nil

##### 行为与约束

成功读取时整个Runtime registry的global_version提交序号；其它无关来源成功更新也可能使它变化。不是胜出来源自己的source_version、File.shared版本或DataVersion，不建立live绑定。

### 失败方式

#### CONF_SECTION_NOT_FOUND

##### 错误码/代码

CONF_SECTION_NOT_FOUND

##### 行为与约束

没有可读取的已接受段（包括ENV不提供读取），返回false,error并保持obj。

#### CONF_ARGUMENT / CONF_BINDING

##### 错误码/代码

CONF_ARGUMENT / CONF_BINDING

##### 行为与约束

名称、plain映射目标或对象树结构不合法，失败不部分覆盖。

#### CONF_PARSE / CONF_YAML / CONF_LIMIT / codec错误

##### 错误码/代码

CONF_PARSE / CONF_YAML / CONF_LIMIT / codec错误

##### 行为与约束

按接收者默认类型转换、YAML结构或资源限制不满足，失败保持原obj。

#### PREPARE_EFFECT_FORBIDDEN

##### 错误码/代码

PREPARE_EFFECT_FORBIDDEN

##### 行为与约束

加载/prepare或VM关闭等生命周期阶段不允许配置访问，直接抛错；在init/消息任务中调用。

#### CONF_MEMORY / CONF_BUSY / CONF_CONTROL

##### 错误码/代码

CONF_MEMORY / CONF_BUSY / CONF_CONTROL

##### 行为与约束

分配、registry重入或控制求值边界错误，返回false,error并保持对象；控制指令/时限超额通常为CONF_LIMIT。

### 限制与注意

- 不返回或保留ConfigFile，不自动开始watch，也不自动publish shared。
- 缺段时可由调用方明确选择沿用默认值；其它错误不可静默当成无配置，例如Telnet启动必须因非法值失败。
- defaults/result经16MiB有界codec复制，另受100000节点/48层与原配置32层等限制。control求值最多20000000指令/1000ms；这些配置转换/控制预算失败保持obj。
- 仅有界可信提交/回滚暂停GC和Lua hooks，结束恢复精确hook倒计数。外部admin/script预算hook可在对象已整笔提交后报错；外层脚本报错或pcall失败不能推断obj未更新。

### 具体示例

#### WS业务启动任务：以本VM默认值读取全局段

##### 标题

WS业务启动任务：以本VM默认值读取全局段

##### 适用语言/范围

ws

##### 错误码/代码

```ws
local conf=require("ws.conf")
local options: {string:any} = {host="127.0.0.1",port=2323,max_clients=4}
return {init=function()
 local ok,err,version=conf.load_section("telnet_debug",options)
 assert(ok,err) -- 段须先被某次load/open或启动预载接受
 print(options.host,options.port,version)
end}
```

### 源码溯源

- `lualib/ws/conf.lua`；SHA-256 `bf8d1f52c2a557f6d75d58a170f31179e219c77b1b6176a57d3b52010b9c4755`；[实现归属](http://127.0.0.1:8770/p/ws/?node=conf)。


---

## GlobalConfigSections

实现状态：**implemented**；契约来源：`docs/api/data/conf.json`，条目 `conf-section-cache`。

### 名称

GlobalConfigSections

### 完整签名

成功conf.load/open/File:reload → Runtime全局分段；conf.load_section(name,obj) → 本VM快照

### 分类

全局分段缓存

### 用途

以每来源整代和最近成功整段覆盖管理进程配置缓存。

### 实现状态

implemented

### 适用语言/范围

WS / Lua兼容

### 实现来源

lualib/ws/conf.lua

### 行为与约束

- WS Runtime为所属module提供统一section registry。成功业务load/open和已提交reload发布文件各段，conf.parse仍纯解析。来源缓存由Runtime独立持有，发布者File关闭/GC、module stop/restart后保留；不跨Runtime/进程，不做持久化。
- 同名分段由最近成功接受该段的文件整段优先，不跨文件逐字段合并。文件B的段若只有port，不能从较早文件A补token；缺失字段由接受者自己的obj默认值决定。相同来源更新整代替换，删除的段撤销该来源贡献并回退到其它文件最近保留段。
- 缓存保留INI原值和YAML标签/引号/null等schema-neutral信息，变量在成功接受文件时冻结。load_section按读取者调用时obj默认值重新转换/overlay，不受发布者obj/defaults/types的类型选择影响；ENV只做变量展开，不能直接读取为段。
- registry与每来源有额度控制的独立稳定Lua状态持有原数据，不将全文件复制到所有业务VM，也不跨VM共享业务Lua table指针。调用者defaults和结果通过codec复制，load_section只把本次结果作为调用VM普通table更新；它不建立live绑定。
- 普通文件发布是明确的ambient配置写作用域，所有module均可读取包括token在内的已接受段。它不沿用shared.publisher授权、不提供字段秘密隔离，也不借此访问别的VM私有对象。
- 同源旧File重载若落后于新句柄接受的来源世代，返回CONF_SOURCE_STALE，全部事务保旧。来源与缓存发布失败不能先提交shared CAS或部分修改obj；全局版本与shared DataVersion分别解释。
- 来源身份采用真实父目录加末级文件名规范化，不按inode或文件字节去重；同一路径原子替换仍替换该来源整代。不同末级别名路径可以形成不同来源，计入最多128个保留来源。文件物理删除导致reload失败并保旧；只有成功接受的新代删除某段才撤销其贡献。
- 字节未变的reload(false)先检查同源世代，未过期时返回false且不重新发布、不提升优先级/版本，也不刷新冻结变量。force=true或文件变化成功提交才增加源/全局版本并参与最近整段优先；过期句柄即使字节相同仍CONF_SOURCE_STALE。

### 参数



### 返回值

#### cache lifetime

##### 名称

cache lifetime

##### 类型

Runtime所有

##### 行为与约束

不因句柄或发布VM生命周期撤销；Runtime销毁后全部释放。读者普通table不会随缓存更新而自动变化。

### 失败方式

#### CONF_SOURCE_STALE

##### 错误码/代码

CONF_SOURCE_STALE

##### 行为与约束

旧File不能覆盖同源新接受代，reload失败且所有旧值保持。

#### CONF_LIMIT / codec错误

##### 错误码/代码

CONF_LIMIT / codec错误

##### 行为与约束

缓存/每来源/跨VM数据超过实现预算，接受失败；不静默丢段或部分更新。

#### CONF_MEMORY / CONF_LIMIT

##### 错误码/代码

CONF_MEMORY / CONF_LIMIT

##### 行为与约束

分配失败、来源/段数、controlVM/native索引或总缓存/临时wire/控制执行预算超限，当前接受/读取失败，保留已有状态。

#### CONF_VERSION_EXHAUSTED

##### 错误码/代码

CONF_VERSION_EXHAUSTED

##### 行为与约束

来源或全局提交版本达到Lua整数上限，拒绝新提交，不回绕。

#### CONF_BUSY

##### 错误码/代码

CONF_BUSY

##### 行为与约束

全局registry正处于不可重入控制操作，拒绝本次重入。

### 限制与注意

- “最近”按成功提交顺序，不按文件mtime、段内单字段时间或VM创建顺序；单文件内重复段/键仍遵守原格式规则。
- load_section再次调用以obj当前内容为默认，不记住第一次读取前的默认值；希望删除项恢复固定默认值时，调用方应先建立新的默认对象再读取。
- 固定预算：最多128来源、每来源1024段；每来源controlVM及native索引合计64MiB，全部已接受与准备候选合计256MiB；defaults/result传输wire最多16MiB，codec另限100000节点/48层；每独立control操作最多20000000指令或1000ms。普通配置输入仍最多4MiB、100000节点/32层，不能用缓存预算绕过。
- 原子提交及必要回滚仅在有界、可信的内部提交区间暂停GC和Lua hooks；读取、解析、类型转换、用户validate及候选准备不在该区间。退出时恢复原GC状态及精确hook倒计数，不能通过反复配置提交重置指令预算。
- 普通解析、转换、校验、CAS或提交前准备失败保留旧状态；但外部admin/script预算hook可能在整笔事务已完成、hooks恢复后才报错。外层脚本报错或pcall失败不能据此推断配置没有副作用，应核对当前对象、File状态和缓存版本。

### 具体示例

#### 两文件同段整段优先（规则示意）

##### 标题

两文件同段整段优先（规则示意）

##### 适用语言/范围

text

##### 错误码/代码

```text
A.ini先成功接受：
[TELNET_DEBUG]
port=2324
token=older-token

B.ini后成功接受：
[TELNET_DEBUG]
port=2325

新默认对象读取时选择整个B段，不从A补token。
B下一代删除该段 → 回退A仍保留的整个段。
close句柄不撤销；no-op reload不改变优先级。
```

### 源码溯源

- `lualib/ws/conf.lua`；SHA-256 `bf8d1f52c2a557f6d75d58a170f31179e219c77b1b6176a57d3b52010b9c4755`；[实现归属](http://127.0.0.1:8770/p/ws/?node=conf)。


