# 框架内部 C 接口：内部 C 接口

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws_loader_create_tool` — 创建只供显式生成工具使用的不可变源码捕获。（internal）
- `ws_loader_project_package` — 查询源码项目中某WS文件的最近目录声明。（internal）
- `ws_loader_create_script` — 创建独立WS脚本执行的不可变源码捕获。（internal）

---

## ws_loader_create_tool

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-loader-create-tool`。

### 名称

ws_loader_create_tool

### 完整签名

WsLoader *ws_loader_create_tool(const char *root, char *error, size_t error_capacity);

### 分类

内部 C 接口

### 用途

创建只供显式生成工具使用的不可变源码捕获。

### 行为与约束

- 与普通loader一样持有捕获的Lua、package.wd和已验证WS来源。工具入口允许.gen.lua及普通同owner/public helper；不允许测试、gen互引或ws业务原生模块。
- 返回loader由调用方独占，与单个工具VM绑定；必须在关闭该VM及其coroutine后destroy。该函数自身不创建VM、不安装io/os或内存预算。

### 参数

#### root

##### 名称

root

##### 类型

const char *

##### 必填

true

##### 行为与约束

借用规范构建根路径，通常为已固定的.ws-gen/current物理generation。

#### error / error_capacity

##### 名称

error / error_capacity

##### 类型

char * / size_t

##### 必填

true

##### 行为与约束

调用者持有的错误缓冲及容量。

### 返回值

#### loader

##### 名称

loader

##### 类型

WsLoader * | NULL

##### 行为与约束

成功返回新捕获，调用方取得所有权；失败NULL并写error。

### 失败方式

#### SOURCE_* / INVALID_PACKAGE_DECLARATION / PACKAGE_METADATA_RENAMED

##### 错误码/代码

SOURCE_* / INVALID_PACKAGE_DECLARATION / PACKAGE_METADATA_RENAMED

##### 行为与约束

路径、捕获或声明失败；提供有界错误文本，不执行源码。

### 限制与注意

- 同步控制面操作，不yield；所有C指针及缓冲由调用者保证有效。

### 具体示例

#### 内部控制面用法

##### 标题

内部控制面用法

##### 适用语言/范围

c

##### 错误码/代码

```c
char error[512];
WsLoader *loader = ws_loader_create_tool(generation, error, sizeof error);
/* Close the tool Lua VM before ws_loader_destroy(loader). */
```

### 实现来源

src/loader/loader.h

### 适用语言/范围

C

### 实现状态

internal

### 源码溯源

