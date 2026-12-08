> 来源 docs/language/data/language.json；保留全部字段与规则。

## format_version

1

## entries

### WS 自维护编译器核心与 Lua 执行后端

#### id

language-foundation

#### 标题

WS 自维护编译器核心与 Lua 执行后端

#### section

语言基础

#### 实现状态

implemented

#### 用途

WS 0.1 使用本项目维护的编译器核心生成Lua5.5，核心由Teal正式fork，来源与当前版本分别记录。

#### 行为与约束

- 当前核心位于src/compiler/core，私有namespace为ws.compiler.core.*，核心版本1.0.0、业务profile为ws-0.1。fork来源是Teal提交28b9e8148adf3aaec029c753c96034adcfd86c6b（0.25.0-alpha+dev）；core/ORIGIN.json与LICENSE记录原始来源和许可证。当前Lua源码由本项目维护，构建和测试不需要vendor/teal或外部tl。
- 生成目标固定为 Lua 5.5，关闭兼容补丁生成。当前项目执行内核使用官方 Lua 5.5.1；WS 自有运行时已经负责 module、MQ、调度、共享数据和诊断。WS 类型通常在生成时擦除，Lua 内核执行生成代码。无初始化表达式的基础类型变量具有 WS 默认值，因此 WS 与 Teal 的全部运行语义并不相同。
- 业务面向WS语言/API/工具链，当前前端核心与运行框架均由本项目维护，Lua作为执行后端。fork不等于从零重写，不改变已有类型/空值/泛型语义，也不把它们描述为完整运行安全保证。
- 运行/测试配置可直接使用可信.ws单文件控制面编译，保留标准库和宽松Lua兼容边界；业务模块由运行时以严格profile透明检查并缓存编译代码。现有.lua程序仍可通过兼容路径执行。首版 WS 编译器的项目输入为 .ws、.wd 和 package.wd，不在同一次类型检查中自动混合导入任意 .lua 源码，也不保证任意动态 Lua 程序能直接通过 WS 的静态规则。
- 核心继承Teal MIT授权实现，保留Copyright 2019 Hisham Muhammad及完整许可证。当前核心是可直接编辑的Lua源码，不以外部Teal编译器自举作为构建前提。历史上游文档可用于理解起源，实际WS规则以当前实现、回归和本参考为准。

#### 具体示例

### 类型擦除后的普通 Lua 算术

#### 标题

类型擦除后的普通 Lua 算术

#### 适用语言/范围

ws

#### 错误码/代码

```ws
local count: integer = 40
local function add(a: integer, b: integer): integer
   return a + b
end
print(add(count, 2))
```

#### expect

pass

#### 限制与注意

- 语言类型检查不会替代运行时的 MQ、共享内存、权限、容量和故障隔离检查。
- 核心源码改动进入LanguageCompilerBuildID；新增/删除源文件需维护核心inventory。上游修复由维护者显式评估与移植，不自动跟随上游分支。

#### sources

- https://github.com/teal-language/tl/tree/28b9e8148adf3aaec029c753c96034adcfd86c6b
- https://www.lua.org/manual/5.5/

### .ws 实现与 .wd 声明文件

#### id

language-source-files

#### 标题

.ws 实现与 .wd 声明文件

#### section

语言基础

#### 实现状态

implemented

#### 用途

.ws 是实现文件；.wd 表示 WS declaration，用于声明 SDK、原生绑定接口及项目类型，本身不提供可执行实现。

#### 行为与约束

- 可达.ws实现编译为同相对路径的.lua及.lua.wsmap，后者保存原始WS快照/行映射；例如app/main.ws对应app/main.lua和app/main.lua.wsmap。package.wd保留为运行时目录元数据。
- .wd 是唯一的声明后缀，可用于复用 record、enum、类型别名，以及描述已存在的 SDK/原生绑定接口。它不生成 Lua，也不作为业务模块执行。旧 .d.ws 不兼容接收，编译器会明确要求更名为 .wd。
- 项目的值导入必须有实际.ws实现，不能用声明文件掩盖实现中的类型错误。内置SDK及lualib/library.json可信catalog登记的扩展声明可代表已注册实现；项目.wd仍只能通过local type做类型导入。
- .wd不是C FFI实现。当前VM直接调用的类库在lualib中显式注册：C标准luaopen_*入口静态链接，WS实现严格检查并嵌入，Lua兼容源码解析后嵌入；声明自动汇总进SDK/VSIX。具名native module另用版本化host函数表，在独立VM/MQ实例中运行，ws native export生成.wd/typed RPC代理/schema。普通check/build不调用类库入口或装载原生module；任意C ABI FFI和在线C卸载未提供。
- 编译器先捕获源文件，再解析依赖；一次编译的检查和生成使用同一个捕获内容。整个可达图有语法、类型或 WS 规则错误时不返回可发布代码。独立 .wd 可作为 check 入口，不能作为 build 的可执行入口。
- 保留名称package.wd例外：它是目录归属元数据，使用return {module="name"}或return {public=true}的受限字面量语法，不是普通类型声明；不能require或作为执行入口。旧package.lua必须迁移。*.test.ws与*.gen.ws分别为测试和生成工具入口。

