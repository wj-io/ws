# 信号激活与异常保护：Log / 全局配置段

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws_log_config_push_state` — 输出日志配置段状态。（internal）
- `ws_log_config_create` — 创建控制器并同步读取已接受的 [log]。（internal）
- `ws_log_config_destroy` — 释放控制器及目录副本。（internal）
- `ws_log_config_reload` — 显式重读缓存中的 [log] 并原子替换基线。（internal）
- `WsLogConfig` — 宿主持有的日志配置段控制器。（internal）

---

## ws_log_config_push_state

实现状态：**internal**；契约来源：`docs/api/data/runtime_controls.json`，条目 `log-section-state`。

### 名称

ws_log_config_push_state

### 完整签名

int ws_log_config_push_state(lua_State *L, const WsLogConfig *config)

### 用途

输出日志配置段状态。

### 分类

Log / 全局配置段

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/log/section_config.h

### 行为与约束

- 只在 Runtime owner 线程使用；读取进程配置缓存的 log 段，不读文件、不经 MQ、不 yield。registry/logger 必须活到控制器销毁后；临时控制 VM 使用 32MiB Lua 堆预算，section 转换还受 ws.conf 的 wire/control 预算约束。
- 基线和状态只在全部转换、日志校验及输出准备成功后更新。失败保留旧基线和版本，记录失败计数及最多1023字节诊断；错误日志只含固定安全元数据，失败时有有界宿主兜底。

### 参数

#### L

##### 名称

L

##### 类型

lua_State *

##### 必填

true

##### 行为与约束

owner线程目标VM；置于保护边界。

#### config

##### 名称

config

##### 类型

const WsLogConfig *|NULL

##### 必填

true

##### 行为与约束

借用控制器；NULL表示未配置。

### 返回值

#### count

##### 名称

count

##### 类型

int

##### 行为与约束

返回1，净压入独立普通table：section="log"；configured:boolean表示最近成功读取时是否存在段；有效控制器另有global_snapshot_version（缺段0）、reloads/failures饱和计数和可选last_error。没有path/watch_ms。查询不读缓存、不读磁盘。

### 失败方式

#### Lua error / LUA_ERRMEM

##### 错误码/代码

Lua error / LUA_ERRMEM

##### 行为与约束

状态输出可能分配/抛错，须放在受保护的 Lua 边界。

### 限制与注意

- 日志自身的筛选和输出策略继续生效；不自动监听配置源或缓存更新。

### 具体示例

#### 内部宿主调用

##### 标题

内部宿主调用

##### 适用语言/范围

c

##### 错误码/代码

```c
return ws_log_config_push_state(L,config);
```

### 源码溯源

- `src/log/section_config.h`；SHA-256 `d96d64e61c20050f8737c5651e1c182aab122ddfcee0ddf36c11c39204a2adfa`；[实现归属](http://127.0.0.1:8770/p/ws/?node=log)。


---

## ws_log_config_create

实现状态：**internal**；契约来源：`docs/api/data/runtime_controls.json`，条目 `log-section-create`。

### 名称

ws_log_config_create

### 完整签名

WsLogConfig *ws_log_config_create(WsLogger *logger, WsConfRegistry *registry, const char *directory, char *error, size_t capacity)

### 用途

创建控制器并同步读取已接受的 [log]。

### 分类

Log / 全局配置段

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/log/section_config.h

### 行为与约束

- 只在 Runtime owner 线程使用；读取进程配置缓存的 log 段，不读文件、不经 MQ、不 yield。registry/logger 必须活到控制器销毁后；临时控制 VM 使用 32MiB Lua 堆预算，section 转换还受 ws.conf 的 wire/control 预算约束。
- 基线和状态只在全部转换、日志校验及输出准备成功后更新。失败保留旧基线和版本，记录失败计数及最多1023字节诊断；错误日志只含固定安全元数据，失败时有有界宿主兜底。

### 参数

#### logger

##### 名称

logger

##### 类型

WsLogger *

##### 必填

true

##### 行为与约束

借用的有效进程 logger。

#### registry

##### 名称

registry

##### 类型

WsConfRegistry *

##### 必填

true

##### 行为与约束

统一预载已经完成的有效 Runtime 配置缓存。

#### directory

##### 名称

directory

##### 类型

const char *

##### 必填

true

##### 行为与约束

有效配置目录，复制字符串；本操作不访问目录。

#### error

##### 名称

error

##### 类型

char *

##### 必填

true

##### 行为与约束

调用方错误缓冲区，capacity=0时可为NULL。

#### capacity

##### 名称

capacity

##### 类型

size_t

##### 必填

true

##### 行为与约束

错误缓冲区字节数。

### 返回值

#### config

##### 名称

config

##### 类型

WsLogConfig *|NULL

##### 行为与约束

成功由调用方独占；缺段也成功。失败返回NULL并写入有界错误，未执行业务 module。

### 失败方式



### 限制与注意

- 日志自身的筛选和输出策略继续生效；不自动监听配置源或缓存更新。

### 具体示例

#### 内部宿主调用

##### 标题

内部宿主调用

##### 适用语言/范围

c

##### 错误码/代码

```c
WsLogConfig *config=ws_log_config_create(logger,registry,directory,error,sizeof error);
```

### 源码溯源

- `src/log/section_config.h`；SHA-256 `d96d64e61c20050f8737c5651e1c182aab122ddfcee0ddf36c11c39204a2adfa`；[实现归属](http://127.0.0.1:8770/p/ws/?node=log)。


---

## ws_log_config_destroy

实现状态：**internal**；契约来源：`docs/api/data/runtime_controls.json`，条目 `log-section-destroy`。

### 名称

ws_log_config_destroy

### 完整签名

void ws_log_config_destroy(WsLogConfig *config)

### 用途

释放控制器及目录副本。

### 分类

Log / 全局配置段

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/log/section_config.h

### 行为与约束

- 只在 Runtime owner 线程使用；读取进程配置缓存的 log 段，不读文件、不经 MQ、不 yield。registry/logger 必须活到控制器销毁后；临时控制 VM 使用 32MiB Lua 堆预算，section 转换还受 ws.conf 的 wire/control 预算约束。
- 基线和状态只在全部转换、日志校验及输出准备成功后更新。失败保留旧基线和版本，记录失败计数及最多1023字节诊断；错误日志只含固定安全元数据，失败时有有界宿主兜底。

### 参数

#### config

##### 名称

config

##### 类型

WsLogConfig *|NULL

##### 必填

true

##### 行为与约束

调用方独占的控制器；NULL无操作。

### 返回值



### 失败方式



### 限制与注意

- 日志自身的筛选和输出策略继续生效；不自动监听配置源或缓存更新。

### 具体示例

#### 内部宿主调用

##### 标题

内部宿主调用

##### 适用语言/范围

c

##### 错误码/代码

```c
ws_log_config_destroy(config);
```

### 源码溯源

- `src/log/section_config.h`；SHA-256 `d96d64e61c20050f8737c5651e1c182aab122ddfcee0ddf36c11c39204a2adfa`；[实现归属](http://127.0.0.1:8770/p/ws/?node=log)。


---

## ws_log_config_reload

实现状态：**internal**；契约来源：`docs/api/data/runtime_controls.json`，条目 `log-section-reload`。

### 名称

ws_log_config_reload

### 完整签名

int ws_log_config_reload(WsLogConfig *config, char *error, size_t capacity)

### 用途

显式重读缓存中的 [log] 并原子替换基线。

### 分类

Log / 全局配置段

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/log/section_config.h

### 行为与约束

- 只在 Runtime owner 线程使用；读取进程配置缓存的 log 段，不读文件、不经 MQ、不 yield。registry/logger 必须活到控制器销毁后；临时控制 VM 使用 32MiB Lua 堆预算，section 转换还受 ws.conf 的 wire/control 预算约束。
- 基线和状态只在全部转换、日志校验及输出准备成功后更新。失败保留旧基线和版本，记录失败计数及最多1023字节诊断；错误日志只含固定安全元数据，失败时有有界宿主兜底。

### 参数

#### config

##### 名称

config

##### 类型

WsLogConfig *

##### 必填

true

##### 行为与约束

有效控制器；NULL失败LOG_CONFIG_NOT_CONFIGURED。

#### error

##### 名称

error

##### 类型

char *

##### 必填

true

##### 行为与约束

借用错误缓冲区。

#### capacity

##### 名称

capacity

##### 类型

size_t

##### 必填

true

##### 行为与约束

缓冲区字节数；0不写错误。

### 返回值

#### ok

##### 名称

ok

##### 类型

int

##### 行为与约束

1成功，0失败；不抛Lua错误。缺段成功重置为内置基线；成功保留运行时覆盖，增加reloads，保存global_snapshot_version（缺段为0）；失败增加failures。

### 失败方式



### 限制与注意

- 日志自身的筛选和输出策略继续生效；不自动监听配置源或缓存更新。

### 具体示例

#### 内部宿主调用

##### 标题

内部宿主调用

##### 适用语言/范围

c

##### 错误码/代码

```c
if(!ws_log_config_reload(config,error,sizeof error)){ /* original baseline remains */ }
```

### 源码溯源

- `src/log/section_config.h`；SHA-256 `d96d64e61c20050f8737c5651e1c182aab122ddfcee0ddf36c11c39204a2adfa`；[实现归属](http://127.0.0.1:8770/p/ws/?node=log)。


---

## WsLogConfig

实现状态：**internal**；契约来源：`docs/api/data/runtime_controls.json`，条目 `log-section-type`。

### 名称

WsLogConfig

### 完整签名

typedef struct WsLogConfig WsLogConfig;

### 用途

宿主持有的日志配置段控制器。

### 分类

Log / 全局配置段

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/log/section_config.h

### 行为与约束

- 只在 Runtime owner 线程使用；读取进程配置缓存的 log 段，不读文件、不经 MQ、不 yield。registry/logger 必须活到控制器销毁后；临时控制 VM 使用 32MiB Lua 堆预算，section 转换还受 ws.conf 的 wire/control 预算约束。
- 基线和状态只在全部转换、日志校验及输出准备成功后更新。失败保留旧基线和版本，记录失败计数及最多1023字节诊断；错误日志只含固定安全元数据，失败时有有界宿主兜底。

### 参数



### 返回值

#### ownership

##### 名称

ownership

##### 类型

opaque pointer

##### 行为与约束

由 create 创建并由 destroy 释放；不持有业务 VM 对象，保存 logger/registry 借用引用、目录副本、最近成功段版本和有界状态。

### 失败方式



### 限制与注意

- 日志自身的筛选和输出策略继续生效；不自动监听配置源或缓存更新。

### 具体示例

#### 内部宿主调用

##### 标题

内部宿主调用

##### 适用语言/范围

c

##### 错误码/代码

```c
WsLogConfig *config=NULL;
```

### 源码溯源

- `src/log/section_config.h`；SHA-256 `d96d64e61c20050f8737c5651e1c182aab122ddfcee0ddf36c11c39204a2adfa`；[实现归属](http://127.0.0.1:8770/p/ws/?node=log)。


