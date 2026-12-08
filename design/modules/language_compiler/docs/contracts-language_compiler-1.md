# WS 检查与编译：构建约束

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `编译资源与捕获边界` — 给出控制 VM、源捕获与生成物的独立限制，避免将 Lua 配额误解为进程资源上限。（implemented）

---

## 编译资源与捕获边界

实现状态：**implemented**；契约来源：`docs/api/data/language_compiler.json`，条目 `language-compiler-limits`。

### 名称

编译资源与捕获边界

### 完整签名

WS compiler snapshot and control-VM budgets

### 分类

构建约束

### 用途

给出控制 VM、源捕获与生成物的独立限制，避免将 Lua 配额误解为进程资源上限。

### 行为与约束

- 源码捕获使用原生内存，编译使用独立Lua控制VM，输出还会复制为原生缓冲；--max-memory-mb只限制其中Lua分配部分。捕获的两份内容和临时缓冲可能同时存在，不能据此推导整个进程RSS上限。
- 捕获只接受普通源码文件；拒绝匹配源码名的符号链接。目录遍历不跟随目录符号链接，跳过隐藏目录、build、vendor、node_modules以及构建输出子树；这些子目录中的.ws、.wd或包声明不进入输入清单和build_id。单次捕获后再次扫描比较文件清单和内容，观察到变化就失败。
- 超时从编译Lua阶段开始，由指令hook检查，结束编译调用后解除。文件扫描、open/read/fsync/rename及不返回的原生调用不具备同样的抢占式超时保证。
- 一个WSMP1最多1048576个生成行、65536个绑定，每个名字最多512字节，原始WS字节最多4MiB。map是数据而非可执行chunk；无效、重复、越界或Lua摘要不匹配时拒绝加载，不退回伪造来源。

### 参数

#### Lua控制VM内存

##### 名称

Lua控制VM内存

##### 类型

bytes

##### 必填

false

##### 默认值

134217728（128MiB）

##### 行为与约束

--max-memory-mb可设16..1024MiB；包含编译器、SDK、AST、类型环境和Lua报告等该VM分配，不含所有原生缓冲和进程开销。

#### Lua阶段时间预算

##### 名称

Lua阶段时间预算

##### 类型

milliseconds

##### 必填

false

##### 默认值

10000

##### 行为与约束

--timeout-ms为100..60000；每10000条Lua指令检查单调时钟。非整个CLI所有操作的强制终止时间。

#### 源文件数量

##### 名称

源文件数量

##### 类型

integer

##### 必填

false

##### 默认值

固定上限1024

##### 行为与约束

每份快照最多1024个.ws/.wd/package.wd，包含未必可达的捕获文件；无CLI覆盖参数。

#### 单源文件大小

##### 名称

单源文件大小

##### 类型

bytes

##### 必填

false

##### 默认值

固定上限4194304（4MiB）

##### 行为与约束

按文件字节数限制；普通文件读取前后身份、大小、时间和内容观察不一致时失败。

#### 源码总字节数

##### 名称

源码总字节数

##### 类型

bytes

##### 必填

false

##### 默认值

固定上限33554432（32MiB）

##### 行为与约束

每份捕获快照的内容总字节数，独立于Lua内存配额。会创建第二份捕获用于比较，因此不是原生峰值内存上限。

#### 目录深度

##### 名称

目录深度

##### 类型

integer

##### 必填

false

##### 默认值

固定上限64

##### 行为与约束

项目根深度0，超过64层拒绝；输出已有代的验证也有深度限制。

#### 生成文件大小

##### 名称

生成文件大小

##### 类型

bytes

##### 必填

false

##### 默认值

Lua单文件4MiB；单个.wsmap8MiB；全部产物64MiB

##### 行为与约束

生成Lua逐文件按目标Lua语法校验；二进制WSMP1不当Lua执行。Lua、package.wd与map总量不超过64MiB；manifest单独不超过4MiB。原生缓冲峰值与逻辑产物限额不同。

#### generation manifest大小

##### 名称

generation manifest大小

##### 类型

bytes

##### 必填

false

##### 默认值

固定上限4194304（4MiB）

##### 行为与约束

序列化后的.ws-build.json上限，包含输入、输出、依赖和行提示，超过时不发布；与生成代码总量分别计数。

#### 诊断保留

##### 名称

诊断保留

##### 类型

integer / bytes

##### 必填

false

##### 默认值

最多1000条；每条message最多4096字节

##### 行为与约束

截断时diagnostics_truncated为true；这不表示只有这些源码错误。

#### 路径长度与编码

##### 名称

路径长度与编码

##### 类型

UTF-8 path within platform limit

##### 必填

false

##### 默认值

平台PATH_MAX（无定义时4096）

##### 行为与约束

项目根、输出根和捕获文件路径必须是有效 UTF-8，操作路径必须在固定原生缓冲范围内；相对源路径拒绝空分段、.、..、控制字符、反斜杠和越界。源码内容本身不受路径编码规则限制。

### 返回值



### 失败方式

#### COMPILER_SOURCE_LIMIT / COMPILER_OUTPUT_LIMIT / COMPILER_PATH_LIMIT

##### 错误码/代码

COMPILER_SOURCE_LIMIT / COMPILER_OUTPUT_LIMIT / COMPILER_PATH_LIMIT

##### 行为与约束

文件数、内容大小、深度或路径超过固定上限；generation manifest 也限制为4MiB，确保后续可验证和复用；退出2。

#### COMPILER_SOURCE_CHANGED / COMPILER_SOURCE_SYMLINK / COMPILER_SOURCE_IO

##### 错误码/代码

COMPILER_SOURCE_CHANGED / COMPILER_SOURCE_SYMLINK / COMPILER_SOURCE_IO

##### 行为与约束

捕获变化、不受支持链接或读取失败；退出2。双扫描不能证明外部写入者没有暂时停在半份数据。

#### COMPILER_MEMORY_LIMIT / COMPILER_OUT_OF_MEMORY

##### 错误码/代码

COMPILER_MEMORY_LIMIT / COMPILER_OUT_OF_MEMORY

##### 行为与约束

Lua配额耗尽或原生/控制VM分配失败；退出2。

#### COMPILER_TIMEOUT

##### 错误码/代码

COMPILER_TIMEOUT

##### 行为与约束

Lua指令hook观察到预算到期；退出2。

### 限制与注意

- 需要整个编译进程的CPU、RSS或强制墙钟限制时，由外部进程管理工具提供；当前CLI参数没有承诺这些功能。
- 编译期间不会执行业务源码，但类型检查本身仍消耗资源，适用上述独立预算。

### 具体示例

#### 调整控制VM预算

##### 标题

调整控制VM预算

##### 适用语言/范围

sh

##### 错误码/代码

```sh
WS=$(make -s print-ws-path)
"$WS" check --json --timeout-ms 5000 --max-memory-mb 64 --project examples/ws_language/modules
```

### 实现状态

implemented

### 适用语言/范围

Shell

### 实现来源

src/compiler/compiler.c

### 源码溯源

- `src/compiler/compiler.c`；SHA-256 `35cc628a7754ba213cc9f5f9392e15558df8bf40d84499286a2f73417bb78d5b`；[实现归属](http://127.0.0.1:8770/p/ws/?node=language_compiler)。