#### 完整签名

implementation.ws → implementation.lua + implementation.lua.wsmap；types.wd → 无运行时代码

#### 具体示例

### 可以独立检查的 .wd 声明

#### 标题

可以独立检查的 .wd 声明

#### 适用语言/范围

wd

#### entry

user.wd

#### 错误码/代码

```wd
local record User
   id: integer
   name: string
end
return User
```

#### expect

pass

### 业务实现通过类型导入使用 .wd

#### 标题

业务实现通过类型导入使用 .wd

#### 适用语言/范围

ws

#### 错误码/代码

```ws
local type User = require("user")
local user: User = {id=42, name="Ada"}
print(user.name)
```

#### files

##### user.wd

local record User
   id: integer
   name: string
end
return User

#### expect

pass

### 只有声明不能作为运行时实现导入

#### 标题

只有声明不能作为运行时实现导入

#### 适用语言/范围

ws

#### 错误码/代码

```ws
local user = require("user")
print(user)
```

#### files

##### user.wd

local record User id: integer end
return User

#### expect

error

### user.d.ws：旧声明后缀必须改名

#### 标题

user.d.ws：旧声明后缀必须改名

#### 适用语言/范围

ws

#### entry

user.d.ws

#### 错误码/代码

```ws
local record User id: integer end
return User
```

#### expect

error

#### 限制与注意

- 声明并不自动验证外部实现符合接口，也不是跨 VM RPC 协议生成器。
- ws-source-map-v1支持已映射的WS行断点、栈来源、捕获源码与变量可视化；未知行保持0。不提供完整列/表达式映射、任意evaluate或活栈热更新。

#### sources

- https://github.com/teal-language/tl/blob/28b9e8148adf3aaec029c753c96034adcfd86c6b/docs/src/declaration_files.md

### 词法、注释与表达式

#### id

language-lexical

#### 标题

词法、注释与表达式

#### section

语言基础

#### 实现状态

implemented

#### 用途

沿用 Lua 风格的标识符、字符串、注释、运算符和控制流，并加入类型语法。

#### 行为与约束

- 单行注释使用 --；字符串可以使用单引号、双引号或长括号。关键字、局部作用域、if/elseif、while/repeat、for、and/or/not 和字符串连接沿用 Lua 规则。
- 类型标注不会改变 Lua 的数值、字符串或布尔运算行为。integer 和 number 用于静态区分整数与一般数值，具体范围仍由 Lua 构建和运行时运算决定。
- require 的模块名额外限制为未转义的静态字符串，不能根据运行时表达式计算。Teal 的宏、macroexp 和编译期执行扩展在 WS 配置中禁止。

#### 具体示例

### 循环与字符串

#### 标题

循环与字符串

#### 适用语言/范围

ws

#### 错误码/代码

```ws
-- 只在本作用域累加
local total: integer = 0
for i = 1, 3 do
   total = total + i
end
local label: string = "count=" .. tostring(total)
if total == 6 and #label > 0 then print(label) end
```

#### expect

pass

#### 限制与注意

- 编译器拒绝宏发生在解析和宏展开之前，依赖文件也受相同限制。

#### sources

- https://github.com/teal-language/tl/blob/28b9e8148adf3aaec029c753c96034adcfd86c6b/docs/src/grammar.md

### EmmyLua风格的文档注释

#### id

language-documentation-comments

#### 标题

EmmyLua风格的文档注释

#### section

语言基础

#### 实现状态

implemented

#### 用途

使用连续---与---@标签说明函数、参数、返回值和类型，供编辑器展示与导航。

#### 行为与约束

