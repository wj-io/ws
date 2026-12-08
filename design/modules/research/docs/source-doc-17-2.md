> 来源 `docs/design/skynet_lua55_runtime_analysis.md`；SHA-256 `c3608b4396f96e7479f5dc4394f5cbfbbb6e7863b5df08de02e90825767d1b94`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。

| 多个工厂实例产生相似闭包 | 环境实例不串接，不能只按变量名匹配 |
| 部分迁移前提在 prepare 后变化 | commit 重校验并拒绝过期计划 |
| 状态迁移失败、hotfix 钩子抛错 | 失败边界明确，不返回失败却留下未说明的部分变更 |
| 诊断含弱表、终结器、userdata 多 uservalue | 强弱边与覆盖完整性准确，不意外增加保留 |
| 反复发布同名文件并 clearcache | 独立测量全局编译所有者与服务堆，不把清索引当回收 |
| 关闭业务 codecache 后反复发布 | 代码、闭包与管理保留在条件满足后能真正释放 |
| V3 修复 V1 的订阅或缓存保留 | 维护生效，V1 最终回收，新版共享状态不损坏 |
| 服务内死循环或长期 C 调用 | 报告不能到达维护安全点的实际限制 |
| 发布期积压与内存预算耗尽 | 有接纳、拒绝或延后策略，不无限扩队列 |
| 两个服务先后提交 | 展示实际混合窗口与协议兼容策略，不宣称全局原子 |

性能验证至少区分稳态调用开销、prepare 成本、commit 最大暂停、迁移与扫描成本、服务独占内存、共享代码内存以及 RSS；不能把 allocator 保留的 RSS 与某个旧 Proto 的存活直接画等号。

## 12. 源码阅读顺序与证据索引

推荐顺序：

1. `service_snlua.c -> loader.lua -> skynet.require`：弄清 state、加载与初始化。
2. `skynet.lua` 的 `co_create/timeout/yield_call/fork/raw_dispatch_message`：弄清逻辑任务与恢复。
3. `skynet_server.c -> skynet_mq.c -> skynet_start.c`：确认单服务串行的实际保障。
4. `snax/hotfix.lua -> skynet/sharetable.lua -> skynet/debug.lua`：学习已实现的修补、引用处理与运维入口。
5. `3rd/lua/lauxlib.c -> lapi.c -> lgc.c/lgc.h/lfunc.c`：核查共享代码生命周期，再设计回收扩展。

下列链接全部固定到本次分析提交，避免后续 master 变化导致行号和结论不对应。

