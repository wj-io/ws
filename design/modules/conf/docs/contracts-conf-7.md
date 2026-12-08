# 配置解析与全局分段缓存：内部C接口

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws_conf_registry_create` — 创建空全局配置registry。（internal）
- `ws_conf_registry_release_vm` — 业务VM关闭后回收其遗留wire/候选，保留已提交全局配置。（internal）
- `ws_conf_registry_destroy` — 在所有绑定VM关闭后释放全局来源和控制状态。（internal）
- `WsConfRegistry` — Runtime私有的全局分段与来源世代registry。（internal）
- `ws_conf_push_registered_api` — 为当前业务VM绑定共享registry的ws.conf。（internal）
- `ws_conf_registry_preload` — 在module创建前按公开open/close事务接受一个配置文件。（internal）

---

## ws_conf_registry_create

实现状态：**internal**；契约来源：`docs/api/data/conf.json`，条目 `c-conf-registry-create`。

### 名称

ws_conf_registry_create

### 完整签名

WsConfRegistry *ws_conf_registry_create(void);

### 分类

内部C接口

### 用途

创建空全局配置registry。

### 行为与约束

- 仅分配空原生registry，不读盘、不执行应用代码、不预载或开启watch。接收来源后由内部稳定control分配器管理其Lua状态及索引，生命周期覆盖所有业务绑定。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/conf/conf.h

### 参数



### 返回值

#### registry

##### 名称

registry

##### 类型

WsConfRegistry *|NULL

##### 行为与约束

成功为宿主拥有的新空registry；分配失败NULL。

### 失败方式

#### NULL

##### 错误码/代码

NULL

##### 行为与约束

原生分配失败，调用方处理；此函数不通过Lua抛错。

### 限制与注意



### 具体示例

#### 宿主集成片段

##### 标题

宿主集成片段

##### 适用语言/范围

c

##### 错误码/代码

```c
WsConfRegistry *registry=ws_conf_registry_create();
if (!registry) return 1;
```

### 源码溯源

- `src/conf/conf.h`；SHA-256 `430fdef992df1a607bb6b3e992fdcf8589f650de8968e6703345c9c7c3639cda`；[实现归属](http://127.0.0.1:8770/p/ws/?node=conf)。


---

## ws_conf_registry_release_vm

实现状态：**internal**；契约来源：`docs/api/data/conf.json`，条目 `c-conf-registry-release-vm`。

### 名称

ws_conf_registry_release_vm

### 完整签名

void ws_conf_registry_release_vm(WsConfRegistry *registry, const void *vm_identity);

### 分类

内部C接口

### 用途

业务VM关闭后回收其遗留wire/候选，保留已提交全局配置。

### 行为与约束

- 关闭前保存lua_topointer(L,LUA_REGISTRYINDEX)，全部lua_close完成后用该身份回收所属原生传输和未提交候选，覆盖永久OOM导致Lua finalizer未运行的关闭路径。不得在仍可执行该VM/协程时调用。
- 不读取已关闭Lua状态、不使用其Lua对象指针，也不撤销已提交的来源快照；其它module继续读取全局缓存。registry仍须存活，调用由其owner线程完成。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/conf/conf.h

### 参数

#### registry

##### 名称

registry

##### 类型

WsConfRegistry *|NULL

##### 必填

true

##### 行为与约束

尚未销毁的Runtime registry；NULL安全。

#### vm_identity

##### 名称

vm_identity

##### 类型

const void *|NULL

##### 必填

true

##### 行为与约束

lua_close之前保存的lua_topointer(L,LUA_REGISTRYINDEX)；只作原生身份匹配，不得在关闭后重新访问L；NULL安全。

### 返回值



### 失败方式



### 限制与注意

- 这不是File:close或全局段删除接口；已提交缓存由registry继续持有直到来源替换/Runtime销毁。

### 具体示例

#### 正常及永久OOM关闭均执行兜底

##### 标题

正常及永久OOM关闭均执行兜底

##### 适用语言/范围

c

##### 错误码/代码

```c
const void *identity=lua_topointer(L,LUA_REGISTRYINDEX);
lua_close(L);
ws_conf_registry_release_vm(registry,identity);
```

### 源码溯源

- `src/conf/conf.h`；SHA-256 `430fdef992df1a607bb6b3e992fdcf8589f650de8968e6703345c9c7c3639cda`；[实现归属](http://127.0.0.1:8770/p/ws/?node=conf)。


---

## ws_conf_registry_destroy

实现状态：**internal**；契约来源：`docs/api/data/conf.json`，条目 `c-conf-registry-destroy`。

### 名称

ws_conf_registry_destroy

### 完整签名

void ws_conf_registry_destroy(WsConfRegistry *registry);

### 分类

内部C接口

### 用途

在所有绑定VM关闭后释放全局来源和控制状态。

### 行为与约束

- 必须先停止使用并关闭全部绑定VM/协程，随后释放来源control状态、索引和在途原生传输资源。不能在File:close或单个module stop时销毁共享registry。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/conf/conf.h

### 参数

#### registry

##### 名称

registry

##### 类型

WsConfRegistry *|NULL

##### 必填

true

##### 行为与约束

create返回的对象；NULL安全，无效/仍被绑定VM使用的指针不合法。

### 返回值



### 失败方式



### 限制与注意

- 只能由owner线程调用，不与读写并发。Runtime销毁结束后缓存不再保留，不承诺跨进程持久化。

### 具体示例

#### 宿主集成片段

##### 标题

宿主集成片段

##### 适用语言/范围

c

##### 错误码/代码

```c
/* After all bound lua_State objects are closed: */
ws_conf_registry_destroy(registry);
```

### 源码溯源

- `src/conf/conf.h`；SHA-256 `430fdef992df1a607bb6b3e992fdcf8589f650de8968e6703345c9c7c3639cda`；[实现归属](http://127.0.0.1:8770/p/ws/?node=conf)。


---

## WsConfRegistry

实现状态：**internal**；契约来源：`docs/api/data/conf.json`，条目 `c-conf-registry`。

### 名称

WsConfRegistry

### 完整签名

typedef struct WsConfRegistry WsConfRegistry;

### 分类

内部C接口

### 用途

Runtime私有的全局分段与来源世代registry。

### 行为与约束

- 不暴露内部布局，由create/destroy管理，独立于发布业务VM存活。只由Runtime owner线程同步访问；所有绑定VM及其协程必须在destroy前关闭。
- 每来源独立稳定control Lua状态持有schema-neutral文件数据，保留128来源/1024段、每来源64MiB/总256MiB等固定预算；不共享业务Lua对象指针。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/conf/conf.h

### 参数



### 返回值

#### registry

##### 名称

registry

##### 类型

opaque pointer

##### 行为与约束

绑定到同一Runtime的module共享的原生所有权对象，不是业务Lua值，也不能经MQ传递。

### 失败方式



### 限制与注意



### 具体示例

#### 宿主集成片段

##### 标题

宿主集成片段

##### 适用语言/范围

c

##### 错误码/代码

```c
WsConfRegistry *registry=ws_conf_registry_create();
/* Bind every VM, run, then close all VMs. */
ws_conf_registry_destroy(registry);
```

### 源码溯源

- `src/conf/conf.h`；SHA-256 `430fdef992df1a607bb6b3e992fdcf8589f650de8968e6703345c9c7c3639cda`；[实现归属](http://127.0.0.1:8770/p/ws/?node=conf)。


---

## ws_conf_push_registered_api

实现状态：**internal**；契约来源：`docs/api/data/conf.json`，条目 `c-conf-push-registered-api`。

### 名称

ws_conf_push_registered_api

### 完整签名

int ws_conf_push_registered_api(lua_State *L, const char *config_directory,
    WsConfGuard guard, void *context, WsConfRegistry *registry,
    int shared_index, int module_index, int log_index);

### 分类

内部C接口

### 用途

为当前业务VM绑定共享registry的ws.conf。

### 行为与约束

- 构造受信任工厂并只压入公开M表，private Controls/AST/冻结环境/control state不向业务暴露。load/open/reload使用registry事务，load_section跨控制VM只传有限codec数据。绑定本身不读配置文件，也不watch。
- 保留输入栈，API表身份来自当前实际VM的shared/module/log绑定。执行受信任Lua并可分配/抛错，调用方须处于保护边界。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/conf/conf.h

### 参数

#### L

##### 名称

L

##### 类型

lua_State *

##### 必填

true

##### 行为与约束

owner线程上的目标业务VM/协程，必须有Lua错误保护。

#### config_directory

##### 名称

config_directory

##### 类型

const char *

##### 必填

true

##### 行为与约束

非空绝对配置目录，须小于PATH_MAX；绑定复制该字符串。

#### guard

##### 名称

guard

##### 类型

WsConfGuard|NULL

##### 必填

true

##### 行为与约束

生命周期检查，NULL表示允许；回调不得调用Lua/分配/yield/保留Lua指针。

#### context

##### 名称

context

##### 类型

void *

##### 必填

true

##### 行为与约束

借用的guard上下文，至少存活至全部相关VM/协程关闭。

#### registry

##### 名称

registry

##### 类型

WsConfRegistry *|NULL

##### 必填

true

##### 行为与约束

Runtime业务绑定传非NULL，借用且必须比VM长寿；NULL退回旧独立解析语义。

#### shared_index / module_index / log_index

##### 名称

shared_index / module_index / log_index

##### 类型

int

##### 必填

true

##### 行为与约束

已经在当前栈中的实际VM API表索引，支持绝对或普通相对索引，不支持pseudo-index。

### 返回值

#### stack results

##### 名称

stack results

##### 类型

int=1

##### 行为与约束

保留原栈，额外压入当前VM的公开ws.conf表。

### 失败方式

#### Lua错误

##### 错误码/代码

Lua错误

##### 行为与约束

参数/栈、分配、嵌入工厂加载或执行失败抛错；不能在未保护的外部资源区调用。

### 限制与注意



### 具体示例

#### 宿主集成片段

##### 标题

宿主集成片段

##### 适用语言/范围

c

##### 错误码/代码

```c
return ws_conf_push_registered_api(L,config_directory,guard,context,registry,
    shared_index,module_index,log_index);
