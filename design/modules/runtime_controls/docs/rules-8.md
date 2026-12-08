来源为项目协作约定快照；与当前 API/源码有时间差时，以实现功能节点的明确现状说明为准。尤其 Web 限时采集/函数指标现已实现。

## 信号按需调试

- 普通服务默认登记SIGUSR1，可用`--debug-signal USR2`改选，`--no-signal-debug`关闭；C options对应disable_signal_debug/debug_signal。进程唯一所有者，保留既有非默认处置（冲突拒启动），关闭恢复自己登记的处置与owner选中信号屏蔽位，不覆盖宿主后改的处置。关闭不把信号改成忽略。
- 信号处理器只置无锁原子合并标记；初始cwd的debug.conf读取、解析和真实系统catalog加载仅在VM外scheduler边界完成。文件缺失选择telnet_debug，存在的INI上限64KiB，[debug].module仅允许telnet_debug/http_debug及ws.全名；错误不静默回退，不执行源码。通过统一conf接受全部分段；对应module仍按已有全局段合并/校验。READY/启动中/pending不重复初始化，关闭/失败复用源码restart；切换类型不自动停止旧模块。
- 调试触发本身不延长空进程寿命、不安装额外COUNT hook、不自动开统计，长Lua/C无调度边界时可延迟。激活失败不计业务Runtime.errors；配置/接纳失败用ws.debug_signal安全ERROR（一秒最多一次，饱和计数），异步失败沿ws.module生命周期日志，不输出原始错误或token，日志失败用有界宿主兜底。配置接受与加载不构成跨层事务，删除文件不撤销缓存。

