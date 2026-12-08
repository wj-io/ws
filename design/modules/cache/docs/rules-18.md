来源为项目协作约定快照；与当前 API/源码有时间差时，以实现功能节点的明确现状说明为准。尤其 Web 限时采集/函数指标现已实现。

## 运行时源码准备与缓存

- 开发者发行WS/WD/package.wd与业务资源，source_root/module_paths.ws指向源码；普通启动、module.load/start/spawn与源码restart共用独立编译器和不可变代码代，不要求预构建Lua。显式编译代与Lua兼容契约保留，ws check/build仍用于可选预检/高级显式输出，普通服务不执行gen指令。
- 私有缓存优先级CLI --cache-dir > root cache.directory（相对CONFIG）> WS_CACHE_DIR > OS用户缓存。缓存与WS项目目录不相互包含；键绑定双次捕获的WS/WD/package源字节、入口、profile、编译器/SDK/catalog及VM/Host构建身份，验证代码代内容与映射后复用，损坏重建，新源码失败不回退旧缓存。
- 每Runtime单槽初始准备队列，LOADING保留名称和incarnation；工作线程不访问业务堆，只传复制路径/独立结果，提交及VM建立在调度边界。stop取消候选不得复活；源码restart仍旧READY准备失败保留、成功安全关闭后新init。测试运行器继续使用封存测试代，不走生产自动源码编译。
- 活跃VM/候选持有跨进程flock pin；清理不等待或强删使用中版本，只操作有所有权标记的条目，不跟随链接。启动日志/配置完成后有界清理，默认30天/1GiB代码内容全局估算配额、扫描128/删除16/25ms软预算，IO系统调用不可抢占，容量是全局代码内容账本估计而非实际磁盘硬限额。失败ERROR但缓存可用时不终止启动；底层ws_cache_prune保留部分结果，admin.cache_prune由管理任务yield等待后台工作，取消不回滚删除，无常驻线程。
