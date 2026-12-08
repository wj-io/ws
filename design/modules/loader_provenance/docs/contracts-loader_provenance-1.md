# 受控加载器与 WSMP1 来源：来源查询 / 内部 C 接口

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws_loader_display_path` — 取得当前捕获版本供诊断和IDE显示的原始源码路径。（internal）
- `ws_loader_executable_path` — 把WS显示身份或chunk标签定位到本捕获的实际Lua实现路径。（internal）
- `ws_loader_display_relative` — 取得原始WS根相对显示身份，兼容Lua返回其捕获相对路径。（internal）
- `ws_loader_compiler_binding` — 查询名字在生成行区间内是否属于编译器临时绑定。（internal）
- `ws_loader_display_line` — 将生成Lua行映射到原始WS行，未知映射返回0。（internal）
- `ws_loader_source_line_exists` — 验证原始WS行是否有生成行对应，供精确断点校验。（internal）
- `ws_loader_has_source_map` — 查询捕获实现是否具有已验证的WS来源映射。（internal）
- `ws_loader_display_content` — 取得原始WS或兼容Lua的不可变捕获源码字节。（internal）

---

## ws_loader_display_path

实现状态：**internal**；契约来源：`docs/api/data/loader_provenance.json`，条目 `c-ws-loader-display-path`。

### 名称

ws_loader_display_path

### 完整签名

const char *ws_loader_display_path(const WsLoader *loader, const char *path_or_tag);

### 分类

来源查询 / 内部 C 接口

### 用途

取得当前捕获版本供诊断和IDE显示的原始源码路径。

### 行为与约束

- 有WSMP1时返回构建时原始WS根与相对路径组合的绝对路径；旧Lua返回捕获Lua规范路径。不会要求当前磁盘还存在该源码。

### 参数

#### loader

##### 名称

loader

##### 类型

const WsLoader * | NULL

##### 必填

true

##### 行为与约束

当前owner线程借用的不可变loader捕获；NULL按未知处理。对象与其VM/协程生命周期绑定，销毁后所有返回指针失效。

#### path_or_tag

##### 名称

path_or_tag

##### 类型

const char * | NULL

##### 必填

true

##### 行为与约束

精确chunk tag、捕获Lua相对/规范路径，或已验证map中的原始WS相对/绝对路径；不读磁盘realpath，NULL按未知处理。身份只用于来源显示，不授予导入权限。

### 返回值

#### path

##### 名称

path

##### 类型

const char * | NULL

##### 行为与约束

借用至loader销毁，未知返回NULL；是显示身份，不能直接用作导入授权。

### 失败方式



### 限制与注意

- 只读、零分配，不调用Lua、不读文件、不yield；只在loader存活期间由owner线程使用。
- 原始WS内容来自该VM捕获的WSMP1快照，不能用后来修改的磁盘源码替代；旧Lua保留其自身内容和行号。

### 具体示例

#### 内部只读查询示例

##### 标题

内部只读查询示例

##### 适用语言/范围

c

##### 错误码/代码

```c
const char *source_path = ws_loader_display_path(loader, chunk_tag);
/* Store only while loader remains alive. */
```

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/loader/loader.h

### 源码溯源

- `src/loader/loader.h`；SHA-256 `2e8666bee6031f726cdba41c381fc853703f594f861e2a6abf632dfd038507aa`；[实现归属](http://127.0.0.1:8770/p/ws/?node=loader_provenance)。


---

## ws_loader_executable_path

实现状态：**internal**；契约来源：`docs/api/data/loader_provenance.json`，条目 `c-ws-loader-executable-path`。

### 名称

ws_loader_executable_path

### 完整签名

const char *ws_loader_executable_path(const WsLoader *loader, const char *path_or_tag);

### 分类

来源查询 / 内部 C 接口

### 用途

把WS显示身份或chunk标签定位到本捕获的实际Lua实现路径。

### 行为与约束

- 成功返回source_root相对的可执行Lua文件名；不会触发加载、执行或重新解析，也不返回package元数据或sidecar本身。

### 参数

#### loader

##### 名称

loader

##### 类型

const WsLoader * | NULL

##### 必填

true

##### 行为与约束

当前owner线程借用的不可变loader捕获；NULL按未知处理。对象与其VM/协程生命周期绑定，销毁后所有返回指针失效。

#### path_or_tag

##### 名称

path_or_tag

##### 类型

const char * | NULL

##### 必填

true

##### 行为与约束

精确chunk tag、捕获Lua相对/规范路径，或已验证map中的原始WS相对/绝对路径；不读磁盘realpath，NULL按未知处理。身份只用于来源显示，不授予导入权限。

### 返回值

#### path

##### 名称

path

##### 类型

const char * | NULL

##### 行为与约束

借用的Lua相对路径，至loader销毁有效；未知返回NULL，调用方不得修改/释放。

### 失败方式



### 限制与注意

- 只读、零分配，不调用Lua、不读文件、不yield；只在loader存活期间由owner线程使用。
- 原始WS内容来自该VM捕获的WSMP1快照，不能用后来修改的磁盘源码替代；旧Lua保留其自身内容和行号。

### 具体示例

#### 内部只读查询示例

##### 标题

内部只读查询示例

##### 适用语言/范围

c

##### 错误码/代码

```c
const char *lua_path = ws_loader_executable_path(loader, "worker/main.ws");
/* No load or permission change occurs. */
```

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/loader/loader.h

### 源码溯源

- `src/loader/loader.h`；SHA-256 `2e8666bee6031f726cdba41c381fc853703f594f861e2a6abf632dfd038507aa`；[实现归属](http://127.0.0.1:8770/p/ws/?node=loader_provenance)。


---

## ws_loader_display_relative

实现状态：**internal**；契约来源：`docs/api/data/loader_provenance.json`，条目 `c-ws-loader-display-relative`。

### 名称

ws_loader_display_relative

### 完整签名

const char *ws_loader_display_relative(const WsLoader *loader, const char *path_or_tag);

### 分类

来源查询 / 内部 C 接口

### 用途

取得原始WS根相对显示身份，兼容Lua返回其捕获相对路径。

### 行为与约束

- 有WSMP1时返回map中原始.ws相对路径；旧Lua返回实际捕获相对路径。用于日志位置和其他诊断显示，不替代可执行Lua身份或owner鉴权。

### 参数

#### loader

##### 名称

loader

##### 类型

const WsLoader * | NULL

##### 必填

true

##### 行为与约束

当前owner线程借用的不可变loader捕获；NULL按未知处理。对象与其VM/协程生命周期绑定，销毁后所有返回指针失效。

#### path_or_tag

##### 名称

path_or_tag

##### 类型

const char * | NULL

##### 必填

true

##### 行为与约束

精确chunk tag、捕获Lua相对/规范路径，或已验证map中的原始WS相对/绝对路径；不读磁盘realpath，NULL按未知处理。身份只用于来源显示，不授予导入权限。

### 返回值

#### path

##### 名称

path

##### 类型

const char * | NULL

##### 行为与约束

只读借用至loader销毁；未知为NULL，不进行文件系统访问或分配。

### 失败方式



### 限制与注意

- 只读、零分配，不调用Lua、不读文件、不yield；只在loader存活期间由owner线程使用。
- 原始WS内容来自该VM捕获的WSMP1快照，不能用后来修改的磁盘源码替代；旧Lua保留其自身内容和行号。

### 具体示例

#### 查询日志显示身份

##### 标题

查询日志显示身份

##### 适用语言/范围

c

##### 错误码/代码

```c
const char *file = ws_loader_display_relative(loader, chunk_tag);
/* Capture owns file; unknown must remain unknown. */
```

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/loader/loader.h

### 源码溯源

- `src/loader/loader.h`；SHA-256 `2e8666bee6031f726cdba41c381fc853703f594f861e2a6abf632dfd038507aa`；[实现归属](http://127.0.0.1:8770/p/ws/?node=loader_provenance)。


---

## ws_loader_compiler_binding

实现状态：**internal**；契约来源：`docs/api/data/loader_provenance.json`，条目 `c-ws-loader-compiler-binding`。

### 名称

ws_loader_compiler_binding

### 完整签名

int ws_loader_compiler_binding(const WsLoader *loader, const char *path_or_tag, int generated_line, const char *name);

### 分类

来源查询 / 内部 C 接口

### 用途

查询名字在生成行区间内是否属于编译器临时绑定。

### 行为与约束

- 使用sidecar明确记录的绑定来源及生成行闭区间，不按名字前缀猜测。匹配source绑定时优先返回0，避免把用户恰好使用相似名字的变量隐藏。
- 调试器可据此过滤真实编译临时变量；该信息不是稳定VarID、值身份或资源权限。

### 参数

#### loader

##### 名称

loader

##### 类型

const WsLoader * | NULL

##### 必填

true

##### 行为与约束

当前owner线程借用的不可变loader捕获；NULL按未知处理。对象与其VM/协程生命周期绑定，销毁后所有返回指针失效。

#### path_or_tag

##### 名称

path_or_tag

##### 类型

const char * | NULL

##### 必填

true

##### 行为与约束

精确chunk tag、捕获Lua相对/规范路径，或已验证map中的原始WS相对/绝对路径；不读磁盘realpath，NULL按未知处理。身份只用于来源显示，不授予导入权限。

#### generated_line

##### 名称

generated_line

##### 类型

int

##### 必填

true

##### 行为与约束

当前生成Lua行，从1开始；<=0返回0。

#### name

##### 名称

name

##### 类型

const char * | NULL

##### 必填

true

##### 行为与约束

调用期间借用的NUL结尾变量名；NULL返回0。名字必须按真实字节匹配，不做前缀推断。

### 返回值

#### compiler_owned

##### 名称

compiler_owned

##### 类型

int

##### 行为与约束

命中compiler区间且无同名source区间时1；无map、未知源/名字、无命中或非正行为0。

### 失败方式



### 限制与注意

- 只读、零分配，不调用Lua、不读文件、不yield；只在loader存活期间由owner线程使用。
- 原始WS内容来自该VM捕获的WSMP1快照，不能用后来修改的磁盘源码替代；旧Lua保留其自身内容和行号。

### 具体示例

#### 内部只读查询示例

##### 标题

内部只读查询示例

##### 适用语言/范围

c

##### 错误码/代码

```c
if (!ws_loader_compiler_binding(loader, chunk_tag, generated_line, local_name)) {
    /* A bounded raw-variable viewer may display this user binding. */
}
```

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/loader/loader.h

### 源码溯源

- `src/loader/loader.h`；SHA-256 `2e8666bee6031f726cdba41c381fc853703f594f861e2a6abf632dfd038507aa`；[实现归属](http://127.0.0.1:8770/p/ws/?node=loader_provenance)。


---

## ws_loader_display_line

实现状态：**internal**；契约来源：`docs/api/data/loader_provenance.json`，条目 `c-ws-loader-display-line`。

### 名称

ws_loader_display_line

### 完整签名

int ws_loader_display_line(const WsLoader *loader, const char *path_or_tag, int generated_line);

### 分类

来源查询 / 内部 C 接口

### 用途

将生成Lua行映射到原始WS行，未知映射返回0。

### 行为与约束

- 生成行从1开始；有map时查表得到原始WS行，表内0表示无可靠来源，不猜测为第1行。未知源、非正行和map表越界都返回0。
- 旧Lua的正行号原样返回，不在此函数核对EOF；需要存在性验证时使用ws_loader_source_line_exists。

### 参数

#### loader

##### 名称

loader

##### 类型

const WsLoader * | NULL

##### 必填

true

##### 行为与约束

当前owner线程借用的不可变loader捕获；NULL按未知处理。对象与其VM/协程生命周期绑定，销毁后所有返回指针失效。

#### path_or_tag

##### 名称

path_or_tag

##### 类型

const char * | NULL

##### 必填

true

##### 行为与约束

精确chunk tag、捕获Lua相对/规范路径，或已验证map中的原始WS相对/绝对路径；不读磁盘realpath，NULL按未知处理。身份只用于来源显示，不授予导入权限。

#### generated_line

##### 名称

generated_line

##### 类型

int

##### 必填

true

##### 行为与约束

Lua生成代码行，1起；<=0返回0。

### 返回值

#### source_line

##### 名称

source_line

##### 类型

int

##### 行为与约束

原始WS正行号，未知或无映射为0；旧Lua正行原样返回。

### 失败方式



### 限制与注意

- 只读、零分配，不调用Lua、不读文件、不yield；只在loader存活期间由owner线程使用。
- 原始WS内容来自该VM捕获的WSMP1快照，不能用后来修改的磁盘源码替代；旧Lua保留其自身内容和行号。

### 具体示例

#### 内部只读查询示例

##### 标题

内部只读查询示例

##### 适用语言/范围

c

##### 错误码/代码

```c
int line = ws_loader_display_line(loader, chunk_tag, generated_line);
if (line == 0) { /* keep source position unknown */ }
```

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/loader/loader.h

### 源码溯源

- `src/loader/loader.h`；SHA-256 `2e8666bee6031f726cdba41c381fc853703f594f861e2a6abf632dfd038507aa`；[实现归属](http://127.0.0.1:8770/p/ws/?node=loader_provenance)。


---

## ws_loader_source_line_exists

实现状态：**internal**；契约来源：`docs/api/data/loader_provenance.json`，条目 `c-ws-loader-source-line-exists`。

### 名称

ws_loader_source_line_exists

### 完整签名

int ws_loader_source_line_exists(const WsLoader *loader, const char *path_or_tag, int source_line);

### 分类

来源查询 / 内部 C 接口

### 用途

验证原始WS行是否有生成行对应，供精确断点校验。

### 行为与约束

- 有WS map时，至少一个生成行映射到给定WS行才返回1；纯类型或未映射行不自动重定位。旧Lua仅检查源行是否位于捕获文本行数内，不证明该行一定有可执行指令。

### 参数

#### loader

##### 名称

loader

##### 类型

const WsLoader * | NULL

##### 必填

true

##### 行为与约束

当前owner线程借用的不可变loader捕获；NULL按未知处理。对象与其VM/协程生命周期绑定，销毁后所有返回指针失效。

#### path_or_tag

##### 名称

path_or_tag

##### 类型

const char * | NULL

##### 必填

true

##### 行为与约束

精确chunk tag、捕获Lua相对/规范路径，或已验证map中的原始WS相对/绝对路径；不读磁盘realpath，NULL按未知处理。身份只用于来源显示，不授予导入权限。

#### source_line

##### 名称

source_line

##### 类型

int

##### 必填

true

##### 行为与约束

原始WS/Lua行，从1开始；<=0返回0。

### 返回值

#### exists

##### 名称

exists

##### 类型

int

##### 行为与约束

满足上述存在条件为1；未知、非正行或不存在为0。

### 失败方式



### 限制与注意

- 只读、零分配，不调用Lua、不读文件、不yield；只在loader存活期间由owner线程使用。
- 原始WS内容来自该VM捕获的WSMP1快照，不能用后来修改的磁盘源码替代；旧Lua保留其自身内容和行号。

### 具体示例

#### 内部只读查询示例

##### 标题

内部只读查询示例

##### 适用语言/范围

c

##### 错误码/代码

```c
if (!ws_loader_source_line_exists(loader, "worker/main.ws", requested_line)) {
    /* Return an unverified breakpoint; do not move it silently. */
}
```

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/loader/loader.h

### 源码溯源

- `src/loader/loader.h`；SHA-256 `2e8666bee6031f726cdba41c381fc853703f594f861e2a6abf632dfd038507aa`；[实现归属](http://127.0.0.1:8770/p/ws/?node=loader_provenance)。


---

## ws_loader_has_source_map

实现状态：**internal**；契约来源：`docs/api/data/loader_provenance.json`，条目 `c-ws-loader-has-source-map`。

### 名称

ws_loader_has_source_map

### 完整签名

int ws_loader_has_source_map(const WsLoader *loader, const char *path_or_tag);

### 分类

来源查询 / 内部 C 接口

### 用途

查询捕获实现是否具有已验证的WS来源映射。

### 行为与约束

- 只查询已构建的捕获数据。无效map在loader创建时已经失败，不在本查询中延迟执行或修复。

### 参数

#### loader

##### 名称

loader

##### 类型

const WsLoader * | NULL

##### 必填

true

##### 行为与约束

当前owner线程借用的不可变loader捕获；NULL按未知处理。对象与其VM/协程生命周期绑定，销毁后所有返回指针失效。

#### path_or_tag

##### 名称

path_or_tag

##### 类型

const char * | NULL

##### 必填

true

##### 行为与约束

精确chunk tag、捕获Lua相对/规范路径，或已验证map中的原始WS相对/绝对路径；不读磁盘realpath，NULL按未知处理。身份只用于来源显示，不授予导入权限。

### 返回值

#### mapped

##### 名称

mapped

##### 类型

int

##### 行为与约束

有WSMP1映射为1；未知、NULL或旧Lua为0。

### 失败方式



### 限制与注意

- 只读、零分配，不调用Lua、不读文件、不yield；只在loader存活期间由owner线程使用。
- 原始WS内容来自该VM捕获的WSMP1快照，不能用后来修改的磁盘源码替代；旧Lua保留其自身内容和行号。

### 具体示例

#### 内部只读查询示例

##### 标题

内部只读查询示例

##### 适用语言/范围

c

##### 错误码/代码

```c
int mapped = ws_loader_has_source_map(loader, "worker/main.ws");
(void)mapped;
```

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/loader/loader.h

### 源码溯源

- `src/loader/loader.h`；SHA-256 `2e8666bee6031f726cdba41c381fc853703f594f861e2a6abf632dfd038507aa`；[实现归属](http://127.0.0.1:8770/p/ws/?node=loader_provenance)。


---

## ws_loader_display_content

实现状态：**internal**；契约来源：`docs/api/data/loader_provenance.json`，条目 `c-ws-loader-display-content`。

### 名称

ws_loader_display_content

### 完整签名

const char *ws_loader_display_content(const WsLoader *loader, const char *path_or_tag, size_t *length);

### 分类

来源查询 / 内部 C 接口

### 用途

取得原始WS或兼容Lua的不可变捕获源码字节。

### 行为与约束

- WS返回WSMP1内嵌的原始.ws完整字节；Lua返回自身捕获字节。返回不是后来读取的文件，不保证UTF-8，也不应依赖NUL终止。

### 参数

#### loader

##### 名称

loader

##### 类型

const WsLoader * | NULL

##### 必填

true

##### 行为与约束

当前owner线程借用的不可变loader捕获；NULL按未知处理。对象与其VM/协程生命周期绑定，销毁后所有返回指针失效。

#### path_or_tag

##### 名称

path_or_tag

##### 类型

const char * | NULL

##### 必填

true

##### 行为与约束

精确chunk tag、捕获Lua相对/规范路径，或已验证map中的原始WS相对/绝对路径；不读磁盘realpath，NULL按未知处理。身份只用于来源显示，不授予导入权限。

#### length

##### 名称

length

##### 类型

size_t * | NULL

##### 必填

false

##### 默认值

NULL

##### 行为与约束

可选输出长度，单位字节；进入时先置0，成功写捕获原始源码长度。

### 返回值

#### bytes

##### 名称

bytes

##### 类型

const char * | NULL

##### 行为与约束

借用只读字节，至loader销毁有效；空文件可非NULL且长度0，未知返回NULL并将length置0。

### 失败方式



### 限制与注意

- 只读、零分配，不调用Lua、不读文件、不yield；只在loader存活期间由owner线程使用。
- 原始WS内容来自该VM捕获的WSMP1快照，不能用后来修改的磁盘源码替代；旧Lua保留其自身内容和行号。

### 具体示例

#### 内部只读查询示例

##### 标题

内部只读查询示例

##### 适用语言/范围

c

##### 错误码/代码

```c
size_t size = 0;
const char *text = ws_loader_display_content(loader, chunk_tag, &size);
/* Use size, never free or alter text. */
```

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/loader/loader.h

### 源码溯源

- `src/loader/loader.h`；SHA-256 `2e8666bee6031f726cdba41c381fc853703f594f861e2a6abf632dfd038507aa`；[实现归属](http://127.0.0.1:8770/p/ws/?node=loader_provenance)。


