# 管理能力与目标 VM 执行：内部C接口

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws_compiler_compile_admin` — 只在隔离编译VM中编译管理脚本，不执行入口。（internal）
- `ws_compiler_admin_clear` — 释放管理编译产物并清零结构。（internal）
- `ws_loader_clear_admin` — VM关闭后释放该VM的管理来源附件并恢复额度。（internal）
- `ws_runtime_admin_jobs_live_for_testing` — 故障测试检查原生管理请求的归属回收。（internal）
- `ws_loader_load_admin` — 挂接目标owner的管理来源并仅装载函数，不执行。（internal）
- `WsAdminCompiled` — 封存管理脚本编译产物、真实WS映射和诊断。（internal）

---

## ws_compiler_compile_admin

实现状态：**internal**；契约来源：`docs/api/data/admin.json`，条目 `c-admin-compile`。

### 名称

ws_compiler_compile_admin

### 完整签名

int ws_compiler_compile_admin(name, source, size, out, error, error_size)

### 分类

内部C接口

### 用途

只在隔离编译VM中编译管理脚本，不执行入口。

### 行为与约束

- 内部动态管理profile保留WS语法、显式类型、已知SDK检查；未知目标全局/项目import按动态边界处理。普通CLI的check/build不能选择该profile。
- 不读取项目磁盘、不执行编译期import、不发布generation。编译VM堆上限128MiB，Lua hook墙钟预算1000ms；不承诺抢占阻塞原生代码。

### 参数

#### name

##### 名称

name

##### 类型

const char *

##### 必填

true

##### 行为与约束

唯一普通相对.ws来源身份，最长512字节，不能使用测试/生成/声明后缀。

#### source / size

##### 名称

source / size

##### 类型

const char * / size_t

##### 必填

true

##### 行为与约束

封存WS字节及长度，最多64KiB。

#### out

##### 名称

out

##### 类型

WsAdminCompiled *

##### 必填

true

##### 行为与约束

初始化为0的产物接收结构，调用者总要clear。

#### error / error_size

##### 名称

error / error_size

##### 类型

char * / size_t

##### 必填

true

##### 行为与约束

调用/资源失败说明的接收缓冲及容量。

### 返回值

#### status

##### 名称

status

##### 类型

int

##### 行为与约束

0成功；1源码诊断；2参数/资源失败。

### 失败方式



### 具体示例

#### 受控编译与装载

##### 标题

受控编译与装载

##### 适用语言/范围

c

##### 错误码/代码

```c
WsAdminCompiled compiled = {0};
int status = ws_compiler_compile_admin("ops/probe.ws", source, size,
    &compiled, error, sizeof error);
