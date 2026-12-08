# 静态/嵌入类库 catalog：类库扩展

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `make lualib` — 在同一构建中编译类库并链接到唯一ws可执行文件。（implemented）
- `lualib SDK publication` — 自动将扩展声明合并进SDK和VSCode扩展。（implemented）
- `lualib.require` — 直接在当前VM使用已登记的静态类库。（implemented）
- `lualib/library.json` — 显式声明需要链接或嵌入的外部类库。（implemented）
- `example.*` — 可运行的C、WS与Lua三种类库示例。（implemented）

---

## make lualib

实现状态：**implemented**；契约来源：`docs/api/data/lualib.json`，条目 `lualib-build`。

### 名称

make lualib

### 完整签名

make native [BUILD=DIR] → ws + embedded libraries

### 分类

类库扩展

### 用途

在同一构建中编译类库并链接到唯一ws可执行文件。

### 行为与约束

- C源码使用当前BUILD/lua/src内核头文件编译；显式静态归档及系统依赖与这些对象一起链接到ws，不部署另一份Lua解释器。入口符号被注册表直接引用，缺失入口在链接阶段失败。
- WS库使用内部构建工具严格检查和生成后嵌入，不依赖已有ws二进制自举。Lua兼容源码直接嵌入，声明不证明其实现通过WS类型检查。
- 每次make重新检查清单图；源码、声明、依赖、构建参数的变化以及扩展的新增/删除进入生成身份。不变的生成文件不更新时间。
- 编译器只读取catalog和.wd，不调用扩展入口。C全局构造器属于原生链接行为，不能据此宣称整个进程绝不执行任意原生初始化。

### 实现状态

implemented

### 适用语言/范围

构建配置

### 实现来源

tools/build_lualib.py

### 参数

#### BUILD

##### 名称

BUILD

##### 类型

path

##### 必填

false

##### 行为与约束

构建输出目录；默认 build，实际原生产物位于 build/<platform>/。

##### 默认值

build

#### CC / AR

##### 名称

CC / AR

##### 类型

command

##### 必填

false

##### 行为与约束

目标平台实际使用的 C 编译器与归档工具；跨平台构建应通过对应前缀变量覆盖。

##### 默认值

cc / ar

#### CPPFLAGS / CFLAGS / LDFLAGS

##### 名称

CPPFLAGS / CFLAGS / LDFLAGS

##### 类型

string

##### 必填

false

##### 行为与约束

宿主构建参数，与清单局部参数共同使用。

##### 默认值

由Makefile默认值决定

### 返回值

#### build/<platform>/bin/ws

##### 名称

build/<platform>/bin/ws

##### 类型

executable

##### 行为与约束

包含静态C入口和嵌入脚本的唯一业务可执行文件。

#### build/<platform>/lualib/catalog.json

##### 名称

build/<platform>/lualib/catalog.json

##### 类型

JSON

##### 行为与约束

该构建使用的类库catalog。

### 失败方式

#### compiler/linker error

##### 错误码/代码

compiler/linker error

##### 行为与约束

源码类型或语法错误、C编译失败、ABI/平台不匹配、归档或入口缺失时不生成可发布的新可执行文件。

### 具体示例

#### 构建与回归

##### 标题

构建与回归

##### 适用语言/范围

sh

##### 错误码/代码

```sh
make
make test-lualib
make vscode-extension
```

### 限制与注意

- 升级Lua/WS VM ABI、目标架构或C实现需要重新构建和测试。已链接类库的在线二进制替换与卸载尚未实现。
- C编译器仍读取实际源码、头文件及系统依赖，构建期间输入须保持稳定。已知输入变动会拒绝发布，但不是任意外部文件的事务快照，也不对抗改后复原的并发修改。仅分发完整成功构建的可执行文件和SDK；多文件发布不宣称断电原子性。

### 源码溯源

