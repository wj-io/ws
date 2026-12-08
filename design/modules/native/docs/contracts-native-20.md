# 框架内部 C 接口：配置

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws_conf_parse_yaml` — 私有 YAML 解析桥：从 Lua 字符串构造保留顺序的语法树。（internal）
- `WsConfGuard` — 检查当前 VM 阶段是否允许配置操作。（internal）
- `ws_conf_push_api` — 建立带当前 VM 身份的受信任 ws.conf 库。（internal）

---

## ws_conf_parse_yaml

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-conf-parse-yaml`。

### 名称

ws_conf_parse_yaml

### 完整签名

int ws_conf_parse_yaml(lua_State *L);

### 分类

配置

### 用途

私有 YAML 解析桥：从 Lua 字符串构造保留顺序的语法树。

### 行为与约束

- 仅供受信任 ws.conf 工厂使用的 lua_CFunction；不是业务 VM 可直接 require 的 API。读取栈索引 1 的 YAML 字符串并返回一个 AST table，不做文件 I/O，不进行配置类型推断、变量展开、别名展开或业务对象更新。
- 节点公用字段为 kind、line、column；行列从 1 开始。map.items 是有序稠密数组，每项为 {keyNode,valueNode}；seq.items 是有序节点数组。scalar 包含 value 字节字符串、quoted 布尔和可选 tag；这里 quoted 表示非 plain 标量风格，包含块字符串。map/seq/scalar 可有 anchor，map/seq 可有 tag；alias 包含 name。
- 字符串在 parser 事件推进前复制为 Lua 所有；返回 AST 与原文、parser 生命周期独立。空流返回空 map；非空流只允许一个文档，根节点类型由 Lua 配置前端进一步验证。
- 原生 parser 与当前事件由可关闭 userdata 持有，Lua 错误或内存分配失败的栈展开会释放 parser/event；正常返回前也显式释放。无跨 VM 资源共享，不创建线程，不 yield。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/conf/yaml.h

### 参数

#### L

##### 名称

L

##### 类型

lua_State *

##### 必填

true

##### 行为与约束

当前 owner 线程持有的 VM/协程；栈索引 1 必须是 string。需要调用方通过 lua_pcall 等捕获 Lua 长跳转错误。

#### stack[1]

##### 名称

stack[1]

##### 类型

string

##### 必填

true

##### 行为与约束

完整 YAML 文本，最多 4194304 字节（4 MiB）。此层不执行 ConfigFile 的较低 max_bytes 预算。

### 返回值

#### result count

##### 名称

result count

##### 类型

int = 1

##### 行为与约束

成功向 C 调用结果返回一棵 Lua AST；节点/元数据的所有权交给 Lua GC。

#### AST

##### 名称

AST

##### 类型

plain table

##### 行为与约束

kind 为 map、seq、scalar 或 alias；kind 专属字段见详细说明。所有重复键和别名以语法节点保留，由 Lua 前端检查语义。

### 失败方式

#### CONF_ARGUMENT

##### 错误码/代码

CONF_ARGUMENT

##### 行为与约束

索引 1 不是 string，抛 Lua 错误。

#### CONF_YAML

##### 错误码/代码

CONF_YAML

##### 行为与约束

libyaml 语法/原生分配失败、流/文档结构错误，抛带行列诊断的 Lua 错误。

#### CONF_LIMIT

##### 错误码/代码

CONF_LIMIT

##### 行为与约束

输入或标量与元数据累计超过 4 MiB；parser 事件/语法节点超过 100000；容器深度超过 32；Lua 栈不足。

#### Lua 内存错误

##### 错误码/代码

Lua 内存错误

##### 行为与约束

构造 Lua AST 失败，抛 Lua 内存错误；parser/event 的关闭保护仍适用。

### 限制与注意

- 绑定为私有 native.yaml；只有受信任 Lua 工厂可访问，不应直接向业务导出。
- 底层 libyaml 0.2.5 及上游嵌套深度修复静态编入 ws；vendor 基线、归档和补丁追溯信息见 vendor/libyaml。
- 不解析自定义对象，不对标签作实例化；配置允许的标准标签和别名规则由 Lua 前端决定。

### 具体示例

#### 受保护地调用内部解析桥

##### 标题

受保护地调用内部解析桥

##### 适用语言/范围

c

##### 错误码/代码

```c
/* Internal host/test context only; not a ws business Lua API. */
lua_pushcfunction(L, ws_conf_parse_yaml);
lua_pushliteral(L, "server:\n  port: 8080\n");
if (lua_pcall(L, 1, 1, 0) != LUA_OK) {
    fprintf(stderr, "%s\n", lua_tostring(L, -1));
    lua_pop(L, 1);
    return 1;
}
/* stack top is the Lua-owned map AST. */
lua_pop(L, 1);
```

### 源码溯源

- `src/conf/yaml.h`；SHA-256 `c6f4ca33f80a69fdf1f0c630e7aa700796bdcb8b8fca80eefe3d6ea25cb3b35e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=conf)。


---

## WsConfGuard

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-conf-guard`。

### 名称

WsConfGuard

### 完整签名

typedef int (*WsConfGuard)(void *context);

### 分类

配置

### 用途

检查当前 VM 阶段是否允许配置操作。

### 行为与约束

- 由配置绑定保留并在原生入口前检查。ws 使用 module 生命周期条件禁止加载/prepare 阶段访问实际配置、环境和发布操作；guard 返回 0 时抛 PREPARE_EFFECT_FORBIDDEN。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/conf/conf.h

