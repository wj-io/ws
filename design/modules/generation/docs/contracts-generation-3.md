# 显式生成 ws gen：编辑器

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `VSCode WS生成命令` — 显式选择并监管生成工具，不在保存或构建时自动运行。（implemented）

---

## VSCode WS生成命令

实现状态：**implemented**；契约来源：`docs/api/data/generation.json`，条目 `vscode-generation`。

### 名称

VSCode WS生成命令

### aliases

- wsLanguage.runCurrentGenerator
- wsLanguage.runGenerator
- wsLanguage.stopGenerator

### 完整签名

WS: Run Current Generator / WS: Select and Run Generator / WS: Stop Generation

### 分类

编辑器

### 用途

显式选择并监管生成工具，不在保存或构建时自动运行。

### 行为与约束

- 统一WS Language扩展提供当前生成器、选择生成器运行和停止命令。只在受信任工作区显式触发，用配置的ws二进制，不经shell拼接。
- 当前生成任务可来自本地.ws内的--ws:gen或旧*.gen.ws自动工具；运行前保存。选择命令通过ws gen --list --json读取真实计划，停止仅取消扩展持有的生成任务。普通build和debug启动不触发生成。
- 保存*.gen.ws只调用ws check --gen --json检查，不执行文件。产物和工具输出规则与ws gen一致，执行结束可查看输出及失败原因。

### 参数

#### wsLanguage.compilerPath

##### 名称

wsLanguage.compilerPath

##### 类型

string

##### 必填

false

##### 默认值

ws

##### 行为与约束

用于发现和执行的ws路径，沿用语言插件路径规则。

#### wsLanguage.projectRoot

##### 名称

wsLanguage.projectRoot

##### 类型

string

##### 必填

false

##### 默认值

当前文件的workspace根

##### 行为与约束

生成器项目根，--path必须位于此根。

#### wsLanguage.generatorTimeoutMs

##### 名称

wsLanguage.generatorTimeoutMs

##### 类型

integer

##### 必填

false

##### 默认值

30000

##### 行为与约束

每工具执行墙钟预算，100..3600000毫秒。

#### wsLanguage.generatorMemoryMb

##### 名称

wsLanguage.generatorMemoryMb

##### 类型

integer

##### 必填

false

##### 默认值

128

##### 行为与约束

工具Lua堆配额，16..1024，每单位1048576字节，不是进程RSS。

### 返回值

#### 编辑器输出

##### 名称

编辑器输出

##### 类型

output channel / diagnostics

##### 行为与约束

显示发现/执行结果；生成成功不自动启动业务或发布。

### 失败方式

#### 工作区/路径/编译/工具失败

##### 错误码/代码

工作区/路径/编译/工具失败

##### 行为与约束

显示错误并停止；用户取消不继续后续工具。

### 限制与注意

- 命令的进程所有权独立于调试launch/attach会话。

### 具体示例

#### 通过命令面板显式运行

##### 标题

通过命令面板显式运行

##### 适用语言/范围

text

##### 错误码/代码

```text
打开 examples/generation/modules/catalog/schema.gen.ws
配置 wsLanguage.projectRoot 为 examples/generation/modules
命令面板：WS: Run Current Generator
需要取消时：WS: Stop Generation
```

### 实现状态

implemented

### 适用语言/范围

VSCode

### 实现来源

extensions/ws-language/package.json

### 源码溯源

- `extensions/ws-language/package.json`；SHA-256 `ff1b5f144ecacc9c9543959688c8f63829b826bfbec48624d2a54e12b70158fb`；[实现归属](http://127.0.0.1:8770/p/ws/?node=ide)。


