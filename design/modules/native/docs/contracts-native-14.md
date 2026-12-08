# 框架内部 C 接口：Loader / 查询

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws_loader_root` — 读取捕获根的规范真实路径。（internal）
- `ws_loader_source_bytes` — 读取捕获源码/声明字节总数。（internal）
- `ws_loader_error` — 读取 loader 最近一次入口装载诊断。（internal）
- `ws_loader_source_count` — 读取捕获文件条目数。（internal）

---

## ws_loader_root

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-loader-root`。

### 名称

ws_loader_root

### 完整签名

const char *ws_loader_root(const WsLoader *loader)

### 分类

Loader / 查询

### 用途

读取捕获根的规范真实路径。

### 行为与约束

- 返回对象持有的 realpath 字符串，不查询当前磁盘，也不会改变已捕获根。

### 实现状态

internal

### 适用语言/范围

C

### 参数

#### loader

##### 名称

loader

##### 类型

WsLoader *

##### 必填

true

##### 行为与约束

有效的源码捕获对象；调用线程负责其生命周期，不能在 Lua 闭包仍引用它时释放。

### 返回值

#### root

##### 名称

root

##### 类型

const char *

##### 行为与约束

借用的 NUL 结尾规范根路径。

### 失败方式



### 限制与注意

- 不可 free/修改；寿命截止 ws_loader_destroy。

### 具体示例

#### 打印来源根

##### 标题

打印来源根

##### 适用语言/范围

c

##### 错误码/代码

```c
printf("source root: %s\n", ws_loader_root(loader));
```

### 实现来源

src/loader/loader.c

### 源码溯源

- `src/loader/loader.c`；SHA-256 `ed86559a6722af6d7b8fe727ad393da3473fe3ae3027daeca8a5a831a051f360`；[实现归属](http://127.0.0.1:8770/p/ws/?node=loader_provenance)。


---

## ws_loader_source_bytes

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-loader-source-bytes`。

### 名称

ws_loader_source_bytes

### 完整签名

size_t ws_loader_source_bytes(const WsLoader *loader)

### 分类

Loader / 查询

### 用途

读取捕获源码/声明字节总数。

### 行为与约束

- 返回捕获的Lua、目录声明和map metadata全部原始字节数；map内嵌WS快照计入其文件大小。不是Lua heap或整个进程RSS。只读不分配，loader必须有效且存活。

### 实现状态

internal

### 适用语言/范围

C

### 参数

#### loader

##### 名称

loader

##### 类型

WsLoader *

##### 必填

true

##### 行为与约束

有效的源码捕获对象；调用线程负责其生命周期，不能在 Lua 闭包仍引用它时释放。

### 返回值

#### bytes

##### 名称

bytes

##### 类型

size_t

##### 行为与约束

本次捕获的源码与目录声明内容总字节数。

### 失败方式



### 限制与注意

- 保持项目捕获指标含义；编译进进程的公共类库不加入此项目计数。

### 具体示例

#### 查看捕获成本

##### 标题

查看捕获成本

##### 适用语言/范围

c

##### 错误码/代码

```c
printf("source bytes: %zu\n", ws_loader_source_bytes(loader));
```

### 实现来源

src/loader/loader.c

### 源码溯源

- `src/loader/loader.c`；SHA-256 `ed86559a6722af6d7b8fe727ad393da3473fe3ae3027daeca8a5a831a051f360`；[实现归属](http://127.0.0.1:8770/p/ws/?node=loader_provenance)。


---

## ws_loader_error

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-loader-error`。

### 名称

ws_loader_error

### 完整签名

const char *ws_loader_error(const WsLoader *loader)

### 分类

Loader / 查询

### 用途

读取 loader 最近一次入口装载诊断。

### 行为与约束

- 返回内部 error buffer 的借用指针；成功 load_entry 会将它清空。create 失败没有 loader，应读取创建调用的 error 输出。

### 实现状态

internal

### 适用语言/范围

C

### 参数

#### loader

##### 名称

loader

##### 类型

WsLoader *

##### 必填

true

##### 行为与约束

有效的源码捕获对象；调用线程负责其生命周期，不能在 Lua 闭包仍引用它时释放。

### 返回值

#### message

##### 名称

message

##### 类型

const char *

##### 行为与约束

内部 NUL 结尾诊断文本；成功后通常为空串。

### 失败方式



### 限制与注意

- 不要 free 或写该指针；下一次装载操作可能修改它，destroy 后立即失效。

### 具体示例

#### 取得最近诊断

##### 标题

取得最近诊断

##### 适用语言/范围

c

##### 错误码/代码

```c
int status = ws_loader_load_entry(L, loader, "room/main.lua");
if (status != LUA_OK) fprintf(stderr, "%s\n", ws_loader_error(loader));
```

### 实现来源

src/loader/loader.c

### 源码溯源

- `src/loader/loader.c`；SHA-256 `ed86559a6722af6d7b8fe727ad393da3473fe3ae3027daeca8a5a831a051f360`；[实现归属](http://127.0.0.1:8770/p/ws/?node=loader_provenance)。


---

## ws_loader_source_count

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-loader-source-count`。

### 名称

ws_loader_source_count

### 完整签名

size_t ws_loader_source_count(const WsLoader *loader)

### 分类

Loader / 查询

### 用途

读取捕获文件条目数。

### 行为与约束

- 返回捕获文件总条数，包括Lua、package.wd和map metadata；不只统计可执行脚本。只读不分配；loader必须有效且存活。

### 实现状态

internal

### 适用语言/范围

C

### 参数

#### loader

##### 名称

loader

##### 类型

WsLoader *

##### 必填

true

##### 行为与约束

有效的源码捕获对象；调用线程负责其生命周期，不能在 Lua 闭包仍引用它时释放。

### 返回值

#### count

##### 名称

count

##### 类型

size_t

##### 行为与约束

捕获文件条目数。

### 失败方式



### 限制与注意

- 保持项目捕获指标含义；编译进进程的公共类库不加入此项目计数。

### 具体示例

#### 来源诊断

##### 标题

来源诊断

##### 适用语言/范围

c

##### 错误码/代码

```c
printf("captured entries: %zu\n", ws_loader_source_count(loader));
```

### 实现来源

src/loader/loader.c

### 源码溯源

- `src/loader/loader.c`；SHA-256 `ed86559a6722af6d7b8fe727ad393da3473fe3ae3027daeca8a5a831a051f360`；[实现归属](http://127.0.0.1:8770/p/ws/?node=loader_provenance)。


