# 配置解析与全局分段缓存：格式与转换

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ConfigFormat` — INI 配置语法、变量展开和转换规则；YAML 规则见 YamlConfigFormat。（implemented）
- `YamlConfigFormat` — 支持嵌套对象和数组的 YAML 配置子集及其与 INI 的对应关系。（implemented）

---

## ConfigFormat

实现状态：**implemented**；契约来源：`docs/api/data/conf.json`，条目 `conf-format`。

### 名称

ConfigFormat

### 完整签名

INI: [ENV] / [CONF] / [SETTING] / [named section]

### 分类

格式与转换

### 用途

INI 配置语法、变量展开和转换规则；YAML 规则见 YamlConfigFormat。

### 行为与约束

- conf.load/conf.open 按文件名扩展名选择格式：.yaml/.yml 不区分大小写，其余扩展名或无扩展名按 INI。conf.parse 没有文件名，默认 INI；parse/open 可用 options.format 显式指定 ini 或 yaml。配置始终作为数据解析，不执行代码。
- 配置是纯文本，不执行 Lua。空行和去空白后以 # 开头的整行注释被忽略；以第一个 = 分成键和值并去掉两端空白。conf.load 允许文件开头不写 [CONF]，此前的键直接属于根对象；conf.parse/conf.open 仍要求键位于分段内。不支持 include、续行、分号注释或行尾注释；值内 # 保留为普通字符。
- 分段名不区分大小写，根默认[CONF]。业务conf.load/open及其reload保留文件中的全部命名分段：显式绑定的段更新目标，未绑定段只进入Runtime全局缓存，不混入原obj或File本地结果。conf.parse及无registry的内部C兼容工厂保持旧语义，未登记自定义段仍CONF_SECTION。重复段/完整键按文件顺序合并覆盖，父子路径与标量冲突失败；选择其它根时[CONF]不绑定本地根。
- [ENV]先按文件顺序建立本次局部变量，不修改进程环境。${name}按vars、文件ENV、options.env、宿主环境查找，USER_HOME_DIR可回退HOME；替换文本不递归展开。文件成功接受时冻结变量展开，后续load_section不读环境或磁盘；ENV只供展开，不能作为全局段读取。
- 结果从 defaults 开始，绑定根/自定义分段，再应用环境中的 CFG_* 覆盖，最后检查 required 并调用 validate。CFG_server.port 对应结果 server.port；环境覆盖使用同一 types 规则。 CFG_* 的值同样会执行本模块的 ${} 展开；这与 Go 版本的部分环境绑定细节不同。
- [SETTING] 保存到结果的 settings 子树，作为普通配置数据；不会写入 Lua 全局变量或 Go 包级指针，也不执行 Go conf.* 控制项。
- conf.parse/conf.open 处理 INI 时，未在 types 登记的值保持 string。conf.load 则从传入对象的默认值推断 integer、number、boolean、string 及数组元素类型；原来是字符串的字段不会因内容像数字而自动改成 number。无默认值的新字段按有限数字、布尔或字符串推断。INI 数组以逗号分列、竖线分行，支持双引号保护逗号；字符串仅剥离外围双引号并处理反斜杠双引号，不执行 Lua 转义或表达式。
- 全局缓存保存schema-neutral的INI原文本值及YAML标量标签/引号/null语义，不保存发布者obj默认值或其最终类型结果；load_section按接受者当前obj默认值重新转换/覆盖。同一份文件可由不同module以整数或字符串等各自schema读取。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

lualib/ws/conf.lua

### 参数



### 返回值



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

conf.parse/conf.open 和 File 方法的无效参数抛 CONF_ARGUMENT；conf.load 将参数与加载失败转换为 false,error。生命周期 guard 的禁止访问仍直接抛 PREPARE_EFFECT_FORBIDDEN。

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

### 限制与注意

- 数据最大深度 32；构建阶段累计最多 100000 节点和 4 MiB 字符串，重复赋值也保守计入工作预算，达到预算提前停止，不只检查最终小结果。累计变量展开文本另限 4 MiB，文件输入受 max_bytes 限制，发布再受 shared 数据集容量约束。
- boolean 接受大小写不敏感的 true/false、yes/no、y/n、1/0。整数仅十进制；number 必须有限。duration_ms 使用 ns、us/µs、ms、s、m、h、d、M、y 组合，d=24h、M=30d、y=365d，结果单位为毫秒。
- 参考 wtools/conf 的文本及变量机制；Go 反射绑定、结构体标签、setter、加密 codec 和静态变量注册不属于此接口。
- 二维数组按竖线分行，空行组忽略；单行数组按逗号分列，整个列表只有一对外围双引号时先去引号再分列，带引号的多个字段可保护各自逗号。

### 具体示例

#### Lua兼容片段：分段、变量、嵌套字段和显式类型

##### 标题

Lua兼容片段：分段、变量、嵌套字段和显式类型

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- app.conf 内容
-- [ENV]
-- REGION=local
-- [CONF]
-- server.port=8080
-- server.region=${REGION}
-- names=alpha,beta
-- timeout=1m30s
-- [DATABASE]
-- host=127.0.0.1
-- [SETTING]
-- feature.enabled=yes
local conf = require "ws.conf"
return {init=function()
    local file, err = conf.open("app.conf", {
        sections = {DATABASE="database"},
        types = {["server.port"]="integer", names="string[]",
            timeout="duration_ms", ["settings.feature.enabled"]="boolean"},
    })
    assert(file, err)
    assert(file:get("server", "port") == 8080)
    assert(file:get("timeout") == 90000)
end}
```

