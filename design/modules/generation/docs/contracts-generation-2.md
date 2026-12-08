# 显式生成 ws gen：命令行

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws gen` — 显式发现--ws:gen注释命令和*.gen.ws工具，按计划逐项执行。（implemented）

---

## ws gen

实现状态：**implemented**；契约来源：`docs/api/data/generation.json`，条目 `generation-cli`。

### 名称

ws gen

### 完整签名

ws gen [--project DIR] [--module NAME ...] [--path PATH ...] [--list | --check] [--json] [--timeout-ms N] [--memory-mb N] [-- ARGS...]

### 分类

命令行

### 用途

显式发现--ws:gen注释命令和*.gen.ws工具，按计划逐项执行。

### 行为与约束

- 扫描项目内.ws，发现真实代码行首的--ws:gen COMMAND ARGS（可space/tab缩进，前缀后需空白/行尾）。字符串、长字符串、既有注释内的相同文本不执行；不支持旧//ws:gen别名。普通check/build/run/test和保存不会触发生成。
- 任务按module、相对文件路径、行号排序。directive命令cwd为源文件所在目录；无目录声明也可运行命令，此时module为空、public=false。已有package.wd继续提供真实owner与包目录。
- 命令采用空白分词或双引号字符串，支持标准Go式双引号转义；分词后做一次$NAME/${NAME}环境展开，未设置为空，不二次分词、不展开glob、管道或重定向。单引号无shell意义；需要shell时明确使用sh -c "..."。首命令ws使用当前ws二进制，不依赖用户PATH安装。
- WSFILE为源文件名，WSLINE为1起始行号，WSMODULE为私有owner或空，WSPACKAGE为最近声明目录的绝对路径（无声明时源文件目录），WSROOT为project绝对路径，DOLLAR为$；同时保留WS_GEN_PROJECT/MODULE/ENTRY上下文。
- 无指令*.gen.ws保留自动严格gen profile编译/执行；有指令的.gen.ws只执行其中命令。能明确解析的ws run目标若同时是已选旧自动脚本，会抑制其自动任务；用户明确写的多条directive不会合并。
- 全部指令先完成语法/参数校验，旧自动工具先严格编译；业务源码不要求预先通过。任一任务失败停止后续；已有输出不承诺回滚。外部指令能运行任意用户工具，不是OS沙箱。

### 参数

#### --project DIR

##### 名称

--project DIR

##### 类型

path

##### 行为与约束

存在的WS源码目录，规范化后用于发现及隔离工具编译。

##### 必填

false

##### 默认值

.

#### --module NAME

##### 名称

--module NAME

##### 类型

string[]

##### 行为与约束

可重复；按package.wd中的定义名匹配，多个名称取并集。 公共包使用@public。 若私有module也叫@public，两者都会选中；用--path细分，JSON public布尔区分真实scope。

##### 必填

false

##### 默认值

全部

#### --path PATH

##### 名称

--path PATH

##### 类型

path[]

##### 行为与约束

可重复，项目内.ws文件或目录；目录递归选择所有指令和旧自动工具。多个path取并集，与module条件取交集。

##### 必填

false

##### 默认值

全部

#### --list

##### 名称

--list

##### 类型

flag

##### 行为与约束

只列同一选择计划，不运行或编译工具；指令参数仍会解析与展开，语法错误会失败。

##### 必填

false

##### 默认值

false

#### --check

##### 名称

--check

##### 类型

flag

##### 行为与约束

不执行：验证所有指令参数，并编译旧自动工具；不检查外部命令的运行结果或其生成的业务源码。可能写.ws-gen内部缓存。

##### 必填

false

##### 默认值

false

#### --json

##### 名称

--json

##### 类型

flag

##### 行为与约束

stdout为结构化报告；工具输出捕获为数据，避免污染JSON。

##### 必填

false

##### 默认值

false

#### --timeout-ms N

##### 名称

--timeout-ms N

##### 类型

integer

##### 行为与约束

每工具父进程墙钟预算，100..3600000毫秒；超时终止进程组并回收。

##### 必填

false

##### 默认值

30000

#### --memory-mb N

##### 名称

--memory-mb N

##### 类型

integer

##### 行为与约束

仅内置自动脚本工具的Lua分配器配额，16..1024，每单位1048576字节；不限制任意外部命令RSS。命令ws run可显式传其自身--memory-mb。

##### 必填

false

##### 默认值

128

#### -- ARGS...

##### 名称

-- ARGS...

##### 类型

string[]

##### 行为与约束

原样传内置自动脚本arg[1...]，以及作为附加参数传外部指令；参数不经shell解释。

##### 必填

false

##### 默认值

空

#### --help / -h

##### 名称

--help / -h

##### 类型

flag

##### 行为与约束

显示文本帮助并退出。

##### 必填

false

##### 默认值

false

### 返回值

#### exit_code

##### 名称

exit_code

##### 类型

integer

##### 行为与约束

0：全部成功、list/check成功或无生成器；1：源码或工具Lua失败；2：参数、系统、配额、超时；中断130，SIGTERM143。

#### JSON报告

##### 名称

JSON报告

##### 类型

object

##### 行为与约束

JSON含schema_version、column_encoding、success、project、mode、diagnostics、compile、entries。compile为旧自动工具的编译报告或null。entries含kind(script/directive)、line、argv、entry/module/public/package_directory/status/exit_code/signal/elapsed_ms、stdout/stderr及各流bytes/truncated。无声明directive为module=""且public=false；不能只看module显示名判断scope。每工具每流64KiB、总512KiB；截断后继续排空。

### 失败方式

#### 编译诊断

##### 错误码/代码

编译诊断

##### 行为与约束

任一选中工具检查失败，所有工具均不执行。

#### 工具错误 / TIMEOUT / MEMORY

##### 错误码/代码

工具错误 / TIMEOUT / MEMORY

##### 行为与约束

当前工具失败，停止后续执行；不会撤销先前已经写入的输出。

#### GEN_SELECTION_EMPTY

##### 错误码/代码

GEN_SELECTION_EMPTY

##### 行为与约束

显式module或path选择未匹配生成器时返回2；无筛选的空项目成功。

#### GEN_PLAN_CHANGED

##### 错误码/代码

GEN_PLAN_CHANGED

##### 行为与约束

发现时的包owner/声明目录与固定构建代不一致，拒绝执行；需要重新发现/构建。

### 限制与注意

- 最多128个选中任务；外部命令墙钟/输出/取消监管，内置脚本另有Luaheap限额；不是文件系统沙箱，不保证回滚写入。
- --list与--check互斥；不是完整Go generate兼容层，不提供-command别名和-run/-skip正则参数。
- 普通服务build/run不会自动生成，独立ws run会忽略指令并执行指定WS文件本体。
- 发现最多1024个候选WS文件、合计32MiB，单文件4MiB，目录深度64、目录项总65536；跳过隐藏目录、build、vendor和node_modules，不执行这些子目录内的生成指令或自动脚本。原命令64KiB，每任务argv最多128项/64KiB，全部argv512KiB。非regular或变化的源输入拒绝。

### 具体示例

#### 列出、检查、执行

##### 标题

列出、检查、执行

##### 适用语言/范围

sh

##### 错误码/代码

```sh
WS=$(make -s print-ws-path)
"$WS" gen --project examples/generation/modules --list --json
"$WS" gen --project examples/generation/modules --check
"$WS" gen --project examples/generation/modules --module catalog
"$WS" gen --project examples/generation/modules --path catalog/schema.gen.ws -- arg1
```

#### 普通WS源码内声明生成命令

##### 标题

普通WS源码内声明生成命令

##### 适用语言/范围

text

##### 错误码/代码

```text
--ws:gen ws run tools/schema.gen.ws
--ws:gen sh -c "printf generated > generated.txt"
```

### 实现来源

src/generation/generation.c

### 适用语言/范围

Shell

### 实现状态

implemented

### 源码溯源

- `src/generation/generation.c`；SHA-256 `f0b3ecdce57998693b7a5e942a999ca5fa195554966ceb390d025f72b08ea29b`；[实现归属](http://127.0.0.1:8770/p/ws/?node=generation)。


