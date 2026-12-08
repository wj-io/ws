# 源码准备与不可变缓存：源码准备与缓存

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `WsCache / WsCacheLease / WsCachePruneOptions / WsCachePruneResult` — 底层缓存句柄、版本pin及清理参数/结果。（internal）
- `ws_cache_open` — 打开或创建私有代码缓存。（internal）
- `runtime.cache` — WS源码自动编译与启动缓存清理。（implemented）
- `ws_cache_close` — 释放句柄。（internal）
- `ws_compiler_prepare_source` — 从同一WS快照透明准备server代码代。（internal）
- `ws_cache_release` — 释放缓存pin/准备锁。（internal）
- `ws_cache_directory` — 查询规范化缓存根。（internal）
- `ws_cache_acquire` — 取得已验证代码代或独占准备槽。（internal）
- `ws_cache_generation` — 查询精确物理代码代。（internal）
- `ws_cache_output` — 查询编译器内部发布目录。（internal）
- `ws_cache_prune` — 有界清理未使用的缓存代码代。（internal）
- `ws_cache_publish` — 校验完整代后发布缓存并转为共享pin。（internal）

---

## WsCache / WsCacheLease / WsCachePruneOptions / WsCachePruneResult

实现状态：**internal**；契约来源：`docs/api/data/cache.json`，条目 `cache-types`。

### 名称

WsCache / WsCacheLease / WsCachePruneOptions / WsCachePruneResult

### 完整签名

opaque handles + bounded options/result

### 分类

源码准备与缓存

### 用途

底层缓存句柄、版本pin及清理参数/结果。

### 行为与约束

- WsCache只包含稳定目录句柄语义，操作期间必须保持有效；lease独立于cache句柄寿命，持有进程间锁，必须release。
- C参数无自动默认值；调用方填全，Runtime的默认值见cache启动配置。并发准备靠每键flock协调；清理使用独占条目锁且不等待。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/cache/cache.h

### 参数

#### options.max_bytes

##### 名称

options.max_bytes

##### 类型

uint64_t

##### 行为与约束

0关闭容量清理；按整个缓存根的generation内容字节估算配额。

##### 必填

true

#### options.max_age_seconds

##### 名称

options.max_age_seconds

##### 类型

uint64_t

##### 行为与约束

0关闭年龄清理；秒。

##### 必填

true

#### options.max_scan

##### 名称

options.max_scan

##### 类型

unsigned

##### 行为与约束

1..65536条候选。

##### 必填

true

#### options.max_delete

##### 名称

options.max_delete

##### 类型

unsigned

##### 行为与约束

0..65536条完整代码代；0只扫描。

##### 必填

true

#### options.budget_ms

##### 名称

options.budget_ms

##### 类型

unsigned

##### 行为与约束

1..60000毫秒软预算，不抢占内核IO。

##### 必填

true

#### options.clear

##### 名称

options.clear

##### 类型

bool

##### 行为与约束

true忽略年龄/容量条件，但仍受预算与锁保护。

##### 必填

true

### 返回值

#### result.scanned / deleted / freed_bytes / skipped_in_use / failed / total_bytes

##### 名称

result.scanned / deleted / freed_bytes / skipped_in_use / failed / total_bytes

##### 类型

uint64_t

##### 行为与约束

依次为本批扫描条目、完整删除数、实际释放文件字节、使用中跳过数、失败数、缓存根内剩余完整代码内容的账本估计字节。total_bytes不包含锁/元数据，不是精确磁盘占用；锁忙时未取得估计可为0。

##### 必填

true

#### result.more

##### 名称

result.more

##### 类型

bool

##### 行为与约束

本次预算/数量或其它清理器占用导致可能仍有待处理内容。

##### 必填

true

### 失败方式

#### CACHE_* / COMPILER_* / OUT_OF_MEMORY

##### 错误码/代码

CACHE_* / COMPILER_* / OUT_OF_MEMORY

##### 行为与约束

实际失败返回NULL/false/非零（C）或抛异常/返回ok=false（管理API）；错误文本有界，资源仍须按所有权释放。

### 限制与注意

- 缓存不是发行物；WS源码、依赖与编译器身份决定代码版本。修改源码不会自动替换正在运行的VM，不等于保留状态热更新。

### 具体示例

#### 宿主C调用片段；运行中在工作线程准备/清理

##### 标题

宿主C调用片段；运行中在工作线程准备/清理

##### 适用语言/范围

c

##### 错误码/代码

```c
char error[256];
WsCache *cache=ws_cache_open(NULL,error,sizeof error);
if(!cache){ fprintf(stderr,"%s\n",error); return 1; }
WsCacheLease *lease=NULL;
char generation[4096];
int status=ws_compiler_prepare_source("/srv/app/modules","app/main.ws",cache,
    &lease,generation,sizeof generation,error,sizeof error);
if(status) fprintf(stderr,"%s\n",error);
/* 成功时在所有使用generation的loader/VM关闭之后释放pin。 */
ws_cache_release(lease);
WsCachePruneOptions opts={.max_age_seconds=30*86400,.max_scan=128,
    .max_delete=16,.budget_ms=25};
WsCachePruneResult result;
if(!ws_cache_prune(cache,&opts,&result,error,sizeof error))
    fprintf(stderr,"%s\n",error); /* 宿主边界同时记录框架ERROR。 */
ws_cache_close(cache);
```