/* Schedule successful code in the authorized target VM. */
ws_compiler_admin_clear(&compiled);
```

### 限制与注意



### 实现来源

src/compiler/compiler.h

### 适用语言/范围

C

### 实现状态

internal

### 源码溯源

- `src/compiler/compiler.h`；SHA-256 `59b8da7891186e55dd413550cd7a433e80d26317010a3ad95fbc61f9418f0131`；[实现归属](http://127.0.0.1:8770/p/ws/?node=language_compiler)。


---

## ws_compiler_admin_clear

实现状态：**internal**；契约来源：`docs/api/data/admin.json`，条目 `c-admin-compile-clear`。

### 名称

ws_compiler_admin_clear

### 完整签名

void ws_compiler_admin_clear(WsAdminCompiled *result)

### 分类

内部C接口

### 用途

释放管理编译产物并清零结构。

### 行为与约束

- 释放code、map和诊断；无Lua执行、无yield。loader复制产物后即可调用。

### 参数

#### result

##### 名称

result

##### 类型

WsAdminCompiled *

##### 必填

true

##### 行为与约束

待释放结果，允许空结构。

### 返回值



### 失败方式



### 具体示例

#### 受控编译与装载

##### 标题

受控编译与装载

##### 适用语言/范围

c

##### 错误码/代码

```c
ws_compiler_admin_clear(&compiled);
```

### 限制与注意



### 实现来源

src/compiler/compiler.h

### 适用语言/范围

C

### 实现状态

internal

### 源码溯源

- `src/compiler/compiler.h`；SHA-256 `59b8da7891186e55dd413550cd7a433e80d26317010a3ad95fbc61f9418f0131`；[实现归属](http://127.0.0.1:8770/p/ws/?node=language_compiler)。


---

## ws_loader_clear_admin

实现状态：**internal**；契约来源：`docs/api/data/admin.json`，条目 `c-loader-admin-clear`。

### 名称

ws_loader_clear_admin

### 完整签名

void ws_loader_clear_admin(WsLoader *loader)

### 分类

内部C接口

### 用途

VM关闭后释放该VM的管理来源附件并恢复额度。

### 行为与约束

- 只能在该VM和全部coroutine关闭、debugger/profiler引用注销后调用；原始业务capture、指纹和项目计数不变。
- 释放来源附件，不分配内存、不访问Lua；旧请求exact tag之后查询为未知。重启的新incarnation可重新使用64条/4MiB附件额度。

### 参数

#### loader

##### 名称

loader

##### 类型

WsLoader *

##### 必填

true

##### 行为与约束

已关闭VM的loader，允许NULL。

### 返回值



### 失败方式



### 具体示例

#### 关闭次序

##### 标题

关闭次序

##### 适用语言/范围

c

##### 错误码/代码

```c
/* after lua_close and diagnostic observer invalidation */
ws_loader_clear_admin(loader);
```

### 限制与注意

- 不能为了腾出额度删除仍运行VM的来源；其留下的闭包可能继续使用这些映射和导入权限。

### 实现来源

src/loader/loader.h

### 适用语言/范围

C

### 实现状态

internal

### 源码溯源

- `src/loader/loader.h`；SHA-256 `2e8666bee6031f726cdba41c381fc853703f594f861e2a6abf632dfd038507aa`；[实现归属](http://127.0.0.1:8770/p/ws/?node=loader_provenance)。


---

## ws_runtime_admin_jobs_live_for_testing

实现状态：**internal**；契约来源：`docs/api/data/admin.json`，条目 `c-admin-live-test`。

### 名称

ws_runtime_admin_jobs_live_for_testing

### 完整签名

size_t ws_runtime_admin_jobs_live_for_testing(void)

### 分类

内部C接口

### 用途

故障测试检查原生管理请求的归属回收。

### 行为与约束

- 内部测试驱动使用的原生job header活跃计数，不向WS业务API导出，也不提供module内存统计。
- 每次完整runtime退出后应为0；故障注入同时检查Lua分配和原生请求ledger，避免Lua finalizer因OOM被跳过后漏释放libc资源。

### 参数



### 返回值

#### live_jobs

##### 名称

live_jobs

##### 类型

size_t

##### 行为与约束

该runtime实现的原生管理请求header活跃数。

### 失败方式



### 具体示例

#### 永久OOM回归

##### 标题

永久OOM回归

##### 适用语言/范围

c

##### 错误码/代码

```c
extern size_t ws_runtime_admin_jobs_live_for_testing(void);
assert(ws_runtime_admin_jobs_live_for_testing() == 0);
```

### 限制与注意

- 只在创建/销毁显式管理请求时计数，默认关闭的性能统计不因此启用。

### 实现来源

src/admin/runtime_adapter.inc

### 适用语言/范围

C

### 实现状态

internal

### 源码溯源

- `src/admin/runtime_adapter.inc`；SHA-256 `f8485934fc4d76b0d8cef659a207e40fc3b0d267b6144fc4dbd0d0214c5c45f4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=admin)。


---

## ws_loader_load_admin

实现状态：**internal**；契约来源：`docs/api/data/admin.json`，条目 `c-loader-admin`。

### 名称

ws_loader_load_admin

### 完整签名

int ws_loader_load_admin(L, loader, anchor_entry, tag, code, code_size, source_map, source_map_size)

### 分类

内部C接口

### 用途

挂接目标owner的管理来源并仅装载函数，不执行。

### 行为与约束

- 在目标VM owner线程且Lua保护边界内调用。anchor_entry须属于loader定义的原始private入口；使用其owner及相对导入锚点，不能给其它module私有代码授权。 anchor_entry=NULL使用无源码锚点模式，只允许内置API和catalog，拒绝所有项目源码导入。
- 复制并校验Lua与WSMP1，成功仅压一个待执行函数，由运行时创建K_ADMIN任务；不能同步pcall伪装可yield脚本。
- 最多64个来源、合计4MiB，每条code最多256KiB、map最多1MiB；成功来源保留到loader销毁（VM关闭之后），使保存在全局的闭包仍可映射和require。不变更原capture、计数或入口可见性。