- 文档块由紧邻声明的连续---行组成，中间不留空行。普通说明使用--，文档标签使用---@param等形式，生成指令仍为--ws:gen。字符串、长注释或普通--中的伪标签不会附着到声明。
- 函数使用@param name TYPE @说明、@return TYPE @说明、@vararg TYPE @说明；类型与字段使用@class、@field、@type、@alias。描述前的@可明确区分类型与说明；类型文本可包含联合、数组、可空、table<K,V>和fun(...)。
- 解析器还保留@generic、@overload、@see、@deprecated、@private、@protected、@public、@async和@nodiscard。泛型/重载标记属于文档元数据，不表示已实现注释驱动的实例化、重载选择或效果检查。
- WS源码中的函数签名、record/type、<T>泛型仍是编译契约，显式类型优先。文档注释补充编辑器信息，不替代类型声明、不改变执行行为，也不会把EmmyLua类型语法加入WS类型检查器。
- 公开函数、方法、类型和字段需要摘要与参数/返回值说明；涉及单位、范围、nil、错误、yield、资源所有权和释放时机时写明约定。@field private等可见性标签是文档，不替代package.wd的module/public隔离。
- 插件提供wsdoc、wsdocfunction、wsdocclass、wsdocparam、wsdocreturn、wsdoctype和wsdocgeneric片段。真实---文档行按Enter续写---；普通--和--ws:gen不触发该规则。

#### 具体示例

### 函数摘要、参数及返回值

#### 标题

函数摘要、参数及返回值

#### 适用语言/范围

ws

#### expect

pass

#### 错误码/代码

```ws
--- 为指定名称生成问候语。
---@param name string @用于显示的名称。
---@return string @问候语。
local function greet(name: string): string
   return "Hello, " .. name
end

return {greet=greet}
```

### 记录与字段保持真实WS声明

#### 标题

记录与字段保持真实WS声明

#### 适用语言/范围

ws

#### expect

pass

#### 错误码/代码

```ws
--- 导航示例的用户。
---@class User
---@field id integer @用户编号。
---@field name string @显示名称。
local record User
   id: integer
   name: string
end

--- 创建一个用户。
---@param id integer @用户编号。
---@param name string @显示名称。
---@return User @新的记录。
local function create_user(id: integer, name: string): User
   return {id=id, name=name}
end

return {create_user=create_user}
```

#### 限制与注意

- 空白行会断开文档与后续声明；未识别的动态类型不能仅凭注释被当作完整编译保证。
- EmmyLua与LuaLS存在不同扩展标签，当前支持范围以上述实用标签为准，不承诺完整兼容其它分析器。

#### sources

- https://emmylua.github.io/annotations/param.html
- https://emmylua.github.io/annotations/return.html
- https://emmylua.github.io/annotations/class.html
- https://emmylua.github.io/annotations/field.html

### 局部变量、推断与闭包

#### id

language-locals

#### 标题

局部变量、推断与闭包

#### section

语言基础

#### 实现状态

implemented

#### 用途

优先使用 local；静态类型可以显式声明，也可以从初始化表达式推断。

#### 行为与约束

- local name: Type = value 声明有类型的局部变量；没有标注时编译器尝试推断。业务状态仍位于所属 module 的 Lua VM 内，不会因为使用 WS 类型而跨 VM 共享。
- 闭包可以捕获外层局部变量，运行时使用 Lua upvalue 保存引用。编译器检查引用的类型，但不把捕获状态变为可自动迁移的热更新状态。
- 不同 module 所有者使用隔离的编译环境，避免一个 module 的编译期全局声明污染另一个 VM。公共代码也应显式返回依赖与对象，减少全局可变状态。

#### 具体示例

### 一个有类型的计数闭包

#### 标题

一个有类型的计数闭包

#### 适用语言/范围

ws

#### 错误码/代码

```ws
local function counter(): (function(): integer)
   local value: integer = 0
   return function(): integer
      value = value + 1
      return value
   end
end
local next_value = counter()
print(next_value(), next_value())
```

#### expect

pass

#### 限制与注意

- 编译器不会对所有全局状态自动建立生命周期、所有权或状态权限检查。

#### sources

- https://github.com/teal-language/tl/blob/28b9e8148adf3aaec029c753c96034adcfd86c6b/docs/src/local_variables.md

### 无初始化表达式的变量默认值

#### id

language-default-values

#### 标题

无初始化表达式的变量默认值

#### section

语言基础

#### 实现状态

implemented

#### 用途

业务 .ws 的 local/global 变量没有任何右侧表达式时，integer初始化为0，number为0.0，boolean为false，string为空字符串；其他类型保持nil。

#### 行为与约束

- 规则只用于业务 .ws 中完全没有初始化表达式的变量声明，例如 local count: integer。integer 默认为0，number 默认为0.0，boolean 默认为false，string 默认为空字符串。global 声明按相同规则处理。
- 能够解析到具体基础类型的类型别名采用相同默认值。table、数组、映射、record、interface、function、thread、userdata、enum、union、any 及尚未具体化的泛型 T 不构造默认对象，继续保持nil；string基础类型的别名和字符串enum并不相同。
- 业务.ws的无RHS global是实际赋值：每次执行到该声明，都会重新写入对应默认值，复杂类型写nil，而非仅为现有外部全局添加类型注解。只想声明外部全局类型时应放到.wd；不能假定它保留Teal原来的纯外部声明行为。
- 显式写出的 nil 赋值不改；有任何右侧表达式的整条声明保留 Lua 多赋值规则，即使右侧返回值不足也不会补齐。函数参数、可选参数、函数返回、record字段声明、{}缺失字段、map缺项和数组洞同样不参与该规则。
- .wd 和 SDK 仍是纯声明，不会因类型标注生成初始化。默认值也不递归构造复杂对象，不建立构造函数、深度非空或状态初始化协议。const、close和其他属性继续遵守原有检查，不会为原生资源自动创建句柄。

