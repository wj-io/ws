# 独立脚本 ws run：命令行

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws run` — 自动严格检查并执行一个独立WS脚本，提供文件读写和命令行参数。（implemented）

---

## ws run

实现状态：**implemented**；契约来源：`docs/api/data/script.json`，条目 `script-cli-run`。

### 名称

ws run

### 完整签名

ws run [--project DIR] [--timeout-ms N] [--memory-mb N] FILE.ws [-- ARGS...]

### 分类

命令行

### 用途

自动严格检查并执行一个独立WS脚本，提供文件读写和命令行参数。

### 行为与约束

- 这是独立脚本执行，不将返回table解释为runtime配置，也不自动创建module。要启动服务仍使用ws runtime.ws。允许普通.ws与显式指定的.gen.ws；测试、声明和package.wd不能作为脚本运行。
- 先在严格run profile检查指定入口和可达依赖，构建至PROJECT/.ws-run，再固定成功build_id的物理generation执行；不把current后续切换混入本次运行。源码出错时不执行脚本。
- 无--project时，相对FILE基启动cwd，默认源码根为脚本真实所在目录；有--project时，相对FILE基该源码根。缺根package.wd时只在run产物合成public声明，不改磁盘源码；已有目录归属和module私有边界继续有效。
- 执行cwd保留命令启动cwd；arg[0]为脚本canonical原WS绝对路径，arg[1...]为文件后的参数。stdin/stdout/stderr实时继承，不缓存为64KiB日志。返回值忽略，顶层正常结束即成功。
- 提供有类型的io及os文件操作/getenv/时间；不提供os.execute、io.popen、动态加载或ws.module/shared/test等服务原生API。运行可信脚本可以读写用户文件，不是文件系统沙箱。普通run不会执行--ws:gen指令。

### 参数

#### --project DIR

##### 名称

--project DIR

##### 类型

path

##### 行为与约束

显式源码根；相对FILE基此根，绝对FILE也必须位于根内。

##### 必填

false

##### 默认值

脚本所在目录

#### --timeout-ms N

##### 名称

--timeout-ms N

##### 类型

integer

##### 行为与约束

100..3600000毫秒，父进程覆盖编译及执行的整个任务；终止时最多另给1秒回收宽限。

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

执行VM的Lua分配器配额，16..1024，每单位1048576字节。编译器另有独立配额，不等于进程RSS限制。

##### 必填

false

##### 默认值

128

#### FILE.ws

##### 名称

FILE.ws

##### 类型

path

##### 行为与约束

唯一脚本入口，普通.ws或.gen.ws；有--project时相对其根，否则相对启动cwd。

##### 必填

true

#### -- ARGS...

##### 名称

-- ARGS...

##### 类型

string[]

##### 行为与约束

FILE后参数直接进入arg；可用一个--分隔并去掉该分隔符，参数不经shell解释。

##### 必填

false

##### 默认值

空数组

#### --help / -h

##### 名称

--help / -h

##### 类型

flag

##### 行为与约束

文件名前显示帮助并退出；文件名之后视为脚本参数。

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

0脚本正常结束（返回值忽略）；1编译诊断或Lua执行错误；2调用、路径、I/O、资源或超时；被信号取消返回128+signal。

#### 标准输出/错误

##### 名称

标准输出/错误

##### 类型

stream

##### 行为与约束

实时转发脚本输出；编译和执行错误写stderr。没有JSON报告选项，不自动生成测试或服务报告。

### 失败方式

#### 编译诊断

##### 错误码/代码

编译诊断

##### 行为与约束

严格类型、静态依赖、宏或权限不满足；错误保留WS原始来源，脚本不运行。

#### 脚本执行/内存/超时

##### 错误码/代码

脚本执行/内存/超时

##### 行为与约束

Lua错误非零退出；超时/取消终止任务进程组并回收，不撤销此前文件写入。

#### 禁止的入口

##### 错误码/代码

禁止的入口

##### 行为与约束

*.test.ws、旧*_test.ws、.wd、旧.d.ws及package.wd均拒绝。

### 限制与注意

- 同步独立进程，每次新VM；不把函数或状态带入生产module。
- 参数选项放在文件名前，文件后的--help等属于脚本；生成出的业务代码仍要正常check/build。

### 具体示例

#### 运行无包声明的独立脚本

##### 标题

运行无包声明的独立脚本

##### 适用语言/范围

sh

##### 错误码/代码

```sh
WS=$(make -s print-ws-path)
"$WS" run examples/scripts/hello.ws -- Alice
```

#### 显式选择项目与执行配额

##### 标题

显式选择项目与执行配额

##### 适用语言/范围

sh

##### 错误码/代码

```sh
WS=$(make -s print-ws-path)
"$WS" run --project examples/generation/modules --timeout-ms 10000 --memory-mb 64 catalog/schema.gen.ws
```

### 实现状态

implemented

### 适用语言/范围

Shell

### 实现来源

src/execution/script.c

### 源码溯源

- `src/execution/script.c`；SHA-256 `213aae14ad744861f8a9286073d31c2c627c4c9693640df2b89c1f6cbd1c520d`；[实现归属](http://127.0.0.1:8770/p/ws/?node=script)。


