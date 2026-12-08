# 业务测试与 benchmark：配置与隔离

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `TestPlan` — 可选测试配置，补充runtime、fixture和预算；自动发现不要求手写文件清单。（implemented）

---

## TestPlan

实现状态：**implemented**；契约来源：`docs/api/data/testing.json`，条目 `test-manifest`。

### 名称

TestPlan

### 完整签名

return {runtime?, source_root?, seed=1, defaults={...}, files?={...}}

### 分类

配置与隔离

### 用途

可选测试配置，补充runtime、fixture和预算；自动发现不要求手写文件清单。

### 行为与约束

- 清单与runtime为可信WS配置（兼容Lua），隔离编译后在控制面执行，结果冻结为纯数据交给子进程；不是安全沙箱。runtime路径相对清单，runtime.source_root相对运行配置；清单source_root覆盖值相对清单目录。file、replace.entry_script相对最终source_root，fixture from相对清单、to相对case临时目录。
- 复用 runtime 的 module 定义和 shared 声明，替换生产 start。unit owner 由测试文件的 package.wd 推导且必须已定义，多例测试宿主使用 #1；与宿主冲突的 start/replace 明确报错。integration 文件必须属于 __ws_test_driver，生产定义使用该保留名字时报冲突。
- replace 在实例创建之前替换指定 module 的 entry_script，源文件仍必须属于该 module。每条 case 复制已捕获的 fixture 数据；t:write_file 只修改临时配置，不修改发布源码。源码捕获指纹在收集/执行重验，变化报 SOURCE_CHANGED。
- 指定--project时，自动检查选中的*.test.ws及依赖并构建到项目/.ws-test；覆盖本次测试source_root，不修改生产runtime。files[].file使用源码相对路径匹配fixture覆盖。兼容显式files模式仍可指向预构建产物。

### 参数

#### runtime

##### 名称

runtime

##### 类型

string

##### 必填

false

##### 行为与约束

业务可信WS/兼容Lua运行配置，路径相对清单目录；显式字段优先，未指定时同目录优先runtime.ws再回退runtime.lua。

##### 默认值

同目录runtime.ws存在时优先，否则runtime.lua

#### source_root

##### 名称

source_root

##### 类型

string | nil

##### 必填

false

##### 默认值

使用runtime.source_root

##### 行为与约束

可选测试源码根覆盖；绝对路径或相对测试清单目录。用于选择build/examples/<name>-test/current，控制测试代的捕获、owner、指纹和加载。不会修改磁盘runtime配置。

#### seed

##### 名称

seed

##### 类型

integer

##### 必填

false

##### 行为与约束

0..2147483647，初始化每个测试VM的math.randomseed，并记录在environment/scenario。

##### 默认值

1

#### files

##### 名称

files

##### 类型

array

##### 必填

false

##### 行为与约束

最多1024项。自动发现模式为同路径测试的fixture覆盖；兼容清单模式仍可提供显式列表。

##### 默认值

自动发现模式可省略

#### files[].file

##### 名称

files[].file

##### 类型

string

##### 必填

true

##### 行为与约束

项目内*.test.ws相对路径；测试产物保持*.test.lua。兼容显式Lua测试路径沿用既有规则。

#### files[].mode

##### 名称

files[].mode

##### 类型

"unit" | "integration"

##### 必填

false

##### 行为与约束

unit 私有测试，integration 测试driver。

##### 默认值

unit

#### files[].start

##### 名称

files[].start

##### 类型

array

##### 必填

false

##### 行为与约束

fixture {name=定义名,id=可选正整数} 列表，按顺序创建并等待READY。

##### 默认值

空列表

#### files[].replace

##### 名称

files[].replace

##### 类型

table

##### 必填

false

##### 行为与约束

定义名→{entry_script=归属正确的替代源码}。

##### 默认值

无

#### files[].files

##### 名称

files[].files

##### 类型

array

##### 必填

false

##### 行为与约束

