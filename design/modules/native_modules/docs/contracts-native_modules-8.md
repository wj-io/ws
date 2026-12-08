# C/WS 具名 module 与 SDK：内部C接口

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws_native_library_open` — 显式dlopen并验证/复制descriptor，返回一个拥有型library引用；失败NULL。普通check/build不得调用。（internal）
- `ws_native_library_release` — 释放library拥有引用，必须晚于所有plugin实例/VM/回调/终结器。（internal）
- `ws_native_library_descriptor` — 返回宿主保存的不可变descriptor快照，借用到library release。（internal）
- `ws_native_method_find` — 查找方法，返回descriptor内借用指针，缺失NULL。（internal）
- `ws_native_push_schema` — 压入一个schema元数据table，返回1；不执行create/init/handler，但可能Lua分配raise。（internal）
- `ws_native_main` — 显式原生元数据导出的CLI调度入口。（internal）
- `ws_native_library_path` — 返回规范库路径借用文本。（internal）
- `ws_native_validate_values` — 严格验证实际参数/结果；1接受/0拒绝，保留正常返回时Lua栈。深度48/节点100000，拒循环、未知record字段、稀疏数组、非有限数及不支持userdata。栈增长仍可能raise，需保护。（internal）
- `ws_native_contract_id` — 返回非加密fnv1a64契约标识借用文本；包含name/version/规范schema，不含description。（internal）
- `WsNativeLibrary` — 已验证原生库的拥有型句柄。（internal）

---

## ws_native_library_open

实现状态：**internal**；契约来源：`docs/api/data/native_modules.json`，条目 `internal-ws-native-library-open`。

### 名称

ws_native_library_open

### 完整签名

WsNativeLibrary * ws_native_library_open(const char *path, char *error, size_t capacity);

### 分类

内部C接口

### 用途

显式dlopen并验证/复制descriptor，返回一个拥有型library引用；失败NULL。普通check/build不得调用。

### 行为与约束

- 显式dlopen并验证/复制descriptor，返回一个拥有型library引用；失败NULL。普通check/build不得调用。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/native/library.h

### 参数

#### path

##### 名称

path

##### 类型

const char *

##### 必填

true

##### 行为与约束

可信显式共享库路径；dlopen可执行库构造器。

#### error

##### 名称

error

##### 类型

char *

##### 必填

true

##### 行为与约束

调用者提供错误输出。

#### capacity

##### 名称

capacity

##### 类型

size_t

##### 必填

true

##### 行为与约束

错误缓冲区容量，字节。

### 返回值

#### result

##### 名称

result

##### 类型

WsNativeLibrary *

##### 行为与约束

显式dlopen并验证/复制descriptor，返回一个拥有型library引用；失败NULL。普通check/build不得调用。

### 失败方式

#### NATIVE_* / Lua allocation error

##### 错误码/代码

NATIVE_* / Lua allocation error

##### 行为与约束

按返回状态/error诊断处理；Lua相关调用必须置于受保护边界。

### 限制与注意

- 这是运行时/导出器内部接口，插件只使用ws_native.h。

### 具体示例

#### 内部调用

##### 标题

内部调用

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 参数按表准备，并保持library引用有效。 */
WsNativeLibrary * value = ws_native_library_open(path, error, capacity);
```

### 源码溯源

- `src/native/library.h`；SHA-256 `48785c47bafbe4337cf3e001043127622baf824a8f47e9bef5acea150cd7dfaf`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


---

## ws_native_library_release

实现状态：**internal**；契约来源：`docs/api/data/native_modules.json`，条目 `internal-ws-native-library-release`。

### 名称

ws_native_library_release

### 完整签名

void ws_native_library_release(WsNativeLibrary *library);

### 分类

内部C接口

### 用途

释放library拥有引用，必须晚于所有plugin实例/VM/回调/终结器。

### 行为与约束

- 释放library拥有引用，必须晚于所有plugin实例/VM/回调/终结器。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/native/library.h

### 参数

#### library

##### 名称

library

##### 类型

WsNativeLibrary *

##### 必填

true

##### 行为与约束

仍存活的library借用指针；只有open返回的引用由调用者release。

### 返回值



### 失败方式

#### NATIVE_* / Lua allocation error

##### 错误码/代码

NATIVE_* / Lua allocation error

##### 行为与约束

按返回状态/error诊断处理；Lua相关调用必须置于受保护边界。

### 限制与注意

- 这是运行时/导出器内部接口，插件只使用ws_native.h。

### 具体示例

#### 内部调用

##### 标题

