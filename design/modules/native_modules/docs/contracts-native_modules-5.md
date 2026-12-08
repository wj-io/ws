# C/WS 具名 module 与 SDK：原生扩展SDK

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `WsNativeModuleV1` — SDK类型：WsNativeModuleV1（implemented）
- `WsNativeInstanceV1` — SDK类型：WsNativeInstanceV1（implemented）
- `WsNativeStatus / WsNativeValueKind` — continuation状态与栈值类型枚举。（implemented）
- `ws_native_module_v1` — 动态库唯一公开入口，返回只读descriptor。（implemented）

---

## WsNativeModuleV1

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-type-wsnativemodulev1`。

### 名称

WsNativeModuleV1

### 完整签名

typedef struct WsNativeModuleV1 {
    uint32_t abi_version;
    size_t struct_size;
    const char *name;
    const char *version;
    const char *description;
    const WsNativeRecordV1 *records;
    size_t record_count;
    const WsNativeMethodV1 *methods;
    size_t method_count;
    /* create is synchronous, performs no WS calls, and reports1/0. Publish any
     * partial allocation to *instance before failure so destroy can reclaim it.
     * destroy is called once even after partial create failure (if non-NULL),
     * after VM tasks/finalizers are closed. It must not yield or call stack APIs.
     * init receives the startup argument table as its first stack value. */
    int (*create)(const WsNativeHostV1 *host, const WsNativeInstanceV1 *identity,
                  void **instance, char *error, size_t error_capacity);
    WsNativeHandler init;
    void (*destroy)(const WsNativeHostV1 *host, void *instance);
} WsNativeModuleV1;

### 分类

原生扩展SDK

### 用途

SDK类型：WsNativeModuleV1

### 行为与约束

- 这是公开SDK类型；ABI版本必须WS_NATIVE_ABI_V1，struct_size用于结构兼容校验；descriptor及其字符串/数组必须在库加载期间保持静态有效。
- create同步且不能WS调用，返回1/0；任何部分分配先发布到*instance，失败也会destroy（若非NULL）。init以启动参数表为首值，可通过invoke等待；destroy在Tasks/VM终结器关闭后一次调用，不yield或使用栈API。
- 每个VM/实例必须有独立可变状态，不可把lua值或call保存在库全局。
- create可NULL表示stateless；若create非NULL则必须提供destroy。destroy也允许instance为NULL，不能假定create成功。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/native/ws_native.h

### 参数

#### abi_version

##### 名称

abi_version

##### 类型

uint32_t

##### 必填

true

##### 行为与约束

必须WS_NATIVE_ABI_V1=1。

#### struct_size

##### 名称

struct_size

##### 类型

size_t

##### 必填

true

##### 行为与约束

必须提供兼容V1布局的实际字节数。

#### name

##### 名称

name

##### 类型

const char *

##### 必填

true

##### 行为与约束

逻辑module名，例如c.counter；目录load要求与目标一致。

#### version

##### 名称

version

##### 类型

const char *

##### 必填

true

##### 行为与约束

契约版本文本，参与contract ID。

#### description

##### 名称

description

##### 类型

const char *

##### 必填

true

##### 行为与约束

库用途文本，不参与contract ID。

#### records

##### 名称

records

##### 类型

const WsNativeRecordV1 *

##### 必填

true

##### 行为与约束

静态record数组，空可NULL；宿主验证后保存快照。

#### record_count

##### 名称

record_count

##### 类型

size_t

##### 必填

true

##### 行为与约束

0..256。

#### methods

##### 名称

methods

##### 类型

const WsNativeMethodV1 *

##### 必填

true

##### 行为与约束

静态方法数组，宿主验证后保存快照；handler代码仍依赖库保持加载。

#### method_count

##### 名称

method_count

##### 类型

size_t

##### 必填

true

##### 行为与约束

0..256，保留握手方法不能覆盖。

#### create

##### 名称

create

##### 类型

int (*)(const WsNativeHostV1 *,const WsNativeInstanceV1 *,void **,char *,size_t)

##### 必填

true

##### 行为与约束

同步可选初始化；*instance先置NULL，部分分配需先发布。返回1成功/0失败，若提供create必须提供destroy。

#### init

##### 名称

init

##### 类型

WsNativeHandler

##### 必填

true

##### 行为与约束

可选启动任务，首参数为启动args；可invoke/yield，返回READY前执行完毕。

#### destroy

##### 名称

destroy

##### 类型

void (*)(const WsNativeHostV1 *,void *)

##### 必填

true

##### 行为与约束

create提供时必填；在VM关闭后一次执行，instance可NULL，不yield或调用栈API。

### 返回值



### 失败方式

#### NATIVE_* / host error

##### 错误码/代码

NATIVE_* / host error

##### 行为与约束

参数、ABI、描述符、类型或生命周期错误按对应阶段报告；原生致命错误不能在同进程安全恢复。host访问/分配错误会中止当前受保护Task。

### 限制与注意

- 结构字段是SDK布局，不是业务Lua参数；所有指针借用约定和callback线程/错误要求仍适用。

### aliases

- WsNativeModuleV1

### 具体示例

#### 使用样例

##### 标题

使用样例

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 完整SDK见头文件，插件只需此头，无Lua链接依赖。 */
#include "native/ws_native.h"
```

### 源码溯源

- `src/native/ws_native.h`；SHA-256 `7482516058cccf796465c516bf00bc64d4e74e7035a6067d682d1ad637101409`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


---

