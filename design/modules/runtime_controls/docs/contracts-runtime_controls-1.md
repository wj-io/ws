# 信号激活与异常保护：按需调试

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `信号按需加载 debug module` — 默认 SIGUSR1 触发；在初始工作目录读取 debug.conf，选择加载 Telnet 或 HTTP Debug。（implemented）

---

## 信号按需加载 debug module

实现状态：**implemented**；契约来源：`docs/api/data/runtime_controls.json`，条目 `signal-debug-startup`。

### 名称

信号按需加载 debug module

### 完整签名

ws [--debug-signal USR1|USR2] [--no-signal-debug] CONFIG.ws; kill -USR1 PID

### 分类

按需调试

### 用途

默认 SIGUSR1 触发；在初始工作目录读取 debug.conf，选择加载 Telnet 或 HTTP Debug。

### 实现状态

implemented

### 适用语言/范围

CLI / INI

### 实现来源

src/diagnostics/signal_debug.inc

### 行为与约束

- 服务进程默认开启，信号默认 SIGUSR1；可用 --debug-signal USR2 改选，仅接受 USR1/SIGUSR1、USR2/SIGUSR2。--no-signal-debug 优先关闭整个入口，保留原信号处置；关闭后不要把相应信号当成调试请求。
- 处理器只写一个 无锁原子标记，不执行 Lua、不分配内存、不读文件、不写日志。重复通知合并；Runtime 在 owner 调度器每轮的 VM 外边界消费标记并加载真实系统 catalog 的固定 debug module。现有正常调度空闲等待最多10毫秒，不新建后台线程、socket 或常驻 debug module，也不安装额外 COUNT hook。纯 Lua 长循环不 yield、不可返回 C 调用、同步配置/源码准备期间均可能延迟处理，不承诺抢占。
- 读取进程启动时 cwd 下的 debug.conf，路径不随 CONFIG 所在目录或后续宿主 chdir 改变。仅文件真正不存在时选择 telnet_debug；文件不可读、类型不为普通文件（可解析到普通文件的符号链接沿 ws.conf 规则）、超过64KiB、解析/校验失败均拒绝本次请求，不静默回退、不终止原业务。文件内容为 INI 数据，绝不作为源码执行。
- [debug] 的唯一字段 module 可为 telnet_debug/ws.telnet_debug 或 http_debug/ws.http_debug；省略模块选择时为 telnet_debug。允许缺少 [debug]，此时也使用默认选择。拒绝业务 module、http_server、源码根、脚本或任意库装载参数，不能借本入口改变系统可信来源与管理权限。
- 存在的 debug.conf 通过 ws.conf.open(section="debug",defaults={module="telnet_debug"},max_bytes=65536,validate=固定选择校验) 接受并关闭，所有命名段按统一缓存规则保留。对应 [telnet_debug]/[http_debug] 在其 init 中覆盖默认/原加载参数；原生传入空 args，监听、Host/Origin/token、未知字段和类型/范围检查继续由真实模块执行。控制 Lua 堆32MiB，配置阶段20000000指令/1000ms；临时控制状态及其转移资源在完整关闭后释放。
- 无 debug.conf 时默认选择 Telnet，其内置默认127.0.0.1:32323；如已接受全局 [telnet_debug] 段，仍按原模块规则覆盖默认。读取缺失文件不会删除此前已接受的配置源；删除磁盘文件不撤销缓存，不声称重置整个进程配置。
- READY/STARTING/LOADING 或 restart_pending 的同一实例不重复初始化；新信号会再检查当前文件选择，但 READY listener/token 不在线变更。已关闭/失败的实例通过既有异步 module.restart 路径重新启动，保留其最初参数并读取最新缓存；QUIESCING/closing 拒绝本次请求。改选另一类 debug 时不会自动停止已运行的另一类。配置源接受与实例准备/新初始化不是跨模块事务，后续失败不撤销已接受配置。
- 启动信号入口的系统调用/占用冲突属于启动失败；运行中本次配置/准备/初始化失败不终止原业务，也不作为进程致命错误计入 Runtime.errors。配置及接纳失败使用 ws.debug_signal ERROR：event=operation_failed、operation=debug.load、安全phase/code、canonical target、request_id、failures和可用incarnation；同一Runtime每秒最多一条，累计计数饱和。异步初始化/重启失败由既有 ws.module 生命周期边界记录，按目标及世代关联。不会记录配置正文、token、原始异常或任意业务对象；遵守日志筛选，日志失败使用有界宿主诊断。

### 参数

#### signal

##### 名称

signal

##### 类型

USR1|USR2

##### 必填

false

##### 默认值

USR1

##### 行为与约束

仅对应已更新、已启用入口的目标服务进程；PID 使用真实 WS 服务 PID。

#### debug.conf [debug].module

##### 名称

debug.conf [debug].module

##### 类型

string

##### 必填

false

##### 默认值

telnet_debug

##### 行为与约束

精确白名单：telnet_debug/ws.telnet_debug/http_debug/ws.http_debug；[debug] 其它字段拒绝。

#### debug.conf [telnet_debug]

##### 名称

