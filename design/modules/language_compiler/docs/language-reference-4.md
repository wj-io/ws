> 来源 docs/language/data/language.json；保留全部字段与规则。

```ws
 local accepted=peer:send(payload,1)
 payload:close()
 return accepted==true
end
return {send=send}
```

#### 限制与注意

- WS编译检查不证明UDP送达或业务完成。
- 完整实现通过可信framework catalog授权，不能用同名项目声明冒充。

#### sources

- ../../examples/wcp/README.md
- ../../clib/wsio/src/wcp/ORIGIN.json

### 运行中通过信号按需开启调试

#### id

framework-signal-debug

#### 标题

运行中通过信号按需开启调试

#### section

框架规则

#### 实现状态

implemented

#### 用途

服务默认接收 SIGUSR1，在 VM 外调度边界按 debug.conf 选择内置调试 module。

#### 行为与约束

- 服务进程默认开启，信号默认 SIGUSR1；可用 --debug-signal USR2 改选，仅接受 USR1/SIGUSR1、USR2/SIGUSR2。--no-signal-debug 优先关闭整个入口，保留原信号处置；关闭后不要把相应信号当成调试请求。
- 处理器只写一个 无锁原子标记，不执行 Lua、不分配内存、不读文件、不写日志。重复通知合并；Runtime 在 owner 调度器每轮的 VM 外边界消费标记并加载真实系统 catalog 的固定 debug module。现有正常调度空闲等待最多10毫秒，不新建后台线程、socket 或常驻 debug module，也不安装额外 COUNT hook。纯 Lua 长循环不 yield、不可返回 C 调用、同步配置/源码准备期间均可能延迟处理，不承诺抢占。
- 读取进程启动时 cwd 下的 debug.conf，路径不随 CONFIG 所在目录或后续宿主 chdir 改变。仅文件真正不存在时选择 telnet_debug；文件不可读、类型不为普通文件（可解析到普通文件的符号链接沿 ws.conf 规则）、超过64KiB、解析/校验失败均拒绝本次请求，不静默回退、不终止原业务。文件内容为 INI 数据，绝不作为源码执行。
- [debug] 的唯一字段 module 可为 telnet_debug/ws.telnet_debug 或 http_debug/ws.http_debug；省略模块选择时为 telnet_debug。允许缺少 [debug]，此时也使用默认选择。拒绝业务 module、http_server、源码根、脚本或任意库装载参数，不能借本入口改变系统可信来源与管理权限。
- 存在的 debug.conf 通过 ws.conf.open(section="debug",defaults={module="telnet_debug"},max_bytes=65536,validate=固定选择校验) 接受并关闭，所有命名段按统一缓存规则保留。对应 [telnet_debug]/[http_debug] 在其 init 中覆盖默认/原加载参数；原生传入空 args，监听、Host/Origin/token、未知字段和类型/范围检查继续由真实模块执行。控制 Lua 堆32MiB，配置阶段20000000指令/1000ms；临时控制状态及其转移资源在完整关闭后释放。
- 无 debug.conf 时默认选择 Telnet，其内置默认127.0.0.1:32323；如已接受全局 [telnet_debug] 段，仍按原模块规则覆盖默认。读取缺失文件不会删除此前已接受的配置源；删除磁盘文件不撤销缓存，不声称重置整个进程配置。
- READY/STARTING/LOADING 或 restart_pending 的同一实例不重复初始化；新信号会再检查当前文件选择，但 READY listener/token 不在线变更。已关闭/失败的实例通过既有异步 module.restart 路径重新启动，保留其最初参数并读取最新缓存；QUIESCING/closing 拒绝本次请求。改选另一类 debug 时不会自动停止已运行的另一类。配置源接受与实例准备/新初始化不是跨模块事务，后续失败不撤销已接受配置。

#### 具体示例

### 启动、触发和显式关闭

#### 标题

启动、触发和显式关闭

#### 适用语言/范围

sh

#### 错误码/代码

```sh
ws runtime.ws &
service_pid=$!
kill -USR1 "$service_pid"
# 使用USR2：ws --debug-signal USR2 runtime.ws
# 完全关闭：ws --no-signal-debug runtime.ws
```

### 初始 cwd/debug.conf

#### 标题

初始 cwd/debug.conf

#### 适用语言/范围

ini

#### 错误码/代码

```ini
[debug]
module=http_debug

[http_debug]
host=127.0.0.1
port=32324
max_clients=32
token="debug-session-token-123456"

```

#### 限制与注意

- 默认不启动调试监听、不自动开启CPU/内存或profiler采集；功能本身不延长已经没有任务/等待的进程寿命。调试 module 加载后的 accept 等待按正常框架语义保持服务。
- 信号处理器在 Runtime 退出时恢复；未开启入口的进程或旧二进制收到 SIGUSR1 可能直接退出，不能把 kill 当成可探测能力的无害命令。无需重启现有业务 VM，也不会替换业务代码或承诺完整热更新。

#### sources



### 统一业务调试工具

#### id

framework-debug-tools

#### 标题

统一业务调试工具

#### section

框架与 module

#### 实现状态

implemented

#### 用途