### aliases

- WsCache
- WsCacheLease
- WsCachePruneOptions
- WsCachePruneResult

### 源码溯源

- `src/cache/cache.h`；SHA-256 `0ceb09f557cb1c8ef5f358d092435d3db9702baa77c3faf45bd4e513393c8ee5`；[实现归属](http://127.0.0.1:8770/p/ws/?node=cache)。


---

## ws_cache_open

实现状态：**internal**；契约来源：`docs/api/data/cache.json`，条目 `cache-c-open`。

### 名称

ws_cache_open

### 完整签名

WsCache *ws_cache_open(const char *directory,char *error,size_t capacity)

### 分类

源码准备与缓存

### 用途

打开或创建私有代码缓存。

### 行为与约束

- 同步C接口，只操作宿主缓存，不进入业务VM。读写系统调用可能阻塞；运行中应由后台线程调用。取得锁最多等待10秒（acquire），prune锁非等待。资源所有权及部分失败语义见类型与签名。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/cache/cache.h

### 参数

#### directory

##### 名称

directory

##### 类型

const char*

##### 行为与约束

NULL/空按环境与系统默认；完整非空路径不得含NUL，最终目录必须私有且非符号链接。

##### 必填

false

#### error / capacity

##### 名称

error / capacity

##### 类型

char* / size_t

##### 行为与约束

调用方有界错误缓冲区及容量。

##### 必填

true

### 返回值

#### cache

##### 名称

cache

##### 类型

WsCache*|NULL

##### 行为与约束

成功句柄，调用方close；失败NULL。

##### 必填

true

### 失败方式

#### CACHE_* / COMPILER_* / OUT_OF_MEMORY

##### 错误码/代码

CACHE_* / COMPILER_* / OUT_OF_MEMORY

##### 行为与约束

实际失败返回NULL/false/非零（C）或抛异常/返回ok=false（管理API）；错误文本有界，资源仍须按所有权释放。

### 限制与注意

- 缓存不是发行物；WS源码、依赖与编译器身份决定代码版本。修改源码不会自动替换正在运行的VM，不等于保留状态热更新。

### 具体示例

#### 宿主C调用片段；运行中在工作线程准备/清理

##### 标题

宿主C调用片段；运行中在工作线程准备/清理

##### 适用语言/范围

c

##### 错误码/代码

```c
char error[256];
WsCache *cache=ws_cache_open(NULL,error,sizeof error);
if(!cache){ fprintf(stderr,"%s\n",error); return 1; }
WsCacheLease *lease=NULL;
char generation[4096];
int status=ws_compiler_prepare_source("/srv/app/modules","app/main.ws",cache,
    &lease,generation,sizeof generation,error,sizeof error);
if(status) fprintf(stderr,"%s\n",error);
/* 成功时在所有使用generation的loader/VM关闭之后释放pin。 */
ws_cache_release(lease);
WsCachePruneOptions opts={.max_age_seconds=30*86400,.max_scan=128,
    .max_delete=16,.budget_ms=25};
WsCachePruneResult result;
if(!ws_cache_prune(cache,&opts,&result,error,sizeof error))
    fprintf(stderr,"%s\n",error); /* 宿主边界同时记录框架ERROR。 */
ws_cache_close(cache);
```

### 源码溯源

- `src/cache/cache.h`；SHA-256 `0ceb09f557cb1c8ef5f358d092435d3db9702baa77c3faf45bd4e513393c8ee5`；[实现归属](http://127.0.0.1:8770/p/ws/?node=cache)。


---

## runtime.cache

实现状态：**implemented**；契约来源：`docs/api/data/cache.json`，条目 `cache-startup`。

### 名称

runtime.cache

### 完整签名

cache={directory?,prune_on_start?,max_bytes?,max_age_days?,max_scan?,max_delete?,budget_ms?}

### 分类

源码准备与缓存

### 用途

WS源码自动编译与启动缓存清理。

### 行为与约束

- 普通WS入口首次使用时在后台单槽准备，状态LOADING，成功后创建独立VM并初始化；module.load仍yield等待READY，module.start/spawn返回接纳名称。多个实例可复用验证过的不可变代码代，VM不共享Lua闭包或表。
- 源码采用编译器双次快照捕获，项目WS/WD/package元数据、入口、server profile和编译器/SDK/catalog构建身份组成缓存键；缓存内容证明和WSMP1完整性校验成功才复用。缓存损坏重建；新源码编译失败不回退旧缓存，报告指向原WS文件。编译不会执行业务入口或gen指令。
- 启动、动态目录module.load与普通源码restart共用准备链。restart_sources的显式兼容构建规则仍保留；未登记源码映射的普通源码项目也会自动重新准备。准备失败保留旧READY实例，关闭/新init按既有生命周期语义。
- 目录必须为当前用户所有且根目录私有（0700），不允许组/其他用户读写访问；缓存条目有所有权标记，清理不跟随符号链接。活跃VM和准备任务持有共享/独占flock，跨进程清理尝试独占锁，忙则跳过；崩溃后内核释放锁。
- complete仅在完整编译代已发布且内容证明校验后原子发布；不完整目录由下次清理处理。清理有界、best effort；目录元数据/系统调用耗时不是硬抢占限制。

### 实现状态

implemented

### 适用语言/范围

WS / Lua兼容

### 实现来源

src/cache/runtime_adapter.inc

### 参数

#### source_root

##### 名称

source_root

##### 类型

string

##### 行为与约束

指向WS源码项目目录，相对CONFIG目录；默认.。entry_script保持原始WS路径。显式编译代/兼容Lua入口仍按原loader契约使用。

##### 必填

false

#### --cache-dir

##### 名称

--cache-dir

##### 类型

PATH

##### 行为与约束

CLI最高优先级，路径相对进程cwd；环境WS_CACHE_DIR次于配置directory。

##### 必填

false

#### cache.directory

##### 名称

cache.directory

##### 类型

string

##### 行为与约束

可选，CONFIG目录相对或绝对；优先级CLI >配置>WS_CACHE_DIR>OS默认。不得与源码项目互相包含。

##### 必填

false

#### cache.prune_on_start

##### 名称

cache.prune_on_start

##### 类型

boolean

##### 行为与约束

默认true；全局配置与日志初始化后、module启动前清理。清理失败ERROR但缓存可用时继续启动，缓存创建失败终止启动。

##### 必填

false

#### cache.max_bytes

##### 名称

cache.max_bytes

##### 类型

integer

##### 行为与约束

默认1073741824（1GiB），0关闭，最大1099511627776；缓存根内全部项目的完整代码代内容字节估算配额，非全局硬磁盘上限。

##### 必填

false

#### cache.max_age_days

##### 名称

cache.max_age_days

##### 类型

integer

##### 行为与约束

默认30，0关闭，最大36500；按complete元数据mtime/86400秒计算，cache命中刷新mtime。

##### 必填

false

#### cache.max_scan

##### 名称

cache.max_scan

##### 类型

integer

##### 行为与约束

默认128，1..65536；本批候选数量。扫描游标在缓存内保存。

##### 必填

false

#### cache.max_delete

##### 名称

cache.max_delete

##### 类型

integer

##### 行为与约束

默认16，0..65536；本批最多完整删除的代码代数。

##### 必填

false

#### cache.budget_ms

##### 名称

cache.budget_ms

##### 类型

integer

##### 行为与约束

默认25，1..60000毫秒，软耗时预算；不能抢占阻塞的文件系统系统调用。

##### 必填

false

### 返回值

#### cache directory

##### 名称

cache directory

##### 类型

path

##### 行为与约束

macOS默认HOME/Library/Caches/ws；Linux默认XDG_CACHE_HOME/ws或HOME/.cache/ws。entries/<SHA256>/compiled/.ws-generations/<build_id>存放内部代码与WSMP1，locks保存进程间锁；用户不处理Lua/current。

##### 必填

true

### 失败方式

#### CACHE_* / COMPILER_* / OUT_OF_MEMORY

##### 错误码/代码

CACHE_* / COMPILER_* / OUT_OF_MEMORY

##### 行为与约束

实际失败返回NULL/false/非零（C）或抛异常/返回ok=false（管理API）；错误文本有界，资源仍须按所有权释放。

### 限制与注意

- 缓存不是发行物；WS源码、依赖与编译器身份决定代码版本。修改源码不会自动替换正在运行的VM，不等于保留状态热更新。
- 清理作用于所选缓存根的所有项目。容量账本在发布/删除时协调更新，缺失/损坏时最多65536条元数据有界重建；容量是代码内容估计，不是硬磁盘限额，配额超出或单次未清完可继续显式调用。稳定锁文件保留以避免跨进程锁inode竞争。

### 具体示例

#### 使用方式；管理调用只能在管理实例任务中执行

##### 标题

使用方式；管理调用只能在管理实例任务中执行

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- runtime.ws
return {source_root="modules",cache={max_age_days=30,prune_on_start=true},modules={app={entry_script="app/main.ws"}},start={{name="app"}}}
```

### 源码溯源

- `src/cache/runtime_adapter.inc`；SHA-256 `6b7f63e71157fd588728fec1fadded24c217a2f832d960b647205b5e0f372363`；[实现归属](http://127.0.0.1:8770/p/ws/?node=cache)。


---

## ws_cache_close

实现状态：**internal**；契约来源：`docs/api/data/cache.json`，条目 `cache-c-close`。

### 名称

ws_cache_close

### 完整签名

void ws_cache_close(WsCache *cache)

### 分类

源码准备与缓存

### 用途

释放句柄。

### 行为与约束

- 同步C接口，不进入业务VM、不等待文件锁；借用字符串的寿命及句柄释放顺序见参数与返回值。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/cache/cache.h

### 参数

#### cache

##### 名称

cache

##### 类型

WsCache*|NULL

##### 行为与约束

所有使用该句柄的操作完成后调用；NULL可接受。

##### 必填

true

### 返回值



### 失败方式



### 限制与注意

- 缓存不是发行物；WS源码、依赖与编译器身份决定代码版本。修改源码不会自动替换正在运行的VM，不等于保留状态热更新。

### 具体示例

#### 宿主C调用片段；运行中在工作线程准备/清理

##### 标题

宿主C调用片段；运行中在工作线程准备/清理

##### 适用语言/范围

c

##### 错误码/代码

```c
char error[256];
WsCache *cache=ws_cache_open(NULL,error,sizeof error);
if(!cache){ fprintf(stderr,"%s\n",error); return 1; }
WsCacheLease *lease=NULL;
char generation[4096];
int status=ws_compiler_prepare_source("/srv/app/modules","app/main.ws",cache,
    &lease,generation,sizeof generation,error,sizeof error);
if(status) fprintf(stderr,"%s\n",error);
/* 成功时在所有使用generation的loader/VM关闭之后释放pin。 */
ws_cache_release(lease);
WsCachePruneOptions opts={.max_age_seconds=30*86400,.max_scan=128,
    .max_delete=16,.budget_ms=25};
WsCachePruneResult result;
if(!ws_cache_prune(cache,&opts,&result,error,sizeof error))
    fprintf(stderr,"%s\n",error); /* 宿主边界同时记录框架ERROR。 */
ws_cache_close(cache);
```

### 源码溯源

- `src/cache/cache.h`；SHA-256 `0ceb09f557cb1c8ef5f358d092435d3db9702baa77c3faf45bd4e513393c8ee5`；[实现归属](http://127.0.0.1:8770/p/ws/?node=cache)。


---

## ws_compiler_prepare_source

实现状态：**internal**；契约来源：`docs/api/data/cache.json`，条目 `cache-compiler-prepare`。

### 名称

ws_compiler_prepare_source

### 完整签名

int ws_compiler_prepare_source(const char *project,const char *entry,WsCache *cache,WsCacheLease **lease,char *out_root,size_t root_capacity,char *error,size_t error_capacity)

### 分类

源码准备与缓存

### 用途

从同一WS快照透明准备server代码代。

### 行为与约束

- 纯编译准备，不执行入口或gen；命中使用内容证明校验，未命中从捕获的同一份源码生成代码、映射及manifest，成功后pin精确物理代。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/compiler/compiler.h

### 参数

#### project / entry

##### 名称

project / entry

##### 类型

const char*

##### 行为与约束

真实WS项目根与相对普通.ws入口，不接受test/gen入口。

##### 必填

true

#### cache

##### 名称

cache

##### 类型

WsCache*

##### 行为与约束

稳定缓存句柄；与项目根不互相包含。

##### 必填

true

#### lease

##### 名称

lease

##### 类型

WsCacheLease**

##### 行为与约束

输出pin，失败NULL；成功调用方release。

##### 必填

true

#### out_root / root_capacity

##### 名称

out_root / root_capacity

##### 类型

char* / size_t

##### 行为与约束

精确物理代目录缓冲，非业务source_root。

##### 必填

true

#### error / error_capacity

##### 名称

error / error_capacity

##### 类型

char* / size_t

##### 行为与约束

有界WS诊断/基础设施错误。

##### 必填

true

### 返回值

#### status

##### 名称

status

##### 类型

int

##### 行为与约束

0成功；1编译诊断；2调用/IO/预算失败。独立编译VM默认128MiB/10秒，文件/输出预算沿原编译器契约。

##### 必填

true

### 失败方式

#### CACHE_* / COMPILER_* / OUT_OF_MEMORY

##### 错误码/代码

CACHE_* / COMPILER_* / OUT_OF_MEMORY

##### 行为与约束

实际失败返回NULL/false/非零（C）或抛异常/返回ok=false（管理API）；错误文本有界，资源仍须按所有权释放。

### 限制与注意

- 缓存不是发行物；WS源码、依赖与编译器身份决定代码版本。修改源码不会自动替换正在运行的VM，不等于保留状态热更新。

### 具体示例

#### 宿主C调用片段；运行中在工作线程准备/清理

##### 标题

宿主C调用片段；运行中在工作线程准备/清理

##### 适用语言/范围

c

##### 错误码/代码

```c
char error[256];
WsCache *cache=ws_cache_open(NULL,error,sizeof error);
if(!cache){ fprintf(stderr,"%s\n",error); return 1; }
WsCacheLease *lease=NULL;
char generation[4096];
int status=ws_compiler_prepare_source("/srv/app/modules","app/main.ws",cache,
    &lease,generation,sizeof generation,error,sizeof error);
if(status) fprintf(stderr,"%s\n",error);
/* 成功时在所有使用generation的loader/VM关闭之后释放pin。 */
ws_cache_release(lease);
WsCachePruneOptions opts={.max_age_seconds=30*86400,.max_scan=128,
    .max_delete=16,.budget_ms=25};
WsCachePruneResult result;
if(!ws_cache_prune(cache,&opts,&result,error,sizeof error))
    fprintf(stderr,"%s\n",error); /* 宿主边界同时记录框架ERROR。 */
ws_cache_close(cache);
```

### 源码溯源

- `src/compiler/compiler.h`；SHA-256 `59b8da7891186e55dd413550cd7a433e80d26317010a3ad95fbc61f9418f0131`；[实现归属](http://127.0.0.1:8770/p/ws/?node=language_compiler)。


---

## ws_cache_release

实现状态：**internal**；契约来源：`docs/api/data/cache.json`，条目 `cache-c-release`。

### 名称

ws_cache_release

### 完整签名

void ws_cache_release(WsCacheLease *lease)

### 分类

源码准备与缓存

### 用途

释放缓存pin/准备锁。

### 行为与约束

- 同步C接口，不进入业务VM、不等待文件锁；借用字符串的寿命及句柄释放顺序见参数与返回值。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/cache/cache.h

### 参数

#### lease

##### 名称

lease

##### 类型

WsCacheLease*|NULL

##### 行为与约束

可NULL；不删除代码，关闭fd，lease只能释放一次。

##### 必填

true

### 返回值



### 失败方式



### 限制与注意

- 缓存不是发行物；WS源码、依赖与编译器身份决定代码版本。修改源码不会自动替换正在运行的VM，不等于保留状态热更新。

### 具体示例

#### 宿主C调用片段；运行中在工作线程准备/清理

##### 标题

宿主C调用片段；运行中在工作线程准备/清理

##### 适用语言/范围

c

##### 错误码/代码

```c
char error[256];
WsCache *cache=ws_cache_open(NULL,error,sizeof error);
if(!cache){ fprintf(stderr,"%s\n",error); return 1; }
WsCacheLease *lease=NULL;
char generation[4096];
int status=ws_compiler_prepare_source("/srv/app/modules","app/main.ws",cache,
    &lease,generation,sizeof generation,error,sizeof error);
if(status) fprintf(stderr,"%s\n",error);
/* 成功时在所有使用generation的loader/VM关闭之后释放pin。 */
ws_cache_release(lease);
WsCachePruneOptions opts={.max_age_seconds=30*86400,.max_scan=128,
    .max_delete=16,.budget_ms=25};
WsCachePruneResult result;
if(!ws_cache_prune(cache,&opts,&result,error,sizeof error))
    fprintf(stderr,"%s\n",error); /* 宿主边界同时记录框架ERROR。 */
ws_cache_close(cache);
```

### 源码溯源

- `src/cache/cache.h`；SHA-256 `0ceb09f557cb1c8ef5f358d092435d3db9702baa77c3faf45bd4e513393c8ee5`；[实现归属](http://127.0.0.1:8770/p/ws/?node=cache)。


---

## ws_cache_directory

实现状态：**internal**；契约来源：`docs/api/data/cache.json`，条目 `cache-c-directory`。

### 名称

ws_cache_directory

### 完整签名

const char *ws_cache_directory(const WsCache *cache)

### 分类

源码准备与缓存

### 用途

查询规范化缓存根。

### 行为与约束

- 同步C接口，不进入业务VM、不等待文件锁；借用字符串的寿命及句柄释放顺序见参数与返回值。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/cache/cache.h

### 参数

#### cache

##### 名称

cache

##### 类型

WsCache*|NULL

##### 行为与约束

缓存句柄。

##### 必填

true

### 返回值

#### directory

##### 名称

directory

##### 类型

const char*|NULL

##### 行为与约束

借用字符串，cache关闭后失效；不读FS。

##### 必填

true

### 失败方式



### 限制与注意

- 缓存不是发行物；WS源码、依赖与编译器身份决定代码版本。修改源码不会自动替换正在运行的VM，不等于保留状态热更新。

### 具体示例

#### 宿主C调用片段；运行中在工作线程准备/清理

##### 标题

宿主C调用片段；运行中在工作线程准备/清理

##### 适用语言/范围

c

##### 错误码/代码

```c
char error[256];
WsCache *cache=ws_cache_open(NULL,error,sizeof error);
if(!cache){ fprintf(stderr,"%s\n",error); return 1; }
WsCacheLease *lease=NULL;
char generation[4096];
int status=ws_compiler_prepare_source("/srv/app/modules","app/main.ws",cache,
    &lease,generation,sizeof generation,error,sizeof error);
if(status) fprintf(stderr,"%s\n",error);
/* 成功时在所有使用generation的loader/VM关闭之后释放pin。 */
ws_cache_release(lease);
WsCachePruneOptions opts={.max_age_seconds=30*86400,.max_scan=128,
    .max_delete=16,.budget_ms=25};
WsCachePruneResult result;
if(!ws_cache_prune(cache,&opts,&result,error,sizeof error))
    fprintf(stderr,"%s\n",error); /* 宿主边界同时记录框架ERROR。 */
ws_cache_close(cache);
```

### 源码溯源

- `src/cache/cache.h`；SHA-256 `0ceb09f557cb1c8ef5f358d092435d3db9702baa77c3faf45bd4e513393c8ee5`；[实现归属](http://127.0.0.1:8770/p/ws/?node=cache)。


---

## ws_cache_acquire

实现状态：**internal**；契约来源：`docs/api/data/cache.json`，条目 `cache-c-acquire`。

### 名称

ws_cache_acquire

### 完整签名

WsCacheLease *ws_cache_acquire(WsCache *cache,const char *key,bool *hit,char *error,size_t capacity)

### 分类

源码准备与缓存

### 用途

取得已验证代码代或独占准备槽。

### 行为与约束

- 同步C接口，只操作宿主缓存，不进入业务VM。读写系统调用可能阻塞；运行中应由后台线程调用。取得锁最多等待10秒（acquire），prune锁非等待。资源所有权及部分失败语义见类型与签名。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/cache/cache.h

### 参数

#### cache

##### 名称

cache

##### 类型

WsCache*

##### 行为与约束

稳定缓存句柄。

##### 必填

true

#### key

##### 名称

key

##### 类型

const char*

##### 行为与约束

64字符小写SHA256。

##### 必填

true

#### hit

##### 名称

hit

##### 类型

bool*

##### 行为与约束

输出是否命中完整有效代。

##### 必填

true

#### error / capacity

##### 名称

error / capacity

##### 类型

char* / size_t

##### 行为与约束

错误缓冲。

##### 必填

true

### 返回值

#### lease

##### 名称

lease

##### 类型

WsCacheLease*|NULL

##### 行为与约束

命中持共享pin；未命中持独占锁，调用方编译后publish或失败release。

##### 必填

true

### 失败方式

#### CACHE_* / COMPILER_* / OUT_OF_MEMORY

##### 错误码/代码

CACHE_* / COMPILER_* / OUT_OF_MEMORY

##### 行为与约束

实际失败返回NULL/false/非零（C）或抛异常/返回ok=false（管理API）；错误文本有界，资源仍须按所有权释放。

### 限制与注意

- 缓存不是发行物；WS源码、依赖与编译器身份决定代码版本。修改源码不会自动替换正在运行的VM，不等于保留状态热更新。

### 具体示例

#### 宿主C调用片段；运行中在工作线程准备/清理

##### 标题

宿主C调用片段；运行中在工作线程准备/清理

##### 适用语言/范围

c

##### 错误码/代码

```c
char error[256];
WsCache *cache=ws_cache_open(NULL,error,sizeof error);
if(!cache){ fprintf(stderr,"%s\n",error); return 1; }
WsCacheLease *lease=NULL;
char generation[4096];
int status=ws_compiler_prepare_source("/srv/app/modules","app/main.ws",cache,
    &lease,generation,sizeof generation,error,sizeof error);
if(status) fprintf(stderr,"%s\n",error);
/* 成功时在所有使用generation的loader/VM关闭之后释放pin。 */
ws_cache_release(lease);
WsCachePruneOptions opts={.max_age_seconds=30*86400,.max_scan=128,
    .max_delete=16,.budget_ms=25};
WsCachePruneResult result;
if(!ws_cache_prune(cache,&opts,&result,error,sizeof error))
    fprintf(stderr,"%s\n",error); /* 宿主边界同时记录框架ERROR。 */
ws_cache_close(cache);
```

### 源码溯源

- `src/cache/cache.h`；SHA-256 `0ceb09f557cb1c8ef5f358d092435d3db9702baa77c3faf45bd4e513393c8ee5`；[实现归属](http://127.0.0.1:8770/p/ws/?node=cache)。


---

## ws_cache_generation

实现状态：**internal**；契约来源：`docs/api/data/cache.json`，条目 `cache-c-generation`。

### 名称

ws_cache_generation

### 完整签名

const char *ws_cache_generation(const WsCacheLease *lease)

### 分类

源码准备与缓存

### 用途

查询精确物理代码代。

### 行为与约束

- 同步C接口，不进入业务VM、不等待文件锁；借用字符串的寿命及句柄释放顺序见参数与返回值。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/cache/cache.h

### 参数

#### lease

##### 名称

lease

##### 类型

WsCacheLease*

##### 行为与约束

有效命中或已publish的lease。

##### 必填

true

### 返回值

#### path

##### 名称

path

##### 类型

const char*

##### 行为与约束

lease持有的精确物理目录；不跟随current，release后失效。

##### 必填

true

### 失败方式



### 限制与注意

- 缓存不是发行物；WS源码、依赖与编译器身份决定代码版本。修改源码不会自动替换正在运行的VM，不等于保留状态热更新。

### 具体示例

#### 宿主C调用片段；运行中在工作线程准备/清理

##### 标题

宿主C调用片段；运行中在工作线程准备/清理

##### 适用语言/范围

c

##### 错误码/代码

```c
char error[256];
WsCache *cache=ws_cache_open(NULL,error,sizeof error);
if(!cache){ fprintf(stderr,"%s\n",error); return 1; }
WsCacheLease *lease=NULL;
char generation[4096];
int status=ws_compiler_prepare_source("/srv/app/modules","app/main.ws",cache,
    &lease,generation,sizeof generation,error,sizeof error);
if(status) fprintf(stderr,"%s\n",error);
/* 成功时在所有使用generation的loader/VM关闭之后释放pin。 */
ws_cache_release(lease);
WsCachePruneOptions opts={.max_age_seconds=30*86400,.max_scan=128,
    .max_delete=16,.budget_ms=25};
WsCachePruneResult result;
if(!ws_cache_prune(cache,&opts,&result,error,sizeof error))
    fprintf(stderr,"%s\n",error); /* 宿主边界同时记录框架ERROR。 */
ws_cache_close(cache);
```

### 源码溯源

- `src/cache/cache.h`；SHA-256 `0ceb09f557cb1c8ef5f358d092435d3db9702baa77c3faf45bd4e513393c8ee5`；[实现归属](http://127.0.0.1:8770/p/ws/?node=cache)。


---

## ws_cache_output

实现状态：**internal**；契约来源：`docs/api/data/cache.json`，条目 `cache-c-output`。

### 名称

ws_cache_output

### 完整签名

const char *ws_cache_output(const WsCacheLease *lease)

### 分类

源码准备与缓存

### 用途

查询编译器内部发布目录。

### 行为与约束

- 同步C接口，不进入业务VM、不等待文件锁；借用字符串的寿命及句柄释放顺序见参数与返回值。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/cache/cache.h

### 参数

#### lease

##### 名称

lease

##### 类型

WsCacheLease*

##### 行为与约束

必填有效lease。

##### 必填

true

### 返回值

#### path

##### 名称

path

##### 类型

const char*

##### 行为与约束

借用字符串，到release为止；只供内部编译器使用。

##### 必填

true

### 失败方式



### 限制与注意

- 缓存不是发行物；WS源码、依赖与编译器身份决定代码版本。修改源码不会自动替换正在运行的VM，不等于保留状态热更新。

### 具体示例

#### 宿主C调用片段；运行中在工作线程准备/清理

##### 标题

宿主C调用片段；运行中在工作线程准备/清理

##### 适用语言/范围

c

##### 错误码/代码

```c
char error[256];
WsCache *cache=ws_cache_open(NULL,error,sizeof error);
if(!cache){ fprintf(stderr,"%s\n",error); return 1; }
WsCacheLease *lease=NULL;
char generation[4096];
int status=ws_compiler_prepare_source("/srv/app/modules","app/main.ws",cache,
    &lease,generation,sizeof generation,error,sizeof error);
if(status) fprintf(stderr,"%s\n",error);
/* 成功时在所有使用generation的loader/VM关闭之后释放pin。 */
ws_cache_release(lease);
WsCachePruneOptions opts={.max_age_seconds=30*86400,.max_scan=128,
    .max_delete=16,.budget_ms=25};
WsCachePruneResult result;
if(!ws_cache_prune(cache,&opts,&result,error,sizeof error))
    fprintf(stderr,"%s\n",error); /* 宿主边界同时记录框架ERROR。 */
ws_cache_close(cache);
```

### 源码溯源

- `src/cache/cache.h`；SHA-256 `0ceb09f557cb1c8ef5f358d092435d3db9702baa77c3faf45bd4e513393c8ee5`；[实现归属](http://127.0.0.1:8770/p/ws/?node=cache)。


---

## ws_cache_prune

实现状态：**internal**；契约来源：`docs/api/data/cache.json`，条目 `cache-c-prune`。

### 名称

ws_cache_prune

### 完整签名

bool ws_cache_prune(WsCache *cache,const WsCachePruneOptions *options,WsCachePruneResult *result,char *error,size_t capacity)

### 分类

源码准备与缓存

### 用途

有界清理未使用的缓存代码代。

### 行为与约束

- 同步C接口，只操作宿主缓存，不进入业务VM。读写系统调用可能阻塞；运行中应由后台线程调用。取得锁最多等待10秒（acquire），prune锁非等待。资源所有权及部分失败语义见类型与签名。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/cache/cache.h

### 参数

#### cache

##### 名称

cache

##### 类型

WsCache*

##### 行为与约束

调用期间有效。

##### 必填

true

#### options

##### 名称

options

##### 类型

const WsCachePruneOptions*

##### 行为与约束

所有字段必填，范围见类型条目。

##### 必填

true

#### result

##### 名称

result

##### 类型

WsCachePruneResult*

##### 行为与约束

必填，调用开始归零，部分失败仍保留实际进度。

##### 必填

true

#### error / capacity

##### 名称

error / capacity

##### 类型

char* / size_t

##### 行为与约束

错误缓冲。

##### 必填

true

### 返回值

#### ok

##### 名称

ok

##### 类型

bool

##### 行为与约束

false为实际失败；预算未完成/锁忙是正常控制流，结果more或skipped_in_use。

##### 必填

true

### 失败方式

#### CACHE_* / COMPILER_* / OUT_OF_MEMORY

##### 错误码/代码

CACHE_* / COMPILER_* / OUT_OF_MEMORY

##### 行为与约束

实际失败返回NULL/false/非零（C）或抛异常/返回ok=false（管理API）；错误文本有界，资源仍须按所有权释放。

### 限制与注意

- 缓存不是发行物；WS源码、依赖与编译器身份决定代码版本。修改源码不会自动替换正在运行的VM，不等于保留状态热更新。

### 具体示例

#### 宿主C调用片段；运行中在工作线程准备/清理

##### 标题

宿主C调用片段；运行中在工作线程准备/清理

##### 适用语言/范围

c

##### 错误码/代码

```c
char error[256];
WsCache *cache=ws_cache_open(NULL,error,sizeof error);
if(!cache){ fprintf(stderr,"%s\n",error); return 1; }
WsCacheLease *lease=NULL;
char generation[4096];
int status=ws_compiler_prepare_source("/srv/app/modules","app/main.ws",cache,
    &lease,generation,sizeof generation,error,sizeof error);
if(status) fprintf(stderr,"%s\n",error);
/* 成功时在所有使用generation的loader/VM关闭之后释放pin。 */
ws_cache_release(lease);
WsCachePruneOptions opts={.max_age_seconds=30*86400,.max_scan=128,
    .max_delete=16,.budget_ms=25};
WsCachePruneResult result;
if(!ws_cache_prune(cache,&opts,&result,error,sizeof error))
    fprintf(stderr,"%s\n",error); /* 宿主边界同时记录框架ERROR。 */
ws_cache_close(cache);
```

### 源码溯源

- `src/cache/cache.h`；SHA-256 `0ceb09f557cb1c8ef5f358d092435d3db9702baa77c3faf45bd4e513393c8ee5`；[实现归属](http://127.0.0.1:8770/p/ws/?node=cache)。


---

## ws_cache_publish

实现状态：**internal**；契约来源：`docs/api/data/cache.json`，条目 `cache-c-publish`。

### 名称

ws_cache_publish

### 完整签名

bool ws_cache_publish(WsCacheLease *lease,const char *build_id,char *error,size_t capacity)

### 分类

源码准备与缓存

### 用途

校验完整代后发布缓存并转为共享pin。

### 行为与约束

- 同步C接口，只操作宿主缓存，不进入业务VM。读写系统调用可能阻塞；运行中应由后台线程调用。取得锁最多等待10秒（acquire），prune锁非等待。资源所有权及部分失败语义见类型与签名。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/cache/cache.h

### 参数

#### lease

##### 名称

lease

##### 类型

WsCacheLease*

##### 行为与约束

未命中的独占lease。

##### 必填

true

#### build_id

##### 名称

build_id

##### 类型

const char*

##### 行为与约束

编译器发布的64字符SHA256，必须对应output/.ws-generations目录。

##### 必填

true

#### error / capacity

##### 名称

error / capacity

##### 类型

char* / size_t

##### 行为与约束

错误缓冲。

##### 必填

true

### 返回值

#### ok

##### 名称

ok

##### 类型

bool

##### 行为与约束

成功可加载generation；失败不得执行候选，调用方release，不回滚已写入内部文件。

##### 必填

true

### 失败方式

#### CACHE_* / COMPILER_* / OUT_OF_MEMORY

##### 错误码/代码

CACHE_* / COMPILER_* / OUT_OF_MEMORY

##### 行为与约束

实际失败返回NULL/false/非零（C）或抛异常/返回ok=false（管理API）；错误文本有界，资源仍须按所有权释放。

### 限制与注意

- 缓存不是发行物；WS源码、依赖与编译器身份决定代码版本。修改源码不会自动替换正在运行的VM，不等于保留状态热更新。

### 具体示例

#### 宿主C调用片段；运行中在工作线程准备/清理

##### 标题

宿主C调用片段；运行中在工作线程准备/清理

##### 适用语言/范围

c

##### 错误码/代码

```c
char error[256];
WsCache *cache=ws_cache_open(NULL,error,sizeof error);
if(!cache){ fprintf(stderr,"%s\n",error); return 1; }
WsCacheLease *lease=NULL;
char generation[4096];
int status=ws_compiler_prepare_source("/srv/app/modules","app/main.ws",cache,
    &lease,generation,sizeof generation,error,sizeof error);
if(status) fprintf(stderr,"%s\n",error);
/* 成功时在所有使用generation的loader/VM关闭之后释放pin。 */
ws_cache_release(lease);
WsCachePruneOptions opts={.max_age_seconds=30*86400,.max_scan=128,
    .max_delete=16,.budget_ms=25};
WsCachePruneResult result;
if(!ws_cache_prune(cache,&opts,&result,error,sizeof error))
    fprintf(stderr,"%s\n",error); /* 宿主边界同时记录框架ERROR。 */
ws_cache_close(cache);
```

### 源码溯源

- `src/cache/cache.h`；SHA-256 `0ceb09f557cb1c8ef5f358d092435d3db9702baa77c3faf45bd4e513393c8ee5`；[实现归属](http://127.0.0.1:8770/p/ws/?node=cache)。