#### 完整签名

无RHS声明：integer → 0；number → 0.0；boolean → false；string → ""；其余类型 → nil

#### 参数

### 声明范围

#### 名称

声明范围

#### 类型

local/global variable declaration

#### 行为与约束

仅业务.ws中完全没有右侧表达式的变量声明；类型信息必须能静态确定为受支持的具体基础类型。

### 类型别名

#### 名称

类型别名

#### 类型

type alias

#### 行为与约束

别名最终解析为integer、number、boolean或string时使用对应默认值；enum、union和未具体化泛型不因底层可能包含基础类型而自动取默认值。

#### 具体示例

### 基础类型、别名和global的默认值

#### 标题

基础类型、别名和global的默认值

#### 适用语言/范围

ws

#### 错误码/代码

```ws
local count: integer
local ratio: number
local enabled: boolean
local label: string
local type Port = integer
local port: Port
global retries: integer
assert(count == 0 and ratio == 0.0)
assert(enabled == false and label == "")
assert(port == 0 and retries == 0)
```

#### expect

pass

### 复杂类型保持nil，不自动创建对象

#### 标题

复杂类型保持nil，不自动创建对象

#### 适用语言/范围

ws

#### 错误码/代码

```ws
local record User id: integer end
local user: User
local values: {integer}
local enum Phase "ready" "running" end
local phase: Phase
local optional_count: integer | nil
print(user, values, phase, optional_count)
```

#### expect

pass

### 有右侧表达式和显式nil不触发补默认

#### 标题

有右侧表达式和显式nil不触发补默认

#### 适用语言/范围

ws

#### 错误码/代码

```ws
local explicit: string = nil
local function nothing(): nil return nil end
local from_call: integer = nothing()
local first, second: integer, string = 7
print(explicit, from_call, first, second)
```

#### expect

pass

### 默认值规则不会放过错误的显式初始化

#### 标题

默认值规则不会放过错误的显式初始化

#### 适用语言/范围

ws

#### 错误码/代码

```ws
local count: integer = "bad"
print(count)
```

#### expect

error

#### 限制与注意

- 默认初始化语义标识为primitive-zero-v1，生成物记录default_initialization用于追踪；不是严格非空类型系统。基础类型参数仍可收到nil，显式nil和缺失值仍需业务验证。
- 本页示例经编译检查；检查器不执行业务断言。默认值的实际生成和运行行为由前端回归单独验证。
- 当前普通加载/执行遵守上述初始化规则；未来受管理热更新不得通过重跑默认初始化覆盖已有持久Cell，普通新调用的局部变量仍照常初始化。Cell状态模型与热更新行为尚未实现，见架构方向规划。

#### sources



### 函数、回调与可变参数

#### id

language-functions

#### 标题

函数、回调与可变参数

#### section

语言基础

#### 实现状态

implemented

#### 用途

函数声明包含参数类型和返回类型；函数值仍是普通 Lua 函数。

#### 行为与约束

- 使用 local function name(arg: Type): ReturnType 定义函数；回调类型写作 function(Type): ReturnType。返回值不为空时应显式写出返回类型，特别是传入框架的匿名回调。
- 可选参数使用 name?: Type；参数值允许 nil 与参数可以省略属于不同概念。WS SDK 根据 API 文档的 required 字段决定可选性。
- 末尾 ...: Type 表示可变参数；Lua 5.5 目标也支持带名字的可变参数 ...args: Type，args.n 保存实际数量。静态类型不验证字符串字节上限或整数单位。

#### 具体示例

### 泛型函数和命名变参

#### 标题

泛型函数和命名变参

#### 适用语言/范围

ws

#### 错误码/代码

```ws
local function identity<T>(value: T): T return value end
local function count(...args: boolean): integer, boolean
   return args.n, args[1]
end
local amount, first = count(true, false)
print(identity(amount), first)
```

#### expect

pass

### 参数类型不匹配会停止构建

#### 标题

参数类型不匹配会停止构建

#### 适用语言/范围

ws

#### 错误码/代码

```ws
local function add(a: integer, b: integer): integer return a+b end
print(add(1, "bad"))
```

#### expect

error