### 参数

#### L

##### 名称

L

##### 类型

lua_State *

##### 必填

true

##### 行为与约束

目标VM受保护调用栈。

#### loader

##### 名称

loader

##### 类型

WsLoader *

##### 必填

true

##### 行为与约束

该目标VM所属loader。

#### anchor_entry

##### 名称

anchor_entry

##### 类型

const char *

##### 必填

true

##### 行为与约束

目标原始private入口身份；原生module无入口时传NULL，采用builtin/catalog-only模式。

#### tag

##### 名称

tag

##### 类型

const char *

##### 必填

true

##### 行为与约束

唯一=ws.admin/<incarnation>/<request>虚拟标记。

#### code / code_size

##### 名称

code / code_size

##### 类型

const char * / size_t

##### 必填

true

##### 行为与约束

编译Lua字节及长度。

#### source_map / source_map_size

##### 名称

source_map / source_map_size

##### 类型

const char * / size_t

##### 必填

true

##### 行为与约束

真实WSMP1字节及长度。

### 返回值

#### status

##### 名称

status

##### 类型

int

##### 行为与约束

LUA_OK压函数；失败压错误并返回Lua错误状态。

### 失败方式



### 具体示例

#### 受控编译与装载

##### 标题

受控编译与装载

##### 适用语言/范围

c

##### 错误码/代码

```c
int status = ws_loader_load_admin(L, loader, entry, tag,
    (const char *)compiled.code, compiled.code_size,
    (const char *)compiled.source_map, compiled.source_map_size);
```

### 限制与注意



### 实现来源

src/loader/loader.h

### 适用语言/范围

C

### 实现状态

internal

### 源码溯源

- `src/loader/loader.h`；SHA-256 `2e8666bee6031f726cdba41c381fc853703f594f861e2a6abf632dfd038507aa`；[实现归属](http://127.0.0.1:8770/p/ws/?node=loader_provenance)。


---

## WsAdminCompiled

实现状态：**internal**；契约来源：`docs/api/data/admin.json`，条目 `c-admin-compiled`。

### 名称

WsAdminCompiled

### 完整签名

struct WsAdminCompiled { code, code_size, source_map, source_map_size, diagnostics_json, diagnostics_size; }

### 分类

内部C接口

### 用途

封存管理脚本编译产物、真实WS映射和诊断。

### 行为与约束

- 所有指针由编译器malloc分配；即使失败也调用ws_compiler_admin_clear释放。
- source_map采用真实WSMP1，包含精确Lua SHA、原始WS字节、行和binding来源，不是只给生成文件改后缀。

### 参数

#### code / code_size

##### 名称

code / code_size

##### 类型

unsigned char * / size_t

##### 必填

true

##### 行为与约束

生成Lua字节和长度，最多256KiB。

#### source_map / source_map_size

##### 名称

source_map / source_map_size

##### 类型

unsigned char * / size_t

##### 必填

true

##### 行为与约束

WSMP1元数据及长度，最多1MiB。

#### diagnostics_json / diagnostics_size

##### 名称

diagnostics_json / diagnostics_size

##### 类型

char * / size_t

##### 必填

true

##### 行为与约束

标准JSON诊断及长度；配合返回码判读。

### 返回值



### 失败方式



### 具体示例

#### 受控编译与装载

##### 标题

受控编译与装载

##### 适用语言/范围

c

##### 错误码/代码

```c
WsAdminCompiled compiled = {0};
/* ... */
ws_compiler_admin_clear(&compiled);
```

### 限制与注意



### 实现来源

src/compiler/compiler.h

### 适用语言/范围

C

### 实现状态

internal

### 源码溯源

- `src/compiler/compiler.h`；SHA-256 `59b8da7891186e55dd413550cd7a433e80d26317010a3ad95fbc61f9418f0131`；[实现归属](http://127.0.0.1:8770/p/ws/?node=language_compiler)。


