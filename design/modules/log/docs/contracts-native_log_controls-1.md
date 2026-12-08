# 日志 C 控制面：Log / 控制与调度

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws_log_apply_config` — 验证并原子替换[log] 配置段基线或patch运行时覆盖。（internal）
- `ws_log_push_state` — 压入进程日志统计与资源占用快照。（internal）
- `ws_log_tick` — 处理mute到期与洪泛汇总，不延长runtime生命周期。（internal）
- `ws_log_push_config` — 压入有效配置与运行时覆盖快照。（internal）
- `ws_log_control` — 通过纯数据命令复用业务日志控制的验证。（internal）
- `ws_log_next_deadline` — 查询下一次日志维护的单调时钟期限。（internal）

---

## ws_log_apply_config

实现状态：**internal**；契约来源：`docs/api/data/native_log_controls.json`，条目 `c-ws-log-apply-config`。

### 名称

ws_log_apply_config

### 完整签名

int ws_log_apply_config(lua_State *L, WsLogger *logger, int table_index, int baseline);

### 用途

验证并原子替换[log] 配置段基线或patch运行时覆盖。

### 行为与约束

- 字段结构同业务log.configure。baseline非0：用内置默认加当前输入构造完整[log] 配置段基线，再叠加既有运行时覆盖。baseline为0：输入作为稀疏运行时patch；缺项保留。
- 候选配置和输出文件全部验证、预打开后原子swap；世代短期引用保证渲染期间格式/目标一致。失败保留基线、覆盖、有效配置；失败前预创建的目录及空文件不回滚。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/log/log.h

### 分类

Log / 控制与调度

### 参数

#### L

##### 名称

L

##### 类型

lua_State *

##### 行为与约束

目标state或协程，只能由owner线程访问。所有会分配Lua值的调用须置于lua_pcall保护边界中。

##### 必填

true

#### logger

##### 名称

logger

##### 类型

WsLogger *

##### 行为与约束

借用的存活日志对象；寿命必须覆盖本次调用及所有使用它的state/finalizer。

##### 必填

true

#### table_index

##### 名称

table_index

##### 类型

int

##### 行为与约束

输入配置table栈索引，正索引或有效相对索引。

##### 必填

true

#### baseline

##### 名称

baseline

##### 类型

int

##### 行为与约束

非0替换[log] 配置段基线；0更新运行时覆盖。

##### 必填

true

### 返回值

#### count

##### 名称

count

##### 类型

int

##### 行为与约束

1，压入true；净增1个栈值。

### 失败方式

#### Lua 错误

##### 错误码/代码

Lua 错误

##### 行为与约束

类型/范围/未知字段、模板、命名/规则上限、文件打开或内存分配错误会抛Lua错误。调用方必须保护；错误不持有logger mutex。

### 限制与注意

- 成功净增1个栈值并返回1；失败抛Lua错误。只读取输入table，不接管其所有权，不执行其元方法，不yield。
- 进程配置互斥共享；从不同VM调用仍须各自由owner线程访问对应L。设置不写文件、不重置mute到期时间。

### 具体示例

#### 内部受保护调用示意

##### 标题

内部受保护调用示意

##### 适用语言/范围

c

##### 错误码/代码

```c
static int load_logging(lua_State *L) {
    WsLogger *logger = lua_touserdata(L, lua_upvalueindex(1));
    return ws_log_apply_config(L, logger, 1, 1);
}
/* Push this C closure plus validated config, then lua_pcall(L,1,1,0). */
```

### 源码溯源

- `src/log/log.h`；SHA-256 `33eabd155917a4e0a973f5b60378018a63c2da01f97ad1f4b99efb28856c3aa4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=log)。


---

## ws_log_push_state

实现状态：**internal**；契约来源：`docs/api/data/native_log_controls.json`，条目 `c-ws-log-push-state`。

### 名称

ws_log_push_state

### 完整签名

int ws_log_push_state(lua_State *L, WsLogger *logger);

### 用途

压入进程日志统计与资源占用快照。

### 行为与约束

- 返回结构同log.status，含config_version/emitted/filtered/suppressed/summaries/io_errors/overflow_count/sites/max_sites/mutes及runtime_overrides布尔。原生累计计数饱和，暴露时最多Lua最大整数。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/log/log.h

### 分类

Log / 控制与调度

### 参数

#### L

##### 名称

L

##### 类型

lua_State *

##### 行为与约束

目标state或协程，只能由owner线程访问。所有会分配Lua值的调用须置于lua_pcall保护边界中。

##### 必填

true

#### logger

##### 名称

logger

##### 类型

WsLogger *

##### 行为与约束

借用的存活日志对象；寿命必须覆盖本次调用及所有使用它的state/finalizer。

##### 必填

true

### 返回值

#### count

##### 名称

count

##### 类型

int

##### 行为与约束

1，栈顶为独立状态table，净增1个栈值。

### 失败方式

#### Lua 错误

##### 错误码/代码

Lua 错误

