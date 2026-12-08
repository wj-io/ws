# 配置解析与全局分段缓存：解析与加载

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `conf.parse` — 将配置文本解析成独立普通 Lua 数据 table。（implemented）
- `conf.open` — 读取并接受文件全局分段，建立可显式shared发布/重载的本VM句柄。（implemented）
- `conf.load` — 以对象当前值为默认配置，原地更新并接受文件全部分段到全局缓存。（implemented）

---

## conf.parse

实现状态：**implemented**；契约来源：`docs/api/data/conf.json`，条目 `conf-parse`。

### 名称

conf.parse

### 完整签名

conf.parse(text [, options]) -> data | nil, error

### 分类

解析与加载

### 用途

将配置文本解析成独立普通 Lua 数据 table。

### 行为与约束

- 同步解析传入字符串并构造独立候选；不读配置文件、不执行内容、不发布shared，也不写Runtime全局section缓存。保持原有显式分段注册规则。变量展开读取本次宿主环境快照，需要固定输入时显式提供vars/env。
- 所有阶段成功才返回完整结果；parse/type/required/validate 失败返回 nil,error。返回 table 由调用 VM 拥有，修改它不会影响其他 VM。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

lualib/ws/conf.lua

### 参数

#### text

##### 名称

text

##### 类型

string

##### 必填

true

##### 行为与约束

INI 或 YAML 配置文本，由 options.format 选择；不能含 NUL，长度不得超过 max_bytes。

#### options

##### 名称

options

##### 类型

table | nil

##### 必填

false

##### 行为与约束

解析规则。文件对象会复制其中的数据配置；只有 validate 回调作为本 VM 函数保留。未知选项拒绝。 选项及其中映射表须为无 metatable 的普通 table；读取不调用元方法。

##### 默认值

{}

#### options.format

##### 名称

options.format

##### 类型

"ini" | "yaml"

##### 必填

false

##### 默认值

parse: "ini"；open: 按扩展名

##### 行为与约束

显式指定解析格式。open 未指定时 .yaml/.yml（不区分大小写）选 YAML，其余名称选 INI；parse 无文件名，默认 INI。选项值必须是小写 ini 或 yaml。

#### options.section

##### 名称

options.section

##### 类型

string

##### 必填

false

##### 行为与约束

绑定到结果根 table 的分段名称，匹配不区分大小写；INI 对应 [CONF] 等分段，YAML 可使用同名根映射。

##### 默认值

CONF

#### options.sections

##### 名称

options.sections

##### 类型

table<string,string>

##### 必填

false

##### 行为与约束

额外分段到本地结果点路径的映射，例如{DATABASE="database"}。conf.parse只接受登记额外段；业务conf.open未绑定段改为保留到全局缓存而不混入本地结果。

##### 默认值

{}

#### options.types

##### 名称

options.types

##### 类型

table<string,string>

##### 必填

false

##### 行为与约束

输出完整点路径到转换类型的映射，例如 {["server.port"]="integer",names="string[]"}。支持 string、integer、number、boolean、duration_ms 以及其 []、[][] 数组形式。INI 未登记叶子保持字符串，YAML 未登记叶子采用 YAML 配置标量类型。

##### 默认值

{}

#### options.vars

##### 名称

options.vars

##### 类型

table<string,string>

##### 必填

false

##### 行为与约束

${name} 的最高优先级额外变量；值必须是字符串，空字符串是已定义值。

##### 默认值

{}

#### options.env

##### 名称

options.env

##### 类型

table<string,string>

##### 必填

false

##### 行为与约束

本次加载的环境覆盖表，覆盖宿主环境快照，不写进程环境。之后文件 [ENV] 仍可覆盖此层；vars 优先级最高。

##### 默认值

{}

#### options.defaults

##### 名称

options.defaults

##### 类型

plain table

##### 必填

false

##### 行为与约束

初始结果默认值，以 Lua 数据类型直接提供；文件字段和 CFG_* 可覆盖同一叶子值。数据必须无元表、无环，不含函数、thread、userdata 或非有限数字。

##### 默认值

{}

#### options.required

##### 名称

options.required

##### 类型

string[]

##### 必填

false

##### 行为与约束

必须存在的输出点路径；只检查 nil，false、0 和空字符串都算存在。types 未出现的字段不会自动变成必填。

##### 默认值