#### 限制与注意

- 函数值、coroutine、原生 userdata 不能作为跨 VM MQ 的普通参数发送。

#### sources

- https://github.com/teal-language/tl/blob/28b9e8148adf3aaec029c753c96034adcfd86c6b/docs/src/functions.md

### 多返回值与失败结果

#### id

language-multiple-returns

#### 标题

多返回值与失败结果

#### section

语言基础

#### 实现状态

implemented

#### 用途

保留 Lua 的多返回值，不自动包装为对象或元组。

#### 行为与约束

- 函数签名可以写成 : integer, nil, string；调用者用多个局部变量接收。nil 中间值不会被编译器改写为缺失数组项。
- 错误返回仍遵守具体 API，例如 conf.open 返回 ConfigFile|nil,error，module.send 返回 accepted,error。不要只依据第一个返回值推断其他返回值类型的关联；当前 SDK 没有判别返回元组。
- 以 any... 声明的返回值数量和类型保持动态，例如 module.call。调用者应执行业务协议校验；as 只影响编译期类型。

#### 具体示例

### 保留返回序列中的 nil

#### 标题

保留返回序列中的 nil

#### 适用语言/范围

ws

#### 错误码/代码

```ws
local function values(): integer, nil, string
   return 7, nil, "end"
end
local first, middle, last = values()
assert(first == 7 and middle == nil and last == "end")
```

#### expect

pass

#### 限制与注意

- 继承的函数返回数量检查可能要求显式标注回调返回类型；框架是否使用这些值以实际 API 为准。

#### sources

- https://github.com/teal-language/tl/blob/28b9e8148adf3aaec029c753c96034adcfd86c6b/docs/src/functions.md

### 数组、映射和元组表

#### id

language-collections

#### 标题

数组、映射和元组表

#### section

类型系统

#### 实现状态

implemented

#### 用途

使用 {T}、{K:V} 和 {T1,T2} 描述不同用途的 Lua table。

#### 行为与约束

- {integer} 表示同类元素数组；{string:integer} 表示键为字符串、值为整数的映射；{integer,string} 表示固定位置的元组表。它们在运行时都使用 Lua table。
- 静态数组类型不保证序列无洞，映射类型也不保证给定键存在。索引缺失、外部输入、长度及数值范围仍需要业务检查。
- table 用于动态表边界。继承的类型系统对已推断 record 向通用 map 的赋值有限制；需要动态配置对象时可以从声明处写 local defaults: table = {...}，而不是依赖推断结果自动转换。

#### 具体示例

### 三种表类型

#### 标题

三种表类型

#### 适用语言/范围

ws

#### 错误码/代码

```ws
local scores: {integer} = {10, 20}
local by_name: {string: integer} = {alice=10}
local row: {integer, string} = {1, "ready"}
print(scores[1], by_name["alice"], row[2])
```

#### expect

pass

#### 限制与注意

- 同一个 union 中多个无法区分的 table 类型受继承的类型规则限制；复杂外部数据优先使用明确 schema 和验证函数。

#### sources

- https://github.com/teal-language/tl/blob/28b9e8148adf3aaec029c753c96034adcfd86c6b/docs/src/arrays.md
- https://github.com/teal-language/tl/blob/28b9e8148adf3aaec029c753c96034adcfd86c6b/docs/src/maps.md

### record 与方法

#### id

language-records

#### 标题

record 与方法

#### section

类型系统

#### 实现状态

implemented

#### 用途

record 声明有名字和字段的对象形状，可以包含函数字段和方法。

#### 行为与约束

- record 的字段可读写，类型检查发现未知字段和字段值类型错误。记录名参与继承的名义类型检查；它不会自动生成构造函数、类层次、析构器或运行时 schema 验证。
- 方法通过 self 参数和冒号调用表达；函数式组合与带方法对象都可使用。语言首版不要求所有业务都采用面向对象，也没有额外的 WS class 关键字。
- record 默认允许遗漏字段，字段类型通常也接受 nil。需要检查字面量是否列齐字段时可以使用 <total>，但显式填 nil 仍不提供严格非空保证。

#### 具体示例

### 带方法的记录

#### 标题

带方法的记录

#### 适用语言/范围

ws

#### 错误码/代码

```ws
local record Counter
   value: integer
   increment: function(self: Counter): integer
end
function Counter:increment(): integer
   self.value = self.value + 1
   return self.value
end
local counter: Counter = {value=1, increment=Counter.increment}
print(counter:increment())
```

#### expect

pass

### 未知字段被拒绝

#### 标题

未知字段被拒绝

#### 适用语言/范围

ws

#### 错误码/代码

```ws
local record User id: integer end
local user: User = {id=1}
print(user.missing)
```

#### expect