内部调用

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 参数按表准备，并保持library引用有效。 */
ws_native_library_release(library);
```

### 源码溯源

- `src/native/library.h`；SHA-256 `48785c47bafbe4337cf3e001043127622baf824a8f47e9bef5acea150cd7dfaf`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


---

## ws_native_library_descriptor

实现状态：**internal**；契约来源：`docs/api/data/native_modules.json`，条目 `internal-ws-native-library-descriptor`。

### 名称

ws_native_library_descriptor

### 完整签名

const WsNativeModuleV1 * ws_native_library_descriptor(const WsNativeLibrary *library);

### 分类

内部C接口

### 用途

返回宿主保存的不可变descriptor快照，借用到library release。

### 行为与约束

- 返回宿主保存的不可变descriptor快照，借用到library release。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/native/library.h

### 参数

#### library

##### 名称

library

##### 类型

const WsNativeLibrary *

##### 必填

true

##### 行为与约束

仍存活的library借用指针；只有open返回的引用由调用者release。

### 返回值

#### result

##### 名称

result

##### 类型

const WsNativeModuleV1 *

##### 行为与约束

返回宿主保存的不可变descriptor快照，借用到library release。

### 失败方式

#### NATIVE_* / Lua allocation error

##### 错误码/代码

NATIVE_* / Lua allocation error

##### 行为与约束

按返回状态/error诊断处理；Lua相关调用必须置于受保护边界。

### 限制与注意

- 这是运行时/导出器内部接口，插件只使用ws_native.h。

### 具体示例

#### 内部调用

##### 标题

内部调用

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 参数按表准备，并保持library引用有效。 */
const WsNativeModuleV1 * value = ws_native_library_descriptor(library);
```

### 源码溯源

- `src/native/library.h`；SHA-256 `48785c47bafbe4337cf3e001043127622baf824a8f47e9bef5acea150cd7dfaf`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


---

## ws_native_method_find

实现状态：**internal**；契约来源：`docs/api/data/native_modules.json`，条目 `internal-ws-native-method-find`。

### 名称

ws_native_method_find

### 完整签名

const WsNativeMethodV1 * ws_native_method_find(const WsNativeLibrary *library, const char *name);

### 分类

内部C接口

### 用途

查找方法，返回descriptor内借用指针，缺失NULL。

### 行为与约束

- 查找方法，返回descriptor内借用指针，缺失NULL。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/native/library.h

### 参数

#### library

##### 名称

library

##### 类型

const WsNativeLibrary *

##### 必填

true

##### 行为与约束

仍存活的library借用指针；只有open返回的引用由调用者release。

#### name

##### 名称

name

##### 类型

const char *

##### 必填

true

##### 行为与约束

查找的方法名。

### 返回值

#### result

##### 名称

result

##### 类型

const WsNativeMethodV1 *

##### 行为与约束

查找方法，返回descriptor内借用指针，缺失NULL。

### 失败方式

#### NATIVE_* / Lua allocation error

##### 错误码/代码

NATIVE_* / Lua allocation error

##### 行为与约束

按返回状态/error诊断处理；Lua相关调用必须置于受保护边界。

### 限制与注意

- 这是运行时/导出器内部接口，插件只使用ws_native.h。

### 具体示例

#### 内部调用

##### 标题

内部调用

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 参数按表准备，并保持library引用有效。 */
const WsNativeMethodV1 * value = ws_native_method_find(library, name);
```

### 源码溯源

- `src/native/library.h`；SHA-256 `48785c47bafbe4337cf3e001043127622baf824a8f47e9bef5acea150cd7dfaf`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


---

## ws_native_push_schema

实现状态：**internal**；契约来源：`docs/api/data/native_modules.json`，条目 `internal-ws-native-push-schema`。

### 名称

ws_native_push_schema

### 完整签名

int ws_native_push_schema(lua_State *L, const WsNativeLibrary *library);

### 分类

内部C接口

### 用途

压入一个schema元数据table，返回1；不执行create/init/handler，但可能Lua分配raise。

### 行为与约束

- 压入一个schema元数据table，返回1；不执行create/init/handler，但可能Lua分配raise。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/native/library.h

### 参数

#### L

##### 名称

L

##### 类型

lua_State *

##### 必填

true

##### 行为与约束

受保护的Lua栈，不对外插件暴露。

#### library

##### 名称

library

##### 类型

const WsNativeLibrary *

##### 必填

true

##### 行为与约束

仍存活的library借用指针；只有open返回的引用由调用者release。

### 返回值

#### result

##### 名称

result

##### 类型

int

##### 行为与约束

压入一个schema元数据table，返回1；不执行create/init/handler，但可能Lua分配raise。

### 失败方式

#### NATIVE_* / Lua allocation error

##### 错误码/代码

NATIVE_* / Lua allocation error

##### 行为与约束

按返回状态/error诊断处理；Lua相关调用必须置于受保护边界。

### 限制与注意

- 这是运行时/导出器内部接口，插件只使用ws_native.h。

### 具体示例

#### 内部调用

##### 标题

内部调用

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 参数按表准备，并保持library引用有效。 */
int value = ws_native_push_schema(L, library);
```

