# WS 检查与编译：机器报告

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `WS 编译 JSON 报告` — 向编辑器和构建工具输出诊断、版本、候选文件与发布位置。（implemented）

---

## WS 编译 JSON 报告

实现状态：**implemented**；契约来源：`docs/api/data/language_compiler.json`，条目 `language-json-report`。

### 名称

WS 编译 JSON 报告

### 完整签名

ws check|build --json ... → schema_version=1 JSON

### 分类

机器报告

### 用途

向编辑器和构建工具输出诊断、版本、候选文件与发布位置。

### 行为与约束

- 普通编译报告与 --version --json 的版本对象是两种不同结构。普通报告提供 success 和 diagnostics；源诊断退出1，资源/调用失败退出2，不应仅按 stdout 是否可解析判断成功。
- 正常前端报告保留最多1000条排序后的诊断，单条 message 最多4096字节。源码文件转为项目根下绝对路径；SDK 位置保留 @sdk/... 虚拟路径。
- 原生驱动失败返回精简对象：schema_version=1、success=false、column_encoding=utf8 和一条 code=COMPILER_FAILURE 的诊断；实际 COMPILER_ARGUMENT、COMPILER_TIMEOUT 等前缀位于 message。极早的进程分配失败可能只返回退出2而无法构造 JSON。

### 参数

#### --json

##### 名称

--json

##### 类型

flag

##### 必填

true

##### 行为与约束

用于 check/build 的机器格式；建议放在其他可能失败的选项之前，使参数解析错误也能按 JSON 输出。

### 返回值

#### schema_version

##### 名称

schema_version

##### 类型

integer

##### 行为与约束

固定1；消费者应据此选择解析规则。

#### success

##### 名称

success

##### 类型

boolean

##### 行为与约束

前端检查通过。build 成功发布后才返回最终成功报告；仍须结合进程退出码处理后续 I/O 失败。

#### language / language_version

##### 名称

language / language_version

##### 类型

string / string

##### 行为与约束

正常前端报告为 ws 和当前语言版本；原生精简失败对象可省略。

#### compiler_build_id

##### 名称

compiler_build_id

##### 类型

string

##### 行为与约束

当前嵌入编译器/SDK 构建身份，与本项目产物的 build_id 不同；正常报告存在。

#### teal_base / teal_commit

##### 名称

teal_base / teal_commit

##### 类型

string / string

##### 行为与约束

原始Teal来源版本与提交，保留兼容字段；不表示当前加载Teal依赖，当前维护身份见compiler_core/core_version。

#### target_lua

##### 名称

target_lua

##### 类型

string

##### 行为与约束

正常报告固定5.5。

#### mode / profile

##### 名称

mode / profile

##### 类型

string / string

##### 行为与约束

production 或 test，以及当前 ws-0.1 配置名。正常报告存在。

#### default_initialization

##### 名称

default_initialization

##### 类型

string

##### 行为与约束

正常前端报告为primitive-zero-v1：业务.ws整条无右侧表达式的local/global声明，基础类型及其已解析别名默认integer=0、number=0.0、boolean=false、string=空字符串；复杂类型保持nil。不改写显式nil、已有RHS、字段、参数或返回值，也不生成声明文件初始化。

#### column_encoding

##### 名称

column_encoding

##### 类型

string

##### 行为与约束

utf8；line、column均从1开始，column按UTF-8字节列表示，编辑器需转换为自身位置编码。

#### diagnostics

##### 名称

diagnostics

##### 类型

Diagnostic[]

##### 行为与约束

最多1000条正常前端诊断；没有诊断时是空数组。原生失败对象含一条兜底诊断。

#### diagnostics[].file

##### 名称

diagnostics[].file

##### 类型

string

##### 行为与约束

绝对源码路径、@sdk/...虚拟路径，或项目级错误的项目根路径。

#### diagnostics[].line / diagnostics[].column

##### 名称

diagnostics[].line / diagnostics[].column

##### 类型

integer / integer

##### 行为与约束

从1开始；项目/驱动错误通常为1:1。