- `src/loader/loader.h`；SHA-256 `2e8666bee6031f726cdba41c381fc853703f594f861e2a6abf632dfd038507aa`；[实现归属](http://127.0.0.1:8770/p/ws/?node=loader_provenance)。


---

## ws_loader_project_package

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-loader-project-package`。

### 名称

ws_loader_project_package

### 完整签名

int ws_loader_project_package(const char *project, const char *relative_ws, char *owner, size_t owner_capacity, char *package_directory, size_t directory_capacity, char *error, size_t error_capacity);

### 分类

内部 C 接口

### 用途

查询源码项目中某WS文件的最近目录声明。

### 行为与约束

- 从项目内相对WS路径读取并验证受限package.wd祖先声明，返回owner与声明目录；不编译或执行源码，不创建业务VM。
- 所有结果写入调用者缓冲，public owner为空字符串，根目录路径为空字符串。结果属于当前磁盘开发输入，不等于某运行VM的封存权限快照。

### 参数

#### project / relative_ws

##### 名称

project / relative_ws

##### 类型

const char *

##### 必填

true

##### 行为与约束

借用有效源码根和根内相对WS路径。

#### owner / owner_capacity

##### 名称

owner / owner_capacity

##### 类型

char * / size_t

##### 必填

true

##### 行为与约束

接收NUL结尾module名；public为空。

#### package_directory / directory_capacity

##### 名称

package_directory / directory_capacity

##### 类型

char * / size_t

##### 必填

true

##### 行为与约束

接收相对project的声明目录；根为""。

#### error / error_capacity

##### 名称

error / error_capacity

##### 类型

char * / size_t

##### 必填

true

##### 行为与约束

调用者错误缓冲及容量。

### 返回值

#### result

##### 名称

result

##### 类型

int

##### 行为与约束

0成功；1失败，结果缓冲不作为有效声明使用。

### 失败方式

#### SOURCE_* / INVALID_PACKAGE_DECLARATION / PACKAGE_METADATA_RENAMED

##### 错误码/代码

SOURCE_* / INVALID_PACKAGE_DECLARATION / PACKAGE_METADATA_RENAMED

##### 行为与约束

路径、捕获或声明失败；提供有界错误文本，不执行源码。

### 限制与注意

- 同步控制面操作，不yield；所有C指针及缓冲由调用者保证有效。

### 具体示例

#### 内部控制面用法

##### 标题

内部控制面用法

##### 适用语言/范围

c

##### 错误码/代码

```c
char owner[256], directory[4096], error[512];
int result = ws_loader_project_package("modules", "app/schema.gen.ws", owner, sizeof owner, directory, sizeof directory, error, sizeof error);
```

### 实现来源

src/loader/loader.h

### 适用语言/范围

C

### 实现状态

internal

### 源码溯源

- `src/loader/loader.h`；SHA-256 `2e8666bee6031f726cdba41c381fc853703f594f861e2a6abf632dfd038507aa`；[实现归属](http://127.0.0.1:8770/p/ws/?node=loader_provenance)。


---

## ws_loader_create_script

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-loader-create-script`。

### 名称

ws_loader_create_script

### 完整签名

WsLoader *ws_loader_create_script(const char *root, char *error, size_t error_capacity);

### 分类

内部 C 接口

### 用途

创建独立WS脚本执行的不可变源码捕获。

### 行为与约束

- 供ws run使用，允许普通.ws编译实现或.gen.lua作为显式脚本入口，入口可public；依赖仍为普通同owner/public helper，不允许测试或gen依赖，不注册服务原生模块。
- loader拥有捕获Lua、目录声明和已验证WSMP1来源；关闭目标VM及所有coroutine后才destroy。该函数自身不创建VM，不提供标准库、内存限额、命令生成或服务启动。

### 参数

#### root

##### 名称

root

##### 类型

const char *

##### 必填

true

##### 行为与约束

借用规范构建根路径，通常为已固定的.ws-gen/current物理generation。

#### error / error_capacity

##### 名称

error / error_capacity

##### 类型

char * / size_t

##### 必填

true

##### 行为与约束

调用者持有的错误缓冲及容量。

### 返回值

#### loader

##### 名称

loader

##### 类型

WsLoader * | NULL

##### 行为与约束

成功返回新捕获，调用方取得所有权；失败NULL并写error。

### 失败方式

#### SOURCE_* / INVALID_PACKAGE_DECLARATION / PACKAGE_METADATA_RENAMED

##### 错误码/代码

SOURCE_* / INVALID_PACKAGE_DECLARATION / PACKAGE_METADATA_RENAMED

##### 行为与约束

路径、捕获或声明失败；提供有界错误文本，不执行源码。

### 限制与注意

- 同步控制面操作，不yield；所有C指针及缓冲由调用者保证有效。

### 具体示例

#### 内部控制面用法

##### 标题

内部控制面用法

##### 适用语言/范围

c

##### 错误码/代码

```c
char error[512];
WsLoader *loader = ws_loader_create_script(generation, error, sizeof error);
/* Close the standalone script VM before destroying the capture. */
```

### 实现来源

src/loader/loader.h

### 适用语言/范围

C

### 实现状态

internal

### 源码溯源

- `src/loader/loader.h`；SHA-256 `2e8666bee6031f726cdba41c381fc853703f594f861e2a6abf632dfd038507aa`；[实现归属](http://127.0.0.1:8770/p/ws/?node=loader_provenance)。