debug.conf [telnet_debug]

##### 类型

mapping

##### 必填

false

##### 默认值

沿用该模块已接受段，否则内置默认

##### 行为与约束

host/port/token/max_clients 等字段、类型、范围、默认值和错误行为见 ws.telnet_debug 配置。INI 嵌套/自动类型转换沿 ws.conf 规则，token请显式加双引号。

#### debug.conf [http_debug]

##### 名称

debug.conf [http_debug]

##### 类型

mapping

##### 必填

false

##### 默认值

沿用该模块已接受段，否则内置默认

##### 行为与约束

host/port/token/max_clients/allowed_hosts 等字段规则见 ws.http_debug。非loopback token要求等安全检查不变；INI 空数组转换限制不因本入口放宽。

### 返回值

#### activation

##### 名称

activation

##### 类型

asynchronous operation

##### 行为与约束

OS signal 没有同步结果；根据系统模块的 listening 日志、真实管理连接及状态观察 READY。信号已送达/被合并不证明加载完成或本次一定初始化。

### 失败方式

#### DEBUG_SIGNAL_INVALID / DEBUG_SIGNAL_BUSY / DEBUG_SIGNAL_IN_USE / DEBUG_SIGNAL_SETUP / DEBUG_SIGNAL_CWD

##### 错误码/代码

DEBUG_SIGNAL_INVALID / DEBUG_SIGNAL_BUSY / DEBUG_SIGNAL_IN_USE / DEBUG_SIGNAL_SETUP / DEBUG_SIGNAL_CWD

##### 行为与约束

信号无效、进程已有所有者、宿主已有非默认处置、登记/屏蔽位设置或初始cwd获取失败，拒绝启动。

#### DEBUG_CONFIG_SELECTOR / DEBUG_CONFIG_MODULE / DEBUG_CONFIG_PATH / DEBUG_CONFIG_IO / DEBUG_CONFIG_TYPE / DEBUG_CONFIG_LIMIT

##### 错误码/代码

DEBUG_CONFIG_SELECTOR / DEBUG_CONFIG_MODULE / DEBUG_CONFIG_PATH / DEBUG_CONFIG_IO / DEBUG_CONFIG_TYPE / DEBUG_CONFIG_LIMIT

##### 行为与约束

本次调试配置选择、路径、输入类型或预算失败；保持业务运行。只有真正无文件才按默认选择。

#### CONF_* / SYSTEM_MODULE_NOT_BUILT / MODULE_BUSY / RESTART_BUSY / OUT_OF_MEMORY / DEBUG_MODULE_LOAD_FAILED

##### 错误码/代码

CONF_* / SYSTEM_MODULE_NOT_BUILT / MODULE_BUSY / RESTART_BUSY / OUT_OF_MEMORY / DEBUG_MODULE_LOAD_FAILED

##### 行为与约束

统一配置接受、可信模块准备或生命周期失败。实际异常不原样写入信号日志，按稳定安全code归类。

### 限制与注意

- 默认不启动调试监听、不自动开启CPU/内存或profiler采集；功能本身不延长已经没有任务/等待的进程寿命。调试 module 加载后的 accept 等待按正常框架语义保持服务。
- 信号处理器在 Runtime 退出时恢复；未开启入口的进程或旧二进制收到 SIGUSR1 可能直接退出，不能把 kill 当成可探测能力的无害命令。无需重启现有业务 VM，也不会替换业务代码或承诺完整热更新。

### 具体示例

#### 按需开启 Telnet（没有 debug.conf 时）

##### 标题

按需开启 Telnet（没有 debug.conf 时）

##### 适用语言/范围

sh

##### 错误码/代码

```sh
ws runtime.ws &
service_pid=$!
# 仅对已更新且没有 --no-signal-debug 的 WS 服务：
kill -USR1 "$service_pid"
# 默认未配置全局覆盖时：telnet 127.0.0.1 32323
```

#### 初始 cwd/debug.conf：选择 HTTP Debug

##### 标题

初始 cwd/debug.conf：选择 HTTP Debug

##### 适用语言/范围

ini

##### 错误码/代码

```ini
[debug]
module=http_debug

[http_debug]
host=127.0.0.1
port=32324
max_clients=32
token="debug-session-token-123456"

```

#### 选择 Telnet 与自定义端口

##### 标题

选择 Telnet 与自定义端口

##### 适用语言/范围

ini

##### 错误码/代码

```ini
[debug]
module=telnet_debug
[telnet_debug]
host=127.0.0.1
port=2323
max_clients=16

```

#### 改用 SIGUSR2 或显式关闭

##### 标题

改用 SIGUSR2 或显式关闭

##### 适用语言/范围

sh

##### 错误码/代码

```sh
ws --debug-signal USR2 runtime.ws &
service_pid=$!
kill -USR2 "$service_pid"

# 另一次独立启动；不再处理信号调试请求：
ws --no-signal-debug runtime.ws
```

### 源码溯源

- `src/diagnostics/signal_debug.inc`；SHA-256 `fd356076cb134b9dfdfc2566ca56cd8e4c0db742c78e77366af4d548542023b4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime_controls)。