error

#### 限制与注意

- 共享句柄声明为 userdata record；不能当成普通 record table 构造。普通业务 record 也不自动成为可序列化的远端对象。

#### sources

- https://github.com/teal-language/tl/blob/28b9e8148adf3aaec029c753c96034adcfd86c6b/docs/src/records.md

### interface 与结构约束

#### id

language-interfaces

#### 标题

interface 与结构约束

#### section

类型系统

#### 实现状态

implemented

#### 用途

interface 说明需要哪些字段，record 可用 is 显式满足接口。

#### 行为与约束

- 接口用于算法、容器和对象之间的静态约束，避免依赖某个具体 record。record User is Named 说明 User 提供 Named 所需字段。
- 接口没有独立的运行时对象或调度机制，不会建立跨 module 引用。多 VM 服务调用仍使用 ws.module。

#### 具体示例

### 对命名对象的泛型约束

#### 标题

对命名对象的泛型约束

#### 适用语言/范围

ws

#### 错误码/代码

```ws
local interface Named name: string end
local record User is Named
   id: integer
end
local function same<T is Named>(value: T): T return value end
local user: User = {name="Ada", id=1}
local result: User = same(user)
print(result.id, result.name)
```

#### expect

pass

#### 限制与注意

- 接口检查不证明值来自可信构造器，也不建立状态访问权限。

#### sources

- https://github.com/teal-language/tl/blob/28b9e8148adf3aaec029c753c96034adcfd86c6b/docs/src/interfaces.md

### enum 与有限字符串

#### id

language-enums

#### 标题

enum 与有限字符串

#### section

类型系统

#### 实现状态

implemented

#### 用途

enum 将一组可接受的字符串值带入编译期检查。

#### 行为与约束

- enum 的值仍是普通 Lua 字符串。WS SDK 用 enum 表达已实现的有限参数，例如日志等级 debug/info/warn/error，以及当前唯一的消息协议 lua。
- 显式枚举可以发现拼写错误，但不会验证外部配置文件中的实际字符串。动态字符串进入枚举边界前仍应检查或规范化。

#### 具体示例

### 业务枚举

#### 标题

业务枚举

#### 适用语言/范围

ws

#### 错误码/代码

```ws
local enum Phase
   "ready"
   "running"
end
local phase: Phase = "ready"
print(phase)
```

#### expect

pass

### SDK 拒绝不存在的日志等级

#### 标题

SDK 拒绝不存在的日志等级

#### 适用语言/范围

ws

#### 错误码/代码

```ws
local log = require("ws.log")
log.set_level("trace")
```

#### expect

error

#### 限制与注意

- 运行时仍验证枚举值，以处理 Lua 调用者、类型断言和动态输入。

#### sources

- https://github.com/teal-language/tl/blob/28b9e8148adf3aaec029c753c96034adcfd86c6b/docs/src/enums.md

### union、is 与类型缩窄

#### id

language-unions

#### 标题

union、is 与类型缩窄

#### section

类型系统

#### 实现状态

limited

#### 用途

联合类型使用 |；通过 is 判断运行时类别并在分支中缩窄类型。

#### 行为与约束

- string | integer 表示静态上可能属于任一类型。if value is integer then 允许在相应分支执行整数操作，其他分支按剩余类型检查。
- Teal 对多个 table 或多个 userdata 组成的 union 存在可区分性限制；is 对 record 的判断也不是深层 schema 验证。它不能证明 table 中每个字段或原生 userdata 的真实身份。
- 当前基线对显式 F | nil 不通过 if value 或 value ~= nil 完成同样的字段访问缩窄；使用 if value is F then。nil 与字段缺失的更广泛限制另见空值条目。

#### 具体示例

### 按类别缩窄

#### 标题

按类别缩窄

#### 适用语言/范围

ws

#### 错误码/代码

```ws
local function describe(value: string | integer): string
   if value is integer then return tostring(value + 1) end
   return value .. "!"
end
print(describe(41))
```

#### expect

pass

#### 限制与注意

- 类型判断的运行时生成行为依赖 Teal 的类型类别；不得把它当作权限验证或原生句柄身份检查。

#### sources

- https://github.com/teal-language/tl/blob/28b9e8148adf3aaec029c753c96034adcfd86c6b/docs/src/union_types.md
- https://github.com/teal-language/tl/blob/28b9e8148adf3aaec029c753c96034adcfd86c6b/docs/src/current_limitations_on_union_types.md

### 泛型函数与泛型 record

#### id

language-generics

#### 标题

泛型函数与泛型 record

#### section

类型系统

#### 实现状态

limited

#### 用途

支持 Teal 的类型参数、泛型集合及接口约束，不宣称拥有所有现代语言的泛型能力。