### 参数

#### context

##### 名称

context

##### 类型

void *

##### 必填

true

##### 行为与约束

ws_conf_push_api 提供的借用上下文；其寿命必须覆盖所有绑定 state/协程。

### 返回值

#### allowed

##### 名称

allowed

##### 类型

int

##### 行为与约束

非 0 允许调用，0 禁止。

### 失败方式

#### 调用约束

##### 错误码/代码

调用约束

##### 行为与约束

回调不得调用 Lua、分配、yield、抛错或保留 Lua 拥有的指针。

### 限制与注意

- NULL guard 表示允许访问。文件对象 close 是本地清理，可用于关闭阶段；具体 Lua 生命周期规则由受信任封装管理。

### 具体示例

#### 绑定 module 阶段检查

##### 标题

绑定 module 阶段检查

##### 适用语言/范围

c

##### 错误码/代码

```c
static int config_guard(void *context) {
    Module *module = context;
    return !module->loading && !module->closing;
}
```

### 源码溯源

- `src/conf/conf.h`；SHA-256 `430fdef992df1a607bb6b3e992fdcf8589f650de8968e6703345c9c7c3639cda`；[实现归属](http://127.0.0.1:8770/p/ws/?node=conf)。


---

## ws_conf_push_api

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-conf-push-api`。

### 名称

ws_conf_push_api

### 完整签名

int ws_conf_push_api(lua_State *L, const char *config_directory,
                    WsConfGuard guard, void *context,
                    int shared_index, int module_index, int log_index);

### 分类

配置

### 用途

建立带当前 VM 身份的受信任 ws.conf 库。

### 行为与约束

- 构造 VM 内原生助手，加载编译时嵌入 ws 的 lualib/ws/conf.lua 受信任工厂，传入助手、shared、module、log API table，最后压入对业务可见的配置 API table。绑定自身不读取配置文件，也不启动监控。
- 输入 API table 必须来自当前实际 VM 身份的框架绑定；配置发布的 publisher/Incarnation 来自传入 shared，监控任务归属来自传入 module。工厂及助手不向业务暴露通用 Lua load、io 或环境修改能力。
- 这是无registry的内部standalone/日志解析兼容工厂，保留旧未登记段与watch前置规则，不自动写Runtime全局缓存。普通Runtime业务改用ws_conf_push_registered_api；此入口的load_section没有保留段时返回CONF_SECTION_NOT_FOUND。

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

由 owner 线程使用的目标 VM/协程，必须处于可捕获 Lua 错误的保护边界内。

#### config_directory

##### 名称

config_directory

##### 类型

const char *

##### 必填

true

##### 行为与约束

runtime.lua 所在绝对目录。绑定时复制到 Lua 所有的上下文；调用返回后不继续借用传入字符串。路径须在平台 PATH_MAX 范围内。

#### guard

##### 名称

guard

##### 类型

WsConfGuard | NULL

##### 必填

true

##### 行为与约束

生命周期检查回调；NULL 允许原生配置入口。

#### context

##### 名称

context

##### 类型

void *

##### 必填

true

##### 行为与约束

借用宿主对象，必须存活到整个 VM（含所有 coroutine）关闭。

#### shared_index

##### 名称

shared_index

##### 类型

int

##### 必填

true

##### 行为与约束

已压栈、具有当前 VM 实例身份的 ws.shared table 索引。

#### module_index

##### 名称

module_index

##### 类型

int

##### 必填

true

##### 行为与约束

当前 VM 的 ws.module table 索引。

#### log_index

##### 名称

log_index

##### 类型

int

##### 必填

true

##### 行为与约束

当前 VM 的 ws.log table 索引。

### 返回值

#### stack results

##### 名称

stack results

##### 类型

int = 1

##### 行为与约束

保留调用前栈值，额外在栈顶压入配置 API table。Lua C 调用者可返回该单一顶层结果。

### 失败方式

#### Lua 错误

##### 错误码/代码

Lua 错误

##### 行为与约束

参数/栈索引无效、Lua 分配失败、嵌入源码加载或工厂执行失败可抛错；必须由调用方 pcall 等保护。

### 限制与注意

- shared/module/log 索引接受绝对或普通相对栈索引，不接受 pseudo-index。函数会在构造前固定其绝对位置。
- 该函数分配并执行受信任 Lua，不得在不能长跳转或持有外部未保护资源的区域调用。文件读取助手在产生 Lua 分配前关闭所有临时描述符。
- 配置文件每次重新从磁盘捕获；内嵌工厂源码属于 ws 构建物，不从业务目录动态替换。
- 不创建 OS 线程，监控由传入 module.spawn_child/sleep 实现；Lua state 仍只能由 owner 线程访问。

### 具体示例

#### 传入既有框架绑定

##### 标题

传入既有框架绑定

##### 适用语言/范围

c

##### 错误码/代码

```c
/* The stack already contains current-VM API tables. */
int shared_index = lua_absindex(L, -3);
int module_index = lua_absindex(L, -2);
int log_index = lua_absindex(L, -1);
return ws_conf_push_api(L, config_directory, config_guard, module,
                        shared_index, module_index, log_index);
```

### 源码溯源

- `src/conf/conf.h`；SHA-256 `430fdef992df1a607bb6b3e992fdcf8589f650de8968e6703345c9c7c3639cda`；[实现归属](http://127.0.0.1:8770/p/ws/?node=conf)。


