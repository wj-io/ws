# WS 检查与编译：命令行

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws build` — 全图检查成功后发布一个内容寻址的 Lua generation，并原子更新 current 链接。（implemented）
- `ws check` — 在独立编译控制 VM 中检查 WS 源码和依赖，不写构建目录，不执行业务入口。（implemented）

---

## ws build

实现状态：**implemented**；契约来源：`docs/api/data/language_compiler.json`，条目 `language-cli-build`。

### 名称

ws build

### 完整签名

ws build [--project DIR] [--out DIR] [--test | --gen | --script] [--json] [--timeout-ms N] [--max-memory-mb N] [--] [FILE.ws ...]

### 分类

命令行

### 用途

全图检查成功后发布一个内容寻址的 Lua generation，并原子更新 current 链接。

### 行为与约束

- build 与 check 使用同一编译配置和检查流程；区别是成功后写出.lua、每个实现的.lua.wsmap来源映射、保留的package.wd及.ws-build.json。首版不会复制配置文件、其他静态资源或任意 .lua 业务源码。
- 输出根采用 WS 专用所有权标记，先写 .ws-generations/.pending-* 临时目录，完成文件后改名为 build_id generation，再用原子 rename 更新 current 符号链接。源诊断或发布失败返回非零，不将半份 generation 设置为 current。
- 相同 compiler、mode、入口序列、捕获内容和输出内容得到相同 build_id。已有同 ID generation 必须完整匹配 manifest 和文件内容才能复用；已修改或夹入其他文件的生成物会拒绝。
- 输出不是热更新事务。已有业务 VM 不会自动重载，构建也不会启动服务。让运行配置的 source_root 指向输出 current 或明确 generation 后，再按原有方式启动运行时。

### 参数

#### --project DIR

##### 名称

--project DIR

##### 类型

path

##### 必填

false

##### 默认值

.（进程工作目录）

##### 行为与约束

已存在的输入目录；先转 realpath。相对 FILE 基于此目录。

#### --out DIR

##### 名称

--out DIR

##### 类型

path

##### 必填

false

##### 默认值

项目/.ws-build；--gen时.ws-gen，--script时.ws-run

##### 行为与约束

输出根。显式相对路径基于进程工作目录，不基于 --project。可不存在，编译器按需创建；不得等于项目根或包含输入项目，根不能是符号链接。已有非空目录必须有与该输入项目匹配的 .ws-build-root。

#### FILE.ws ...

##### 名称

FILE.ws ...

##### 类型

path[]

##### 必填

false

##### 默认值

server默认普通.ws，test包含测试，gen只选*.gen.ws入口

##### 行为与约束

入口路径规则同 check，允许多个。build 不接受 .wd 作为显式入口；可通过依赖进行类型导入，声明仍不生成 Lua。

#### --test

##### 名称

--test

##### 类型

flag

##### 必填

false

##### 默认值

false

##### 行为与约束

测试编译模式；只有*.test.ws调用者可引用测试文件和ws.test，普通源不能借该模式越界。生成*.test.lua，不执行测试。与--gen互斥。

#### --json

##### 名称

--json

##### 类型

flag

##### 必填

false

##### 默认值

false

##### 行为与约束

stdout输出机器报告；解析前预扫描--之前的--json，因此参数错误也使用JSON。帮助始终是文本。成功build才含output_directory。

#### --timeout-ms N

##### 名称

--timeout-ms N

##### 类型

integer

##### 必填

false

##### 默认值

10000

##### 行为与约束

100..60000毫秒，仅约束编译 Lua 阶段；不为捕获、fsync、rename 等所有文件系统调用提供强制超时。

#### --max-memory-mb N

##### 名称

--max-memory-mb N

##### 类型

integer

##### 必填

false

##### 默认值

128

##### 行为与约束

16..1024，每单位1048576字节，仅限制 Lua 控制 VM 分配量。

#### --

##### 名称

--

##### 类型

delimiter

##### 必填

false

##### 默认值

继续解析选项

##### 行为与约束

之后只接收入口文件名。

#### --help / -h

##### 名称

--help / -h

##### 类型

flag

##### 必填

false

##### 默认值

false

##### 行为与约束

打印文本帮助并退出0，不执行构建。

#### --version

##### 名称

--version

##### 类型

flag

##### 必填

false

##### 默认值

false

##### 行为与约束

打印当前WS核心、语言与来源版本并退出0，不捕获项目；与--json合用时返回language、language_version、compiler_build_id、target_lua、default_initialization，以及compiler_core、core_version、core_origin、teal_base、teal_commit；core_origin为{repository,commit,version}，其余为字符串。版本对象不含success或diagnostics。

#### --gen

##### 名称

--gen

##### 类型

flag

##### 必填

false

##### 默认值

false

##### 行为与约束

严格生成工具编译profile；默认选择*.gen.ws，可用typed io/os文件操作。只检查/构建，不执行工具；不能导入业务原生ws模块、测试或其他gen入口，与--test互斥。实际执行请用ws gen。

#### --script

##### 名称

--script

##### 类型

flag

##### 必填

false

##### 默认值

false

##### 行为与约束

严格独立脚本run profile，允许普通.ws或.gen.ws入口和工具I/O/arg；无根声明时只在产物合成public。与--test/--gen互斥，不执行源码或生成指令。默认输出.ws-run。

### 返回值

#### exit_code

##### 名称

exit_code

##### 类型

integer

##### 行为与约束

0：构建发布成功或帮助/版本成功；1：源码图诊断；2：调用、资源、生成 Lua 校验或发布 I/O 失败。

#### output_directory

##### 名称

output_directory

##### 类型

string（仅成功build的JSON报告）

##### 行为与约束

规范化输出根/current的绝对路径；仅构建成功发布后返回，源码或驱动失败报告均无此字段。

#### build_id

##### 名称

build_id

##### 类型

64位小写十六进制 SHA-256

##### 行为与约束

成功检查得到的内容标识，generation 路径为 .ws-generations/build_id。不是活跃函数 ID 或热更新 ABI。

### 失败方式

#### ws check 的编译错误

##### 错误码/代码

ws check 的编译错误

##### 行为与约束

参数、捕获、语法、类型、权限或资源失败，退出码规则同 check。

#### COMPILER_OUTPUT_NOT_OWNED / COMPILER_OUTPUT_PATH

##### 错误码/代码

COMPILER_OUTPUT_NOT_OWNED / COMPILER_OUTPUT_PATH

##### 行为与约束

输出路径不适合由 WS 管理，或已有非空目录缺少匹配所有权标记；退出2。

#### COMPILER_OUTPUT_CHANGED

##### 错误码/代码

COMPILER_OUTPUT_CHANGED

##### 行为与约束

复用的同代 generation 被修改、内容不匹配，或 current 的链接/原代清单无效；退出2。原代清单校验合法 JSON、schema、语言、build_id、编译器身份字段与源项目，不重新逐项核对原代输出；复用同代才完整比对。

#### COMPILER_OUTPUT_IO / COMPILER_PATH_LIMIT / COMPILER_OUTPUT_LIMIT

##### 错误码/代码

COMPILER_OUTPUT_IO / COMPILER_PATH_LIMIT / COMPILER_OUTPUT_LIMIT

##### 行为与约束

写文件、同步或目录替换失败，路径或生成大小超过限制；退出2。可能留下未激活的临时目录或完整旧代。

### 限制与注意

- 旧 generation 不会自动清理；运行中进程可能仍使用旧代。释放历史目录由外部部署或维护流程负责。
- current 的目录项切换是原子的，不表示运行时 VM 已切换，也不提供整个跨文件读取过程的事务保证。需要固定发布版本时使用具体 generation 路径。
- 发布Lua实现及不可执行的WSMP1来源映射；不把SDK声明、编译器代码或stubs放入生产源码路径。
- --ws:gen为原生注释指令；check/build只检查代码，不执行命令。扫描保留原WS文本与行号，不把字符串中的标记当作任务。
- language_version取自根VERSION，与ws --version、SDK和插件使用同一发布版本；core_version/core_origin保留独立维护与历史来源值。

### 具体示例

#### 构建后用现有运行配置执行 Lua

##### 标题

构建后用现有运行配置执行 Lua

##### 适用语言/范围

sh

##### 错误码/代码

```sh
WS=$(make -s print-ws-path)
"$WS" build --project examples/ws_language/modules --out build/examples/ws_language
"$WS" examples/ws_language/runtime.ws
```

#### 为外部工具获取发布报告

##### 标题

为外部工具获取发布报告

##### 适用语言/范围

sh

##### 错误码/代码

```sh
WS=$(make -s print-ws-path)
"$WS" build --json --project examples/ws_language/modules --out build/examples/ws_language --timeout-ms 10000 --max-memory-mb 128
```

### 实现状态

implemented

### 适用语言/范围

Shell

### 实现来源

src/compiler/compiler.c

### 源码溯源

- `src/compiler/compiler.c`；SHA-256 `35cc628a7754ba213cc9f5f9392e15558df8bf40d84499286a2f73417bb78d5b`；[实现归属](http://127.0.0.1:8770/p/ws/?node=language_compiler)。


---

## ws check

实现状态：**implemented**；契约来源：`docs/api/data/language_compiler.json`，条目 `language-cli-check`。

### 名称

ws check

### 完整签名

ws check [--project DIR] [--test | --gen | --script] [--json] [--timeout-ms N] [--max-memory-mb N] [--] [FILE.ws|FILE.wd ...]

### 分类

命令行

### 用途

在独立编译控制 VM 中检查 WS 源码和依赖，不写构建目录，不执行业务入口。

### 行为与约束

- 编译器来自单个ws可执行文件内嵌的WS自维护核心、规则层和SDK，无需安装Teal或Lua。核心位于src/compiler/core，私有namespace为ws.compiler.core.*；当前profile为ws-0.1，目标Lua5.5。Teal仅是保留来源，当前类型语义继承已有行为，不因此获得严格非空。
- 先对项目内 .ws、.wd 和 package.wd 进行两次有界捕获并比较，再检查依赖图。显式 FILE 相对 --project，绝对 FILE 必须位于规范化项目根内；不能使用 .. 跨目录或符号链接源码。项目根、输出根及捕获文件路径必须是有效 UTF-8；源码内容仍按字节捕获。
- 省略FILE时按profile选择：server排除*.test.ws、*.gen.ws及旧*_test.ws；test包含测试但排除gen；gen只选*.gen.ws。生成脚本仅由ws gen显式执行。可显式检查.wd纯声明；旧.d.ws拒绝；package.wd是保留的受限目录声明，不能作为类型或值导入。旧package.lua要求迁移。
- 检查涵盖 WS语法/继承的类型规则、包边界、受限全局、静态导入、宏禁令和生产测试禁令。即使有警告也可以成功；任何错误都会阻止成功报告和可执行输出。检查阶段会生成并解析候选 Lua 以验证目标语法，但不写磁盘产物。
- 可信运行/测试配置.ws由独立ws-config-0.1控制面profile编译，保留标准库和Lua兼容宽松边界，不等于本命令的严格业务类型检查。导入不会在配置编译阶段执行，后续执行受生产配置加载策略控制。

### 参数

#### --project DIR

##### 名称

--project DIR

##### 类型

path

##### 必填

false

##### 默认值

.（进程工作目录）

##### 行为与约束

必须存在的目录，先转为 realpath；后续相对 FILE 均基于此目录。源码需通过最近的 package.wd 声明 module 所有者或 public。

#### FILE.ws / FILE.wd ...

##### 名称

FILE.ws / FILE.wd ...

##### 类型

path[]

##### 必填

false

##### 默认值

server默认普通.ws，test包含测试，gen只选*.gen.ws入口

##### 行为与约束

可重复的检查入口，顺序保留。相对路径基于项目根，允许开头 ./；路径必须安全且存在于捕获快照。显式 .wd 入口仅检查声明。

#### --test

##### 名称

--test

##### 类型

flag

##### 必填

false

##### 默认值

false（production）

##### 行为与约束

测试编译模式；只有*.test.ws调用者可引用测试文件和ws.test，普通源不能借该模式越界。生成*.test.lua，不执行测试。与--gen互斥。

#### --json

##### 名称

--json

##### 类型

flag

##### 必填

false

##### 默认值

false

##### 行为与约束

stdout输出机器报告；解析前预扫描--之前的--json，因此参数错误也使用JSON。帮助始终是文本。成功build才含output_directory。

#### --timeout-ms N

##### 名称

--timeout-ms N

##### 类型

integer

##### 必填

false

##### 默认值

10000

##### 行为与约束

编译 Lua 阶段墙钟预算，单位毫秒，100..60000。指令 hook 每10000条指令检查；不保证抢占原生函数或限制所有文件系统操作耗时。

#### --max-memory-mb N

##### 名称

--max-memory-mb N

##### 类型

integer

##### 必填

false

##### 默认值

128

##### 行为与约束

编译控制 VM 的 Lua 分配器配额，16..1024；名称为 mb，实际每单位按1024×1024字节计算。不是整个进程 RSS 或原生捕获/输出内存配额。

#### --

##### 名称

--

##### 类型

delimiter

##### 必填

false

##### 默认值

继续解析选项

##### 行为与约束

其后参数全部作为 FILE，不再识别选项；可用于以 - 开头的相对文件名。

#### --help / -h

##### 名称

--help / -h

##### 类型

flag

##### 必填

false

##### 默认值

false

##### 行为与约束

打印文本用法并退出0，不捕获项目；即使此前指定 --json，也输出帮助文本。

#### --version

##### 名称

--version

##### 类型

flag

##### 必填

false

##### 默认值

false

##### 行为与约束

打印当前WS核心、语言与来源版本并退出0，不捕获项目；与--json合用时返回language、language_version、compiler_build_id、target_lua、default_initialization，以及compiler_core、core_version、core_origin、teal_base、teal_commit；core_origin为{repository,commit,version}，其余为字符串。版本对象不含success或diagnostics。

#### --gen

##### 名称

--gen

##### 类型

flag

##### 必填

false

##### 默认值

false

##### 行为与约束

严格生成工具编译profile；默认选择*.gen.ws，可用typed io/os文件操作。只检查/构建，不执行工具；不能导入业务原生ws模块、测试或其他gen入口，与--test互斥。实际执行请用ws gen。

#### --script

##### 名称

--script

##### 类型

flag

##### 必填

false

##### 默认值

false

##### 行为与约束

严格独立脚本run profile，允许普通.ws或.gen.ws入口和工具I/O/arg；无根声明时只在产物合成public。与--test/--gen互斥，不执行源码或生成指令。默认输出.ws-run。

### 返回值

#### exit_code

##### 名称

exit_code

##### 类型

integer

##### 行为与约束

0：检查通过，或成功打印帮助/版本；1：源码、类型或 WS 规则诊断；2：调用参数、路径、I/O、超时、资源或内部生成失败。

#### JSON / 文本报告

##### 名称

JSON / 文本报告

##### 类型

stdout / stderr

##### 行为与约束

普通调用的机器格式见编译 JSON 报告。检查成功时 JSON 包含 build_id 和候选 files 清单，但没有发布 output_directory，也没有磁盘 generation。

### 失败方式

#### COMPILER_ARGUMENT

##### 错误码/代码

COMPILER_ARGUMENT

##### 行为与约束

未知选项、缺少值、数值越界或在 check 中使用 --out；退出2。

#### COMPILER_PROJECT_IO / COMPILER_ENTRY_*

##### 错误码/代码

COMPILER_PROJECT_IO / COMPILER_ENTRY_*

##### 行为与约束

项目根不存在或非目录，入口路径越界或格式无效；退出2。入口未捕获或声明规则错误也可能由前端报告为退出1的源码诊断。

#### COMPILER_PATH_ENCODING

##### 错误码/代码

COMPILER_PATH_ENCODING

##### 行为与约束

项目根、输出根或捕获文件路径包含非法 UTF-8 字节；退出2，不发布产物。失败 JSON 将无法表示的字节替换为 Unicode 替换字符。

#### TYPE_ERROR / SYNTAX_ERROR / IMPORT_NOT_ALLOWED / TEST_MODE_REQUIRED

##### 错误码/代码

TYPE_ERROR / SYNTAX_ERROR / IMPORT_NOT_ALLOWED / TEST_MODE_REQUIRED

##### 行为与约束

源码图不满足类型、语法、私有包或测试模式规则；退出1。完整 code 以报告为准。

#### DECLARATION_EXTENSION_RENAMED

##### 错误码/代码

DECLARATION_EXTENSION_RENAMED

##### 行为与约束

捕获到旧.d.ws文件，必须更名为.wd；不把旧后缀当成声明兼容层或普通.ws实现。退出1。

#### COMPILER_SOURCE_* / COMPILER_TIMEOUT / COMPILER_MEMORY_LIMIT

##### 错误码/代码

COMPILER_SOURCE_* / COMPILER_TIMEOUT / COMPILER_MEMORY_LIMIT

##### 行为与约束

捕获内容变化、文件读取或预算失败；退出2，不把失败当作源码通过。

### 限制与注意

- 本命令不会运行 init、dispatch 或任何业务入口，不安装 Teal 运行时 loader。
- 运行配置可以直接使用可信runtime.ws；业务模块仍需先build，entry_script可用原.ws身份并通过真实构建映射定位生成代码，不进行纯后缀猜测。
- 128 MiB 默认值只限制编译控制 VM；原生内存和文件数另受捕获/输出上限约束，见编译资源与捕获边界。
- .wd可描述SDK、原生绑定及项目类型，但不是C FFI或动态库实现。C库仍需已注册binding、匹配目标ABI与受控加载。当前CLI/业务SDK仅提供固定内置原生模块，没有通用外部库加载或配置机制；内部C扩展已有ws_loader_set_native接点，仍须宿主实现native resolver，声明不会自动注册或加载任意.so。
- check package.wd只验证受限元数据，不执行或生成Lua；build仍拒绝把package.wd作为入口。
- --ws:gen为原生注释指令；check/build只检查代码，不执行命令。扫描保留原WS文本与行号，不把字符串中的标记当作任务。
- language_version取自根VERSION，与ws --version、SDK和插件使用同一发布版本；core_version/core_origin保留独立维护与历史来源值。

### 具体示例

#### 检查仓库示例

##### 标题

检查仓库示例

##### 适用语言/范围

sh

##### 错误码/代码

```sh
WS=$(make -s print-ws-path)
"$WS" check --project examples/ws_language/modules
"$WS" check --json --project examples/ws_language/modules client/main.ws
"$WS" check --version
```

### 实现状态

implemented

### 适用语言/范围

Shell

### 实现来源

src/compiler/compiler.c

### 源码溯源

- `src/compiler/compiler.c`；SHA-256 `35cc628a7754ba213cc9f5f9392e15558df8bf40d84499286a2f73417bb78d5b`；[实现归属](http://127.0.0.1:8770/p/ws/?node=language_compiler)。


