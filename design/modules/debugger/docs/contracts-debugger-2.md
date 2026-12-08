# WS/Lua 调试与 DAP：命令行

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws --debug-connect / --debug-wait` — 让当前 ws 主动连接 VSCode 的本机统一监听入口。（implemented）

---

## ws --debug-connect / --debug-wait

实现状态：**implemented**；契约来源：`docs/api/data/debugger.json`，条目 `ws-debug-cli`。

### 名称

ws --debug-connect / --debug-wait

### 完整签名

ws [--debug-connect PATH [--debug-wait]] CONFIG.ws|CONFIG.lua

### 分类

命令行

### 用途

让当前 ws 主动连接 VSCode 的本机统一监听入口。

### 行为与约束

- 先在WS Language执行WS: Start Debug Listener，再将本机Unix socket传给多个ws；每个进程有独立会话。WSMP1把断点/栈/捕获源码定位到原.ws；旧Lua仍可调试。暂停当前ws全部业务任务，不影响其他进程。
- --debug-wait 在 source_root 与 module 声明解析之后、任何业务 VM 创建之前等待 attach/configurationDone，因而可以提前安装启动断点。未带该选项则业务正常启动，极短任务可能在 IDE 完成初始化前结束。
- 暂停期间冻结当前 ws 的 RPC timeout、sleep 与自动重启逻辑时钟；日志限流汇总、mute 到期、日志配置watch和已启用管理入口继续使用真实时钟。disconnect、IDE关闭或连接失效会脱离并恢复业务，terminateDebuggee 不会终止业务。 runtime的disconnect不杀业务进程；统一插件launch拥有自己启动的子进程，停止会话时会单独终止它，外部attach不杀进程。

### 参数

#### --debug-connect PATH

##### 名称

--debug-connect PATH

##### 类型

path

##### 必填

false

##### 行为与约束

必需连接一个调用用户拥有、权限不包含group/other位的 Unix socket（推荐0600）；仅本机POSIX实现，连接最多等待3秒。

##### 默认值

不启动调试，不安装 LINE hook

#### --debug-wait

##### 名称

--debug-wait

##### 类型

flag

##### 必填

false

##### 行为与约束

必须同时指定 --debug-connect；等待 IDE 完成配置后才加载业务。

##### 默认值

false

#### CONFIG.ws / CONFIG.lua

##### 名称

CONFIG.ws / CONFIG.lua

##### 类型

path

##### 必填

true

##### 行为与约束

可信运行配置；WS由控制面编译，业务代先构建，source_root规则不变。

### 返回值

#### exit_code

##### 名称

exit_code

##### 类型

integer

##### 行为与约束

成功运行0；业务错误1；参数、调试socket不安全或连接失败2。

### 失败方式

#### DEBUG_SOCKET_MUST_BE_OWNER_ONLY

##### 错误码/代码

DEBUG_SOCKET_MUST_BE_OWNER_ONLY

##### 行为与约束

路径不是socket、属主不同、权限过宽或不存在。

#### DEBUG_CONNECT_FAILED

##### 错误码/代码

DEBUG_CONNECT_FAILED

##### 行为与约束

连接失败；退出2。

#### DAP_ACTIVE

##### 错误码/代码

DAP_ACTIVE

##### 行为与约束

调试连接有效时在线profiler不可启动。

#### SOURCE_CONTENT_ENCODING / SOURCE_CONTENT_LIMIT

##### 错误码/代码

SOURCE_CONTENT_ENCODING / SOURCE_CONTENT_LIMIT

##### 行为与约束

调试器文本查看仅接受有效UTF-8且不超过512KiB的捕获源码；原始二进制字节仍保存在不可变来源映射中。拒绝本次source请求，不伪造源码或输出非法DAP JSON。

### 限制与注意

- 只支持原生 DAP：initialize、launch/attach、configurationDone、disconnect、threads、stackTrace、scopes、variables、source、setBreakpoints、pause、continue、next、stepIn、stepOut；setExceptionBreakpoints只返回空集合。
- 无条件精确行断点应用于所有捕获了该相对路径的 VM；不做行号自动重定位。条件、命中次数和logpoint返回verified:false；任意evaluate、赋值、异常断点、远程TCP调试、原生C栈单步均未实现。
- 暂停和断点依靠Lua行/指令hook；长时间不返回的原生C函数不能被调试器抢占。调试和profiler互斥。
- WS的source.path使用map保留的原始WS绝对路径，source请求返回本VM原始快照；兼容Lua使用其规范路径。符号链接workspace应使用规范化路径（例如macOS /private/var 而不是 /var 别名）。
- 只读变量通过raw访问获取，不运行__index/__tostring/finalizer；table分页每次最多200，深度最多12，查找最多10000键，字符串/名称显示有界截断，超长table key不创建嵌套引用。
- 每连接最多1024协程、512帧、4096变量引用、512源码引用、512断点；超出容量不会无限增长。帧/变量引用仅当前stop有效，continue或VM关闭后失效；source引用是当前VM捕获版本，重启后旧引用失效，单个源码响应上限512KiB。
- 暂停检查会按需预留少量Lua栈槽。固定Lua5.5.1的lua_checkstack在此路径不抛错、不触发业务GC或finalizer；可扩容原生栈，失败以DEBUG_STACK_RESERVE_FAILED拒绝该次读取。
- source_map_kind=ws-source-map-v1按真实生成行表映射，未知行0；纯类型或未映射行不自动重定位。行表不是完整Proto有效PC表，verified不保证该行一定触发执行hook。局部变量/表只读展示，编译器临时绑定按显式来源区间过滤，不按前缀隐藏用户变量；Lua优化后未暴露的const值不伪造，不提供完整列/表达式映射或活栈热更新。

### 具体示例

#### 构建后让外部WS连接统一监听

##### 标题

构建后让外部WS连接统一监听

##### 适用语言/范围

sh

##### 错误码/代码

```sh
WS=$(make -s print-ws-path)
python3 tools/build_examples.py --only debugging
# VSCode: WS: Start Debug Listener
"$WS" --debug-connect SOCKET --debug-wait examples/debugging/runtime.ws
```

### 实现状态

implemented

### 实现来源

src/main.c

### 适用语言/范围

Shell

### 源码溯源

- `src/main.c`；SHA-256 `e58d61e7d8f704d42afba9d400ada531a9c5a8cec7ca6311bc7a15331c418134`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime)。


