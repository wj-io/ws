# HTTP/Web 系统管理后台：Web工作台

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `WS工作台：全部module执行` — 按实例快照在全部READY module各执行一次，逐目标保留有界结果。（implemented）

---

## WS工作台：全部module执行

实现状态：**implemented**；契约来源：`docs/api/data/http_debug.json`，条目 `http-debug-exec-batch`。

### 名称

WS工作台：全部module执行

### 完整签名

全部 module → POST /api/v1/exec 或 /exec-file × 点击快照中的READY实例（最多4并发）

### 分类

Web工作台

### 用途

按实例快照在全部READY module各执行一次，逐目标保留有界结果。

### 实现状态

implemented

### 适用语言/范围

Web UI

### 行为与约束

- WS工作台的目标下拉可选择“全部 module（当前 READY 实例）”，随后点击“全部执行”；文件模式复用相同批次调度。点击时复制当前已加载实例的name/incarnation/state快照，不随着后续轮询扩充目标，不按module定义名合并实例。单例、多例的每个#id、系统及C module均包含；非READY实例列为跳过。
- 只对快照中READY目标各发一次原有单目标POST，携带该实例的expected_incarnation；没有新增批量HTTP端点，不通过组负载均衡选择实例。原生执行入口原子检查世代，已重建的同名目标返回409/ADMIN_INSTANCE_CHANGED且uncertain=false；不会误投新VM。
- 最多4个请求并发，单个目标脚本失败、明确拒绝或结果未知都继续调度其它目标；整批不是事务，不回滚已成功目标。每实例仍有自己的时间/指令/内存和来源附件预算，不把整批当一次共享VM执行，也不提供跨module一致状态快照。
- 批次总文本输出预算固定1048576字节。设N为点击快照的READY数量，每实例提交的max_output_bytes=min(用户设定,max(1024,floor(1048576/N)))；N=0时不发送执行请求。当前state最多列1000实例，因此分配的最小1KiB不会突破总捕获额度。页面累计保留的output/values/error文本另受1MiB总限制，必要时按UTF-8边界截断；实例名、状态等元数据不计为执行输出。
- 结果按实例name/快照incarnation展示queued/running/success/failed/skipped/unknown，以及各自output、values、error、truncated或reason；显示进度与每实例实际分配的输出额度。跳过非READY不等于执行失败；unknown不等于未执行。
- “停止调度”、离开工作台或页面卸载会停止尚未开始目标并结束浏览器等待：排队目标标记跳过，在途目标标记结果未知。已提交的服务器任务和副作用可能继续，不能声称已取消或回滚；所有POST均不自动重试。
- “同时将 print 输出到进程终端”默认勾选，控制每目标HTTP options.echo_print。多个VM的stdout输出可能交错；界面按实例归属分别显示捕获，不将交错终端文字冒充一份有序批次日志。

### 参数

#### 目标实例

##### 名称

目标实例

##### 类型

UI选择

##### 必填

true

##### 行为与约束

显式选择“全部 module（当前 READY 实例）”；快照取当前页面已加载的实例列表，不是未来持续自动发现。

#### source / filename

##### 名称

source / filename

##### 类型

string

##### 必填

true

##### 行为与约束

直接执行最多65536字节WS源码；文件模式使用允许目录内的.ws文件，路径最多4096字节。整个批次复用相同输入，分别在每个目标权限内执行。

#### options.timeout_ms / instruction_limit / memory_limit_bytes

##### 名称

options.timeout_ms / instruction_limit / memory_limit_bytes

##### 类型

integer

##### 必填

false

##### 默认值

1000ms / 1000000条 / 8388608字节

##### 行为与约束

每目标独立预算，范围沿用单目标HTTP执行API；不设置整批累计CPU、指令或内存总额。

#### options.max_output_bytes

##### 名称

options.max_output_bytes

##### 类型

integer

##### 必填

false

##### 默认值

65536字节（随后按READY数量向下限制）

##### 行为与约束

用户额度1024..524288字节，再按固定1MiB批次额度计算每实例上限；页面展示实际分配值。

#### options.echo_print

##### 名称

options.echo_print

##### 类型

boolean

##### 必填

false

##### 默认值

true（默认勾选）

##### 行为与约束

每目标同时回显安全print至WS进程stdout；关闭后页面捕获仍保留。

#### 并发上限 / 批次总文本额度

##### 名称

并发上限 / 批次总文本额度

##### 类型

固定UI限制

##### 必填

false

##### 默认值

4 / 1048576字节

##### 行为与约束

当前不可通过页面任意扩大；不是HTTP body中的配置字段。

### 返回值

#### 逐实例结果

##### 名称

逐实例结果

##### 类型

UI结果列表

##### 行为与约束

每个快照实例的name/incarnation/state及调度状态，完成时含单目标结果或失败/跳过/未知原因；非一份合并脚本结果。

#### 进度与截断状态

##### 名称

进度与截断状态

##### 类型

UI信息

##### 行为与约束

显示完成数/总数及分类计数、单实例额度和逐目标截断；1MiB文本保留额度耗尽后不无限保留输出。

### 失败方式

#### 单目标失败 / HTTP409 / unknown

##### 错误码/代码

单目标失败 / HTTP409 / unknown

##### 行为与约束

脚本错误、实例换代/不就绪、网络等待失败按各目标展示，其它目标继续；明确409未执行与在途结果未知分别处理。

#### 停止调度 / 页面卸载

##### 错误码/代码

停止调度 / 页面卸载

##### 行为与约束

停止未开始目标及浏览器等待；在途服务器操作可能继续，无撤销或跨module事务保证。

### 限制与注意

- 此条描述Web客户端调度策略，HTTP客户端若自行遍历必须自己维护快照、expected_incarnation、并发和总预算，不能假定服务器自动把单目标请求广播。
- 系统/C目标保持它们自身已有权限；没有WS入口的C module只可导入内置API和登记类库。全部执行不会统一授予项目源码或管理权限。

### 具体示例

#### 在全部READY实例中确认实际VM身份

##### 标题

在全部READY实例中确认实际VM身份

##### 适用语言/范围

text

##### 错误码/代码

```text
WS工作台 → 目标实例：全部 module（当前 READY 实例）
源码：
local m=require("ws.module")
print("当前实例",m.self())
return m.self()

保留“同时将 print 输出到进程终端”勾选 → 全部执行
需要停止剩余调度时点击“停止调度”，在途结果按未知处理。
```

### 实现来源

modules/ws/http_debug/web/src/app.jsx

### 源码溯源

- `modules/ws/http_debug/web/src/app.jsx`；SHA-256 `2c85d7d623e57d463346c1cf0a5efd60b3ce6b478779c110c3ff8d4356a897e4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=http_debug&document=merged-web-overview#module-documents)。


