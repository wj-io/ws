来源为项目协作约定快照；与当前 API/源码有时间差时，以实现功能节点的明确现状说明为准。尤其 Web 限时采集/函数指标现已实现。

## 后台源码重启

- `module.restart(name)` 接纳精确实例的异步源码重启，保留名称、编号、每实例最初保存的实际 `startup_args` 和宿主预算，不保留 Lua 状态。每 Runtime 最多一个后台准备任务；旧 READY 在准备时继续服务，失败保留旧 VM 并记录最多 2047 字节 `restart_error`。成功后只在调度安全边界关闭旧任务/MQ/RPC/net/VM，再以候选 loader 建立新 incarnation 并运行原参数 init；不得并发关闭正在执行的 VM，也不重放旧请求。
- `restart_pending` 包含自动退避、prepare/commit 与新 VM 的 STARTING，READY/FAILED 或取消后结束。接纳新请求/成功 READY 清错；同实例重复 `RESTART_PENDING`，准备槽占用 `RESTART_BUSY`，LOADING/closing `MODULE_BUSY`。`stop` 取消未提交准备，立即清 pending 并记 `RESTART_CANCELLED`；后台编译只能丢弃结果，不能因任务稍后返回复活已停止实例。新 init 失败发生在旧 VM 已关闭之后，不承诺回滚初始化副作用。手动与 auto_restart 均读取新来源，自动路径保留原退避/次数规则。
- 可信启动配置 `restart_sources[定义名]={project_root,build_root?}` 最多 128 项，路径相对配置目录固定选择；默认输出 `project_root/.ws-restart/<定义名>`。仅普通 WS 入口适用（包括目录 module 的 main.ws），使用生产 server profile、独立缓存及 compiler report build_id 固定物理代；不得覆盖共享生产 output。拒系统 catalog 保留名、c. 或已知 native 入口，不接受 HTTP/业务 load 参数提供源码根。后台只接收复制的来源参数，不执行源码入口、不读取其它 VM 堆或借用调用方权限。
- 重启缓存按真实路径检查冲突：不同定义不能共用同一真实 `build_root`，缓存根不能等于或包含进程初始 `source_root` / 各 Definition 的 `source_root`，不能位于内置系统 catalog 内部或包含其目录；项目输入/输出所有权继续由编译器检查。后台以 `RESTART_CACHE_CONFLICT` 写入 `restart_error` 并保留旧 VM，不修改启动配置或已有发布代，不能把异步准备失败伪装成接纳请求未发生。
- 可选关闭回调由 `shutdown_export`（默认 `shutdown`）指定，参数为 `stop` / `restart`；定义和首次 `module.load` 的 `shutdown_timeout_ms` 默认 5000，范围 1..60000 毫秒。回调在旧 VM 的 QUIESCING 阶段可 yield，结束/报错/超时后取消剩余旧任务，完整关闭旧 VM 与原生资源才执行新实例 init。用户选择的策略为关闭异常记日志后强制旧关并继续重启；`shutdown_error` 独立保留，不由新 READY 清除。没有回调的普通 stop 保留原排空语义；fatal/OOM/初始化失败/进程销毁不调用业务回调。相关失败必须写 `ws.module` 错误日志，包含精确实例、编号、阶段和旧/新世代；日志自身失败有有界 stderr 兜底，不把恢复性准备失败计入进程致命错误。
- 普通WS源码入口重启时从保存的原 `source_root` 或源码catalog准备最新代码，无需登记restart_sources；显式编译来源仍刷新已发布代。修改磁盘WS不会自行替换活跃VM。manifest/wsmap/display 原始路径不是重编译读取权限。其它实例继续自己的不可变捕获；测试框架保持封存身份/profile 检查。C 动态库在实例重启期间不换载，原生库升级仍需宿主进程重启。完整热更新的多代状态/协程保留能力仍未实现。