{from=输入文件路径,to=临时目录相对路径}；每文件最多4MiB，不允许to穿越目录。

##### 默认值

无

#### defaults.collect_timeout_ms

##### 名称

defaults.collect_timeout_ms

##### 类型

integer

##### 必填

false

##### 行为与约束

每suite收集预算，1..3600000ms。

##### 默认值

5000

#### defaults.boot_timeout_ms

##### 名称

defaults.boot_timeout_ms

##### 类型

integer

##### 必填

false

##### 行为与约束

该case全部fixture启动预算，1..3600000ms。

##### 默认值

5000

#### defaults.timeout_ms

##### 名称

defaults.timeout_ms

##### 类型

integer

##### 必填

false

##### 行为与约束

setup+body预算，1..3600000ms。

##### 默认值

5000

#### defaults.cleanup_timeout_ms

##### 名称

defaults.cleanup_timeout_ms

##### 类型

integer

##### 必填

false

##### 行为与约束

after_each/defer/drain/关闭的整体预算，1..3600000ms。

##### 默认值

1000

### 返回值

#### plan

##### 名称

plan

##### 类型

internal immutable data

##### 行为与约束

父进程持有规范化结果；Lua闭包不跨进程传输。

### 失败方式

#### INVALID_TEST_CONFIG / INVALID_TEST_OWNER

##### 错误码/代码

INVALID_TEST_CONFIG / INVALID_TEST_OWNER

##### 行为与约束

清单结构、路径或归属无效。

#### TEST_HOST_CONFLICT / TEST_DRIVER_CONFLICT

##### 错误码/代码

TEST_HOST_CONFLICT / TEST_DRIVER_CONFLICT

##### 行为与约束

测试宿主或driver身份与配置冲突。

#### SOURCE_CHANGED

##### 错误码/代码

SOURCE_CHANGED

##### 行为与约束

计划与当前捕获源码不一致。

### 限制与注意

- 可信配置准备保留5000ms父进程硬期限；进入自动发现/构建阶段后使用独立30000ms预算，准备总预算35000ms。单条配置不能自行无限延长。
- 默认保留真实调度和GC；没有虚拟时间、任意生产进程attach或外部NIO压测。
- 各VM使用独立PRNG但相同初始种子；固定seed不等于确定性的线程/协程调度重放。
- 生产拒绝*.test.ws/*.test.lua和旧*_test.ws/*_test.lua；不能借测试模式让普通源导入测试文件。测试配置使用ws.tests.ws，避免撞上*.test.ws角色。
- 测试文件必须有私有module owner；public目录不能作为测试宿主。选中测试及其声明归属在构建捕获后重验，变化失败。
- 即使使用兼容显式files，原始WS测试身份也必须以.test.ws结尾，不能传生成.lua别名绕过命名规则；fixture的普通entry_script不受测试入口命名约束。

### 具体示例

#### 完整WS测试构建与清单入口

##### 标题

完整WS测试构建与清单入口

##### 适用语言/范围

sh

##### 错误码/代码

```sh
WS=$(make -s print-ws-path)
python3 tools/build_examples.py --only testing
"$WS" test --config examples/testing/ws.tests.ws
"$WS" bench --config examples/testing/ws.tests.ws
```

#### 测试代清单配置（可信WS）

##### 标题

测试代清单配置（可信WS）

##### 适用语言/范围

ws

##### 错误码/代码

```ws
return {
  runtime="runtime.ws",
  source_root="../../build/examples/testing-test/current",
  files={{file="app/tests/pricing.test.ws",mode="unit"}},
}
```

### 实现状态

implemented

### 实现来源

src/testing/runner.c

### 适用语言/范围

WS

### 源码溯源

- `src/testing/runner.c`；SHA-256 `163cc77c506891d36ceacc45f3c464e95a06d1dacc93b1981eaecf2a9726a3b2`；[实现归属](http://127.0.0.1:8770/p/ws/?node=testing)。


