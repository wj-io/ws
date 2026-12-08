# Telnet 系统管理终端：业务调试扩展

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `telnet_debug tools/history` — 共享业务工具入口及会话命令历史。（implemented）

---

## telnet_debug tools/history

实现状态：**implemented**；契约来源：`docs/api/data/telnet_debug.json`，条目 `telnet-debug-tools-history`。

### 名称

telnet_debug tools/history

### 完整签名

tools [INSTANCE] | tool INSTANCE TOOL COMMAND [--key VALUE] [--confirm] | history clear

### 分类

业务调试扩展

### 用途

共享业务工具入口及会话命令历史。

### 行为与约束

- 先完成原有token认证；工具目录来自Runtime，操作使用当前查询快照的incarnation执行。权限不沿MQ表转授。无自动重试；超时副作用可能继续。
- 上下键支持CSI/SS3序列及跨包解析；恢复未提交草稿，可继续编辑再Enter。每连接100条/64KiB，连续重复只留一次，断开释放；auth、exec命令与多行源码不保存，不落盘。
- Telnet协商服务器回显与SGA字符输入，客户端不支持时保留按行输入。部分客户端需选择字符模式；普通业务输出仍转义控制字符，只有固定终端编辑序列原样发送。

### 实现状态

implemented

### 适用语言/范围

Telnet

### 参数

#### INSTANCE

##### 名称

INSTANCE

##### 类型

string

##### 行为与约束

tools可省略；tool必填精确实例名。

##### 必填

true

#### TOOL / COMMAND

##### 名称

TOOL / COMMAND

##### 类型

string

##### 行为与约束

ws.debug注册的工具与命令名。

##### 必填

true

#### --key VALUE

##### 名称

--key VALUE

##### 类型

string

##### 行为与约束

按声明转换为string/integer/number/boolean；引号支持空格；boolean仅true/false，未知或重复参数拒绝。

##### 必填

false

#### --confirm

##### 名称

--confirm

##### 类型

flag

##### 行为与约束

副作用命令必填；参数名confirm保留为确认选项，请勿用作业务参数名。

##### 必填

false

### 返回值

#### output

##### 名称

output

##### 类型

text

##### 行为与约束

tools输出JSON目录与参数描述；tool输出结构化结果的JSON或ERROR；history clear清除连接历史。

##### 必填

true

### 失败方式

#### DEBUG_* / ADMIN_*

##### 错误码/代码

DEBUG_* / ADMIN_*

##### 行为与约束

非法定义、参数、权限、预算或生命周期失败抛异常；已接纳执行的失败返回result.ok=false。安全ERROR限流记录，不输出参数或原始异常。

### 限制与注意

- 注册项属于当前VM，关闭自动撤销；不启动调试监听、不自动开启统计。

### 具体示例

#### 调用示意；完整可运行WS见examples/debug_tools

##### 标题

调用示意；完整可运行WS见examples/debug_tools

##### 适用语言/范围

text

##### 错误码/代码

```text
tools app
tool app cache stats
tool app cache evict --key hello --confirm
history clear
```

### 实现来源

modules/ws/telnet_debug/commands.ws

### 源码溯源

- `modules/ws/telnet_debug/commands.ws`；SHA-256 `fc4ec27939ec29987c4c3c54d7dcc79b57a20a16163a800ddb0c0e3973be5ee5`；[实现归属](http://127.0.0.1:8770/p/ws/?node=telnet_debug)。