{}

#### options.validate

##### 名称

options.validate

##### 类型

function(candidate) -> accepted?, message?

##### 必填

false

##### 行为与约束

候选全部解析/覆盖/required 检查完成后调用。可修改候选以归一化数据；返回 false,message 或抛错拒绝本次结果，返回 true 或 nil 接受。通过不允许 yield 的原生调用执行，结束后再次复制和检查纯数据，回调保留的候选引用不能更改已接受值。

##### 默认值

无

#### options.max_bytes

##### 名称

options.max_bytes

##### 类型

integer

##### 必填

false

##### 行为与约束

文件或传入文本的输入字节预算，范围 1..4194304。不是 shared 的原生内存容量；发布还受数据集 max_bytes 约束。

##### 默认值

1048576（1 MiB）

### 返回值

#### data

##### 名称

data

##### 类型

plain table | nil

##### 行为与约束

成功为本 VM 独立结果。INI 未指定 types 的叶子为 string；YAML 按配置标量类型解析。

#### error

##### 名称

error

##### 类型

string | nil

##### 行为与约束

失败为带 CONF_* 前缀的诊断，成功无第二返回值。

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

#### CONF_SECTION

##### 错误码/代码

CONF_SECTION

##### 行为与约束

配置出现未登记的自定义分段，返回 nil,error。

#### CONF_REQUIRED

##### 错误码/代码

CONF_REQUIRED

##### 行为与约束

required 点路径缺失，包括 validate 修改后缺失；返回 nil,error。

#### CONF_YAML

##### 错误码/代码

CONF_YAML

##### 行为与约束

YAML 语法、多文档或底层解析错误，返回 nil,error；标签、根结构等配置语义错误为 CONF_PARSE。

### 限制与注意

- 不 yield；validate 中调用 module.sleep/call 等等待操作会拒绝。
- 验证回调可能产生的业务外部副作用不受配置回滚保护；应只验证或归一化候选。
- 选项中的 vars/env/types/sections 每个字符串映射最多 100000 项，键和值合计最多 4 MiB；required 最多 100000 个路径且总路径文本最多 4 MiB。超过这些选项预算抛 CONF_ARGUMENT。

### 具体示例

#### Lua兼容片段：解析文本并校验

##### 标题

Lua兼容片段：解析文本并校验

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local conf = require "ws.conf"
return {init=function()
    local data, err = conf.parse("[CONF]\nport=8080\nenabled=yes\n", {
        types={port="integer",enabled="boolean"}, required={"port"},
        validate=function(candidate)
            return candidate.port > 0 and candidate.port < 65536, "port out of range"
        end,
    })
    assert(data, err)
    assert(data.port == 8080 and data.enabled)
end}
```

#### Lua兼容片段：直接解析 YAML 文本

##### 标题

Lua兼容片段：直接解析 YAML 文本

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local conf = require "ws.conf"
return {init=function()
    local data, err = conf.parse("server:\n  port: 8080\n", {format="yaml"})
    assert(data, err)
    assert(data.server.port == 8080)
end}
```

### 源码溯源