#### diagnostics[].severity

##### 名称

diagnostics[].severity

##### 类型

string

##### 行为与约束

error 或 warning。警告本身不改变成功为失败。

#### diagnostics[].code / diagnostics[].message

##### 名称

diagnostics[].code / diagnostics[].message

##### 类型

string / string

##### 行为与约束

机器诊断码和说明；正常 message 最多4096字节。不要依赖本地化文本进行判断。

#### diagnostics_truncated

##### 名称

diagnostics_truncated

##### 类型

boolean

##### 行为与约束

正常报告中，原诊断数量超过保留条数时为true；精简驱动失败对象可省略。

#### source_map_kind

##### 名称

source_map_kind

##### 类型

string

##### 行为与约束

正常报告为ws-source-map-v1；提供已实现的生成行→原始WS行与编译绑定区间，不是完整列/表达式映射。

#### build_id

##### 名称

build_id

##### 类型

string（成功检查时）

##### 行为与约束

64位小写十六进制 SHA-256 内容身份；检查失败时省略。check 会计算它但不发布目录。

#### files

##### 名称

files

##### 类型

Artifact[]（成功检查时）

##### 行为与约束

成功检查时的候选或已发布文件清单，含Lua、package.wd和.lua.wsmap；按路径排序，失败时省略。

#### files[].path / files[].sha256 / files[].bytes

##### 名称

files[].path / files[].sha256 / files[].bytes

##### 类型

string / string / integer

##### 行为与约束

generation内的相对路径、64位小写SHA-256、文件字节数；不包含manifest自身。

#### output_directory

##### 名称

output_directory

##### 类型

string（仅成功build时）

##### 行为与约束

绝对输出根/current；只在构建成功发布后出现。check、源码失败及驱动失败报告均无此字段。

#### --version --json

##### 名称

--version --json

##### 类型

object

##### 行为与约束

返回language、language_version、compiler_build_id、target_lua、default_initialization，以及compiler_core、core_version、core_origin、teal_base、teal_commit；core_origin为{repository,commit,version}，其余为字符串。版本对象不含success或diagnostics。

#### compiler_core / core_version / core_origin

##### 名称

compiler_core / core_version / core_origin

##### 类型

string / string / object

##### 行为与约束

当前维护核心ws、独立版本1.0.0及原始来源{repository,commit,version}；原生参数/I/O失败同样携带，不把来源版本当当前核心版本。

### 失败方式

#### COMPILER_FAILURE

##### 错误码/代码

COMPILER_FAILURE

##### 行为与约束

原生驱动的精简错误结构，message给出详细前缀；退出2。

#### 输出中断

##### 错误码/代码

输出中断

##### 行为与约束

宿主stdout不可写或进程异常结束时，调用方可能无法得到完整JSON，应结合退出状态处理。

### 限制与注意

- 检查报告不是运行时监控数据，不含业务执行时长、MQ结果或测试报告。
- 新增字段可随schema扩展；消费者应容忍不认识的字段，并处理失败对象缺少成功字段。

### 具体示例

#### 请求机器诊断

##### 标题

请求机器诊断

##### 适用语言/范围

sh

##### 错误码/代码

```sh
WS=$(make -s print-ws-path)
"$WS" check --json --project examples/ws_language/modules
```

#### 精简驱动失败结构示意

##### 标题

精简驱动失败结构示意

##### 适用语言/范围

json

##### 错误码/代码

```json
{"schema_version":1,"success":false,"column_encoding":"utf8","diagnostics":[{"file":"/project","line":1,"column":1,"severity":"error","code":"COMPILER_FAILURE","message":"COMPILER_ARGUMENT: invalid timeout"}]}
```

### 实现状态

implemented

### 适用语言/范围

JSON

### 实现来源

src/compiler/driver.lua

### 源码溯源

- `src/compiler/driver.lua`；SHA-256 `2384b520f9c45da27403bf54e2027731ad676d9781121d7b4795214afbe74d1f`；[实现归属](http://127.0.0.1:8770/p/ws/?node=language_compiler)。


