# WS 检查与编译：内部 C 接口

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws_compiler_print_version` — 输出WS语言、当前核心版本和原始来源信息，不创建编译VM。（internal）
- `ws_compiler_main` — 以check/build语义调用独立的WS编译控制VM，供ws命令分发使用。（internal）
- `ws_compiler_loadfile` — 将可信.ws配置隔离编译并在调用方state上装载函数，兼容Lua文本文件；不执行该函数。（internal）
- `WsGenDirectiveCallback` — 接收源文件中真实行首--ws:gen的原始命令字节。（internal）
- `ws_compiler_scan_gen_directives` — 通过共享有界词法扫描器发现真实--ws:gen指令。（internal）
- `ws_compiler_build_project` — 静默检查并发布隔离构建，供测试和生成命令调用。（internal）
- `ws_compiler_build_project_report` — 隔离构建并返回由调用者释放的编译JSON报告。（internal）

---

## ws_compiler_print_version

实现状态：**internal**；契约来源：`docs/api/data/language_compiler.json`，条目 `c-ws-compiler-print-version`。

### 名称

ws_compiler_print_version

### 完整签名

void ws_compiler_print_version(void);

### 分类

内部 C 接口

### 用途

输出WS语言、当前核心版本和原始来源信息，不创建编译VM。

### 行为与约束

- 按行输出Language、LanguageVersion、LanguageCompilerBuildID、LanguageCompilerCore、LanguageCompilerCoreVersion、TealBase、TealCommit、LanguageTargetLua与LanguageDefaultInitialization。当前核心身份为ws、独立版本1.0.0；TealBase/TealCommit仅为兼容来源字段，不表示当前仍加载Teal依赖。
- LanguageCompilerBuildID标识嵌入的语言工具链构建，不等同于运行时VM ABI，也不是某个项目的generation build_id。此内部C函数只输出文本，JSON版本对象由CLI分支单独生成。

### 参数



### 返回值



### 失败方式

#### stdout I/O

##### 错误码/代码

stdout I/O

##### 行为与约束

底层printf输出失败不通过本void函数返回状态；调用方负责报告通道和进程级I/O处理。

### 限制与注意

- 不捕获项目，不解析源码，不取得或释放业务VM资源。
- 字段值由编译器构建时固定；更新核心源码或SDK后应重新构建ws。

### 具体示例

#### 内部版本输出

##### 标题

内部版本输出

##### 适用语言/范围

c

##### 错误码/代码

```c
#include "compiler/compiler.h"
void print_language_provenance(void) {
    ws_compiler_print_version();
}
```

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/compiler/compiler.h

### 源码溯源

- `src/compiler/compiler.h`；SHA-256 `59b8da7891186e55dd413550cd7a433e80d26317010a3ad95fbc61f9418f0131`；[实现归属](http://127.0.0.1:8770/p/ws/?node=language_compiler)。


---

## ws_compiler_main

实现状态：**internal**；契约来源：`docs/api/data/language_compiler.json`，条目 `c-ws-compiler-main`。

### 名称

ws_compiler_main

### 完整签名

int ws_compiler_main(int argc, char **argv, int build);

### 分类

内部 C 接口

### 用途

以check/build语义调用独立的WS编译控制VM，供ws命令分发使用。

### 行为与约束

- argc/argv只包含子命令之后的参数，不包含ws程序名和check/build。函数自行捕获输入、创建有界Lua状态、运行编译器、输出报告并关闭该状态；不会访问某个现有业务VM。
- build=0使用check规则；非0使用build规则。调用语义、相对路径、选项、错误和产物生命周期与对应CLI一致。此接口是内部命令行驱动，不是稳定HostABI或业务Lua API。

### 参数

#### argc

##### 名称

argc

##### 类型

int

##### 必填

true

##### 行为与约束

非负的有效参数数量；由调用者保证，不包含子命令本身。

#### argv

##### 名称

argv

##### 类型

char **

##### 必填

true

##### 行为与约束

借用的参数指针数组；至少argc个非NULL、NUL结尾字符串，在整个同步调用期间存活。函数不取得字符串所有权、不修改业务源码；argc为0时可传NULL。

#### build

##### 名称

build

##### 类型

int

##### 必填

true

##### 行为与约束

0检查；非0构建并发布。函数是同步控制面调用，报告写进程stdout/stderr。

### 返回值

#### result

##### 名称

result

##### 类型

int

##### 行为与约束

0接受/帮助/版本；1源码诊断；2调用、资源、I/O或内部失败。函数返回前释放本次Lua状态、快照与输出缓冲；已发布磁盘代保留。

### 失败方式

#### 参数前提不满足

##### 错误码/代码

参数前提不满足

##### 行为与约束

负argc、无效指针或NULL字符串不属于受支持输入；调用者必须先保证C参数有效。

#### 可恢复编译失败

##### 错误码/代码

可恢复编译失败

##### 行为与约束

编译Lua调用处于受保护边界，失败转换为非零返回和诊断；极早分配失败可能无法输出完整报告。

#### 原生致命故障

##### 错误码/代码

原生致命故障

##### 行为与约束

沿用项目原生致命故障诊断/退出策略，不承诺从内存破坏中恢复。

### 限制与注意

- 没有返回可继续使用的lua_State或原生编译句柄；资源仅本次同步调用拥有。
- 调用者应在命令控制线程中调用并独占其报告通道，不把它放入业务任务或当作异步/yield接口。

### 具体示例

#### 内部命令分发示例

##### 标题

内部命令分发示例

##### 适用语言/范围

c

##### 错误码/代码

```c
#include "compiler/compiler.h"
int check_project(void) {
    char *args[] = {"--json", "--project", "examples/ws_language/modules"};
    return ws_compiler_main(3, args, 0);
}
```

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/compiler/compiler.h

### 源码溯源

- `src/compiler/compiler.h`；SHA-256 `59b8da7891186e55dd413550cd7a433e80d26317010a3ad95fbc61f9418f0131`；[实现归属](http://127.0.0.1:8770/p/ws/?node=language_compiler)。


---

## ws_compiler_loadfile

实现状态：**internal**；契约来源：`docs/api/data/language_compiler.json`，条目 `c-ws-compiler-loadfile`。

### 名称

ws_compiler_loadfile

### 完整签名

int ws_compiler_loadfile(lua_State *L, const char *path);

### 分类

内部 C 接口

### 用途

将可信.ws配置隔离编译并在调用方state上装载函数，兼容Lua文本文件；不执行该函数。

### 行为与约束

- 这是控制面单文件入口，不是业务模块的即时编译器。.ws在独立控制VM中使用ws-config-0.1 profile，保留标准库类型和Lua兼容宽松边界，禁止宏；require等导入在编译期不执行，由后续可信配置加载策略处理。
- 默认控制VM配额128MiB、Lua阶段10秒，单个配置4MiB；返回前关闭控制VM并释放其捕获/生成缓冲，最终函数属于调用方L。对.lua等兼容路径调用Lua的text loader；.wd返回DECLARATION_NOT_EXECUTABLE，旧.d.ws要求改后缀。
- 生产配置策略在此入口外继续检查请求/真实路径的.test.ws和_test.lua，以及ws.test的require缓存/preload禁令。本函数对.ws真实文件名也执行测试禁令；不能用它替代宿主完整加载策略。

### 参数

#### L

##### 名称

L

##### 类型

lua_State *

##### 必填

true

##### 行为与约束

存活且由当前owner线程独占访问的目标state或协程。函数/错误被压入该栈；target分配仍应位于宿主Lua保护边界。

#### path

##### 名称

path

##### 类型

const char * | NULL

##### 必填

true

##### 行为与约束

调用期间借用的NUL结尾路径。.ws规范化并读取，成功chunk标签为真实配置路径；NULL按Lua兼容text loader读取stdin。不会取得路径所有权。

### 返回值

#### status

##### 名称

status

##### 类型

int

##### 行为与约束

成功LUA_OK，栈净增一个已装载函数；失败净增错误对象。WS读取/编译失败通常LUA_ERRSYNTAX，调用方Lua装载可返回LUA_ERRMEM；兼容text loader保留LUA_ERRFILE等状态。调用方负责弹出结果或受保护执行。

### 失败方式

#### WS_CONFIG_COMPILE / COMPILER_*

##### 错误码/代码

WS_CONFIG_COMPILE / COMPILER_*

##### 行为与约束

源码、路径、宏、生成代码、内存或时间预算失败；不执行应用或配置入口。内部WS失败文本保留具体前缀。

#### TEST_SOURCE_FORBIDDEN / DECLARATION_NOT_EXECUTABLE / DECLARATION_EXTENSION_RENAMED

##### 错误码/代码

TEST_SOURCE_FORBIDDEN / DECLARATION_NOT_EXECUTABLE / DECLARATION_EXTENSION_RENAMED

##### 行为与约束

测试配置或不可执行声明被拒绝；不因可信profile放宽这些边界。

#### 调用方Lua分配错误

##### 错误码/代码

调用方Lua分配错误

##### 行为与约束

目标L的错误压栈等分配仍可能抛Lua错误；宿主须保护，不能跨线程调用。

### 限制与注意

- 同步、不yield；会读文件并创建原生/Lua资源，不属于noalloc接口。
- 10秒预算仅覆盖控制VM编译阶段，不能抢占所有文件系统或原生阻塞调用；这不是整个进程RSS或总墙钟限制。

### 具体示例

#### 受保护控制面装载

##### 标题

受保护控制面装载

##### 适用语言/范围

c

##### 错误码/代码

```c
static int load_config(lua_State *L) {
    int status = ws_compiler_loadfile(L, "runtime.ws");
    if (status != LUA_OK) return lua_error(L);
    return 1; /* caller owns the function; execute only via lua_pcall */
}
```

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/compiler/compiler.h

### 源码溯源

- `src/compiler/compiler.h`；SHA-256 `59b8da7891186e55dd413550cd7a433e80d26317010a3ad95fbc61f9418f0131`；[实现归属](http://127.0.0.1:8770/p/ws/?node=language_compiler)。


---

## WsGenDirectiveCallback

实现状态：**internal**；契约来源：`docs/api/data/language_compiler.json`，条目 `c-gen-directive-callback`。

### 名称

WsGenDirectiveCallback

### 完整签名

typedef int (*WsGenDirectiveCallback)(void *context, unsigned line, const char *command, size_t size);

### 分类

内部 C 接口

### 用途

接收源文件中真实行首--ws:gen的原始命令字节。

### 行为与约束

- 按源行顺序同步调用；command不包含前导space/tab或行尾CR/LF，尚未做命令分词或环境展开。借用字节只在回调期间有效，不保证可按NUL结尾读取。

### 参数

#### context

##### 名称

context

##### 类型

void *

##### 必填

true

##### 行为与约束

由调用者传入的上下文，回调期间借用。

#### line

##### 名称

line

##### 类型

unsigned

##### 必填

true

##### 行为与约束

原始WS的1起始行号。

#### command / size

##### 名称

command / size

##### 类型

const char * / size_t

##### 必填

true

##### 行为与约束

借用的命令原字节与长度；需自行验证命令参数和NUL等不支持内容。

### 返回值

#### result

##### 名称

result

##### 类型

int

##### 行为与约束

0继续；非零停止扫描并让外层API失败，回调上下文可写具体错误。

### 失败方式

#### 回调失败

##### 错误码/代码

回调失败

##### 行为与约束

不能从回调跨Lua边界longjmp；回调自己的阻塞/I/O不受Lua指令hook强制抢占。

### 限制与注意

- 不执行用户源码或命令；调用者保证C指针有效，生命周期与同步调用一致。

### 具体示例

#### 内部生成任务发现

##### 标题

内部生成任务发现

##### 适用语言/范围

c

##### 错误码/代码

```c
static int collect(void *context, unsigned line, const char *command, size_t size) {
    /* Copy command[0..size) into an owned plan; never execute it here. */
    return 0;
}
```

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/compiler/compiler.h

### 源码溯源

- `src/compiler/compiler.h`；SHA-256 `59b8da7891186e55dd413550cd7a433e80d26317010a3ad95fbc61f9418f0131`；[实现归属](http://127.0.0.1:8770/p/ws/?node=language_compiler)。


---

## ws_compiler_scan_gen_directives

实现状态：**internal**；契约来源：`docs/api/data/language_compiler.json`，条目 `c-scan-gen-directives`。

### 名称

ws_compiler_scan_gen_directives

### 完整签名

int ws_compiler_scan_gen_directives(const char *source, size_t size, WsGenDirectiveCallback callback, void *context, char *error, size_t error_size);

### 分类

内部 C 接口

### 用途

通过共享有界词法扫描器发现真实--ws:gen指令。

### 行为与约束

- 加载与frontend相同的受信directives.lua helper，只解析字符串输入，不加载整个编译器核心、不访问源码路径、不执行用户命令。原始字符串不修改。
- 输入最多4MiB、单源最多4096条指令；隔离扫描VM默认64MiB、Lua阶段2秒。回调、原生I/O和OS阻塞不属于Lua hook抢占保证。

### 参数

#### source / size

##### 名称

source / size

##### 类型

const char * / size_t

##### 必填

true

##### 行为与约束

有效借用原字节和长度，不依赖strlen；source非NULL，调用期间存活。

#### callback / context

##### 名称

callback / context

##### 类型

WsGenDirectiveCallback / void *

##### 必填

true

##### 行为与约束

有效同步回调及其借用上下文。

#### error / error_size

##### 名称

error / error_size

##### 类型

char * / size_t

##### 必填

true

##### 行为与约束

调用者错误缓冲与容量，失败提供有界诊断。

### 返回值

#### result

##### 名称

result

##### 类型

int

##### 行为与约束

0扫描完成；1参数、资源、扫描或回调失败；返回前关闭扫描VM，借用命令字节失效。

### 失败方式

#### GEN_DIRECTIVE_* / 扫描预算

##### 错误码/代码

GEN_DIRECTIVE_* / 扫描预算

##### 行为与约束

源码大小、数量、内存、指令预算或回调失败；失败不是零任务成功。

### 限制与注意

- 不执行用户源码或命令；调用者保证C指针有效，生命周期与同步调用一致。

### 具体示例

#### 内部生成任务发现

##### 标题

内部生成任务发现

##### 适用语言/范围

c

##### 错误码/代码

```c
char error[512];
int result = ws_compiler_scan_gen_directives(bytes, size, collect, context, error, sizeof error);
```

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/compiler/compiler.h

### 源码溯源

- `src/compiler/compiler.h`；SHA-256 `59b8da7891186e55dd413550cd7a433e80d26317010a3ad95fbc61f9418f0131`；[实现归属](http://127.0.0.1:8770/p/ws/?node=language_compiler)。


---

## ws_compiler_build_project

实现状态：**internal**；契约来源：`docs/api/data/language_compiler.json`，条目 `c-ws-compiler-build-project`。

### 名称

ws_compiler_build_project

### 完整签名

int ws_compiler_build_project(const char *project, const char *out, const char *const *entries, size_t count, const char *profile, char *error, size_t error_size);

### 分类

内部 C 接口

### 用途

静默检查并发布隔离构建，供测试和生成命令调用。

### 行为与约束

- 复用同一快照、预算及原子generation发布流程；不输出CLI报告，不执行业务源码。成功后out/current指向本次构建。

### 参数

#### project

##### 名称

project

##### 类型

const char *

##### 行为与约束

借用有效输入根路径，调用期间存活。

##### 必填

true

#### out

##### 名称

out

##### 类型

const char *

##### 行为与约束

借用有效输出根路径；遵守WS输出所有权校验。

##### 必填

true

#### entries / count

##### 名称

entries / count

##### 类型

const char *const * / size_t

##### 行为与约束

借用count个入口；相对project，count=0使用profile默认入口。

##### 必填

true

#### profile

##### 名称

profile

##### 类型

const char *

##### 行为与约束

server、test、gen或run；run为严格独立脚本环境，在缺根metadata时于产物合成public，不写源目录。

##### 必填

true

#### error / error_size

##### 名称

error / error_size

##### 类型

char * / size_t

##### 行为与约束

调用者错误缓冲及容量，失败时提供有界诊断。

##### 必填

true

### 返回值

#### result

##### 名称

result

##### 类型

int

##### 行为与约束

0成功发布；1源码诊断；2调用、资源或I/O失败。函数返回后临时VM/快照已释放，磁盘代保留。

### 失败方式

#### COMPILER_*

##### 错误码/代码

COMPILER_*

##### 行为与约束

规则与ws build一致；调用者保证C参数有效。

### 限制与注意

- 同步、不yield；不是业务即时编译接口。

### 具体示例

#### 测试控制面构建

##### 标题

测试控制面构建

##### 适用语言/范围

c

##### 错误码/代码

```c
char error[512];
const char *entries[] = {"app/unit.test.ws"};
int result = ws_compiler_build_project("modules", "modules/.ws-test", entries, 1, "test", error, sizeof error);
```

### 实现来源

src/compiler/compiler.h

### 适用语言/范围

C

### 实现状态

internal

### 源码溯源

- `src/compiler/compiler.h`；SHA-256 `59b8da7891186e55dd413550cd7a433e80d26317010a3ad95fbc61f9418f0131`；[实现归属](http://127.0.0.1:8770/p/ws/?node=language_compiler)。


---

## ws_compiler_build_project_report

实现状态：**internal**；契约来源：`docs/api/data/language_compiler.json`，条目 `c-ws-compiler-build-project-report`。

### 名称

ws_compiler_build_project_report

### 完整签名

int ws_compiler_build_project_report(const char *project, const char *out, const char *const *entries, size_t count, const char *profile, char **report_json, size_t *report_size, char *error, size_t error_size);

### 分类

内部 C 接口

### 用途

隔离构建并返回由调用者释放的编译JSON报告。

### 行为与约束

- 复用同一快照、预算及原子generation发布流程；不输出CLI报告，不执行业务源码。成功后out/current指向本次构建。
- 返回0或1时提供既有编译schema JSON，不打印console；调用者必须free(*report_json)。返回2时*report_json为NULL并通过error说明失败。报告长度由*report_size返回，不依赖调用者猜测长度。

### 参数

#### project

##### 名称

project

##### 类型

const char *

##### 行为与约束

借用有效输入根路径，调用期间存活。

##### 必填

true

#### out

##### 名称

out

##### 类型

const char *

##### 行为与约束

借用有效输出根路径；遵守WS输出所有权校验。

##### 必填

true

#### entries / count

##### 名称

entries / count

##### 类型

const char *const * / size_t

##### 行为与约束

借用count个入口；相对project，count=0使用profile默认入口。

##### 必填

true

#### profile

##### 名称

profile

##### 类型

const char *

##### 行为与约束

server、test、gen或run；run为严格独立脚本环境，在缺根metadata时于产物合成public，不写源目录。

##### 必填

true

#### report_json / report_size

##### 名称

report_json / report_size

##### 类型

char ** / size_t *

##### 必填

true

##### 行为与约束

有效输出指针；返回报告缓冲由本函数分配，调用者取得所有权并free；报告长为字节数。

#### error / error_size

##### 名称

error / error_size

##### 类型

char * / size_t

##### 行为与约束

调用者错误缓冲及容量，失败时提供有界诊断。

##### 必填

true

### 返回值

#### result

##### 名称

result

##### 类型

int

##### 行为与约束

0成功发布；1源码诊断；2调用、资源或I/O失败。函数返回后临时VM/快照已释放，磁盘代保留。

### 失败方式

#### COMPILER_*

##### 错误码/代码

COMPILER_*

##### 行为与约束

规则与ws build一致；调用者保证C参数有效。

### 限制与注意

- 同步、不yield；不是业务即时编译接口。

### 具体示例

#### 测试控制面构建

##### 标题

测试控制面构建

##### 适用语言/范围

c

##### 错误码/代码

```c
char error[512], *report = NULL; size_t size = 0;
int result = ws_compiler_build_project_report("modules", "modules/.ws-gen", NULL, 0, "gen", &report, &size, error, sizeof error);
/* Use report[0..size), then free(report). */
```

### 实现来源

src/compiler/compiler.h

### 适用语言/范围

C

### 实现状态

internal

### 源码溯源

- `src/compiler/compiler.h`；SHA-256 `59b8da7891186e55dd413550cd7a433e80d26317010a3ad95fbc61f9418f0131`；[实现归属](http://127.0.0.1:8770/p/ws/?node=language_compiler)。


