# 业务测试与 benchmark：内部执行桥

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `test._collect / test._run` — 可信内置Lua库与C执行器之间的内部方法。（internal）
- `ws_runtime_test_execute` — 执行一份冻结测试计划并压入结构化结果。（internal）
- `WsTestHooks` — 测试子进程到父watchdog的阶段通知。（internal）
- `ws_testing_main` — 分派test/bench命令的父监督器。（internal）

---

## test._collect / test._run

实现状态：**internal**；契约来源：`docs/api/data/testing.json`，条目 `test-internal-execution`。

### 名称

test._collect / test._run

### 完整签名

test._collect(suite) / test._run(suite, name, kind)

### 分类

内部执行桥

### 用途

可信内置Lua库与C执行器之间的内部方法。

### 行为与约束

- _collect返回不含闭包的case/benchmark元数据。_run在K_TEST managed task中执行setup/body/cleanup，返回status/errors/skip/duration_ns/benchmark等纯数据。
- 内部桥不是业务测试入口，不应手工调用；它依赖C层阶段预算、sticky失败、微基准限制及父进程watchdog。
- 自动发现时_collect允许普通table导出的helper，返回helper标记和空case列表；实际_run仍要求注册的Suite，错误suite或抛错不当作通过。

### 参数

#### suite

##### 名称

suite

##### 类型

Suite | plain table（_collect）

##### 必填

true

##### 行为与约束

_run必须为本VM中test.suite注册的声明；_collect也接收无metatable普通helper表并返回helper=true及空用例。

#### name

##### 名称

name

##### 类型

string

##### 必填

true

##### 行为与约束

选中的名称；仅_run需要。

#### kind

##### 名称

kind

##### 类型

"case" | "bench"

##### 必填

true

##### 行为与约束

执行种类；仅_run需要。

### 返回值

#### data

##### 名称

data

##### 类型

table

##### 行为与约束

收集元数据或结构化执行结果；供内部控制协议编码。

### 失败方式

#### TEST_ARGUMENT

##### 错误码/代码

TEST_ARGUMENT

##### 行为与约束

参数类型、范围、数组结构或上下文状态错误时抛 Lua 错误。

#### 测试断言

##### 错误码/代码

测试断言

##### 行为与约束

断言先记录原生 sticky 失败，再抛私有错误标记；业务 pcall 吞掉错误也不会恢复通过。

### 限制与注意

- 内部实现可随执行器调整。

### 具体示例

#### 内部调用

##### 标题

内部调用

##### 适用语言/范围

c

##### 错误码/代码

```c
/* C executor resolves _collect / _run from the VM-local ws.test binding. */
```

### 实现状态

internal

### 实现来源

lualib/ws/test.lua

### 适用语言/范围

Lua

### aliases

- test._collect
- test._run

### 源码溯源