#### 行为与约束

- 函数和 record 可声明 <T> 等类型参数，调用时通常根据参数推断。T is Interface 可以约束允许使用的字段，并保留具体返回类型。
- 泛型通常在生成时擦除，不生成各类型独立的运行时实例，也不会给任意 Lua table 添加标签。
- 推断遵循当前WS核心继承的规则，类型参数可能在首次匹配时固定；复杂联合、多个异构容器和递归推断需额外标注。没有 WS 自定义的高阶类型、依赖类型、泛型特化 ABI 或跨 VM 泛型 RPC。

#### 具体示例

### 泛型盒子

#### 标题

泛型盒子

#### 适用语言/范围

ws

#### 错误码/代码

```ws
local record Box<T>
   value: T
end
local function unwrap<T>(box: Box<T>): T return box.value end
local box: Box<integer> = {value=42}
local result: integer = unwrap(box)
print(result)
```

#### expect

pass

#### 限制与注意

- 泛型类型检查不改变运行时 nil、序列洞、元表或数据序列化规则。

#### sources

- https://github.com/teal-language/tl/blob/28b9e8148adf3aaec029c753c96034adcfd86c6b/docs/src/generics.md
- https://github.com/teal-language/tl/blob/28b9e8148adf3aaec029c753c96034adcfd86c6b/docs/src/type_variables.md

### 类型别名与仅类型导入

#### id

language-type-import

#### 标题

类型别名与仅类型导入

#### section

类型系统

#### 实现状态

implemented

#### 用途

local type 声明类型别名；local type T = require(...) 的导入在生成时擦除。

#### 行为与约束

- 类型可以从 .wd 接口文件导入。仅类型导入不会在业务 VM 中执行该模块，适合复用 record、enum 和配置类型。
- 框架共用类型通过 local type T = require("ws.types") 访问，例如 T.WsTestContext。ws.types 只有声明，不存在运行时值模块，普通值 require 会被编译器拒绝。
- 类型导入同样遵守 package.wd 所有者规则，不能借此引用其他私有 module 的代码。需要共享的类型应放在 public 包。

#### 具体示例

### 从声明文件导入类型

#### 标题

从声明文件导入类型

#### 适用语言/范围

ws

#### 错误码/代码

```ws
local type User = require("user")
local user: User = {id=42}
print(user.id)
```

#### files

##### user.wd

local record User
   id: integer
end
return User

#### expect

pass

#### 限制与注意

- 同名 .wd 不会代替项目实现的真实类型检查。未实现声明与实现的自动协议一致性证明。

#### sources

- https://github.com/teal-language/tl/blob/28b9e8148adf3aaec029c753c96034adcfd86c6b/docs/src/declaration_files.md

### const、total 与 close

#### id

language-attributes

#### 标题

const、total 与 close

#### section

类型系统

#### 实现状态

limited

#### 用途

使用变量属性表达不可重新绑定、字面量字段完整性和作用域退出清理。

#### 行为与约束

- <const> 禁止对局部变量重新赋值，不会递归冻结 table 的字段；<total> 检查 record 字面量是否列齐要求的字段，不保证字段非 nil。
- <close> 使用 Lua 5.5 的作用域关闭机制，值必须提供受支持的 __close 行为。WS SDK 已声明 SharedSnapshot 的关闭元方法；关闭快照会使其租约派生视图失效。
- 属性不是完整的资源所有权类型系统。编译器不证明一个句柄未重复关闭、未越过其租约，也不保证其他别名不再引用该对象。

#### 具体示例

### const 绑定和 total 字面量

#### 标题

const 绑定和 total 字面量

#### 适用语言/范围

ws

#### 错误码/代码

```ws
local record User id: integer end
local user <total>: User = {id=1}
local alias <const>: User = user
alias.id = 2
print(alias.id)
```

#### expect

pass

### 作用域内使用共享快照

#### 标题

作用域内使用共享快照

#### 适用语言/范围

ws

#### 错误码/代码

```ws
local shared = require("ws.shared")
return {init=function()
   local snapshot <close> = shared.open("config"):snapshot()
   print(snapshot:version())
end}
```

#### expect

pass

#### 限制与注意

- const 不等于深度只读。共享数据真正的只读保护仍由原生 userdata 元表实施。

#### sources

- https://github.com/teal-language/tl/blob/28b9e8148adf3aaec029c753c96034adcfd86c6b/docs/src/variable_attributes.md

### any、as 与动态边界

#### id

language-any-assertions

#### 标题

any、as 与动态边界

#### section

类型系统

#### 实现状态

limited

#### 用途

any 和 as 允许接入动态数据，也会削弱编译期保证。

#### 行为与约束