### 源码溯源

- `src/native/library.h`；SHA-256 `48785c47bafbe4337cf3e001043127622baf824a8f47e9bef5acea150cd7dfaf`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


---

## ws_native_main

实现状态：**internal**；契约来源：`docs/api/data/native_modules.json`，条目 `native-export-main`。

### 名称

ws_native_main

### 完整签名

int ws_native_main(int argc,char **argv);

### 分类

内部C接口

### 用途

显式原生元数据导出的CLI调度入口。

### 行为与约束

- 参数不含ws/native，从export开始。只执行库构造器和descriptor入口，不创建/初始化module实例。使用独立128MiB/10s控制VM生成四份artifact，单份最多4MiB；文件IO/dlopen/plugin代码不受Lua指令超时抢占。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/native/export.h

### 参数

#### argc

##### 名称

argc

##### 类型

int

##### 必填

true

##### 行为与约束

argv元素数量。

#### argv

##### 名称

argv

##### 类型

char **

##### 必填

true

##### 行为与约束

有效借用参数数组，形如export,LIB,--out,DIR。

### 返回值

#### exit_code

##### 名称

exit_code

##### 类型

int

##### 行为与约束

0成功，1元数据/渲染/输出失败，2命令参数失败。

### 失败方式

#### NATIVE_*

##### 错误码/代码

NATIVE_*

##### 行为与约束

按stderr诊断与返回码处理，已有不同输出目录不覆盖。

### 限制与注意

- 不在普通check/build、业务handler或prepare中自动调用。

### 具体示例

#### CLI内部入口

##### 标题

CLI内部入口

##### 适用语言/范围

c

##### 错误码/代码

```c
char *args[]={"export",library,"--out",directory};
int status=ws_native_main(4,args);
```

### 源码溯源

- `src/native/export.h`；SHA-256 `db4f9e13ad47e9944872f52cba53cdedd99fdc50699ccee0cbf98afb5014d1ad`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


---

## ws_native_library_path

实现状态：**internal**；契约来源：`docs/api/data/native_modules.json`，条目 `internal-ws-native-library-path`。

### 名称

ws_native_library_path

### 完整签名

const char * ws_native_library_path(const WsNativeLibrary *library);

### 分类

内部C接口

### 用途

返回规范库路径借用文本。

### 行为与约束

- 返回规范库路径借用文本。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/native/library.h

### 参数

#### library

##### 名称

library

##### 类型

const WsNativeLibrary *

##### 必填

true

##### 行为与约束

仍存活的library借用指针；只有open返回的引用由调用者release。

### 返回值

#### result

##### 名称

result

##### 类型

const char *

##### 行为与约束

返回规范库路径借用文本。

### 失败方式

#### NATIVE_* / Lua allocation error

##### 错误码/代码

NATIVE_* / Lua allocation error

##### 行为与约束

按返回状态/error诊断处理；Lua相关调用必须置于受保护边界。

### 限制与注意

- 这是运行时/导出器内部接口，插件只使用ws_native.h。

### 具体示例

#### 内部调用

##### 标题