- `tools/build_lualib.py`；SHA-256 `09ccc38371b295127b9349c3e53bd6c0cfda86812ef97e05b4a2c8441149efb2`；[实现归属](http://127.0.0.1:8770/p/ws/?node=lualib)。


---

## lualib SDK publication

实现状态：**implemented**；契约来源：`docs/api/data/lualib.json`，条目 `lualib-sdk-release`。

### 名称

lualib SDK publication

### 完整签名

make language-sdk; make vscode-extension

### 分类

类库扩展

### 用途

自动将扩展声明合并进SDK和VSCode扩展。

### 行为与约束

- 从同一清单收集.wd，按库名的点分路径发布至language/sdk，例如example.native对应example/native.wd。声明作为编译期输入，不复制C源码、静态归档或脚本实现到VSIX。
- index.json同时记录模块、来源和成员位置，编辑器按登记名称提供require、成员补全、悬浮和跳转，支持非ws前缀和多层名称。声明成员索引的静态提取范围以生成器为准，不等于完整LSP。
- 添加、修改、删除扩展后重新生成；此前由catalog管理的旧声明会被清理，未知手写生成文件继续报错。make的类库构建自动更新SDK；check-language-sdk只检查，不修改。
- VSIX自动包含发布SDK中登记的声明和索引。开发工具应与服务使用同一次catalog构建，避免声明与运行时入口不匹配。
- SDK index.json的ws_version与根VERSION一致，并进入摘要；VSIX打包前核对该字段与包版本，拒绝混用不同WS发布版本。生成的内置.wd注释也标明同一发布版本；外部声明字节保持原样。

### 实现状态

implemented

### 适用语言/范围

构建配置

### 实现来源

tools/build_ws_language_sdk.py

### 参数



### 返回值

#### index.ws_version

##### 名称

index.ws_version

##### 类型

string

##### 行为与约束

构建时从根VERSION读取的WS发布版本，与运行时、编译器和VSIX一致，不是format_version或provider_version。

### 失败方式



### 具体示例

#### 发布并校验

##### 标题

发布并校验

##### 适用语言/范围

sh

##### 错误码/代码

```sh
make
make check-language-sdk
make vscode-extension
```

### 限制与注意

- .wd只提供类型，不生成或装载C binding。C和兼容Lua实现仍由库维护者保证与声明一致。

### 源码溯源

- `tools/build_ws_language_sdk.py`；SHA-256 `08723c19a19efae55c1fcc432dc4ed5b4a8459d8a940f3bcef6e6ab97b3622e2`；[实现归属](http://127.0.0.1:8770/p/ws/?node=sdk)。


---

## lualib.require

实现状态：**implemented**；契约来源：`docs/api/data/lualib.json`，条目 `lualib-require`。

### 名称

lualib.require

### 完整签名

local lib = require("example.native") → export

### 分类

类库扩展

### 用途

直接在当前VM使用已登记的静态类库。

### 行为与约束

- 生产、测试、独立run/gen及可信配置通过同一构建catalog检查允许环境；config仅允许显式登记的库。类型声明与实际注册项对应，单独添加项目.wd不能伪造一个可值导入的实现。
- 第一次require惰性执行C luaopen_*或嵌入脚本并缓存导出，后续同VM调用返回缓存；VM内协程共享该缓存，不同module的VM分别初始化。初始化不能yield，循环依赖或初始化失败报错。
- C状态若要按VM隔离，需由闭包upvalue、userdata或registry持有；C全局变量仍然是进程共享。VM关闭按Lua资源生命周期清理，代码随进程存在。
- 库可以require已登记的库及其环境允许的框架API；公共库不能借调用者身份导入业务module私有文件。生产测试隔离与ws.test限制继续生效。

### 实现状态

implemented

### 适用语言/范围

构建配置

### 实现来源

src/lualib/library.c

### 参数

#### name

##### 名称

name

##### 类型

string

##### 必填

true

##### 行为与约束

已登记的安全库名；WS源码使用静态字符串require。

### 返回值

#### export

##### 名称

export

##### 类型

any

##### 行为与约束

当前VM缓存的库导出值；示例库导出table。

### 失败方式

#### profile/circular/initialization error

##### 错误码/代码

profile/circular/initialization error

##### 行为与约束

环境未批准、初始化依赖形成环、脚本/C入口抛错或内存不足时按Lua错误返回。

### 具体示例

#### WS直接调用

##### 标题

WS直接调用

##### 适用语言/范围

ws

##### 错误码/代码

```ws
local native = require("example.native")
local text = require("example.text")
assert(native.add(20, 22) == 42)
print(text.greet("WS"))
```

### 限制与注意

- 没有module身份、不经过MQ；普通userdata不自动获得跨VM序列化或零拷贝传输。
- 不恢复package.loadlib、cpath或任意动态库搜索。C模块自身可能要求package等标准Lua环境，移植时应检查其兼容性。
- 测试mock_import只替换项目源码导入；catalog类库不支持此替换，显式返回TEST_IMPORT_FORBIDDEN。

### 源码溯源

- `src/lualib/library.c`；SHA-256 `2f8ed434eded3e908f5229b9002c5867a6885ec69dca499dab300ce8a26b9933`；[实现归属](http://127.0.0.1:8770/p/ws/?node=lualib)。


---

## lualib/library.json

实现状态：**implemented**；契约来源：`docs/api/data/lualib.json`，条目 `lualib-manifest`。

### 名称

lualib/library.json

### 完整签名

lualib/<package>/library.json → 静态类库 catalog

### 分类

类库扩展

### 用途

显式声明需要链接或嵌入的外部类库。

### 行为与约束

- 构建递归发现lualib目录中的library.json。普通源码目录不会自动导出；同一清单可登记多个库名及C、WS、Lua三种实现。
- 类库与module.load的具名module不同：库在调用者VM内直接调用，独立module则具有实例身份、MQ和监督生命周期。
- 文件路径均相对清单所在目录，必须留在包内；命令参数按数组传给编译器，不执行shell展开。库名和发布后的SDK路径不允许冲突、大小写冲突或覆盖ws.*及保留标准库名。

### 实现状态

implemented

### 适用语言/范围

构建配置

### 实现来源

tools/ws_lualib.py

### 参数

#### format_version

##### 名称

format_version

##### 类型

integer

##### 必填

true

##### 行为与约束

清单格式版本；当前只接受整数 1，未知版本直接拒绝，不做向前兼容猜测。

#### id

##### 名称

id

##### 类型

string

##### 必填

true

##### 行为与约束

扩展包唯一标识，非空；同 catalog 内不得大小写冲突，也不得覆盖 ws.* 或保留标准库名。

#### build

##### 名称

build

##### 类型

object

##### 必填

false

##### 行为与约束

本包公共 C 编译/链接设置；只作用于该 package 内 exports 的 C 构建，不执行 shell 展开。

##### 默认值

{}

#### build.sources

##### 名称

build.sources

##### 类型

string[]

##### 必填

false

##### 行为与约束

明确列出的C源码文件，使用当前WS内核头文件编译。

##### 默认值

[]

#### build.archives

##### 名称

build.archives

##### 类型

string[]

##### 必填

false

##### 行为与约束

按顺序链接的本包普通静态.a归档；必须匹配目标架构，不得再次链接Lua。thin archive只保存外部对象引用，本实现拒绝，需先转换为自包含普通归档。

##### 默认值

[]

#### build.include_dirs

##### 名称

build.include_dirs

##### 类型

string[]

##### 必填

false

##### 行为与约束

本包头文件搜索目录；可用.表示包根。

##### 默认值

[]

#### build.cflags

##### 名称

build.cflags

##### 类型

string[]

##### 必填

false

##### 行为与约束

本包附加编译参数；每项一个参数，不进行shell求值。

##### 默认值

[]

#### build.ldflags

##### 名称

build.ldflags

##### 类型

string[]

##### 必填

false

##### 行为与约束

本包附加链接参数，库的系统依赖需显式登记。

##### 默认值

[]

#### build.system_libraries

##### 名称

build.system_libraries

##### 类型

string[]

##### 必填

false

##### 行为与约束

系统库名称，构建器转换为-l<name>。

##### 默认值

[]

#### exports

##### 名称

exports

##### 类型

object[]

##### 必填

true

##### 行为与约束

非空导出数组；每项独立选择 c/ws/lua，并声明对应的实现文件和 .wd 声明。

#### exports[].name

##### 名称

exports[].name

##### 类型

string

##### 必填

true

##### 行为与约束

WS require使用的安全点分名称，例如codec.json；框架ws.*命名空间保留。

#### exports[].kind

##### 名称

exports[].kind

##### 类型

string

##### 必填

true

##### 行为与约束

"c" 链接原生 luaopen_*；"ws" 嵌入经检查的 WS 源码；"lua" 嵌入兼容 Lua 源码；决定 entry/source 哪个必填。

#### exports[].entry

##### 名称

exports[].entry

##### 类型

string

##### 必填

false

##### 行为与约束

c实现必填，标准luaopen_*函数符号；必须有实际链接实现。

#### exports[].source

##### 名称

exports[].source

##### 类型

string

##### 必填

false

##### 行为与约束

ws/lua实现必填，单一实现文件；内部依赖也须以export显式登记。

#### exports[].declaration

##### 名称

exports[].declaration

##### 类型

string

##### 必填

true

##### 行为与约束

与该export对应的.wd类型声明文件。

#### exports[].profiles

##### 名称

exports[].profiles

##### 类型

string[]

##### 必填

false

##### 行为与约束

允许装载的环境：server/test/run/gen/config。配置求值须显式声明config；库的依赖应兼容所选环境。

##### 默认值

["server","test","run","gen"]

### 返回值



### 失败方式

#### INVALID_LIBRARY_MANIFEST

##### 错误码/代码

INVALID_LIBRARY_MANIFEST

##### 行为与约束

格式、名称、路径、重复导出、保留名称或必填项不符合约定时构建失败；详细原因由构建器输出。

### 具体示例

#### C binding与WS包装层

##### 标题

C binding与WS包装层

##### 适用语言/范围

json

##### 错误码/代码

```json
{
  "format_version": 1,
  "id": "example",
  "build": {
    "sources": ["native.c"]
  },
  "exports": [
    {
      "name": "example.native",
      "kind": "c",
      "entry": "luaopen_example_native",
      "declaration": "native.wd"
    },
    {
      "name": "example.text",
      "kind": "ws",
      "source": "text.ws",
      "declaration": "text.wd"
    },
    {
      "name": "example.compat",
      "kind": "lua",
      "source": "compat.lua",
      "declaration": "compat.wd"
    }
  ]
}

```

### 限制与注意

- 生产扩展禁止嵌入测试或生成入口。没有清单的lualib/ws内部文件不会因此成为公共库。
- 类库是受信宿主扩展；原生C代码可以直接调用系统接口，profile不是系统沙箱。

### 源码溯源

- `tools/ws_lualib.py`；SHA-256 `528f08dbb17ce0324634cd2f9da15104030ba0c335f05eee3de09bc69dd851f0`；[实现归属](http://127.0.0.1:8770/p/ws/?node=lualib)。


---

## example.*

实现状态：**implemented**；契约来源：`docs/api/data/lualib.json`，条目 `lualib-example`。

### 名称

example.*

### 完整签名

example.native / example.text / example.compat

### 分类

类库扩展

### 用途

可运行的C、WS与Lua三种类库示例。

### 行为与约束

- example.native.add(left:integer,right:integer):integer使用内核整数模运算；next_value():integer返回此VM计数器的下一值，从1开始，达到整数最大值后抛错。
- example.text.greet(name:string):string返回hello <name> (2)，示范嵌入WS调用静态C依赖。example.compat.label(value:string):string返回compat:<value>，示范Lua兼容实现配套.wd。
- 示例用于验证类库接入，不作为稳定业务工具库承诺。服务例子通过两个独立module验证缓存及VM状态隔离；独立脚本验证run profile。

### 实现状态

implemented

### 适用语言/范围

构建配置

### 实现来源

lualib/example/native.c

### 参数



### 返回值



### 失败方式



### 具体示例

#### 运行示例

##### 标题

运行示例

##### 适用语言/范围

sh

##### 错误码/代码

```sh
WS=$(make -s print-ws-path)
make examples
"$WS" examples/lualib/runtime.ws
"$WS" run examples/lualib/hello.ws
```

### 限制与注意

- 扩展库文档由维护者维护真实接口说明；内置框架API的文档生成和类型覆盖检查继续独立运行。

### 源码溯源

- `lualib/example/native.c`；SHA-256 `64f3849e405fbe0f8774898dcb3f670962bc943ef977ce66d2e53adbbb65e6c8`；[实现归属](http://127.0.0.1:8770/p/ws/?node=lualib)。