- any 表达未知的动态类型。Teal 的 any 并非任意上下文都自动转换的万能类型；进入具体 record 或数值类型时可能仍需显式断言。
- value as Type 告诉编译器按 Type 使用该值，不在运行时验证转换是否正确。使用不正确的断言，代码仍可能在运行时访问不存在的字段、执行错误运算或违反 codec 限制。
- module.call 的返回类型是 any...。首版不根据字符串目标和命令推导返回类型，也不生成强类型 RPC stub；建议在协议边界检查实际结果，再交给有类型的内部函数。

#### 具体示例

### 动态 RPC 返回需要业务验证

#### 标题

动态 RPC 返回需要业务验证

#### 适用语言/范围

ws

#### 错误码/代码

```ws
local module = require("ws.module")
return {init=function()
   local result = module.call("math", "lua", "double", 21)
   if result is integer then
      print(result + 1)
   else
      error("unexpected RPC result")
   end
end}
```

#### expect

pass

#### 限制与注意

- 原生 API 仍验证参数身份、容量和阶段；通过 as 绕过静态检查不会绕过运行时校验。

#### sources

- https://github.com/teal-language/tl/blob/28b9e8148adf3aaec029c753c96034adcfd86c6b/docs/src/the_type_any.md

### nil、缺失字段与静态保证的界限

#### id

language-nil-boundary

#### 标题

nil、缺失字段与静态保证的界限

#### section

类型系统

#### 实现状态

limited

#### 用途

WS 0.1 兼容 Teal 的 nil 赋值语义，并为特定基础类型声明增加默认值；尚不提供严格非空检查。

#### 行为与约束

- 业务.ws中无任何右侧表达式的基础类型变量声明会获得WS默认值，复杂类型保持nil。这条初始化规则不意味着所有标注了基础类型的位置都自动补值。
- 参数写 string 并不保证运行时一定非 nil。Teal 可以发现某些直接局部变量 nil 流，但函数参数、缺失 record 字段和不存在的 map 键仍可能通过检查。
- <total> 只能检查字面量是否给出字段；显式 id=nil 仍可能通过。as、外部数据和普通 Lua 生产者也可以引入类型不匹配。
- 因此当前编译通过的含义是满足该语言配置已实现的静态规则，不是证明服务不会出现空值错误。严格非空、合同和状态权限系统属于后续设计范围。

#### 具体示例

### 能通过检查，但调用时会因 nil 失败的边界示例

#### 标题

能通过检查，但调用时会因 nil 失败的边界示例

#### 适用语言/范围

ws

#### 错误码/代码

```ws
local function size(value: string): integer return #value end
-- 错误行为示例：请勿作为正常业务调用执行。
print(size(nil))
```

#### expect

pass

#### 限制与注意

- 该例明确展示当前限制；它不是推荐的 API 使用方法。需要非空时在业务入口显式验证。

#### sources

- https://github.com/teal-language/tl/blob/28b9e8148adf3aaec029c753c96034adcfd86c6b/docs/src/types_in_teal.md

### 静态导入与 package.wd 隔离

#### id

framework-imports

#### 标题

静态导入与 package.wd 隔离

#### section

框架规则

#### 实现状态

implemented

#### 用途

编译期提前拒绝越过 module 私有边界的代码引用，运行时继续执行相同隔离。

#### 行为与约束

- 目录最近的 package.wd 声明所有者：return {module="name"} 表示 module 私有包；return {public=true} 表示公共代码。元数据只按受限字面量语法解析，不执行 Lua。
- 静态 require 可以引用本 module 的代码和 public 包，其他私有 module 必须通过 ws.module.call/send 交互。公共包也不能反向引用某个私有 module。
- 模块名直接映射捕获的相对路径，只接受字面量模块名。缺失依赖、多路径歧义、动态 require、require 别名及字符串拼接导入都在编译期失败。进入 WS 回退加载器时仍验证实际加载者和目录归属；原生 Lua 路径不在该规则范围内。

#### 具体示例

### 导入公共辅助代码

#### 标题

导入公共辅助代码

#### 适用语言/范围

ws

#### 错误码/代码

```ws
local helper = require("common.math")
print(helper.double(21))
```

#### files

##### common/package.wd

return {public=true}

##### common/math.ws

local record Helper double: function(integer): integer end
function Helper.double(value: integer): integer return value*2 end
return Helper

#### expect

pass

### 动态导入被拒绝

#### 标题

动态导入被拒绝

#### 适用语言/范围

ws

#### 错误码/代码

```ws
local name = "helper"
local value = require(name)
print(value)
```

#### expect

error

#### 限制与注意

- 声明文件和仅类型导入也遵守包边界。公共仅指代码可导入，不表示其值会跨 VM 共享。

#### sources