内部调用

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 参数按表准备，并保持library引用有效。 */
const char * value = ws_native_library_path(library);
```

### 源码溯源

- `src/native/library.h`；SHA-256 `48785c47bafbe4337cf3e001043127622baf824a8f47e9bef5acea150cd7dfaf`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


---

## ws_native_validate_values

实现状态：**internal**；契约来源：`docs/api/data/native_modules.json`，条目 `internal-ws-native-validate-values`。

### 名称

ws_native_validate_values

### 完整签名

int ws_native_validate_values(const WsNativeLibrary *library, const WsNativeMethodV1 *method, lua_State *L, int first, int count, int returns, char *error, size_t capacity);

### 分类

内部C接口

### 用途

严格验证实际参数/结果；1接受/0拒绝，保留正常返回时Lua栈。深度48/节点100000，拒循环、未知record字段、稀疏数组、非有限数及不支持userdata。栈增长仍可能raise，需保护。

### 行为与约束

- 严格验证实际参数/结果；1接受/0拒绝，保留正常返回时Lua栈。深度48/节点100000，拒循环、未知record字段、稀疏数组、非有限数及不支持userdata。栈增长仍可能raise，需保护。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/native/library.h

### 参数

#### library

##### 名称

library

##### 类型

const WsNativeLibrary *

##### 必填

true

##### 行为与约束

仍存活的library借用指针；只有open返回的引用由调用者release。

#### method

##### 名称

method

##### 类型

const WsNativeMethodV1 *

##### 必填

true

##### 行为与约束

此library descriptor内的借用方法指针。

#### L

##### 名称

L

##### 类型

lua_State *

##### 必填

true

##### 行为与约束

受保护的Lua栈，不对外插件暴露。

#### first

##### 名称

first

##### 类型

int

##### 必填

true

##### 行为与约束

连续值起始Lua栈索引。

#### count

##### 名称

count

##### 类型

int

##### 必填

true

##### 行为与约束

实际参数/结果数。

#### returns

##### 名称

returns

##### 类型

int

##### 必填

true

##### 行为与约束

0验证参数，非0验证返回值。

#### error

##### 名称

error

##### 类型

char *

##### 必填

true

##### 行为与约束

调用者提供错误输出。

#### capacity

##### 名称

capacity

##### 类型

size_t

##### 必填

true

##### 行为与约束

错误缓冲区容量，字节。

### 返回值

#### result

##### 名称

result

##### 类型

int

##### 行为与约束

严格验证实际参数/结果；1接受/0拒绝，保留正常返回时Lua栈。深度48/节点100000，拒循环、未知record字段、稀疏数组、非有限数及不支持userdata。栈增长仍可能raise，需保护。

### 失败方式

#### NATIVE_* / Lua allocation error

##### 错误码/代码

NATIVE_* / Lua allocation error

##### 行为与约束

按返回状态/error诊断处理；Lua相关调用必须置于受保护边界。

### 限制与注意

- 这是运行时/导出器内部接口，插件只使用ws_native.h。

### 具体示例

#### 内部调用

##### 标题

内部调用

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 参数按表准备，并保持library引用有效。 */
int value = ws_native_validate_values(library, method, L, first, count, returns, error, capacity);
```

### 源码溯源

- `src/native/library.h`；SHA-256 `48785c47bafbe4337cf3e001043127622baf824a8f47e9bef5acea150cd7dfaf`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


---

## ws_native_contract_id

实现状态：**internal**；契约来源：`docs/api/data/native_modules.json`，条目 `internal-ws-native-contract-id`。

### 名称

ws_native_contract_id

### 完整签名

const char * ws_native_contract_id(const WsNativeLibrary *library);

### 分类

内部C接口

### 用途

返回非加密fnv1a64契约标识借用文本；包含name/version/规范schema，不含description。

### 行为与约束

- 返回非加密fnv1a64契约标识借用文本；包含name/version/规范schema，不含description。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/native/library.h

### 参数

#### library

##### 名称

library

##### 类型

const WsNativeLibrary *

##### 必填

true

##### 行为与约束

仍存活的library借用指针；只有open返回的引用由调用者release。

### 返回值

#### result

##### 名称

result

##### 类型

const char *

##### 行为与约束

返回非加密fnv1a64契约标识借用文本；包含name/version/规范schema，不含description。

### 失败方式

#### NATIVE_* / Lua allocation error

##### 错误码/代码

NATIVE_* / Lua allocation error

##### 行为与约束

按返回状态/error诊断处理；Lua相关调用必须置于受保护边界。

### 限制与注意

- 这是运行时/导出器内部接口，插件只使用ws_native.h。

### 具体示例

#### 内部调用

##### 标题

内部调用

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 参数按表准备，并保持library引用有效。 */
const char * value = ws_native_contract_id(library);
```

### 源码溯源

- `src/native/library.h`；SHA-256 `48785c47bafbe4337cf3e001043127622baf824a8f47e9bef5acea150cd7dfaf`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


---

## WsNativeLibrary

实现状态：**internal**；契约来源：`docs/api/data/native_modules.json`，条目 `native-library-type`。

### 名称

WsNativeLibrary

### 完整签名

typedef struct WsNativeLibrary WsNativeLibrary;

### 分类

内部C接口

### 用途

已验证原生库的拥有型句柄。

### 行为与约束

- open创建，release释放；内部拥有dlopen句柄、规范路径、描述符快照、schema和contract ID。不得在原生代码仍可能执行时卸载。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/native/library.h

### 参数



### 返回值



### 失败方式



### 限制与注意

- 不向业务Lua或外部插件暴露。

### 具体示例

#### 引用生命周期

##### 标题

引用生命周期

##### 适用语言/范围

c

##### 错误码/代码

```c
WsNativeLibrary *library=ws_native_library_open(path,error,sizeof error);
/* keep alive through instance/VM finalization */
ws_native_library_release(library);
```

### 源码溯源

- `src/native/library.h`；SHA-256 `48785c47bafbe4337cf3e001043127622baf824a8f47e9bef5acea150cd7dfaf`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