##### 行为与约束

类型/范围/未知字段、模板、命名/规则上限、文件打开或内存分配错误会抛Lua错误。调用方必须保护；错误不持有logger mutex。

### 限制与注意

- 成功净增1个栈值并返回1；失败抛Lua错误。只读取输入table，不接管其所有权，不执行其元方法，不yield。
- 读取时移除已过期mutes；不会触发文件写入。

### 具体示例

#### 内部受保护调用示意

##### 标题

内部受保护调用示意

##### 适用语言/范围

c

##### 错误码/代码

```c
static int query_log_state(lua_State *L) {
    return ws_log_push_state(L, lua_touserdata(L, lua_upvalueindex(1)));
}
```

### 源码溯源

- `src/log/log.h`；SHA-256 `33eabd155917a4e0a973f5b60378018a63c2da01f97ad1f4b99efb28856c3aa4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=log)。


---

## ws_log_tick

实现状态：**internal**；契约来源：`docs/api/data/native_log_controls.json`，条目 `c-ws-log-tick`。

### 名称

ws_log_tick

### 完整签名

void ws_log_tick(WsLogger *logger, uint64_t now_ms, int force);

### 用途

处理mute到期与洪泛汇总，不延长runtime生命周期。

### 行为与约束

- 定期移除到期屏蔽规则，尝试输出到期的suppressed摘要。force非0忽略摘要间隔，适用于flush、配置切换和退出收尾；仍尊重总/按名enabled=false。
- 摘要绕过等级、mute和token bucket，采用固定单行格式；写入失败保留计数并后移重试期限，累计io_errors。没有Lua操作、不抛Lua错误。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/log/log.h

### 分类

Log / 控制与调度

### 参数

#### logger

##### 名称

logger

##### 类型

WsLogger * | NULL

##### 行为与约束

借用日志对象；NULL为空操作。

##### 必填

true

#### now_ms

##### 名称

now_ms

##### 类型

uint64_t

##### 行为与约束

CLOCK_MONOTONIC毫秒；0时自行取得当前时间。

##### 必填

true

##### 默认值

0：当前单调时间

#### force

##### 名称

force

##### 类型

int

##### 行为与约束

非0立即尝试待汇总摘要；0只处理到期项。

##### 必填

true

##### 默认值

0

### 返回值



### 失败方式



### 限制与注意

- 调用可能同步写文件/终端并进行轮转；应从既有worker轮询，不新增长驻线程。
- 待汇总和mute定时器不得单独维持进程存活；短进程业务耗尽后强制尝试一次，然后退出。关闭全部state后destroy仍会最后尝试摘要。

### 具体示例

#### 内部受保护调用示意

##### 标题

内部受保护调用示意

##### 适用语言/范围

c

##### 错误码/代码

```c
ws_log_tick(logger, 0, 0); /* scheduler maintenance */
/* When business work is exhausted, do not wait for another deadline. */
ws_log_tick(logger, 0, 1);
```

### 源码溯源

- `src/log/log.h`；SHA-256 `33eabd155917a4e0a973f5b60378018a63c2da01f97ad1f4b99efb28856c3aa4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=log)。


---

## ws_log_push_config

实现状态：**internal**；契约来源：`docs/api/data/native_log_controls.json`，条目 `c-ws-log-push-config`。

### 名称

ws_log_push_config

### 完整签名

int ws_log_push_config(lua_State *L, WsLogger *logger);

### 用途

压入有效配置与运行时覆盖快照。

### 行为与约束

- 结果结构同log.get_config：总字段、limits、rate_limit、names、输出配置，以及config_version和runtime_overrides稀疏patch。配置世代在构造返回值期间保持存活。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/log/log.h

### 分类

Log / 控制与调度

### 参数

#### L

##### 名称

L

##### 类型

lua_State *

##### 行为与约束

目标state或协程，只能由owner线程访问。所有会分配Lua值的调用须置于lua_pcall保护边界中。

##### 必填

true

#### logger

##### 名称

logger

##### 类型

WsLogger *

##### 行为与约束

借用的存活日志对象；寿命必须覆盖本次调用及所有使用它的state/finalizer。

##### 必填

true

### 返回值

#### count

##### 名称

count

##### 类型

int

##### 行为与约束

1；栈顶为独立Lua table，净增1个栈值。

### 失败方式

#### Lua 错误

##### 错误码/代码

Lua 错误

##### 行为与约束

类型/范围/未知字段、模板、命名/规则上限、文件打开或内存分配错误会抛Lua错误。调用方必须保护；错误不持有logger mutex。

### 限制与注意

- 成功净增1个栈值并返回1；失败抛Lua错误。只读取输入table，不接管其所有权，不执行其元方法，不yield。
- 不检查输出是否可写，不渲染业务global，不消耗token；结果不与其他VM共享。

### 具体示例

#### 内部受保护调用示意

##### 标题

内部受保护调用示意

##### 适用语言/范围

c

##### 错误码/代码

