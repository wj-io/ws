# WS 检查与编译：生成物与生命周期

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `WS generation 与 .ws-build.json` — 说明编译输出的目录所有权、内容身份、依赖和来源记录。（implemented）

---

## WS generation 与 .ws-build.json

实现状态：**implemented**；契约来源：`docs/api/data/language_compiler.json`，条目 `language-build-artifacts`。

### 名称

WS generation 与 .ws-build.json

### 完整签名

OUT/{.ws-build-root,.ws-generations/BUILD_ID/.ws-build.json,current}

### 分类

生成物与生命周期

### 用途

说明编译输出的目录所有权、内容身份、依赖和来源记录。

### 行为与约束

- 输出根 .ws-build-root 标记记录格式版本和规范化输入项目根；编译器不接管无匹配标记的非空目录。current 是指向 .ws-generations/BUILD_ID 的相对符号链接；每一代包含自己的完整文件清单和manifest。
- 输入清单记录所有捕获的.ws、.wd和package.wd，不限于可达实现；输出清单记录生成的可达实现和保留的包声明。SDK为嵌入内容，其发布版本与根VERSION一致，由language_version、compiler_build_id和独立核心/来源字段追踪，不复制进业务目录。
- manifest描述构建时状态，不是运行时热更新协议。managed_vm=false，hot_reload=experimental-model-only 明确表示完整热更新未落地。旧代和失败构建留下的未激活临时目录不自动回收。
- WSMP1 sidecar包含原始.ws完整字节、构建时原始根/相对路径、生成Lua的SHA-256、生成行到WS行的表及source/compiler绑定区间。加载器在捕获时验证结构与生成Lua摘要，之后调试等来源消费者可使用同一不可变版本；各消费者的行映射支持以对应API为准；当前磁盘WS修改不能替代运行中源码。来源元数据不授予导入权限，也不是稳定FunctionID或签名机制。

### 参数

#### OUT

##### 名称

OUT

##### 类型

path

##### 必填

true

##### 行为与约束

ws build 选定的专用输出根，规则见 --out；只由对应输入项目复用。

#### BUILD_ID

##### 名称

BUILD_ID

##### 类型

SHA-256 string

##### 必填

true

##### 行为与约束

64位小写十六进制。计算输入为compiler身份、mode、入口序列、排序的输入/输出内容摘要及字节数；不作为安全签名。

### 返回值

#### .ws-build-root

##### 名称

.ws-build-root

##### 类型

text file

##### 行为与约束

WS-BUILD-ROOT 1及规范化项目根；由构建器管理的输出所有权标记。

#### current

##### 名称

current

##### 类型

relative symlink

##### 行为与约束

最近一次成功发布的generation。原子更新目录项，旧generation保留；不是运行中VM的自动切换开关。

#### .ws-generations/BUILD_ID

##### 名称

.ws-generations/BUILD_ID

##### 类型

directory

##### 行为与约束

生成.lua、对应.lua.wsmap、package.wd及.ws-build.json。已有同ID代必须逐文件与manifest核对后复用，拒绝用户修改的文件。

#### manifest.schema_version

##### 名称

manifest.schema_version

##### 类型

integer

##### 行为与约束

当前为1。

#### manifest.language / manifest.language_version

##### 名称

manifest.language / manifest.language_version

##### 类型

string / string

##### 行为与约束

ws及语言版本。

#### manifest.build_id / manifest.compiler_build_id

##### 名称

manifest.build_id / manifest.compiler_build_id

##### 类型

string / string

##### 行为与约束

本代内容身份和嵌入编译器身份，分别用于产物寻址与工具链溯源。

#### manifest.teal_commit / manifest.target_lua

##### 名称

manifest.teal_commit / manifest.target_lua

##### 类型

string / string

##### 行为与约束

原始来源提交与Lua5.5目标；当前核心身份另见compiler_core/core_version，manifest也含来源版本teal_base。

#### manifest.profile / manifest.mode