| 编号 | 文件与定位 | 支持的主要结论 |
| --- | --- | --- |
| S01 | [README.md：Lua 版本声明](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/README.md#L37) | 修改版 Lua 声明、官方 Lua 的构建选择 |
| S02 | [3rd/lua/lua.h：版本与扩展 API](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/3rd/lua/lua.h#L20) | 实际为 5.5.1；共享/克隆 API 另见 L258 |
| S03 | [Makefile](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/Makefile#L13)、[.gitmodules](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/.gitmodules) | Lua 库和头文件构建配置；仅 jemalloc 为登记子模块 |
| S04 | [skynet_server.c：context 与服务创建](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/skynet-src/skynet_server.c#L42) | 服务容器、邮箱、创建与派发；创建函数见 L125 |
| S05 | [skynet_mq.c](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/skynet-src/skynet_mq.c#L15) | 邮箱 in_global、调度状态；扩容与 push 见 L175/L190 |
| S06 | [skynet_start.c：worker 与线程启动](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/skynet-src/skynet_start.c#L157) | 多 worker、timer/socket/monitor 线程 |
| S07 | [skynet_server.c：send](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/skynet-src/skynet_server.c#L675)、[lua-seri.c](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/lualib-src/lua-seri.c) | 消息字段、payload 所有权、序列化基础 |
| S08 | [skynet_timer.c](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/skynet-src/skynet_timer.c#L135) | 到期发 PTYPE_RESPONSE；timeout 登记见 L205 |
| S09 | [skynet_socket.c](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/skynet-src/skynet_socket.c#L39) | socket 事件封装并投服务邮箱 |
| S10 | [service_snlua.c](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/service-src/service_snlua.c#L36) | codecache 兼容分支；lalloc/Lua state 生命周期见 L483/L517；信号 hook 见 L64 |
| S11 | [skynet.lua：co_create](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/lualib/skynet.lua#L370)、[timeout](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/lualib/skynet.lua#L497)、[yield_call](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/lualib/skynet.lua#L716)、[消息派发](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/lualib/skynet.lua#L887) | 协程池、等待登记、fork、响应恢复与新请求分派 |
| S12 | [loader.lua](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/lualib/loader.lua#L42) | preload 与替换全局 require 的顺序 |
| S13 | [skynet/require.lua](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/lualib/skynet/require.lua#L18) | package.loaded、并发加载等待、两阶段初始化 |
| S14 | [snax/hotfix.lua](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/lualib/snax/hotfix.lua#L17)、[snaxd.lua](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/service/snaxd.lua#L50) | upvalue 采集/连接、逐个 desc[4] 替换与 hotfix 入口 |
| S15 | [skynet/debug.lua](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/lualib/skynet/debug.lua#L16) | MEM/GC/STAT/TASK/INFO/RUN 和 reg_debugcmd |
| S16 | [debug_console.lua：inject](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/service/debug_console.lua#L270)、[skynet/inject.lua](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/lualib/skynet/inject.lua)、[injectcode.lua](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/lualib/skynet/injectcode.lua) | 维护注入链路与注入环境 |
| S17 | [skynet/sharetable.lua：引用替换](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/lualib/skynet/sharetable.lua#L264) | replace_map、分类遍历、registry 根与 update |
| S18 | [lua-sharetable.c](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/lualib-src/lua-sharetable.c#L10) | 共享表/函数的约束、stackvalues、matrix state；官方 Lua 分支见文件末尾 |
| S19 | [3rd/lua/lauxlib.c：codecache](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/3rd/lua/lauxlib.c#L1221) | clearcache、全局索引、缓存模式、loadfile 与 eL 长期保留 |
| S20 | [3rd/lua/lapi.c：clone/share](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/3rd/lua/lapi.c#L1149)、[lfunc.c](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/3rd/lua/lfunc.c#L286) | 克隆闭包与共享 Proto、共享对象释放边界 |
| S21 | [3rd/lua/lgc.h：G_SHARED](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/3rd/lua/lgc.h#L117)、[lgc.c：sweeplist](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/3rd/lua/lgc.c#L892) | 共享对象标记与 GC 特殊处理 |
| S22 | [malloc_hook.c](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/skynet-src/malloc_hook.c#L26)、[lua-memory.c](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/lualib-src/lua-memory.c)、[skynet_monitor.c](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/skynet-src/skynet_monitor.c#L38) | 服务分配归属、内存查询、停滞监测 |
| S23 | [skynet/cluster.lua：reload](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/lualib/skynet/cluster.lua#L88)、[clusterd.lua](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/service/clusterd.lua#L139) | 节点配置 reload，非通用业务代码发布 |
| S24 | [skynet_module.c](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/skynet-src/skynet_module.c#L26)、[launcher.lua](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/service/launcher.lua) | C 服务动态装载和 Lua 服务管理；不等于原生扩展版本热卸载 |
| S25 | [LICENSE](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/LICENSE) | Skynet 的 MIT 许可与版权声明 |

## 13. 下一步应先作出的决定

1. 将首期范围固定为单服务、单 state 内的受管理业务模块，框架自身和原生扩展不随业务一起热更。
2. 明确独立事件、旧 continuation、fork 子任务与可迁移检查点的版本规则。
3. 选择首个稳定引用原型，明确普通函数缓存、闭包工厂和动态加载的支持范围。
4. 确认业务首次加载前关闭共享代码缓存，并为全局缓存与服务堆分别建立观测。
5. 写出 a/b/c/d、共享 upvalue、timer/RPC、协程复用、连续多代发布的最小可执行验收例子。

完成这些决定后，再落实 Skynet 接入改动清单。当前最值得投入的是热更新语义与可回收代码模型，而服务调度、网络和时间轮可以优先沿用现有实现。