- `lualib/ws/conf.lua`；SHA-256 `bf8d1f52c2a557f6d75d58a170f31179e219c77b1b6176a57d3b52010b9c4755`；[实现归属](http://127.0.0.1:8770/p/ws/?node=conf)。


---

## conf.open

实现状态：**implemented**；契约来源：`docs/api/data/conf.json`，条目 `conf-open`。

### 名称

conf.open

### 完整签名

conf.open(path [, options]) -> ConfigFile | nil, error

### 分类

解析与加载

### 用途

读取并接受文件全局分段，建立可显式shared发布/重载的本VM句柄。

### 行为与约束

- path 相对 runtime.lua 所在目录解释，也接受绝对路径；不相对工作目录或业务 source_root。每次读取按原始路径重新打开，因此编辑器原子替换文件或软链接目标更新可被后续 reload 看到。
- 只接受普通文件，同步完成两次有界捕获并比较内容与文件身份/元数据。读取期间检测到变化会失败；文件不会作为业务源码封存，也不执行其中的代码。
- 成功读取/解析后提交Runtime全局section缓存并建立本地File；显式publish才写shared，显式watch才启动监控。options数据复制保留，后续修改原options不改变此句柄；全局缓存保存原始schema-neutral段，不照搬本地默认值/转换结果。
- 需要直接以现有 Lua 对象的字段作为默认值并原地更新时，优先使用 conf.load；open 仍适合显式 defaults/types/required/validate 的独立配置快照。
- 未绑定命名段保留在全局缓存而不进入File本地结果。另一module可直接load_section读取，不要求保存File、注册shared数据集或通过MQ找发布者；该操作是面向全Runtime的配置写入，所有module均可读接受的字段。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

lualib/ws/conf.lua

### 参数

#### path

##### 名称

path

##### 类型

string

##### 必填

true

##### 行为与约束

非空、不含 NUL 的路径；普通文件父目录需已存在。

#### options

##### 名称

options

##### 类型

table | nil

##### 必填

false

##### 行为与约束

解析规则。文件对象会复制其中的数据配置；只有 validate 回调作为本 VM 函数保留。未知选项拒绝。

##### 默认值

{}

#### options.format

##### 名称

options.format

##### 类型

"ini" | "yaml"

##### 必填

false

##### 默认值

parse: "ini"；open: 按扩展名

##### 行为与约束

显式指定解析格式。open 未指定时 .yaml/.yml（不区分大小写）选 YAML，其余名称选 INI；parse 无文件名，默认 INI。选项值必须是小写 ini 或 yaml。

#### options.section

##### 名称

options.section

##### 类型

string

##### 必填

false

##### 行为与约束

绑定到结果根 table 的分段名称，匹配不区分大小写；INI 对应 [CONF] 等分段，YAML 可使用同名根映射。

##### 默认值

CONF

#### options.sections

##### 名称

options.sections

##### 类型

table<string,string>

##### 必填

false

##### 行为与约束

额外分段到本地结果点路径的映射，例如{DATABASE="database"}。conf.parse只接受登记额外段；业务conf.open未绑定段改为保留到全局缓存而不混入本地结果。

##### 默认值

{}

#### options.types

##### 名称

options.types

##### 类型

table<string,string>

##### 必填

false

##### 行为与约束

输出完整点路径到转换类型的映射，例如 {["server.port"]="integer",names="string[]"}。支持 string、integer、number、boolean、duration_ms 以及其 []、[][] 数组形式。INI 未登记叶子保持字符串，YAML 未登记叶子采用 YAML 配置标量类型。

##### 默认值

{}

#### options.vars

##### 名称

options.vars

##### 类型

table<string,string>

##### 必填

false

##### 行为与约束

${name} 的最高优先级额外变量；值必须是字符串，空字符串是已定义值。

##### 默认值

{}

#### options.env

##### 名称

options.env

##### 类型

table<string,string>

##### 必填

false

##### 行为与约束

本次加载的环境覆盖表，覆盖宿主环境快照，不写进程环境。之后文件 [ENV] 仍可覆盖此层；vars 优先级最高。

##### 默认值

{}

#### options.defaults

##### 名称

options.defaults

##### 类型

plain table

##### 必填

false

##### 行为与约束

初始结果默认值，以 Lua 数据类型直接提供；文件字段和 CFG_* 可覆盖同一叶子值。数据必须无元表、无环，不含函数、thread、userdata 或非有限数字。

##### 默认值

{}

#### options.required

##### 名称

options.required

##### 类型

string[]

##### 必填

false

##### 行为与约束

必须存在的输出点路径；只检查 nil，false、0 和空字符串都算存在。types 未出现的字段不会自动变成必填。

##### 默认值

{}

#### options.validate

##### 名称

options.validate

##### 类型

function(candidate) -> accepted?, message?

##### 必填

false

##### 行为与约束

候选全部解析/覆盖/required 检查完成后调用。可修改候选以归一化数据；返回 false,message 或抛错拒绝本次结果，返回 true 或 nil 接受。通过不允许 yield 的原生调用执行，结束后再次复制和检查纯数据，回调保留的候选引用不能更改已接受值。

##### 默认值

无

#### options.max_bytes

##### 名称

options.max_bytes

##### 类型

integer

##### 必填

false

##### 行为与约束

文件或传入文本的输入字节预算，范围 1..4194304。不是 shared 的原生内存容量；发布还受数据集 max_bytes 约束。

##### 默认值

1048576（1 MiB）

### 返回值

#### file

##### 名称

file

##### 类型

ConfigFile | nil

##### 行为与约束

当前VM拥有的File，保留最后接受字节与规则、不保留打开fd；成功前已提交全局分段，close不撤销该缓存。

#### error

##### 名称

error

##### 类型

string | nil

##### 行为与约束

读取、解析或验证失败的 CONF_* 诊断。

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

#### CONF_IO

##### 错误码/代码

CONF_IO

##### 行为与约束

文件不存在、不可访问或不是普通文件。

#### CONF_SOURCE_CHANGED

##### 错误码/代码

CONF_SOURCE_CHANGED

##### 行为与约束

两次捕获或读取前后身份/元数据不同，请在下一轮重试。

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

YAML 语法、多文档或底层解析错误，返回 nil,error；标签、根结构等配置语义错误为 CONF_PARSE。

#### CONF_MEMORY / CONF_LIMIT / CONF_VERSION_EXHAUSTED

##### 错误码/代码

CONF_MEMORY / CONF_LIMIT / CONF_VERSION_EXHAUSTED

##### 行为与约束

全局缓存分配、固定来源/段数/control/wire预算或提交版本耗尽，当前接受失败；对象、File、缓存及已有shared保持旧值。

### 限制与注意

- 每次文件读取与解析都同步执行，不 yield。文件描述符在向 Lua 分配结果字符串前已关闭。
- File不能经MQ发送；其它module可以load_section取得自己的普通table快照，或在显式publish后通过shared.open读取共享数据。两者是不同接口和版本域。
- 双次捕获只能发现观察到的内容/元数据变化，不能判断原地写入者是否暂时停在半份文件。生产更新应写临时文件后原子 rename，并用 required/validate 检查业务完整性；shared 发布本身仍是整版本原子切换。
- 选项中的 vars/env/types/sections 每个字符串映射最多 100000 项，键和值合计最多 4 MiB；required 最多 100000 个路径且总路径文本最多 4 MiB。超过这些选项预算抛 CONF_ARGUMENT。
- 已识别解析/校验及缓存准备错误保留旧缓存；有界可信提交/回滚才暂停GC和Lua hooks并恢复精确hook倒计数。外部admin/script预算hook可能在整笔提交后报错，外层脚本失败不意味着全局段未发布。

### 具体示例

#### Lua兼容片段：打开并读取配置

##### 标题

Lua兼容片段：打开并读取配置

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local conf = require "ws.conf"
return {init=function()
    local cfg, err = conf.open("app.conf", {types={["server.port"]="integer"}})
    assert(cfg, err)
    print(cfg:get("server", "port"))
    cfg:close()
end}
```

### 源码溯源

- `lualib/ws/conf.lua`；SHA-256 `bf8d1f52c2a557f6d75d58a170f31179e219c77b1b6176a57d3b52010b9c4755`；[实现归属](http://127.0.0.1:8770/p/ws/?node=conf)。


---

## conf.load

实现状态：**implemented**；契约来源：`docs/api/data/conf.json`，条目 `conf-load`。

### 名称

conf.load

### 完整签名

conf.load(filename, obj [, section1, sectionobj1, ...]) -> true, nil, ConfigFile | false, error

### 分类

解析与加载

### 用途

以对象当前值为默认配置，原地更新并接受文件全部分段到全局缓存。

### 行为与约束

- 主入口面向已有默认值的 Lua 对象。文件根配置加载到 obj；可继续成对传入分段名与目标对象。只需读取第一个返回值判断成功，失败为 false,error，不需要通过 get 访问字段。
- 按扩展名选择YAML/INI；相对路径基于运行配置文件目录，也接受绝对路径。同步不yield，不执行配置内容。成功事务同时更新绑定对象、File快照和Runtime全局section缓存；shared发布和watch仍需显式调用。
- 先完整读取、解析、类型转换并构造所有对象候选，成功后一次提交。文件仅覆盖出现的字段，未出现字段保留初始默认值；例如 obj.a.b.c 原为整数 12，INI 的 a.b.c=13 加载后可直接读取 obj.a.b.c==13。 INI 可以直接从 a.b.c=13 开始，不必额外添加 [CONF]；后续显式分段仍可正常使用。
- 从默认值推断 INI 字段类型：integer、有限 number、boolean、string 及非空数组元素；已有字符串字段仍保留字符串。无默认值的新字段自动识别小写 true/false、有限十进制数字、逗号/竖线数组，其他值保留字符串，双引号可保持字符串。嵌套映射递归覆盖，数组整体替换。
- 根[CONF]/YAML根映射绑定obj，额外命名段按调用时名称绑定，匹配不区分大小写。未显式绑定的命名段仍被接受并全局保留，不进入obj或File本地数据；ENV只用于展开，不能作为业务分段读取。File完整本地数据仍由根字段与显式绑定段组成。
- 成功返回的第三项可选句柄保留本次初始默认值、文件位置及对象绑定；用于 publish/reload/watch。使用同一句柄重载时，文件删除的字段会恢复到本次 load 开始时的默认值；重新调用 conf.load 则以对象当时的内容作为新的默认值。
- 文件、解析、类型、绑定或全局缓存准备失败不修改传入对象。成功前完成普通可失败准备；绑定句柄重载遇这些错误仍保留缓存、文件快照和已有shared CAS版本。原根table与可复用嵌套table保持身份。外部脚本预算中断的结果边界见本页事务说明，不能仅凭外层报错推断未提交。
- 全局缓存是用户明确选择的ambient配置写作用域：任何module成功load/open文件都会发布其分段，所有module可load_section读取，包括token等字段，不承诺秘密隔离。close/GC或发布者停止/重启不会撤销已接受缓存；Runtime销毁才释放。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

lualib/ws/conf.lua

### 参数

#### filename

##### 名称

filename

##### 类型

string

##### 必填

true

##### 行为与约束

非空、不含 NUL 的配置路径。.yaml/.yml 不区分大小写选择 YAML，其余按 INI；默认输入限制 1 MiB。

#### obj

##### 名称

obj

##### 类型

plain table

##### 必填

true

##### 行为与约束

根配置映射对象及默认值，不接受非空稠密数组作为根。目标树须无元表、无环且没有重复子表引用；键允许 string 或正 integer，嵌套稠密正整数表按数组处理，叶子为 string、boolean、有限 number。成功时原地更新。

#### section1, sectionobj1, ...

##### 名称

section1, sectionobj1, ...

##### 类型

string, plain table, ...

##### 必填

false

##### 默认值

不绑定额外分段

##### 行为与约束

零组或多组名称/映射对象。名称非空、不含 NUL 且无首尾空白，分段匹配不区分大小写；对象规则同 obj，不能使用非空稠密数组作为分段根。分段名不可重复或使用 ENV/CONF/SETTING；合成数据中的分段键是调用时原名的单个字面量键（不拆分其中的点），不能与根字段冲突。所有目标树必须相互独立，不允许同一 table 出现在多个目标位置。

### 返回值

#### ok

##### 名称

ok

##### 类型

boolean

##### 行为与约束

true表示读盘、对象/File及全局段接受已提交；已识别配置失败返回false,error并保留旧值。外部admin/script预算中断可能晚于完整提交，外层失败不证明未生效。

#### error

##### 名称

error

##### 类型

string | nil

##### 行为与约束

成功为 nil；失败为诊断字符串，通常带 CONF_* 前缀。生命周期 guard 或保护边界外的 Lua 内存错误仍可能直接抛出。

#### file

##### 名称

file

##### 类型

ConfigFile | nil

##### 行为与约束

仅成功时提供，当前 VM 所有；不需要 shared/重载时可以忽略。保留它可 publish、reload、watch、close；不能跨 VM 发送。

### 失败方式

#### PREPARE_EFFECT_FORBIDDEN

##### 错误码/代码

PREPARE_EFFECT_FORBIDDEN

##### 行为与约束

加载/prepare、VM 关闭或运行器退出阶段禁止配置访问，直接抛错。require 可放在文件顶部，load 放入 init 或消息任务。

#### CONF_ARGUMENT

##### 错误码/代码

CONF_ARGUMENT

##### 行为与约束

文件名、名称/对象对数量、分段名称等参数无效，返回 false,error；目标对象结构错误一般为 CONF_BINDING。

#### CONF_BINDING

##### 错误码/代码

CONF_BINDING

##### 行为与约束

目标对象树共享/重复引用、命名分段与根字段冲突或重载时绑定结构不再满足约定，返回 false,error；所有对象保持原值。

#### CONF_IO / CONF_SOURCE_CHANGED

##### 错误码/代码

CONF_IO / CONF_SOURCE_CHANGED

##### 行为与约束

路径不可读、不是普通文件或捕获过程中变动，返回 false,error。

#### CONF_PARSE / CONF_YAML / CONF_SECTION / CONF_VARIABLE

##### 错误码/代码

CONF_PARSE / CONF_YAML / CONF_SECTION / CONF_VARIABLE

##### 行为与约束

格式、类型、路径、分段结构/歧义或变量错误；普通未绑定命名段在业务load中保留，不因未绑定而失败。

#### CONF_LIMIT

##### 错误码/代码

CONF_LIMIT

##### 行为与约束

输入、节点、展开文本、递归深度超过预算，返回 false,error。

#### Lua 内存错误

##### 错误码/代码

Lua 内存错误

##### 行为与约束

受保护加载阶段的分配错误通常返回false,error；进入保护调用前或构造结果等保护边界外仍可能抛Lua原生错误。事务不留下部分对象更新，但错误若发生在完整提交之后，不撤销已提交结果。

#### CONF_MEMORY / CONF_LIMIT / CONF_VERSION_EXHAUSTED

##### 错误码/代码

CONF_MEMORY / CONF_LIMIT / CONF_VERSION_EXHAUSTED

##### 行为与约束

全局缓存分配、固定来源/段数/control/wire预算或提交版本耗尽，当前接受失败；对象、File、缓存及已有shared保持旧值。

### 限制与注意

- 目标对象不应使用共享子表形成多个配置位置；即使没有环，重复引用也拒绝，避免一个目标字段同时表示两处独立配置。业务在绑定之外缓存子表引用不受此限制。
- load 的简单签名不接受 options；需要显式格式、types、vars、required 或 validate 时使用 conf.open。
- File已接受本地快照与业务obj分开，直接改obj不会写文件、shared或全局缓存；reload仍按该File初始默认值构造绑定候选。全局原始段不掺入发布者默认值。
- 关闭句柄解除本地自动更新并释放其状态；业务对象、shared最后值和Runtime全局缓存继续保留。
- INI 自动数组最多二维；有默认数组时按对应索引元素推断，新增元素沿用第一个默认元素的类型，空默认数组的元素自动推断。
- 提交/回滚短暂暂停GC和Lua hooks并恢复精确hook倒计数，仅限有界可信提交；正常解析和用户校验仍受预算约束。外部预算hook恢复后报错可能发生在整笔提交之后，详见全局缓存事务说明。

### 具体示例

#### Lua兼容片段：INI 点路径覆盖默认值，直接读取对象

##### 标题

Lua兼容片段：INI 点路径覆盖默认值，直接读取对象

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- app.ini:
-- a.b.c=13
-- enabled=false
-- [DATABASE]
-- port=5433
local conf = require "ws.conf"
local obj = {a={b={c=12}}, enabled=true, timeout=30}
local database = {host="127.0.0.1", port=5432}
return {init=function()
    local ok, err = conf.load("app.ini", obj, "DATABASE", database)
    assert(ok, err)
    assert(obj.a.b.c == 13 and obj.timeout == 30)
    assert(obj.enabled == false)
    assert(database.port == 5433 and database.host == "127.0.0.1")
end}
```

#### Lua兼容片段：可选句柄负责 shared 发布与自动重载

##### 标题

Lua兼容片段：可选句柄负责 shared 发布与自动重载

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- runtime.lua 需声明当前实例 config 为发布者：
-- shared={app_config={publisher="config",max_bytes=16777216}}
local conf = require "ws.conf"
local obj = {server={port=8080}, enabled=true}
local cfg -- 保留句柄以执行后续手动管理。
return {init=function()
    local ok, err
    ok, err, cfg = conf.load("app.yaml", obj)
    assert(ok, err)
    local version, publish_err = cfg:publish("app_config")
    assert(version, publish_err)
    local task, watch_err = cfg:watch({interval_ms=1000})
    assert(task, watch_err)
    print(obj.server.port)
end}
-- 其他 VM 在任务中使用 shared.open("app_config"):get("server","port")。
```

### 源码溯源

- `lualib/ws/conf.lua`；SHA-256 `bf8d1f52c2a557f6d75d58a170f31179e219c77b1b6176a57d3b52010b9c4755`；[实现归属](http://127.0.0.1:8770/p/ws/?node=conf)。