```c
static int query_log(lua_State *L) {
    WsLogger *logger = lua_touserdata(L, lua_upvalueindex(1));
    return ws_log_push_config(L, logger);
}
```

### 源码溯源

- `src/log/log.h`；SHA-256 `33eabd155917a4e0a973f5b60378018a63c2da01f97ad1f4b99efb28856c3aa4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=log)。


---

## ws_log_control

实现状态：**internal**；契约来源：`docs/api/data/native_log_controls.json`，条目 `c-ws-log-control`。

### 名称

ws_log_control

### 完整签名

int ws_log_control(lua_State *L, WsLogger *logger, int command_index);

### 用途

通过纯数据命令复用业务日志控制的验证。

### 行为与约束

- 输入{op=...}，支持get_config/status/configure/reset/set_enabled/set_level/set_name_enabled/set_name_level/mute/unmute/list_mutes/flush。configure使用config字段；set_enabled用enabled，set_level用level，按名setter另给name；mute给rule和duration_ms，unmute给id。
- 成功返回{ok=true,result=<对应Lua接口单一返回值>}；flush失败转为抛Lua错误。此接口没有业务加载guard，应仅暴露给受控内部管理入口，不直接交给不可信业务或远端调用者。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/log/log.h

### 分类

Log / 控制与调度

### 参数

#### L

##### 名称

L

##### 类型

lua_State *

##### 行为与约束

目标state或协程，只能由owner线程访问。所有会分配Lua值的调用须置于lua_pcall保护边界中。

##### 必填

true

#### logger

##### 名称

logger

##### 类型

WsLogger *

##### 行为与约束

借用的存活日志对象；寿命必须覆盖本次调用及所有使用它的state/finalizer。

##### 必填

true

#### command_index

##### 名称

command_index

##### 类型

int

##### 行为与约束

纯数据命令table的有效栈索引；字段与对应业务Lua API一致。

##### 必填

true

### 返回值

#### count

##### 名称

count

##### 类型

int

##### 行为与约束

1，压入成功结果table；净增1个栈值。

### 失败方式

#### Lua 错误

##### 错误码/代码

Lua 错误

##### 行为与约束

类型/范围/未知字段、模板、命名/规则上限、文件打开或内存分配错误会抛Lua错误。调用方必须保护；错误不持有logger mutex。

### 限制与注意

- 成功净增1个栈值并返回1；失败抛Lua错误。只读取输入table，不接管其所有权，不执行其元方法，不yield。
- 所有更改只影响进程内logger，不自动写盘。调用方负责管理入口权限、帧上限、编码和外层错误应答。
- 由进程内 ws.admin.log 复用；不再通过性能采集 socket 暴露，也没有 ws log 客户端。

### 具体示例

#### 内部受保护调用示意

##### 标题

内部受保护调用示意

##### 适用语言/范围

c

##### 错误码/代码

```c
static int log_admin_command(lua_State *L) {
    WsLogger *logger = lua_touserdata(L, lua_upvalueindex(1));
    return ws_log_control(L, logger, 1);
}
/* Protect with lua_pcall; encode result or the caught error. */
```

### 源码溯源

- `src/log/log.h`；SHA-256 `33eabd155917a4e0a973f5b60378018a63c2da01f97ad1f4b99efb28856c3aa4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=log)。


---

## ws_log_next_deadline

实现状态：**internal**；契约来源：`docs/api/data/native_log_controls.json`，条目 `c-ws-log-next-deadline`。

### 名称

ws_log_next_deadline

### 完整签名

uint64_t ws_log_next_deadline(WsLogger *logger);

### 用途

查询下一次日志维护的单调时钟期限。

### 行为与约束

- 扫描现存mute的到期时间和可输出的pending摘要，返回最早绝对CLOCK_MONOTONIC毫秒。总/按名关闭的摘要不提供期限；重新开启后可再次形成待处理期限。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/log/log.h

### 分类

Log / 控制与调度

### 参数

#### logger

##### 名称

logger

##### 类型

WsLogger * | NULL

##### 行为与约束

借用日志对象；NULL返回0。

##### 必填

true

### 返回值

#### deadline

##### 名称

deadline

##### 类型

uint64_t

##### 行为与约束

绝对单调毫秒；0表示无待调度期限。

### 失败方式



### 限制与注意

- 不分配Lua值、不写日志、不yield、不抛错误；内部互斥读取。
- 只在仍有业务工作时用于缩短已有poll/sleep；不得因为这个deadline而让已完成进程继续等待。

### 具体示例

#### 内部受保护调用示意

##### 标题

内部受保护调用示意

##### 适用语言/范围

c

##### 错误码/代码

```c
uint64_t deadline = ws_log_next_deadline(logger);
/* Merge into the scheduler wake deadline only while business work exists. */
```

### 源码溯源

- `src/log/log.h`；SHA-256 `33eabd155917a4e0a973f5b60378018a63c2da01f97ad1f4b99efb28856c3aa4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=log)。


