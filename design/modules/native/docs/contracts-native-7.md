# 框架内部 C 接口：Loader / 捕获

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws_loader_create` — 扫描并固定整个源码根及有效 package.wd 声明。（internal）

---

## ws_loader_create

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-loader-create`。

### 名称

ws_loader_create

### 完整签名

WsLoader *ws_loader_create(const char *root, const char *definition, char *error, size_t error_capacity)

### 分类

Loader / 捕获

### 用途

扫描并固定整个源码根及有效 package.wd 声明。

### 行为与约束

- 规范化 root 的真实路径，完成两次捕获比对后返回不可变源码对象，不执行目录声明或业务源文件。首轮限制：总源码 64 MiB、单文件 4 MiB、16384 项、64 层目录。
- 捕获范围是整个根，不只是本 module 静态依赖；私有/公共许可在后续装载时根据调用来源和当前 VM definition 检查。
- 捕获仍包含 *.test.lua 和旧 *_test.lua，用于完整源码快照、指纹和测试计划；生产仅在入口/依赖加载时拒绝执行这些文件，不因目录中存在它们而整体拒绝捕获。
- 捕获实际Lua实现、package.wd和WSMP1 sidecar；加载时验证map数据及生成Lua SHA。业务原.ws通过map身份定位，不在此即时编译原始WS。捕获总量64MiB、Lua单文件4MiB、map单文件8MiB、文件最多16384。

### 实现状态

internal

### 适用语言/范围

C

### 参数

#### root

##### 名称

root

##### 类型

const char *

##### 必填

true

##### 行为与约束

存在的源码根目录路径；内部保存 realpath 结果。

#### definition

##### 名称

definition

##### 类型

const char *

##### 必填

true

##### 行为与约束

当前 module 定义名，非空且不能含 #；不是 room#17 这类实例名。

#### error

##### 名称

error

##### 类型

char *

##### 必填

true

##### 行为与约束

失败诊断的调用方缓冲区；建议至少 192 字节。capacity 为 0 时可不提供存储。

#### error_capacity

##### 名称

error_capacity

##### 类型

size_t

##### 必填

true

##### 行为与约束

error 缓冲容量，包含末尾 NUL 的空间；0 时不写诊断。

### 返回值

#### loader

##### 名称

loader

##### 类型

WsLoader * | NULL

##### 行为与约束

成功返回持有封存字节的对象；失败 NULL，诊断写入 error。

### 失败方式

#### INVALID_MODULE_NAME

##### 错误码/代码

INVALID_MODULE_NAME

##### 行为与约束

root/definition 缺失、定义名为空或含 #。

#### SOURCE_MISSING

##### 错误码/代码

SOURCE_MISSING

##### 行为与约束

根/文件不存在、不可读或捕获路径失效。

#### SOURCE_CHANGED

##### 错误码/代码

SOURCE_CHANGED

##### 行为与约束

读取/二次扫描发现文件、声明或真实路径变化。

#### SOURCE_LIMIT

##### 错误码/代码

SOURCE_LIMIT

##### 行为与约束

总大小、文件大小、数量或深度超过上限。

#### SOURCE_OUTSIDE_ROOT / SOURCE_PATH_CYCLE

##### 错误码/代码

SOURCE_OUTSIDE_ROOT / SOURCE_PATH_CYCLE

##### 行为与约束

软链接逃出允许根或形成目录循环。

#### INVALID_PACKAGE_DECLARATION

##### 错误码/代码

INVALID_PACKAGE_DECLARATION

##### 行为与约束

package.wd 不符合受限声明格式。

#### OUT_OF_MEMORY

##### 错误码/代码

OUT_OF_MEMORY

##### 行为与约束

原生存储分配失败。

### 限制与注意

- error_capacity>0 时 error 必须是有效可写缓冲，不能传 NULL。
- 创建成功不代表入口已编译或模块已启动。

### 具体示例

#### 捕获源码

##### 标题

捕获源码

##### 适用语言/范围

c

##### 错误码/代码

```c
char error[512];
WsLoader *loader = ws_loader_create("build/examples/demo/current", "room", error, sizeof error);
if (!loader) { fprintf(stderr, "%s\n", error); return 1; }
/* keep loader alive until every associated Lua state is closed */
```

### 实现来源

src/loader/loader.c

### 源码溯源

- `src/loader/loader.c`；SHA-256 `ed86559a6722af6d7b8fe727ad393da3473fe3ae3027daeca8a5a831a051f360`；[实现归属](http://127.0.0.1:8770/p/ws/?node=loader_provenance)。