- `lualib/ws/test.lua`；SHA-256 `c2cab12b336a056df63c7e301f1f8dc746f2f884c8662bda925c82ca381c1a7e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=testing)。


---

## ws_runtime_test_execute

实现状态：**internal**；契约来源：`docs/api/data/testing.json`，条目 `c-test-runtime-execute`。

### 名称

ws_runtime_test_execute

### 完整签名

int ws_runtime_test_execute(lua_State *control, int spec, const char *phase, const char *case_name, const WsTestHooks *hooks)

### 分类

内部执行桥

### 用途

执行一份冻结测试计划并压入结构化结果。

### 行为与约束

- 仅在受监管子进程调用。执行器与生产runtime共用核心，但独立编译测试分支；collect不执行业务fixture，case/bench按真实生命周期执行。

### 参数

#### control

##### 名称

control

##### 类型

lua_State *

##### 必填

true

##### 行为与约束

调用线程独占的控制state。

#### spec

##### 名称

spec

##### 类型

int

##### 必填

true

##### 行为与约束

冻结的纯数据计划table栈索引。

#### phase

##### 名称

phase

##### 类型

const char *

##### 必填

true

##### 行为与约束

collect/case/bench。

#### case_name

##### 名称

case_name

##### 类型

const char *

##### 必填

false

##### 行为与约束

选中名称，collect可NULL。

##### 默认值

NULL

#### hooks

##### 名称

hooks

##### 类型

const WsTestHooks *

##### 必填

false

##### 行为与约束

借用阶段通知，调用期间有效。

##### 默认值

NULL

### 返回值

#### count

##### 名称

count

##### 类型

int

##### 行为与约束

1，控制state压入一个结果table；Lua错误须由调用者保护。

### 失败方式

#### Lua/runtime errors

##### 错误码/代码

Lua/runtime errors

##### 行为与约束

保护边界、所有权或计划错误；父进程另外施加硬期限。

### 限制与注意

- 不能在无父watchdog时把此函数当安全的任意Lua执行器。

### 具体示例

#### 受保护调用

##### 标题

受保护调用

##### 适用语言/范围

c

##### 错误码/代码

```c
/* inside lua_pcall-protected child callback */
return ws_runtime_test_execute(L, spec, "case", "加法", &hooks);
```

### 实现状态

internal

### 实现来源

src/testing/testing.h

### 适用语言/范围

C

### 源码溯源

- `src/testing/testing.h`；SHA-256 `fc03fee0a5a180a197932ce3e849bbc1ddbe24621aa1cc4f40f9b4cff76128ab`；[实现归属](http://127.0.0.1:8770/p/ws/?node=testing)。


---

## WsTestHooks

实现状态：**internal**；契约来源：`docs/api/data/testing.json`，条目 `c-test-hooks`。

### 名称

WsTestHooks

### 完整签名

struct WsTestHooks { void *context; void (*phase)(void *, const char *, uint64_t); }

### 分类

内部执行桥

### 用途

测试子进程到父watchdog的阶段通知。

### 行为与约束

- 借用的context和phase回调存活至本轮执行结束；回调只传有限的boot/body/cleanup阶段与毫秒预算，不执行用户Lua。父进程仍校验阶段推进和总期限。

### 参数

#### context

##### 名称

context

##### 类型

void *

##### 必填

true

##### 行为与约束

调用者拥有的协议上下文。

#### phase

##### 名称

phase

##### 类型

callback

##### 必填

true

##### 行为与约束

接收context、阶段名、budget_ms；不可无限重置期限。

### 返回值



### 失败方式

#### protocol / timeout

##### 错误码/代码

protocol / timeout

##### 行为与约束

父进程拒绝错误协议或终止超时子进程。

### 限制与注意

- 内部C接口，不是HostABI承诺。

### 具体示例

#### 内部协议

##### 标题

内部协议

##### 适用语言/范围

c

##### 错误码/代码

```c
WsTestHooks hooks = {.context = child, .phase = child_phase};
```

### 实现状态

internal

### 实现来源

src/testing/testing.h

### 适用语言/范围

C

### 源码溯源

- `src/testing/testing.h`；SHA-256 `fc03fee0a5a180a197932ce3e849bbc1ddbe24621aa1cc4f40f9b4cff76128ab`；[实现归属](http://127.0.0.1:8770/p/ws/?node=testing)。


---

## ws_testing_main

实现状态：**internal**；契约来源：`docs/api/data/testing.json`，条目 `c-test-main`。

### 名称

ws_testing_main

### 完整签名

int ws_testing_main(int argc, char **argv, int benchmark)

### 分类

内部执行桥

### 用途

分派test/bench命令的父监督器。

### 行为与约束

- argv从子命令之后开始；只在planning子进程执行受信任配置Lua。父进程读取冻结数据、启动隔离子进程、drain日志与控制协议，按显式参数生成报告。

### 参数

#### argc

##### 名称

argc

##### 类型

int

##### 必填

true

##### 行为与约束

剩余参数数量。

#### argv

##### 名称

argv

##### 类型

char **

##### 必填

true

##### 行为与约束

剩余CLI参数，借用。

#### benchmark

##### 名称

benchmark

##### 类型

int

##### 必填

true

##### 行为与约束

0=test，非0=bench。

### 返回值

#### exit_code

##### 名称

exit_code

##### 类型

int

##### 行为与约束

命令退出码，见ws test/ws bench。

### 失败方式

#### CLI / configuration / subprocess / REPORT_IO

##### 错误码/代码

CLI / configuration / subprocess / REPORT_IO

##### 行为与约束

通过终端与状态报告，返回非零。

### 限制与注意

- 内部C接口，不能与业务VM并发操作同一control state。

### 具体示例

#### 命令分派

##### 标题

命令分派

##### 适用语言/范围

c

##### 错误码/代码

```c
return ws_testing_main(argc-2, argv+2, 0);
```

### 实现状态

internal

### 实现来源

src/testing/testing.h

### 适用语言/范围

C

### 源码溯源

- `src/testing/testing.h`；SHA-256 `fc03fee0a5a180a197932ce3e849bbc1ddbe24621aa1cc4f40f9b4cff76128ab`；[实现归属](http://127.0.0.1:8770/p/ws/?node=testing)。