## WsNativeInstanceV1

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-type-wsnativeinstancev1`。

### 名称

WsNativeInstanceV1

### 完整签名

typedef struct WsNativeInstanceV1 {
    size_t struct_size;
    const char *name;
    const char *definition;
    uint64_t number;
    uint64_t incarnation;
} WsNativeInstanceV1;

### 分类

原生扩展SDK

### 用途

SDK类型：WsNativeInstanceV1

### 行为与约束

- 这是公开SDK类型；ABI版本必须WS_NATIVE_ABI_V1，struct_size用于结构兼容校验；descriptor及其字符串/数组必须在库加载期间保持静态有效。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/native/ws_native.h

### 参数

#### struct_size

##### 名称

struct_size

##### 类型

size_t

##### 必填

true

##### 行为与约束

宿主提供的完整结构字节数。

#### name

##### 名称

name

##### 类型

const char *

##### 必填

true

##### 行为与约束

精确实例名称，借用至实例销毁。

#### definition

##### 名称

definition

##### 类型

const char *

##### 必填

true

##### 行为与约束

定义/逻辑module名。

#### number

##### 名称

number

##### 类型

uint64_t

##### 必填

true

##### 行为与约束

多例公开编号，单例为0。

#### incarnation

##### 名称

incarnation

##### 类型

uint64_t

##### 必填

true

##### 行为与约束

非零世代，新VM递增，不能用number代替。

### 返回值



### 失败方式

#### NATIVE_* / host error

##### 错误码/代码

NATIVE_* / host error

##### 行为与约束

参数、ABI、描述符、类型或生命周期错误按对应阶段报告；原生致命错误不能在同进程安全恢复。host访问/分配错误会中止当前受保护Task。

### 限制与注意

- 结构字段是SDK布局，不是业务Lua参数；所有指针借用约定和callback线程/错误要求仍适用。

### aliases

- WsNativeInstanceV1

### 具体示例

#### 使用样例

##### 标题

使用样例

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 完整SDK见头文件，插件只需此头，无Lua链接依赖。 */
#include "native/ws_native.h"
```

### 源码溯源

- `src/native/ws_native.h`；SHA-256 `7482516058cccf796465c516bf00bc64d4e74e7035a6067d682d1ad637101409`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


---

## WsNativeStatus / WsNativeValueKind

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-sdk-enums`。

### 名称

WsNativeStatus / WsNativeValueKind

### 完整签名

enum WsNativeStatus {WS_NATIVE_OK=0,WS_NATIVE_ERROR=1}; enum WsNativeValueKind {WS_NATIVE_NIL,WS_NATIVE_BOOLEAN,WS_NATIVE_INTEGER,WS_NATIVE_NUMBER,WS_NATIVE_STRING,WS_NATIVE_TABLE,WS_NATIVE_BYTEBUF,WS_NATIVE_OBJECT};

### 分类

原生扩展SDK

### 用途

continuation状态与栈值类型枚举。

### 行为与约束

- 状态只表示host invoke成功或错误，错误栈保留一个值。ValueKind用于严格getter之前判断；其他原生对象/函数/thread归OBJECT，不自动赋予MQ传输权限。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/native/ws_native.h

### 参数



### 返回值



### 失败方式



### 限制与注意

- 整数与浮点分别标记；NIL也代表不存在的栈槽。

### 具体示例

#### 查询类型

##### 标题

查询类型

##### 适用语言/范围

c

##### 错误码/代码

```c
if(host->kind(call,1)==WS_NATIVE_INTEGER){int64_t value=host->get_integer(call,1);/* use value */}
```

### 源码溯源

- `src/native/ws_native.h`；SHA-256 `7482516058cccf796465c516bf00bc64d4e74e7035a6067d682d1ad637101409`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


---

## ws_native_module_v1

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-module-entry`。

### 名称

ws_native_module_v1

### 完整签名

WS_NATIVE_EXPORT const WsNativeModuleV1 *ws_native_module_v1(void);

### 分类

原生扩展SDK

### 用途

动态库唯一公开入口，返回只读descriptor。

### 行为与约束

- 入口只返回静态元数据，不创建VM状态、不调用WS；host验证ABI/schema后，才为实例执行create/init。C++实现使用extern "C"。
- 通过host函数表调用框架，无Lua全局符号依赖，不链接另一份liblua。动态库是受信任原生代码，dlopen阶段构造器已可能执行。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/native/ws_native.h

### 参数



### 返回值

#### descriptor

##### 名称

descriptor

##### 类型

const WsNativeModuleV1 *

##### 行为与约束

借用静态指针；库加载期间有效，宿主不释放。

### 失败方式

#### NATIVE_* / host error

##### 错误码/代码

NATIVE_* / host error

##### 行为与约束

参数、ABI、描述符、类型或生命周期错误按对应阶段报告；原生致命错误不能在同进程安全恢复。host访问/分配错误会中止当前受保护Task。

### 限制与注意



### aliases



### 具体示例

#### 使用样例

##### 标题

使用样例

##### 适用语言/范围

c

##### 错误码/代码

```c
static const WsNativeModuleV1 descriptor={.abi_version=WS_NATIVE_ABI_V1,.struct_size=sizeof(WsNativeModuleV1),/* 其余字段按SDK填写 */};
WS_NATIVE_EXPORT const WsNativeModuleV1 *ws_native_module_v1(void){return &descriptor;}
```

### 源码溯源

- `src/native/ws_native.h`；SHA-256 `7482516058cccf796465c516bf00bc64d4e74e7035a6067d682d1ad637101409`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


