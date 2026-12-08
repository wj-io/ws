# 动态纯 C 能力库：框架扩展 / C SDK

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws_extension_query` — 查询兼容能力表，不执行表中函数。（implemented）
- `WsExtensionV1` — 描述纯C框架能力provider及依赖。（implemented）
- `WsExtensionCapabilityV1` — 发布一个版本化的只读C函数表。（implemented）
- `ws_extension_load` — 显式加载受信任能力库并登记canonical provider。（implemented）
- `ws_extension_provider_id` — 读取已接纳provider的标识。（implemented）
- `WsExtensionDependencyV1` — 声明必须预先装载的能力依赖。（implemented）
- `ws_extension_entry_v1` — 动态库唯一约定的descriptor入口。（implemented）
- `ws_io_api` — 取得已经初始化的canonical wsio函数表。（implemented）
- `WsIoApiV1` — wsio纯C引擎的版本化函数表及布局证明。（implemented）
- `ws_extension_provider_path` — 读取已接纳provider的规范库路径。（implemented）
- `WsExtensionRequirements` — 设置宿主装载校验，不提供Lua绑定权限。（implemented）
- `ws_extension_provider_version` — 读取已接纳provider的版本。（implemented）
- `ws_io_initialize_at` — 由C宿主或测试明确选择wsio共享库路径。（implemented）
- `ws_io_initialize` — 按可执行文件位置初始化必需的wsio provider。（implemented）
- `ws_io_get_api_v1` — 从wsio库实例直接借用静态API表。（implemented）
- `WsExtensionEntryV1` — 共享库descriptor入口的C函数指针类型。（implemented）

---

## ws_extension_query

实现状态：**implemented**；契约来源：`docs/api/data/framework_extensions.json`，条目 `extension-query`。

### 名称

ws_extension_query

### 完整签名

const void *ws_extension_query(const WsExtensionProvider *provider, const char *capability, uint32_t abi_major, size_t min_api_size, char *error, size_t capacity);

### 分类

框架扩展 / C SDK

### 用途

查询兼容能力表，不执行表中函数。

### 行为与约束

- 只读、无分配、无Lua、无文件IO、不yield。精确major匹配且实际api_size>=min_api_size才返回表；minor字段不替代必要的表尺寸检查。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/extension/loader.h

### 参数

#### provider

##### 名称

provider

##### 类型

const WsExtensionProvider * | NULL

##### 必填

true

##### 行为与约束

借用已接纳的进程级provider；NULL按未知处理，不释放，不跨进程使用。

#### capability

##### 名称

capability

##### 类型

const char * | NULL

##### 必填

true

##### 行为与约束

能力标识，逐字匹配；NULL按缺失。

#### abi_major

##### 名称

abi_major

##### 类型

uint32_t

##### 必填

true

##### 行为与约束

要求的精确major。

#### min_api_size

##### 名称

min_api_size

##### 类型

size_t

##### 必填

true

##### 行为与约束

宿主使用字段所需的最小字节数；0允许任意非空API。

#### error

##### 名称

error

##### 类型

char *

##### 必填

false

##### 行为与约束

调用方错误缓冲；capacity=0时不访问。

##### 默认值

NULL（capacity=0）

#### capacity

##### 名称

capacity

##### 类型

size_t

##### 必填

false

##### 行为与约束

error容量，单位字节；0禁止写入，正数含末尾NUL空间。

##### 默认值

0

### 返回值

#### api

##### 名称

api

##### 类型

const void * | NULL

##### 行为与约束

只读借用表，进程寿命有效。须按已匹配的具体API类型转换。

### 失败方式

#### EXTENSION_CAPABILITY_MISSING / EXTENSION_CAPABILITY_ABI / EXTENSION_CAPABILITY_SIZE

##### 错误码/代码

EXTENSION_CAPABILITY_MISSING / EXTENSION_CAPABILITY_ABI / EXTENSION_CAPABILITY_SIZE

##### 行为与约束

provider或能力不存在、major不符或尺寸不足；返回NULL。

### 具体示例

#### C用法

##### 标题

C用法

##### 适用语言/范围

c

##### 错误码/代码

```c
const MathApi *math=ws_extension_query(p,"example.math",1,sizeof(MathApi),error,sizeof error);
if(!math) return 1;
printf("%d\n",math->add(19,23));
```

### 限制与注意

- 本项属于已实现的C宿主/框架扩展接口，不是WS业务代码可直接调用的Lua API。

### 源码溯源

- `src/extension/loader.h`；SHA-256 `fc754d216e98319686d42c8e561724f57af9c845acc48cfd7ae8dc81c3ddfe39`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions)。


---

## WsExtensionV1

实现状态：**implemented**；契约来源：`docs/api/data/framework_extensions.json`，条目 `extension-descriptor`。

### 名称

WsExtensionV1

### 完整签名

WsExtensionV1 { abi_major, struct_size, id, version, host_abi, lua_abi, capabilities, capability_count, dependencies, dependency_count }

### 分类

框架扩展 / C SDK

### 用途

描述纯C框架能力provider及依赖。

### 行为与约束

- 这是进程框架能力ABI，与原生actor module的WsNativeModuleV1以及静态luaopen类库分开。当前只提供纯C capability查询及wsio-v1现有host适配器；没有通用第三方Lua factory、Task await或任意ws.*注册SPI。
- descriptor、数组、API表及函数地址由provider静态持有且不可变。ABI1允许descriptor追加尾字段，host只读取已知前缀；能力/依赖数组按各记录struct_size前进。不得借此改变既有字段布局。
- entry只返回元数据；不得初始化VM、启动worker或调用host。动态装载器仍可能执行C/C++构造器，库是受信任原生代码，接口验证不是沙箱。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/extension/ws_extension.h

### 参数

#### abi_major

##### 名称

abi_major

##### 类型

uint32_t

##### 必填

true

##### 行为与约束

必须WS_EXTENSION_ABI_V1=1；破坏性布局变化需新major。

#### struct_size

##### 名称

struct_size

##### 类型

size_t

##### 必填

true

##### 行为与约束

描述符字节数，至少sizeof(WsExtensionV1)。

#### id

##### 名称

id

##### 类型

const char *

##### 必填

true

##### 行为与约束

provider标识，1..128字节，仅小写ASCII字母/数字/下划线/点/连字符。进程内同id仅接纳一个规范实现路径。

#### version

##### 名称

version

##### 类型

const char *

##### 必填

true

##### 行为与约束

1..128字节版本token，允许ASCII大小写字母/数字/下划线/点/连字符/+；宿主可要求精确匹配，不自动解释版本范围。

#### host_abi

##### 名称

host_abi

##### 类型

uint32_t

##### 必填

true

##### 行为与约束

必须WS_EXTENSION_HOST_ABI_V1=1；不表示已实现Lua/调度插件SPI。

#### lua_abi

##### 名称

lua_abi

##### 类型

const char * | NULL

##### 必填

false

##### 行为与约束

NULL或空串表示无直接Lua ABI依赖；非空必须与requirements.lua_abi逐字相等。纯C wsio为NULL。

##### 默认值

NULL

#### capabilities / capability_count

##### 名称

capabilities / capability_count

##### 类型

const WsExtensionCapabilityV1 * / size_t

##### 必填

true

##### 行为与约束

非空数组，1..64项；每个能力id必须唯一。

#### dependencies / dependency_count

##### 名称

dependencies / dependency_count

##### 类型

const WsExtensionDependencyV1 * / size_t

##### 必填

false

##### 行为与约束

0..64项；非零时数组非NULL，引用的provider/能力必须已接纳；不自动寻找或装载依赖。

##### 默认值

NULL / 0

### 返回值

#### descriptor

##### 名称

descriptor

##### 类型

const WsExtensionV1 *

##### 行为与约束

由ws_extension_entry_v1返回的不可变借用对象。

### 失败方式

#### EXTENSION_DESCRIPTOR_ABI / EXTENSION_HOST_ABI / EXTENSION_METADATA

##### 错误码/代码

EXTENSION_DESCRIPTOR_ABI / EXTENSION_HOST_ABI / EXTENSION_METADATA

##### 行为与约束

ABI、尺寸、标识、数量或元数据错误时拒绝，注册表保持原状态。

### 具体示例

#### C用法

##### 标题

C用法

##### 适用语言/范围

c

##### 错误码/代码

```c
static const WsExtensionV1 descriptor = {
 .abi_major=WS_EXTENSION_ABI_V1, .struct_size=sizeof(WsExtensionV1),
 .id="example", .version="1.0.0", .host_abi=WS_EXTENSION_HOST_ABI_V1,
 .capabilities=caps, .capability_count=1
};
```

### 限制与注意

- 本项属于已实现的C宿主/框架扩展接口，不是WS业务代码可直接调用的Lua API。

### 源码溯源

- `src/extension/ws_extension.h`；SHA-256 `a0a83bfbedae4e55043bb57baa1bb59d0e3a0bd92705b6f62c252153af747d69`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions)。


---

## WsExtensionCapabilityV1

实现状态：**implemented**；契约来源：`docs/api/data/framework_extensions.json`，条目 `extension-capability`。

### 名称

WsExtensionCapabilityV1

### 完整签名

WsExtensionCapabilityV1 { struct_size, id, abi_major, abi_minor, api_size, api }

### 分类

框架扩展 / C SDK

### 用途

发布一个版本化的只读C函数表。

### 行为与约束

- API具体参数、线程、资源所有权由该能力版本定义；不能把任意表强制转换成别的接口。API函数地址和所有不透明对象依赖provider存活。
- 数组记录struct_size至少当前类型尺寸，最多4096字节且满足该类型对齐；host按该尺寸定位下一项，以容纳未来尾部元数据。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/extension/ws_extension.h

### 参数

#### struct_size

##### 名称

struct_size

##### 类型

size_t

##### 必填

true

##### 行为与约束

sizeof(WsExtensionCapabilityV1)或兼容追加后的记录尺寸，字节。

#### id

##### 名称

id

##### 类型

const char *

##### 必填

true

##### 行为与约束

1..128字节小写ASCII能力token，字符范围同provider id；如wsio.core。

#### abi_major

##### 名称

abi_major

##### 类型

uint32_t

##### 必填

true

##### 行为与约束

正整数；query要求精确major。

#### abi_minor

##### 名称

abi_minor

##### 类型

uint32_t

##### 必填

true

##### 行为与约束

兼容性minor元数据；新增函数还需通过api_size/表内struct_size确认。

#### api_size

##### 名称

api_size

##### 类型

size_t

##### 必填

true

##### 行为与约束

API对象的有效字节数，必须>0。

#### api

##### 名称

api

##### 类型

const void *

##### 必填

true

##### 行为与约束

非NULL、只读进程寿命API表；不是所有权转移。

### 返回值

#### api

##### 名称

api

##### 类型

const void *

##### 行为与约束

query成功后返回同一借用表。

### 失败方式

#### EXTENSION_CAPABILITY_METADATA / EXTENSION_CAPABILITY_DUPLICATE

##### 错误码/代码

EXTENSION_CAPABILITY_METADATA / EXTENSION_CAPABILITY_DUPLICATE

##### 行为与约束

非法字段或同provider重复能力id导致整个provider拒绝。

### 具体示例

#### C用法

##### 标题

C用法

##### 适用语言/范围

c

##### 错误码/代码

```c
static const WsExtensionCapabilityV1 caps[] = {
 { sizeof(WsExtensionCapabilityV1), "example.math", 1, 0, sizeof(MathApi), &math_api }
};
```

### 限制与注意

- 本项属于已实现的C宿主/框架扩展接口，不是WS业务代码可直接调用的Lua API。

### 源码溯源

- `src/extension/ws_extension.h`；SHA-256 `a0a83bfbedae4e55043bb57baa1bb59d0e3a0bd92705b6f62c252153af747d69`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions)。


---

## ws_extension_load

实现状态：**implemented**；契约来源：`docs/api/data/framework_extensions.json`，条目 `extension-load`。

### 名称

ws_extension_load

### 完整签名

const WsExtensionProvider *ws_extension_load(const char *path, const WsExtensionRequirements *requirements, char *error, size_t capacity);

### 分类

框架扩展 / C SDK

### 用途

显式加载受信任能力库并登记canonical provider。

### 行为与约束

- path必须可realpath为现存regular文件；允许部署中的版本化库软链接。使用RTLD_NOW|RTLD_LOCAL，不搜索项目目录，不读取环境变量，不调用shell。
- 线程安全。入口及回调验证在注册前完成；同id同规范路径和版本返回已接纳对象，不同路径或版本报冲突。能力信息复制为宿主只读元数据，函数表由库静态持有。
- 已接纳句柄驻留至进程退出，无release/dlclose/热卸载接口。不同Runtime共用同一API实现，但各自创建pool/reactor状态。被拒绝或重复的额外dlopen引用会释放。
- C入口或构造器是受信任原生代码，Lua预算/指令hook不能隔离其崩溃或阻塞。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/extension/loader.h

### 参数

#### path

##### 名称

path

##### 类型

const char *

##### 必填

true

##### 行为与约束

共享库显式路径；不是module名字，路径由可信宿主选择。

#### requirements

##### 名称

requirements

##### 类型

const WsExtensionRequirements * | NULL

##### 必填

false

##### 行为与约束

可选宿主要求及API校验回调；NULL只做通用ABI检查。

##### 默认值

NULL

#### error

##### 名称

error

##### 类型

char *

##### 必填

false

##### 行为与约束

调用方错误缓冲；capacity=0时不访问。

##### 默认值

NULL（capacity=0）

#### capacity

##### 名称

capacity

##### 类型

size_t

##### 必填

false

##### 行为与约束

error容量，单位字节；0禁止写入，正数含末尾NUL空间。

##### 默认值

0

### 返回值

#### provider

##### 名称

provider

##### 类型

const WsExtensionProvider * | NULL

##### 行为与约束

成功借用进程寿命不透明句柄；调用方不得free。

### 失败方式

#### EXTENSION_* / NULL

##### 错误码/代码

EXTENSION_* / NULL

##### 行为与约束

失败返回NULL并在capacity>0时写入截断、NUL结尾的error；不yield，不抛Lua错误。error缓冲区在capacity>0时必须有效。

### 具体示例

#### C用法

##### 标题

C用法

##### 适用语言/范围

c

##### 错误码/代码

```c
char error[1024];
WsExtensionRequirements wanted={.id="example",.version="1.0.0"};
const WsExtensionProvider *p=ws_extension_load("/opt/ws/lib/libexample.so",&wanted,error,sizeof error);
if(!p) { fprintf(stderr,"%s\n",error); return 1; }
```

### 限制与注意

- 本项属于已实现的C宿主/框架扩展接口，不是WS业务代码可直接调用的Lua API。

### 源码溯源

- `src/extension/loader.h`；SHA-256 `fc754d216e98319686d42c8e561724f57af9c845acc48cfd7ae8dc81c3ddfe39`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions)。


---

## ws_extension_provider_id

实现状态：**implemented**；契约来源：`docs/api/data/framework_extensions.json`，条目 `extension-provider-id`。

### 名称

ws_extension_provider_id

### 完整签名

const char *ws_extension_provider_id(const WsExtensionProvider *provider);

### 分类

框架扩展 / C SDK

### 用途

读取已接纳provider的标识。

### 行为与约束

- 只读、无分配，不执行扩展；返回宿主持有的NUL结尾借用字符串。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/extension/loader.h

### 参数

#### provider

##### 名称

provider

##### 类型

const WsExtensionProvider * | NULL

##### 必填

true

##### 行为与约束

借用已接纳的进程级provider；NULL按未知处理，不释放，不跨进程使用。

### 返回值

#### id

##### 名称

id

##### 类型

const char * | NULL

##### 行为与约束

进程寿命有效；provider=NULL返回NULL，禁止free或修改。

### 失败方式

#### NULL provider

##### 错误码/代码

NULL provider

##### 行为与约束

返回NULL，不写日志、不抛错误。

### 具体示例

#### C用法

##### 标题

C用法

##### 适用语言/范围

c

##### 错误码/代码

```c
const char *value=ws_extension_provider_id(p);
if(value) puts(value);
```

### 限制与注意

- 本项属于已实现的C宿主/框架扩展接口，不是WS业务代码可直接调用的Lua API。

### 源码溯源

- `src/extension/loader.h`；SHA-256 `fc754d216e98319686d42c8e561724f57af9c845acc48cfd7ae8dc81c3ddfe39`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions)。


---

## WsExtensionDependencyV1

实现状态：**implemented**；契约来源：`docs/api/data/framework_extensions.json`，条目 `extension-dependency`。

### 名称

WsExtensionDependencyV1

### 完整签名

WsExtensionDependencyV1 { struct_size, provider_id, capability_id, abi_major, min_api_size }

### 分类

框架扩展 / C SDK

### 用途

声明必须预先装载的能力依赖。

### 行为与约束

- 仅查询已经接纳的provider，不解析磁盘依赖路径；调用方负责可信顺序装载。任何依赖失败都不注册当前provider。记录尺寸按能力记录同样规则验证。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/extension/ws_extension.h

### 参数

#### struct_size

##### 名称

struct_size

##### 类型

size_t

##### 必填

true

##### 行为与约束

当前记录sizeof或兼容尾扩展尺寸，<=4096并满足对齐。

#### provider_id

##### 名称

provider_id

##### 类型

const char *

##### 必填

true

##### 行为与约束

依赖provider id，1..128字节小写ASCII token。

#### capability_id

##### 名称

capability_id

##### 类型

const char *

##### 必填

true

##### 行为与约束

依赖能力id，token范围相同。

#### abi_major

##### 名称

abi_major

##### 类型

uint32_t

##### 必填

true

##### 行为与约束

要求的精确能力major，>0。

#### min_api_size

##### 名称

min_api_size

##### 类型

size_t

##### 必填

true

##### 行为与约束

要求的API最小字节数，>0。

### 返回值

#### accepted dependency

##### 名称

accepted dependency

##### 类型

borrowed capability

##### 行为与约束

只验证依赖，不额外创建引擎、VM或worker。

### 失败方式

#### EXTENSION_DEPENDENCY_METADATA / EXTENSION_DEPENDENCY_MISSING / EXTENSION_CAPABILITY_*

##### 错误码/代码

EXTENSION_DEPENDENCY_METADATA / EXTENSION_DEPENDENCY_MISSING / EXTENSION_CAPABILITY_*

##### 行为与约束

依赖声明无效、尚未加载或接口不匹配。

### 具体示例

#### C用法

##### 标题

C用法

##### 适用语言/范围

c

##### 错误码/代码

```c
static const WsExtensionDependencyV1 deps[] = {
 { sizeof(WsExtensionDependencyV1), "wsio", "wsio.core", 1, sizeof(WsIoApiV1) }
};
```

### 限制与注意

- 本项属于已实现的C宿主/框架扩展接口，不是WS业务代码可直接调用的Lua API。

### 源码溯源

- `src/extension/ws_extension.h`；SHA-256 `a0a83bfbedae4e55043bb57baa1bb59d0e3a0bd92705b6f62c252153af747d69`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions)。


---

## ws_extension_entry_v1

实现状态：**implemented**；契约来源：`docs/api/data/framework_extensions.json`，条目 `extension-entry`。

### 名称

ws_extension_entry_v1

### 完整签名

const WsExtensionV1 *ws_extension_entry_v1(void);

### 分类

框架扩展 / C SDK

### 用途

动态库唯一约定的descriptor入口。

### 行为与约束

- 使用C linkage和WS_EXTENSION_EXPORT导出，返回只读静态descriptor。普通check/build、SDK索引和WS语言检查不调用它。
- 共享core函数默认隐藏；wsio额外导出ws_io_get_api_v1。不要依靠主程序全局导出私有WS符号，也不要在扩展里链接另一份Lua。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/extension/ws_extension.h

### 参数



### 返回值

#### descriptor

##### 名称

descriptor

##### 类型

const WsExtensionV1 *

##### 行为与约束

非NULL进程寿命静态元数据，不得返回栈上对象。

### 失败方式

#### EXTENSION_ENTRY_MISSING / EXTENSION_DESCRIPTOR_ABI

##### 错误码/代码

EXTENSION_ENTRY_MISSING / EXTENSION_DESCRIPTOR_ABI

##### 行为与约束

缺入口、返回NULL或不兼容descriptor时拒绝。

### 具体示例

#### C用法

##### 标题

C用法

##### 适用语言/范围

c

##### 错误码/代码

```c
WS_EXTENSION_EXPORT const WsExtensionV1 *ws_extension_entry_v1(void) {
 return &descriptor;
}
```

### 限制与注意

- 本项属于已实现的C宿主/框架扩展接口，不是WS业务代码可直接调用的Lua API。

### 源码溯源

- `src/extension/ws_extension.h`；SHA-256 `a0a83bfbedae4e55043bb57baa1bb59d0e3a0bd92705b6f62c252153af747d69`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions)。


---

## ws_io_api

实现状态：**implemented**；契约来源：`docs/api/data/framework_extensions.json`，条目 `io-api`。

### 名称

ws_io_api

### 完整签名

const WsIoApiV1 *ws_io_api(void);

### 分类

框架扩展 / C SDK

### 用途

取得已经初始化的canonical wsio函数表。

### 行为与约束

- 无分配、不执行装载、不yield；每个ws_buf/ws_net/ws_reactor宿主转发函数使用这张表。必须先initialize成功。失败初始化期间，NULL对象的retain/release/close/destroy等明确生命周期no-op仍可调用；不借此运行core或提供静态回退。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/extension/io_dispatch.h

### 参数



### 返回值

#### api

##### 名称

api

##### 类型

const WsIoApiV1 *

##### 行为与约束

只读进程寿命表，不能free或替换。

### 失败方式

#### EXTENSION_NOT_INITIALIZED

##### 错误码/代码

EXTENSION_NOT_INITIALIZED

##### 行为与约束

未初始化时属于C宿主编程错误，打印原因并abort；业务Runtime先显式initialize，避免进入该路径。

### 具体示例

#### C用法

##### 标题

C用法

##### 适用语言/范围

c

##### 错误码/代码

```c
const WsIoApiV1 *api=ws_io_api();
WsBufLimits limits; api->ws_buf_limits_default(&limits);
```

### 限制与注意

- 本项属于已实现的C宿主/框架扩展接口，不是WS业务代码可直接调用的Lua API。

### 源码溯源

- `src/extension/io_dispatch.h`；SHA-256 `979beb3a097d26557ced8a0066fa38292064f1d891f6179a4608c0c9b6501beb`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions)。


---

## WsIoApiV1

实现状态：**implemented**；契约来源：`docs/api/data/framework_extensions.json`，条目 `io-api-v1`。

### 名称

WsIoApiV1

### 完整签名

WsIoApiV1 { abi_major, struct_size, version, pointer_bits, buf_limits_size, buf_stats_size, net_limits_size, net_address_size, net_error_size, net_stats_size, reactor_event_size, ws_buf_*/ws_net_*/ws_reactor_* }

### 分类

框架扩展 / C SDK

### 用途

wsio纯C引擎的版本化函数表及布局证明。

### 行为与约束

- 函数清单的规范来源是clib/wsio/include/wsio/api.def。现有函数签名、owner/线程、预算、零拷贝及取消语义沿用对应C接口文档；表转发不改变这些约定。
- API只使用公开纯C类型，无Lua/Runtime/Task/Module私有布局。shared library隐藏core直接符号，通过表调用；可选静态.a供独立C测试/使用，不被WS用作动态失败回退。
- 对象与函数表不可混用；一个进程的WS实例通过同一provider创建各自pool，跨VM pins/网络发送仍共享各自Runtime的canonical pool。所有provider句柄必须活到最后一个pool/owner/pin/op/回调结束，本实现直接驻留到进程退出。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/api.h

### 参数

#### abi_major / struct_size / version

##### 名称

abi_major / struct_size / version

##### 类型

uint32_t / size_t / const char *

##### 必填

true

##### 行为与约束

当前1、至少sizeof(WsIoApiV1)、1.0.0；新增尾函数需更大struct_size，破坏性参数/布局变化升major。

#### pointer_bits

##### 名称

pointer_bits

##### 类型

uint32_t

##### 必填

true

##### 行为与约束

必须等于sizeof(void*)*CHAR_BIT。

#### *_size

##### 名称

*_size

##### 类型

size_t

##### 必填

true

##### 行为与约束

各字段分别等于sizeof对应WsBufLimits/WsBufStats/WsNetLimits/WsNetAddress/WsNetError/WsNetStats/WsReactorEvent)，字节，任一不符拒绝。

#### function fields

##### 名称

function fields

##### 类型

versioned C function pointers

##### 必填

true

##### 行为与约束

api.def全部必需指针非NULL；所有资源只能通过所属表操作/释放。

### 返回值

#### table

##### 名称

table

##### 类型

const WsIoApiV1 *

##### 行为与约束

由query或ws_io_get_api_v1借用，调用方不得直接修改、free或跨库混用对象。

### 失败方式

#### EXTENSION_WSIO_ABI / EXTENSION_WSIO_LAYOUT / EXTENSION_WSIO_FUNCTION

##### 错误码/代码

EXTENSION_WSIO_ABI / EXTENSION_WSIO_LAYOUT / EXTENSION_WSIO_FUNCTION

##### 行为与约束

host在发布前验证不兼容布局、尺寸、版本及缺失函数。

### 具体示例

#### C用法

##### 标题

C用法

##### 适用语言/范围

c

##### 错误码/代码

```c
const WsIoApiV1 *io=ws_extension_query(p,"wsio.core",WS_IO_ABI_V1,sizeof(WsIoApiV1),error,sizeof error);
/* 必须额外核对表内布局与函数；宿主通常直接调用ws_io_initialize。 */
```

### 限制与注意

- 本项属于已实现的C宿主/框架扩展接口，不是WS业务代码可直接调用的Lua API。

### 源码溯源

- `clib/wsio/include/wsio/api.h`；SHA-256 `1faf887a84dfadbe5f1c68b566bb8be07b29ec4e8311fba058db91b6e38944e8`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_extension_provider_path

实现状态：**implemented**；契约来源：`docs/api/data/framework_extensions.json`，条目 `extension-provider-path`。

### 名称

ws_extension_provider_path

### 完整签名

const char *ws_extension_provider_path(const WsExtensionProvider *provider);

### 分类

框架扩展 / C SDK

### 用途

读取已接纳provider的规范库路径。

### 行为与约束

- 只读、无分配，不执行扩展；返回宿主持有的NUL结尾借用字符串。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/extension/loader.h

### 参数

#### provider

##### 名称

provider

##### 类型

const WsExtensionProvider * | NULL

##### 必填

true

##### 行为与约束

借用已接纳的进程级provider；NULL按未知处理，不释放，不跨进程使用。

### 返回值

#### path

##### 名称

path

##### 类型

const char * | NULL

##### 行为与约束

进程寿命有效；provider=NULL返回NULL，禁止free或修改。

### 失败方式

#### NULL provider

##### 错误码/代码

NULL provider

##### 行为与约束

返回NULL，不写日志、不抛错误。

### 具体示例

#### C用法

##### 标题

C用法

##### 适用语言/范围

c

##### 错误码/代码

```c
const char *value=ws_extension_provider_path(p);
if(value) puts(value);
```

### 限制与注意

- 本项属于已实现的C宿主/框架扩展接口，不是WS业务代码可直接调用的Lua API。

### 源码溯源

- `src/extension/loader.h`；SHA-256 `fc754d216e98319686d42c8e561724f57af9c845acc48cfd7ae8dc81c3ddfe39`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions)。


---

## WsExtensionRequirements

实现状态：**implemented**；契约来源：`docs/api/data/framework_extensions.json`，条目 `extension-requirements`。

### 名称

WsExtensionRequirements

### 完整签名

WsExtensionRequirements { id, version, lua_abi, validate, validation_context }

### 分类

框架扩展 / C SDK

### 用途

设置宿主装载校验，不提供Lua绑定权限。

### 行为与约束

- 未指定expected id/version时接受任意合法provider；wsio宿主明确要求id=wsio、version=1.1.0。校验回调在common metadata验证之后、canonical注册之前执行；失败不会占据该provider id。
- validate只能读取/query候选表，不得执行能力、初始化资源或递归加载provider。context仅在此次load期间借用，不被provider保留。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/extension/loader.h

### 参数

#### id / version

##### 名称

id / version

##### 类型

const char * | NULL

##### 必填

false

##### 行为与约束

可选精确标识/版本要求；NULL不限制。

##### 默认值

NULL / NULL

#### lua_abi

##### 名称

lua_abi

##### 类型

const char * | NULL

##### 必填

false

##### 行为与约束

descriptor直接依赖Lua时要求逐字匹配；NULL不能接纳非空Lua ABI声明。

##### 默认值

NULL

#### validate

##### 名称

validate

##### 类型

int (*)(const WsExtensionProvider *, void *, char *, size_t)

##### 必填

false

##### 行为与约束

可选API特定校验，返回1接纳、0拒绝；候选provider可调用ws_extension_query。error可写失败原因。

##### 默认值

NULL

#### validation_context

##### 名称

validation_context

##### 类型

void *

##### 必填

false

##### 行为与约束

传给validate的借用上下文，不跨出load调用。

##### 默认值

NULL

### 返回值

#### validation

##### 名称

validation

##### 类型

1 / 0

##### 行为与约束

成功继续canonical注册；失败由load返回NULL。

### 失败方式

#### EXTENSION_PROVIDER_MISMATCH / EXTENSION_LUA_ABI / EXTENSION_API_REJECTED

##### 错误码/代码

EXTENSION_PROVIDER_MISMATCH / EXTENSION_LUA_ABI / EXTENSION_API_REJECTED

##### 行为与约束

精确要求不符、Lua ABI不匹配或API校验失败；回调写入的具体EXTENSION_WSIO_*错误会保留。

### 具体示例

#### C用法

##### 标题

C用法

##### 适用语言/范围

c

##### 错误码/代码

```c
WsExtensionRequirements wanted={.id="example",.version="1.0.0"};
```

### 限制与注意

- 本项属于已实现的C宿主/框架扩展接口，不是WS业务代码可直接调用的Lua API。

### 源码溯源

- `src/extension/loader.h`；SHA-256 `fc754d216e98319686d42c8e561724f57af9c845acc48cfd7ae8dc81c3ddfe39`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions)。


---

## ws_extension_provider_version

实现状态：**implemented**；契约来源：`docs/api/data/framework_extensions.json`，条目 `extension-provider-version`。

### 名称

ws_extension_provider_version

### 完整签名

const char *ws_extension_provider_version(const WsExtensionProvider *provider);

### 分类

框架扩展 / C SDK

### 用途

读取已接纳provider的版本。

### 行为与约束

- 只读、无分配，不执行扩展；返回宿主持有的NUL结尾借用字符串。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/extension/loader.h

### 参数

#### provider

##### 名称

provider

##### 类型

const WsExtensionProvider * | NULL

##### 必填

true

##### 行为与约束

借用已接纳的进程级provider；NULL按未知处理，不释放，不跨进程使用。

### 返回值

#### version

##### 名称

version

##### 类型

const char * | NULL

##### 行为与约束

进程寿命有效；provider=NULL返回NULL，禁止free或修改。

### 失败方式

#### NULL provider

##### 错误码/代码

NULL provider

##### 行为与约束

返回NULL，不写日志、不抛错误。

### 具体示例

#### C用法

##### 标题

C用法

##### 适用语言/范围

c

##### 错误码/代码

```c
const char *value=ws_extension_provider_version(p);
if(value) puts(value);
```

### 限制与注意

- 本项属于已实现的C宿主/框架扩展接口，不是WS业务代码可直接调用的Lua API。

### 源码溯源

- `src/extension/loader.h`；SHA-256 `fc754d216e98319686d42c8e561724f57af9c845acc48cfd7ae8dc81c3ddfe39`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions)。


---

## ws_io_initialize_at

实现状态：**implemented**；契约来源：`docs/api/data/framework_extensions.json`，条目 `io-initialize-at`。

### 名称

ws_io_initialize_at

### 完整签名

int ws_io_initialize_at(const char *path, char *error, size_t capacity);

### 分类

框架扩展 / C SDK

### 用途

由C宿主或测试明确选择wsio共享库路径。

### 行为与约束

- 与默认初始化使用同一canonical provider注册及完整API校验；调用不创建pool/VM/socket。坏API在注册前拒绝，因此同一进程后续仍可装载正确实现。成功后不支持切换到另一实现路径或卸载。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/extension/io_dispatch.h

### 参数

#### path

##### 名称

path

##### 类型

const char *

##### 必填

true

##### 行为与约束

可信显式regular共享库路径；可为相对路径，按本次C调用cwd解释，区别于默认初始化。

#### error

##### 名称

error

##### 类型

char *

##### 必填

false

##### 行为与约束

调用方错误缓冲；capacity=0时不访问。

##### 默认值

NULL（capacity=0）

#### capacity

##### 名称

capacity

##### 类型

size_t

##### 必填

false

##### 行为与约束

error容量，单位字节；0禁止写入，正数含末尾NUL空间。

##### 默认值

0

### 返回值

#### accepted

##### 名称

accepted

##### 类型

int

##### 行为与约束

1成功，0失败；成功只发布API，不自动调用引擎功能。

### 失败方式

#### EXTENSION_WSIO_ABI / EXTENSION_WSIO_LAYOUT / EXTENSION_WSIO_FUNCTION / EXTENSION_*

##### 错误码/代码

EXTENSION_WSIO_ABI / EXTENSION_WSIO_LAYOUT / EXTENSION_WSIO_FUNCTION / EXTENSION_*

##### 行为与约束

表版本/布局/必需函数不符或通用装载失败。

### 具体示例

#### C用法

##### 标题

C用法

##### 适用语言/范围

c

##### 错误码/代码

```c
if(!ws_io_initialize_at("/opt/ws/lib/libwsio.so",error,sizeof error)) return 1;
```

### 限制与注意

- 本项属于已实现的C宿主/框架扩展接口，不是WS业务代码可直接调用的Lua API。

### 源码溯源

- `src/extension/io_dispatch.h`；SHA-256 `979beb3a097d26557ced8a0066fa38292064f1d891f6179a4608c0c9b6501beb`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions)。


---

## ws_io_initialize

实现状态：**implemented**；契约来源：`docs/api/data/framework_extensions.json`，条目 `io-initialize`。

### 名称

ws_io_initialize

### 完整签名

int ws_io_initialize(char *error, size_t capacity);

### 分类

框架扩展 / C SDK

### 用途

按可执行文件位置初始化必需的wsio provider。

### 行为与约束

- 生产/测试Runtime必须在任何buf/net/reactor core调用前完成。Linux通过/proc/self/exe、macOS通过_NSGetExecutablePath取得实际可执行文件，再定位../lib/libwsio.so或libwsio.dylib；不依赖cwd或环境变量。
- 要求provider wsio、版本1.1.0、capability wsio.core ABI1，校验完整WsIoApiV1尺寸、各公开C结构布局、指针宽度及全部函数非NULL。失败没有静态回退。
- 初始化成功后线程安全地发布同一只读API；后续Runtime复用。check/build与ws --version不必加载库。默认位置当前仅实现Linux/macOS。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/extension/io_dispatch.h

### 参数

#### error

##### 名称

error

##### 类型

char *

##### 必填

false

##### 行为与约束

调用方错误缓冲；capacity=0时不访问。

##### 默认值

NULL（capacity=0）

#### capacity

##### 名称

capacity

##### 类型

size_t

##### 必填

false

##### 行为与约束

error容量，单位字节；0禁止写入，正数含末尾NUL空间。

##### 默认值

0

### 返回值

#### accepted

##### 名称

accepted

##### 类型

int

##### 行为与约束

1成功，0失败；capacity>0时error保留具体原因。

### 失败方式

#### EXTENSION_EXECUTABLE_PATH / EXTENSION_LIBRARY_PATH / EXTENSION_PLATFORM / EXTENSION_*

##### 错误码/代码

EXTENSION_EXECUTABLE_PATH / EXTENSION_LIBRARY_PATH / EXTENSION_PLATFORM / EXTENSION_*

##### 行为与约束

定位失败、库缺失、平台未实现、ABI或API不匹配。正常Runtime在core调用前报告并退出，不使用旧实现。

### 具体示例

#### C用法

##### 标题

C用法

##### 适用语言/范围

c

##### 错误码/代码

```c
char error[1024];
if(!ws_io_initialize(error,sizeof error)){fprintf(stderr,"%s\n",error);return 1;}
WsBufLimits limits; ws_buf_limits_default(&limits);
```

### 限制与注意

- 本项属于已实现的C宿主/框架扩展接口，不是WS业务代码可直接调用的Lua API。

### 源码溯源

- `src/extension/io_dispatch.h`；SHA-256 `979beb3a097d26557ced8a0066fa38292064f1d891f6179a4608c0c9b6501beb`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions)。


---

## ws_io_get_api_v1

实现状态：**implemented**；契约来源：`docs/api/data/framework_extensions.json`，条目 `io-get-api-v1`。

### 名称

ws_io_get_api_v1

### 完整签名

const WsIoApiV1 *ws_io_get_api_v1(void);

### 分类

框架扩展 / C SDK

### 用途

从wsio库实例直接借用静态API表。

### 行为与约束

- 由共享库导出或独立静态core客户端链接；不分配、不读盘、不启动线程、不接触Lua、不初始化任何pool。此函数不等于宿主ws_io_api，也不执行宿主ABI验证。
- 独立动态C客户端应保持library handle存活，并先验证ABI、struct_size及布局后调用表。WS服务应使用framework manager和ws_io_initialize，不能额外装载第二套provider混合对象。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/api.h

### 参数



### 返回值

#### api

##### 名称

api

##### 类型

const WsIoApiV1 *

##### 行为与约束

非NULL、借用当前库实例的静态表；库卸载后指针和函数都失效。

### 失败方式

#### caller validation failure

##### 错误码/代码

caller validation failure

##### 行为与约束

查询本身不报告失败；ABI/布局验证由使用者负责。

### 具体示例

#### C用法

##### 标题

C用法

##### 适用语言/范围

c

##### 错误码/代码

```c
#include "wsio/api.h"
const WsIoApiV1 *io=ws_io_get_api_v1();
if(io->abi_major!=WS_IO_ABI_V1 || io->struct_size<sizeof *io) return 1;
/* 再检查pointer_bits和各*_size，保持库实例存活。 */
```

### 限制与注意

- 本项属于已实现的C宿主/框架扩展接口，不是WS业务代码可直接调用的Lua API。

### 源码溯源

- `clib/wsio/include/wsio/api.h`；SHA-256 `1faf887a84dfadbe5f1c68b566bb8be07b29ec4e8311fba058db91b6e38944e8`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## WsExtensionEntryV1

实现状态：**implemented**；契约来源：`docs/api/data/framework_extensions.json`，条目 `extension-type-wsextensionentryv1`。

### 名称

WsExtensionEntryV1

### 完整签名

typedef const WsExtensionV1 *(*WsExtensionEntryV1)(void);

### 分类

框架扩展 / C SDK

### 用途

共享库descriptor入口的C函数指针类型。

### 行为与约束

- manager只通过dlsym查找固定ws_extension_entry_v1，并按该签名调用。函数须返回静态只读descriptor，不能返回栈地址或执行VM/资源初始化；不向其传入私有host结构。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/extension/ws_extension.h

### 参数



### 返回值

#### borrowed value

##### 名称

borrowed value

##### 类型

WsExtensionEntryV1

##### 行为与约束

遵守provider进程寿命与不可变descriptor约定，不发生Lua调用或所有权转移。

### 失败方式

#### invalid native pointer / ABI

##### 错误码/代码

invalid native pointer / ABI

##### 行为与约束

调用者必须先通过装载与ABI验证；无效原生地址不提供内存隔离或自动恢复保证。

### 具体示例

#### C用法

##### 标题

C用法

##### 适用语言/范围

c

##### 错误码/代码

```c
WS_EXTENSION_EXPORT const WsExtensionV1 *ws_extension_entry_v1(void) { return &descriptor; }
```

### 限制与注意

- 本项属于已实现的C宿主/框架扩展接口，不是WS业务代码可直接调用的Lua API。

### 源码溯源

- `src/extension/ws_extension.h`；SHA-256 `a0a83bfbedae4e55043bb57baa1bb59d0e3a0bd92705b6f62c252153af747d69`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions)。


