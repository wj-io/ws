# 结构化日志与动态控制：格式与上下文

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `log.set_format` — 设置进程内各 module 共用的日志行格式。（implemented）

---

## log.set_format

实现状态：**implemented**；契约来源：`docs/api/data/log.json`，条目 `log-set-format`。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/log/log_controls.inc

### 名称

log.set_format

### 完整签名

log.set_format(format) -> true

### 分类

格式与上下文

### 用途

设置进程内各 module 共用的日志行格式。

### 行为与约束

- 日志格式是一段带占位符的字符串，成功设置后作用于所有日志名、所有 VM 及其后续写入。替换格式不会改变日志等级或输出目标。设置时检查语法；格式无效时原配置继续有效。
- 系统变量由框架自动提供：`{sys.time}` 为宿主本地时间（含毫秒与数字时区），`{sys.level}` 等级，`{sys.name}` 日志名，`{sys.moduleid}` 精确 module 实例名，`{sys.thread}` 当前宿主线程，`{sys.coroutine}` 当前协程，`{sys.file}` 源码文件，`{sys.line}` 行号，`{sys.pid}` 进程号，`{sys.incarnation}` module VM 世代。`{fields}` 输出本次字段列表。
- `{global.region}` 或 `{global.app.region}` 读取写入发生时当前 VM 全局表中的值；点号表示逐层原始 table 查询，缺失得到 nil。不执行表达式、函数或元方法，不跨 VM 查找其他 module 的全局变量。占位符在等级筛选通过后才取值。
- 使用 `{{` 和 `}}` 输出字面量花括号。文件位置取日志调用的最近 Lua 栈帧；moduleid 是 `room#17` 这类导航名称，不是可变的 OS 线程号或 VM 指针。
- 业务帧有可靠WSMP1行映射时，sys.file/line使用原.ws相对路径/行；没有该映射时保留可用Lua来源，完全未知为<unknown>/0。位置屏蔽与限流使用实际显示位置，不把未知映射假装成有效WS行。

### 参数

#### format

##### 名称

format

##### 类型

string

##### 必填

true

##### 默认值

{sys.time} [{sys.level}] [{sys.name}] module={sys.moduleid} thread={sys.thread} co={sys.coroutine} {sys.file}:{sys.line} {fields}

##### 行为与约束

日志行模板；不能含 NUL。系统占位符名称必须是支持的名称，global 后必须是有效的点分路径。 上限 8192 字节。

### 返回值

#### ok

##### 名称

ok

##### 类型

true

##### 行为与约束

新格式已生效；不 yield。

### 失败方式

#### PREPARE_EFFECT_FORBIDDEN

##### 错误码/代码

PREPARE_EFFECT_FORBIDDEN

##### 行为与约束

业务源码加载/准备阶段禁止调用。可在 init、dispatch、运行中的普通协程及关闭阶段的 __close/__gc 诊断中使用；logger 必须仍存活。

#### LOG_FORMAT

##### 错误码/代码

LOG_FORMAT

##### 行为与约束

模板语法、占位符或长度无效；抛 Lua 错误，保留原格式。

#### OUT_OF_MEMORY

##### 错误码/代码

OUT_OF_MEMORY

##### 行为与约束

原生配置/命名规则分配失败或有效日志名配置超过 1024 个，抛 Lua 错误；Lua 结果分配还可能抛内存错误。

### 限制与注意

- 普通 Lua coroutine 与框架任务的协程身份分别标识；线程号不等于 worker 编号，也不等于 module 名。
- 原始字段和 global 值受 log.set_limits 配置的深度、逐表项数、字符串字节、单次总节点和整行字节限制。达到上限留下标记，控制字符转义，单次调用保持为一行。
- 格式中没有真正的 `{fields}` 时不附加或遍历字段值，也不消耗这些值的节点预算，但字段参数语法仍须正确；`{{fields}}` 仅为字面量。重复 `{fields}` 复用已渲染文本；建议保留此占位符以输出业务字段。
- 配置保存在宿主日志对象中，不随某个 module 的 VM 重启而重置。
- 默认整行（含结尾换行）最多 16384 字节，硬上限为 65536 字节；默认展开 3 层 table、每表 64 项、每个业务字符串 1024 输入字节、一次写入总计 256 值节点。字段值和所有 global 占位符共用节点预算，重复展开也计费。可使用 log.set_limits 调整；有效 UTF-8 保留、非法字节转义，截断不切断 UTF-8 字符。
- 受管任务的协程表示为 task:<TaskID>，普通 Lua coroutine 为 VM 内稳定的 lua:<编号>，主 state 为 main。普通协程编号须结合 moduleid 与 incarnation 才能跨 VM 区分。macOS/Linux 使用原生线程号；其余 POSIX 平台使用 pthread 标识的稳定表示。
- table 输出是诊断文本，键遍历顺序不作保证；不是 JSON 编码协议。
- 每条写入在等级筛选通过后取得格式与限制的一致快照；并发配置修改只影响之后取得快照的记录。
- 配置依次叠加内置默认、最近成功的[log] 配置段基线、运行时覆盖。configure 和旧 setter 写运行时覆盖；管理显式 reload 从全局缓存重新读取 [log] 并只替换基线；reset 清全部运行时覆盖。更改不写回文件。
- 配置先准备并验证整体候选，再原子切换配置世代；本条日志持有短期世代引用，格式、限制和输出目标不会混用。失败保留旧配置；预创建的目录及空文件不承诺删除。

### 具体示例

#### Lua兼容片段：在启动任务中设置上下文与全局变量

##### 标题

Lua兼容片段：在启动任务中设置上下文与全局变量

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local log = require "ws.log"
return { init = function()
    _G.app = {region = "cn-east"}
    log.set_format("{sys.time} {sys.level} {sys.name} {sys.moduleid} "
        .. "t={sys.thread} co={sys.coroutine} {sys.file}:{sys.line} "
        .. "region={global.app.region} {fields}")
    assert(log.info("", "event", "ready", "port", 9000))
end }
```

### 源码溯源

- `src/log/log_controls.inc`；SHA-256 `3c1fe603e8b238dd28d1209e400b53344bdded190a5a2bba4bf741f2bdf29c51`；[实现归属](http://127.0.0.1:8770/p/ws/?node=log)。