### 源码溯源

- `lualib/ws/conf.lua`；SHA-256 `bf8d1f52c2a557f6d75d58a170f31179e219c77b1b6176a57d3b52010b9c4755`；[实现归属](http://127.0.0.1:8770/p/ws/?node=conf)。


---

## YamlConfigFormat

实现状态：**implemented**；契约来源：`docs/api/data/conf.json`，条目 `conf-yaml-format`。

### 名称

YamlConfigFormat

### 完整签名

YAML: root mapping | CONF mapping + named sections

### 分类

格式与转换

### 用途

支持嵌套对象和数组的 YAML 配置子集及其与 INI 的对应关系。

### 行为与约束

- YAML支持缩进/流式映射序列、引号、多行字符串和注释。无CONF包裹时维持原根映射语义，普通顶层键仍是obj字段；业务全局缓存同时把每个顶层mapping按大写section名保留。有显式CONF时，未绑定的额外mapping仅作为全局section保留、不混入obj，额外scalar仍拒绝。conf.parse及NULLregistry兼容工厂继续要求额外段显式登记。ENV/SETTING及已登记段沿原保留项规则处理。
- 嵌套映射自然对应 Lua table，序列对应从 1 开始的稠密数组。键须为字符串；支持 a.b.c 这样的点路径键。配置中的重复键、重复点路径以及点路径与嵌套映射产生的歧义均拒绝，不静默选择其一。
- 无 types 或默认值约束时，未加引号的小写 true/false 解析为 boolean；十进制整数、浮点数及指数写法解析为有限 number，0x/0o 不作隐式数值转换，.nan/.inf 等非有限数字拒绝。null、~ 或空标量用于清除映射字段。引号内标量保持字符串；显式标准标量标签按对应类型处理。提供 types 或非 nil 默认值时优先按该类型转换，字符串默认值可保留看似数字的文本。拒绝自定义对象标签，不构造任意原生对象或执行代码。
- 提供默认值时，字段按目标默认类型检查/转换；映射递归覆盖，数组整体替换，不把新数组元素逐项拼进旧数组。未配置字段继续使用默认值。YAML null 显式清除字段，与缺省不同；数组中的 null 拒绝，以保持连续索引。
- 锚点与后向别名支持有界深复制；别名不是共享 Lua table 引用。拒绝重复锚点、尚未定义的前向别名、循环别名及 << 合并键；展开结果受相同节点、字符串与深度预算约束。
- YAML 更适合层次化对象、多行字符串与数组；INI 更适合简单键值、人工快速修改和已有配置迁移。两种格式最终走同一候选验证、默认值覆盖和 shared 发布流程。
- YAML 字符串同样支持 ${name} 变量展开，包括引号字符串与键名；ENV 顶层映射先按文件顺序建立局部变量，CFG_* 最后覆盖根配置。需要字面量 ${ 时，不存在的变量仍会导致 CONF_VARIABLE；不递归展开替换结果。
- 业务文件加载会保留未显式绑定的命名段供全局load_section读取，而不混入调用方原obj；conf.parse保持其原有根/命名段识别和未登记段错误。缓存保留YAML标签、引号与null，不先按发布者defaults/types丢失这些信息，读段时再按调用者默认值转换。

### 实现状态

implemented

### 适用语言/范围

YAML

### 实现来源

lualib/ws/conf.lua

### 参数



### 返回值



### 失败方式

#### CONF_YAML

##### 错误码/代码

CONF_YAML

##### 行为与约束

YAML 文本语法、多文档或底层解析错误；parse/open 返回 nil,error，load 返回 false,error。

#### CONF_PARSE

##### 错误码/代码

CONF_PARSE

##### 行为与约束

根/分段不是映射、非法或重复键、点路径与嵌套歧义、目标类型、自定义/不匹配标签、前向/循环别名或 << 合并键不符合配置规则。

#### CONF_LIMIT

##### 错误码/代码

CONF_LIMIT

##### 行为与约束

输入/标量文本、数据节点、别名展开量或递归深度超过预算。

### 限制与注意

- 只接受一个 YAML 文档，根必须是映射；空文件视为空映射。不是 YAML 的任意对象序列化接口。
- 底层 libyaml 静态链接到 ws，部署不要求系统安装 YAML 解析器；Lua 前端负责配置类型与变量语义。
- 共享发布仍受数据集容量约束；文件输入默认上限 1 MiB，可通过 parse/open 的 max_bytes 提高到 4 MiB，数据深度最多 32。

### 具体示例

#### Lua兼容片段：同一对象使用 YAML 或 INI 覆盖

##### 标题

Lua兼容片段：同一对象使用 YAML 或 INI 覆盖

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- app.yaml:
-- a:
--   b:
--     c: 13
-- peers: [alpha, beta]
-- 对应 app.ini:
-- a.b.c=13
-- peers=alpha,beta
local conf = require "ws.conf"
local obj = {a={b={c=12}}, peers={"fallback"}, enabled=true}
return {init=function()
    local ok, err = conf.load("app.yaml", obj)
    assert(ok, err)
    assert(obj.a.b.c == 13)
    assert(obj.enabled == true) -- 文件未配置，保留默认值。
end}
```

### 源码溯源

- `lualib/ws/conf.lua`；SHA-256 `bf8d1f52c2a557f6d75d58a170f31179e219c77b1b6176a57d3b52010b9c4755`；[实现归属](http://127.0.0.1:8770/p/ws/?node=conf)。