ws.debug注册一份业务回调，由Telnet和Web共用。

#### 行为与约束

- 业务VM内require("ws.debug")，register注册本VM闭包、参数schema及可选声明式页面；不要求调试服务存在，不授予管理权限。两端通过管理权限查询快照，带精确incarnation提交原生预算任务，回调仍在业务VM执行，可yield。
- 页面支持指标卡、表格、表单和JSON；不执行业务提供的网页脚本。自定义HTML/JS资源包尚未实现。
- VM关闭撤销注册，重启重新登记；超时不证明撤销副作用，不自动重试。Telnet上下键历史仅当前连接、最多100条/64KiB，认证和exec源码不保存。

#### 具体示例

### 注册示例；在module init中调用

#### 标题

注册示例；在module init中调用

#### 适用语言/范围

ws

#### expect

pass

#### 错误码/代码

```ws
local tools=require("ws.debug")
local function stats(args: table): table
   return {entries=12}
end
return {init=function()
   tools.register({name="cache",commands={{name="stats",handler=stats}}})
end}
```

#### 限制与注意

- 完整运行示例和构建命令见examples/debug_tools/README.md；API字段和预算见API手册ws.debug。

#### sources

- ../../src/diagnostics/debug_tools.inc
- ../../src/diagnostics/debug_tools.lua
- ../../examples/debug_tools/README.md

### 定义名、实例模式与具名多例

#### id

framework-named-instances

#### 标题

定义名、实例模式与具名多例

#### section

框架与 module

#### 实现状态

implemented

#### 用途

module.start接受已登记的定义，多例可指定全局唯一名称。

#### 行为与约束

- 启动配置modules的键是运行时定义名；instance_mode省略为singleton，multiple允许多VM。entry_script相对source_root选择入口，package.wd管理编译归属与导入权限，不自动登记运行时定义。目录库由首次module.load登记，系统catalog可固定模式。
- module.start(definition_name,instance_name?)不搜索磁盘、不隐式load。多例省略名称生成定义名#N，指定名称不要求定义名前缀，但必须满足名称格式、全Runtime唯一（关闭/失败记录也保留）；单例不能改名。数字number独立于文本名称。
- call/send精确自定义实例名优先于同名Definition的组路由；建议区分命名以保留组入口。返回名称仅接纳，不等于READY。stop/restart使用精确名称，重启保留名称与原启动参数，不保留VM状态。

#### 具体示例

### 在init中启动具名多例（worker须在运行配置登记）

#### 标题

在init中启动具名多例（worker须在运行配置登记）

#### 适用语言/范围

ws

#### expect

pass

#### 错误码/代码

```ws
local m=require("ws.module")
local type T=require("ws.types")
return {init=function()
 local name=m.start("worker","worker-east")
 while true do
  local s=assert(m.status(name)) as T.WsModuleStatus
  if s.state=="READY" then break end
  assert(s.state~="FAILED",s.state)
  m.sleep(1)
 end
 print(name)
end}
```

#### 限制与注意

- 完整配置、模块源码和构建/执行命令见examples/named_instances。静态shared.publisher仍按其既有配置校验规则，不从任意自定义实例名推导数字发布者。

#### sources

- ../../examples/named_instances/README.md
- ../api/index.html#module-start

### WS源码发行与内部代码缓存

#### id

framework-runtime-source-cache

#### 标题

WS源码发行与内部代码缓存

#### section

框架与 module

#### 实现状态

implemented

#### 用途

运行时从WS源码自动准备，启动/管理清理仅删除未使用代码代。

#### 行为与约束

- source_root和普通module_paths.ws指向WS目录；入口使用原WS路径，运行时捕获源码、检查类型/框架规则并编译，不要求开发者预构建或部署Lua。ws check/build保留可选预检；不自动执行gen。
- 代码版本绑定源内容、依赖、编译器/SDK/catalog及VM身份；完整性校验后复用，失效重建，源码失败不回退旧缓存。每Runtime单槽初始准备、独立编译VM，调度边界创建VM；多实例复用不可变代码字节但各有自己的Lua对象。
- 缓存默认OS用户缓存目录，可由--cache-dir/root cache.directory/WS_CACHE_DIR设置；源码目录不要求可写。启动初始化日志/配置后有界清理，admin.cache_prune管理权限、yield后台执行，flock保护各进程活跃版本，部分删除不回滚。
- 代码准备和旧代保存不等于保留状态热更新。源码restart保留既有安全边界；原生动态库仍需真实平台库，标准Lua require不由此变成受控WS加载路径。

#### 具体示例

### WS源码直接启动配置

#### 标题

WS源码直接启动配置

#### 适用语言/范围

ws

#### expect

pass

#### 错误码/代码

```ws
return {source_root="modules",cache={max_age_days=30,prune_on_start=true},modules={app={entry_script="app/main.ws"}},start={{name="app"}}}
```

#### 限制与注意

- 清理容量/耗时为本批best effort软预算；详见API手册cache与admin.cache_prune。完整运行验证见tests/test_source_cache.py。

#### sources

- ../api/index.html#cache-startup
- ../../tests/test_source_cache.py