```

### 源码溯源

- `src/conf/conf.h`；SHA-256 `430fdef992df1a607bb6b3e992fdcf8589f650de8968e6703345c9c7c3639cda`；[实现归属](http://127.0.0.1:8770/p/ws/?node=conf)。


---

## ws_conf_registry_preload

实现状态：**internal**；契约来源：`docs/api/data/conf.json`，条目 `c-conf-registry-preload`。

### 名称

ws_conf_registry_preload

### 完整签名

int ws_conf_registry_preload(lua_State *L, WsConfRegistry *registry,
    const char *config_directory, const char *path);

### 分类

内部C接口

### 用途

在module创建前按公开open/close事务接受一个配置文件。

### 行为与约束

- 在受保护启动控制VM中同步执行注册版open/close，按扩展名选格式并接受全局分段，不执行配置代码、不启动watch、不保留业务File。列表调用方负责顺序，逐文件是事务而不是任意多文件联合回滚。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/conf/conf.h

### 参数

#### L

##### 名称

L

##### 类型

lua_State *

##### 必填

true

##### 行为与约束

owner线程的启动控制VM，调用方必须保护Lua错误。

#### registry

##### 名称

registry

##### 类型

WsConfRegistry *

##### 必填

true

##### 行为与约束

本次Runtime全局registry，覆盖控制/业务VM寿命。

#### config_directory

##### 名称

config_directory

##### 类型

const char *

##### 必填

true

##### 行为与约束

绝对配置目录；CONFIG实际目录，无CONFIG时cwd。

#### path

##### 名称

path

##### 类型

const char *

##### 必填

true

##### 行为与约束

非空无NUL的普通数据文件路径，绝对或相对config_directory；读取/解析/预算规则同conf.open。

### 返回值

#### status

##### 名称

status

##### 类型

int=0

##### 行为与约束

成功恢复原栈并返回0；失败通过Lua错误交给外层启动保护，不能据返回值忽略错误。

### 失败方式

#### CONF_* / Lua错误

##### 错误码/代码

CONF_* / Lua错误

##### 行为与约束

读取、解析、缓存预算、类型或内存失败抛错；Runtime启动路径不继续创建module。

### 限制与注意



### 具体示例

#### 宿主集成片段

##### 标题

宿主集成片段

##### 适用语言/范围

c

##### 错误码/代码

```c
/* Each call is inside the host protected configuration boundary. */
ws_conf_registry_preload(L,registry,config_directory,"app.ini");
```

### 源码溯源

- `src/conf/conf.h`；SHA-256 `430fdef992df1a607bb6b3e992fdcf8589f650de8968e6703345c9c7c3639cda`；[实现归属](http://127.0.0.1:8770/p/ws/?node=conf)。