##### 名称

manifest.profile / manifest.mode

##### 类型

string / string

##### 行为与约束

ws-0.1，以及production或test。

#### manifest.default_initialization

##### 名称

manifest.default_initialization

##### 类型

string

##### 行为与约束

primitive-zero-v1；标明基础类型默认初始化规则，具体语义同编译报告的default_initialization。旧产物可能无此字段，不能据此假定其已使用默认值。

#### manifest.source_root

##### 名称

manifest.source_root

##### 类型

absolute path

##### 行为与约束

构建时规范化输入项目根，不是生成Lua的运行时source_root设置。

#### manifest.entries

##### 名称

manifest.entries

##### 类型

string[]

##### 行为与约束

项目相对入口序列，保留显式调用顺序；省略入口时由捕获文件顺序确定。

#### manifest.inputs / manifest.outputs

##### 名称

manifest.inputs / manifest.outputs

##### 类型

Artifact[]

##### 行为与约束

按路径排序的输入/输出清单，每项含path、sha256、bytes；bytes单位字节。outputs不包括manifest自身。

#### manifest.dependencies

##### 名称

manifest.dependencies

##### 类型

Dependency[]

##### 行为与约束

可达依赖边，每项from、to为相对路径或SDK虚拟路径，name为require模块名，type_only为是否仅类型导入。

#### manifest.mappings

##### 名称

manifest.mappings

##### 类型

Mapping[]

##### 行为与约束

轻量映射数组：source、output、map_file、generated_sha256、source_map_kind、source_lines、generated_lines、binding_count。实际原始源码、行表和绑定区间在二进制WSMP1 sidecar，不在manifest内展开。

#### manifest.source_map_kind

##### 名称

manifest.source_map_kind

##### 类型

string

##### 行为与约束

ws-source-map-v1：WS源码行映射及只读变量可视化已实现；未知行0，不伪造为有效源行。不是完整列级映射或活栈热更新。

#### manifest.managed_vm / manifest.hot_reload

##### 名称

manifest.managed_vm / manifest.hot_reload

##### 类型

boolean / string

##### 行为与约束

固定false和experimental-model-only；不得解释为编译后已支持活跃栈、upvalue或状态迁移。

#### manifest.compiler_core / manifest.core_version / manifest.core_origin

##### 名称

manifest.compiler_core / manifest.core_version / manifest.core_origin

##### 类型

string / string / object

##### 行为与约束

当前维护核心ws/1.0.0和原始来源分别记录；schema_version仍1追加字段。当前核心全部字节进入compiler_build_id，旧代不被误用为新编译身份。

### 失败方式

#### COMPILER_OUTPUT_CHANGED

##### 错误码/代码

COMPILER_OUTPUT_CHANGED

##### 行为与约束

已有代被修改、清单不匹配或不符合预期目录结构，拒绝复用。

#### COMPILER_OUTPUT_IO

##### 错误码/代码

COMPILER_OUTPUT_IO

##### 行为与约束

文件或链接发布失败；原current保持，可能留下未激活临时或完整代。

### 限制与注意

- 不要手工编辑generation后继续复用同ID；修改输入后重新构建。
- 编译产物为源码，不提供签名验证、打包资源、自动部署或历史保留数量策略。

### 具体示例

#### 查看已发布manifest

##### 标题

查看已发布manifest

##### 适用语言/范围

sh

##### 错误码/代码

```sh
WS=$(make -s print-ws-path)
"$WS" build --project examples/ws_language/modules --out build/examples/ws_language
cat build/examples/ws_language/current/.ws-build.json
```

### 实现状态

implemented

### 适用语言/范围

JSON

### 实现来源

src/compiler/driver.lua

### 源码溯源

- `src/compiler/driver.lua`；SHA-256 `2384b520f9c45da27403bf54e2027731ad676d9781121d7b4795214afbe74d1f`；[实现归属](http://127.0.0.1:8770/p/ws/?node=language_compiler)。


