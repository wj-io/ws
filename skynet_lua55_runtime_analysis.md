# 参考 Skynet 构建 Lua 5.5 服务框架与热更新运行时：源码分析

- 分析日期：2026-10-28。
- 分析对象：[cloudwu/skynet](https://github.com/cloudwu/skynet)。
- 固定提交：[`64391f732e76507ea6615f312cb71be1fd7bfbdd`](https://github.com/cloudwu/skynet/commit/64391f732e76507ea6615f312cb71be1fd7bfbdd)，提交日期 2026-09-29。
- 需求依据：[Lua 多脚本在线热更新设计](lua_hot_reload_design.md)。
- 方法与边界：阅读固定提交的 C 内核、内置 Lua、Lua 调度和热修补实现；本文没有编译运行完整 Skynet，也没有进行性能测试。下文将源码现状、设计判断和新增建议分别说明。

## 1. 结论与建议

**可以参考 Skynet 实现这个服务框架，而且更值得先基于 Skynet 验证，再决定是否拆出自己的框架。Skynet 已经提供 Lua 5.5 服务运行的基础设施，但没有直接实现我们要求的完整热更新语义。**

主要结论：

1. **无需从“把 Skynet 升级到 Lua 5.5”开始。** 当前提交内置的 `3rd/lua/lua.h` 已标明 Lua **5.5.1**；README 仍写修改版 5.5.0，描述落后于源码。[S01](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/README.md#L37)、[S02](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/3rd/lua/lua.h#L20)
2. **最值得复用的是服务运行底座。** 独立 Lua state、服务地址、邮箱、工作线程池、消息路由、定时器、socket 事件和协程 RPC，能显著缩小我们需要自行实现的范围。[S04](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/skynet-src/skynet_server.c#L42)、[S05](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/skynet-src/skynet_mq.c#L15)、[S06](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/skynet-src/skynet_start.c#L157)、[S07](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/skynet-src/skynet_server.c#L675)、[S08](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/skynet-src/skynet_timer.c#L135)、[S09](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/skynet-src/skynet_socket.c#L39)
3. **热更新的关键新增工作集中在管理层与部分 VM 能力。** 批次版本环境、稳定函数与环境身份、兼容迁移、安全提交、旧版本引用诊断和实际回收，需要我们设计实现。
4. **已有热修补代码值得研究，但不能直接作为目标实现。** `snax.hotfix` 有 upvalue 共享重接，`inject` 有维护入口，`sharetable.update` 有引用遍历和替换；三者都只覆盖目标的一部分。[S14](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/lualib/snax/hotfix.lua#L17)、[S15](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/lualib/skynet/debug.lua#L16)、[S16](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/service/debug_console.lua#L270)、[S17](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/lualib/skynet/sharetable.lua#L264)、[S18](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/lualib-src/lua-sharetable.c#L10)
5. **默认共享代码缓存需要优先处理。** 当前缓存成功保存代码后长期保留编译 state；清缓存不等于回收这些代码。它与“多代代码最终回收”的要求存在直接冲突。[S19](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/3rd/lua/lauxlib.c#L1221)、[S20](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/3rd/lua/lapi.c#L1149)、[S21](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/3rd/lua/lgc.h#L117)
6. **第一版发布边界应是一个服务内的一个 Lua state。** 在其中实现 a/b/c/d 多模块批次更新。跨服务、跨节点的统一发布需要额外协议，不能从单服务串行执行推导出来。

推荐路线：

> 先完成单 VM 的热更新语义原型，再接入 Skynet 的一个 Lua 服务；保留 Skynet 的服务与 I/O 底座，新增受管理的加载、调用、异步入口、迁移与诊断能力。首期关闭受管理业务代码的共享代码缓存，不从零重写线程池、网络层或 Lua VM。

这是一条候选实施路线，尚未意味着已经接受全部 Skynet API、历史兼容层和共享 VM 补丁。

三种建设方式的取舍如下：

| 方式 | 主要收益 | 主要成本 | 当前建议 |
| --- | --- | --- | --- |
| 基于固定 Skynet 分支扩展 | 可以立即使用服务、网络、调度和运维设施，集中验证热更新 | 维护上游合并与自有补丁边界 | 首个框架接入实验优先采用 |
| 抽取 Skynet 部分内核组成自己的框架 | 可以重新设计外部 API、目录和构建边界 | 内核、Lua 桥接、分配器和平台层存在依赖，抽取本身需要验证 | 热更新原型稳定后再评估 |
| 只参考思路、从头实现框架 | 实现组织完全自主 | 重新承担调度、I/O、服务生命周期等正确性和性能工作 | 当前缺少足够理由优先投入 |

## 2. 分析基线：当前 Skynet 与 Lua 5.5 的关系

| 核实项 | 固定提交的实际情况 | 对我们的影响 |
| --- | --- | --- |
| README 中的 Lua 版本 | 声明使用修改版 Lua 5.5.0，指向 `ejoy/lua` 的 `skynet55` 分支 | 可说明项目已经走到 5.5，但不能据此确定准确补丁版本 |
| 内置 Lua 源码版本 | `lua.h` 的 major/minor/release 为 5/5/1 | 本文以实际源码 5.5.1 为准 |
| Lua 来源形态 | `3rd/lua` 源码随主仓库提交；`.gitmodules` 只登记 jemalloc | 应固定整个 Skynet 提交，不能只记录一个浮动 Lua 分支 |
| 默认构建 | `Makefile` 使用 `3rd/lua/liblua.a`，允许配置 `LUA_LIB`、`LUA_INC` | 具备替换 Lua 库的构建接点，但更换后仍需核对扩展兼容性 |
| 修改版 Lua 特有能力 | `lua_clonefunction`、`lua_sharefunction`、`lua_sharestring`、`lua_clonetable`、`LUA_CACHELIB` 等 | 共享代码/数据相关模块不能不经检查就迁移到官方 Lua |
| 框架对官方 Lua 的支持 | README 说明可修改 Makefile 使用官方 Lua；`service_snlua.c` 有无 `LUA_CACHELIB` 时的兼容分支 | 可以评估官方 Lua 基线；并不代表全部修改版特性仍然可用 |

证据：[S01](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/README.md#L37)、[S02](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/3rd/lua/lua.h#L20)、[S03](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/Makefile#L13)、[S10](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/service-src/service_snlua.c#L36)、[S19](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/3rd/lua/lauxlib.c#L1221)。官方 Lua 5.5 的语言/API 差异还应对照[参考手册第 8 章](https://www.lua.org/manual/5.5/manual.html#8)。

**建议记录两个版本：框架提交与 Lua 内核来源/补丁集。** “支持 Lua 5.5”不足以表达我们对共享对象、GC 和热更新语义的修改。

## 3. Skynet 的运行模型为什么适合做底座

### 3.1 一个 Lua 服务是一个状态容器

`snlua_create` 为服务创建 Lua state，分配器关联到该服务；`snlua_release` 关闭整个 state。`skynet_context` 管理服务模块实例、地址、邮箱、消息回调和统计等。[S04](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/skynet-src/skynet_server.c#L42)、[S10](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/service-src/service_snlua.c#L36)

适合我们的组织方式是：

```text
一个 Skynet Lua 服务
  ├─ 一个 Lua state
  ├─ 服务级业务状态与已有对象
  ├─ a / b / c / d 多个业务模块
  ├─ 当前批次版本与仍存活的旧实现
  └─ 多个运行中、挂起或等待执行的任务
```

**服务、模块和代码版本是三个不同层次。** 不需要为每个脚本创建一个服务，也不应每次发布就创建一个全新 state。保持原 state 有利于保留对象身份、共享 upvalue 和旧协程栈；重启服务会销毁整个 state，无法直接满足这些目标。

每个服务有独立的执行状态和全局环境，但修改版 Lua 可以共享部分编译代码和数据。因此，“独立 state”也不代表全部物理内存都不共享。

### 3.2 服务共享工作线程池，单服务消息派发串行

worker 从全局可调度队列取得一个服务邮箱，再处理其中若干消息。邮箱的调度标志同时覆盖“等待执行”和“正在执行”，避免同一个服务被多个 worker 同时普通派发；服务没有固定绑定的 OS 线程。[S05](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/skynet-src/skynet_mq.c#L15)、[S06](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/skynet-src/skynet_start.c#L157)

这让单服务版本提交具备良好起点：在该服务的受管理控制操作中，不中途 yield 地切换当前版本及必要绑定，可以避免其他普通消息看到提交中间状态。

但这不是完整的事务保证：

- RPC、sleep、wait 等可以使业务协程挂起，同服务继续处理别的消息。
- 发布时没有正在运行的旧帧，不代表没有挂起的旧帧。
- 旧实现和新实现可以先后访问同一个业务状态，仍需要状态结构与含义兼容。
- 不 yield 只能阻止普通协程交错；提交还需要避免用户 metamethod、finalizer 或其他可重入路径观察到半成品，并预先准备可能失败的分配。

因此安全点应定义为“受控、可校验、可完成短提交的运行时状态”，不能仅定义为“收到了更新消息”。

### 3.3 异步事件统一回到服务邮箱

定时器到期生成 `PTYPE_RESPONSE` 消息，socket 事件也被封装并投递到所属服务。Lua 不在 timer/socket 线程里直接执行业务回调。[S08](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/skynet-src/skynet_timer.c#L135)、[S09](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/skynet-src/skynet_socket.c#L39)

这对我们非常有用：可以保留异步 I/O 底层，把任务归属、等待原因、版本选择和恢复策略集中到服务调度层。

需要特别注意：**消息类型不能单独决定版本语义。** 定时器新触发和 RPC 返回都可能走 `PTYPE_RESPONSE`，但前者可能是新独立事件，后者可能恢复真实旧栈；应在登记 session/任务时额外保存用途。[S11](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/lualib/skynet.lua#L370)

## 4. 哪些组成对我们有用

以下“复用”指优先沿用实现和机制；如果以后抽取到独立项目，还需处理依赖与构建边界。

| 组成 | 价值与可复用内容 | 我们需要补充的部分 | 建议 |
| --- | --- | --- | --- |
| 服务容器、handle、launcher | 状态归属、启动确认、地址、退出流程 | 每服务版本管理对象、热更新状态机 | 保留底座 |
| 邮箱、全局队列、worker pool | 单服务串行派发、多服务并发 | 短提交边界、发布期接纳策略 | 保留底座 |
| 消息路由与序列化 | 服务通信、请求响应关联、payload 生命周期 | 必要时增加发布上下文与协议版本 | 保留；不要把序列化当闭包迁移 |
| 时间轮、socket 事件 | 稳定的异步事件入口 | CallbackID、等待用途、归属与取消状态 | 保留并扩展登记 |
| Lua 协程调度与 RPC | `dispatch/call/fork/timeout/wait/wakeup` 等执行框架 | 执行段版本、父任务、入口类型、迁移判断 | 重点改造 |
| loader 与 require | 服务脚本入口、初始化、并发加载等待 | 按批次解析依赖、隔离准备、状态复用 | 建立受管理加载路径 |
| `snax.hotfix` | 通过 `upvalueid/upvaluejoin` 保持共享存储关系 | 稳定身份、兼容元数据、整批计划与提交 | 借鉴算法，不直接充当发布器 |
| `sharetable.update` | 从 registry、表、闭包和协程遍历并替换引用 | 完整 GC 边语义、代码对象、快照、预算与回滚边界 | 借鉴遍历骨架 |
| debug 协议、INFO/TASK 等 | 现成的运维查询与命令扩展接点 | `hot.explain/references/migrate` 等结构化接口 | 扩展既有通道 |
| 内存/CPU/队列统计 | 服务级预算与运行状态观测 | 按版本归属、共享代码单列、实际回收证明 | 保留并补充 |
| 全局共享 Proto/codecache | 多 state 重复加载相同代码时的共享机制 | 可回收所有权、版本化缓存键、多 state 生命周期 | 首期业务代码关闭 |
| sharedata/sharetable 等共享配置 | 配置与数据共享的独立能力 | 配置版本与代码版本的兼容规则 | 按需要后置接入 |
| cluster/harbor | 跨节点通信与服务定位 | 跨 VM 发布一致性、协议兼容、故障恢复 | 后置；不作为首期发布事务 |
| 数据库、HTTP、网关等库 | 后续服务框架功能 | 异步登记适配、阻塞/原生边界 | 按实际业务引入 |

上述能力的源码索引见第 12 节。第一阶段不建议复制完整目录后同时重构所有组成。

## 5. Skynet 现有“热更新相关机制”的真实能力

### 5.1 require 与 codecache 处理的是不同层次

`loader.lua` 会把全局 `require` 替换为 `skynet.require`。后者使用 `package.loaded`，同时处理模块初始化、协程并发加载等待等问题；它没有按代码批次选择模块的版本环境。[S12](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/lualib/loader.lua#L42)、[S13](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/lualib/skynet/require.lua#L18)

另外，修改版 Lua 的 codecache 位于 `luaL_loadfilex`，它缓存编译后的共享代码。两者不能混为一谈：

| 操作 | 能改变什么 | 不能据此保证什么 |
| --- | --- | --- |
| 清理 `package.loaded[name]` | 后续 require 可以重新执行模块加载 | 已缓存模块表/原始函数引用自动更新、旧状态保留 |
| `codecache.clear()` | 清理全局代码缓存索引，使后续文件加载不再命中旧索引 | 已加载闭包被替换、旧栈迁移、编译所有者被回收 |
| 覆盖磁盘文件 | 为后续读取提供新内容 | 一组文件作为不可分割批次生效、已加载代码改变 |

我们需要的是 `版本环境 -> 模块实现组合`，而不只是 `模块名 -> 单个 package.loaded 条目`。

### 5.2 inject/RUN：适合维护，缺少发布协议

控制台 `inject` 读取脚本，通过 debug 协议的 `RUN` 在目标服务中执行；目标侧由 `skynet.inject` 提供注入环境。[S15](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/lualib/skynet/debug.lua#L16)、[S16](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/service/debug_console.lua#L270)

可借鉴的部分是“外部管理入口 -> 服务内执行维护代码 -> 返回结果”。它适合人工诊断、定向状态修复和后续维护能力。

但任意注入脚本没有自动获得批次校验、无副作用准备、兼容迁移、失败恢复和旧代码回收保证。正式发布应通过独立的结构化接口；维护入口也要走状态与对象世代校验，不能依赖注入者临时拼接正确操作。

在本次审阅的 debug 命令集中，没有发现通用的业务模块 `RELOAD` 命令。`cluster.reload` 是节点配置更新，不能作为业务 Lua 代码热更新的证据。[S15](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/lualib/skynet/debug.lua#L16)、[S23](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/lualib/skynet/cluster.lua#L88)

### 5.3 snax.hotfix：最有用的是共享 upvalue 的处理

当前实现会收集旧接口函数的 upvalue，使用 `debug.upvalueid` 检查同名变量是否指向同一存储，再在补丁函数中通过 `debug.upvaluejoin` 接回旧存储；匹配接口的函数被写入 `desc[4]`。[S14](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/lualib/snax/hotfix.lua#L17)

它说明我们无需通过“复制当前值”来模拟共享变量。对于兼容的环境，可以把新函数接到原存储，使多个闭包继续共享状态。

它的边界也很明确：

- 匹配主要依赖接口 group/name、upvalue 名称和若干约定，不是稳定函数/变量身份系统。
- 按接口逐项修改；后续接口匹配或 hotfix 钩子失败时，外围 `pcall` 只报告失败，没有撤销已完成修改的发布事务。
- 通过接口描述表的未来调用可以使用新函数，但其他地方保存的原始函数对象不会自动重定向。
- 旧活动帧的代码不会自动换成新实现，但如果新旧闭包连接了同一存储，修改该状态可能立刻影响旧帧；“继续旧代码”不等于“数据快照隔离”。

因此适合借鉴 upvalue 共享处理，再另行建立身份、计划、验证和提交机制。

### 5.4 sharetable.update：值得重点研究的引用替换原型

这部分比简单清缓存更接近我们关心的问题。它构造旧表到新表的映射，然后从 registry 等入口扫描表键值、metatable、函数 upvalue、协程可见栈帧局部变量，并替换对应引用。[S17](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/lualib/skynet/sharetable.lua#L264)

可以借鉴：

1. 用对象映射集中描述替换关系。
2. 分类型遍历表、函数、userdata、thread。
3. 在遍历时排除自身的工作表和内部对象，避免诊断/迁移逻辑干扰自身。
4. 将配置版本及客户端持有关系单独登记，再提供维护操作。

但它面向共享表替换，不能直接推广成任意 Lua 代码迁移器：

- 新旧子表主要按路径对应，旧子表的别名/循环结构可能触发映射断言，不是通用对象图匹配。
- userdata 路径只处理第一个 uservalue 的直接映射，不能代表全部 uservalue 和原生私有引用都被完整遍历。
- 没有完整表达弱引用、终结器、Proto 等 GC 对象边，也没有从根到旧代码的完整路径报告。
- 多个名字逐次 `query` 会经历 RPC/yield，不能直接当作跨文件一致准备快照。
- 替换过程会修改已有引用和局部变量，缺少我们要求的逐项兼容判断与旧执行段保护；异常也没有整批撤销保证。

建议把它作为“如何接近引用问题”的阅读材料。我们的实现应先采集和分类，再生成计划，在受控边界应用；不要扫描到旧对象就无条件替换。

### 5.5 共享代码缓存：与旧代码最终回收存在直接冲突

当前源码路径如下：[S19](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/3rd/lua/lauxlib.c#L1221)

```text
luaL_loadfilex(服务 state, filename)
  -> 按 filename 查询全局 codecache
  -> 未命中时，新建编译 state eL
  -> 在 eL 编译文件并标记共享代码
  -> 保存指针，向服务 state 克隆闭包
  -> 首次成功入缓存的 eL 不关闭
```

成功路径有明确注释：`Never close it. notice: memory leak`。共享对象带有 `G_SHARED` 标记，GC 的相关扫描/清扫路径对这些对象另作处理；`clearcache` 替换的是保存索引的 `CC.L`，没有收集和关闭这些成功编译的 `eL`。[S19](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/3rd/lua/lauxlib.c#L1221)、[S20](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/3rd/lua/lapi.c#L1149)、[S21](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/3rd/lua/lgc.h#L117)

这意味着：

- 不能用“服务内没有旧回调”推断这批共享代码已回收。
- 不能用“清过 codecache，再执行 collectgarbage”证明旧 Proto 已释放。
- 每服务 Lua 内存数字不足以包含这部分全局代码所有者的占用；缓存 state 使用 `luaL_alloc`，没有经过 snlua 的服务级 `lalloc`。[S10](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/service-src/service_snlua.c#L36)、[S19](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/3rd/lua/lauxlib.c#L1221)
- 只把缓存键改成版本路径/内容哈希，可以区分内容，却不能解决编译所有者长期存活；持续发布仍需内存生命周期方案。
- `lua_clonefunction` 创建新闭包与 upvalue，不会自动迁移真实业务闭包的捕获环境。[S20](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/3rd/lua/lapi.c#L1149)

**首期建议：在受管理业务代码首次加载前关闭该加载路径的 codecache，或使用明确绕开此缓存的受控加载器。** `cache.mode` 是每个 state 的配置，不是按模块配置的开关；若要保留框架缓存而仅让业务绕行，需要实现独立的受控加载路径。已经放入共享缓存的旧代码不会因为之后设置 OFF 而自动释放。版本管理器仍需处理自身保留、闭包和旧栈，关闭缓存只解决这一条额外保留路径。

后续若确实需要跨 state 共享代码，应另设可回收代码仓库：明确每个代码对象的所有者、使用者、跨 state 保留与退出协议，并为 GC/销毁路径增加相应支持。不能简单关闭 eL，否则仍被服务使用的共享指针可能失效。

## 6. 与我们目标逐项对照

| 现有目标 | Skynet 可以提供的基础 | 仍需新增的核心能力 |
| --- | --- | --- |
| b、c 作为一个批次发布 | 服务内串行执行、加载与消息入口 | 隔离 prepare、依赖快照、提交校验、失败不生效 |
| 新 b 使用新 c | 可控制 loader、require、dispatch | 按执行段解析同批次依赖，避免全局单值替换 |
| 旧活动帧继续旧实现 | Lua 协程和闭包自然保留旧代码 | 旧段依赖绑定与共享状态兼容规则 |
| a、d 缓存 b/handle 后仍能用新版 | snax 描述表等间接调用先例 | 统一稳定引用，覆盖普通缓存及受支持语法 |
| 兼容待执行回调自动迁移 | timeout/fork/session 登记结构 | 回调与环境身份、入口分类、迁移计划 |
| 多个函数继续共享 upvalue | upvalueid/upvaluejoin 的实际用法 | 变量身份和闭包实例匹配，结构/语义兼容政策 |
| 不能迁移时有明确原因 | TASK、INFO、debug 扩展通道 | 结构化兼容差异、归属、版本与安全操作 |
| 解释旧代码为何存活 | 部分任务登记、sharetable 遍历先例 | VM 对象图、根路径、原生引用登记、扫描完整性 |
| 多次更新后旧代码实际回收 | Lua GC、服务内存观测 | 清除管理保留、处理共享代码所有者、对象回收观测 |
| V3 修复 V1 的保留原因 | 注入和调试控制入口 | 独立维护执行段、世代校验、修复后再观测回收 |
| 跨服务或跨节点整体发布 | RPC、cluster | 单独的协调、协议兼容、故障恢复设计 |

这张表也界定了项目工作量：服务框架基础可大量沿用，但热更新不能只增加一个 `reload()` API。

## 7. 建议架构与具体接入点

### 7.1 框架底座与热更新内核分开组织

```mermaid
flowchart TD
    A[发布与维护入口] --> B[版本包校验与发布协调]
    B --> C[目标服务控制消息]
    D[Skynet 邮箱与 worker pool] --> C
    D --> E[受管理业务事件入口]
    C --> F[每服务热更新管理器]
    E --> G[任务与执行段上下文]
    F --> H[批次模块环境与稳定函数引用]
    G --> H
    H --> I[Lua 5.5 VM 与共享业务状态]
    F --> J[引用登记与 VM 诊断扩展]
    J --> I
```

建议将热更新核心做成可以在独立单 VM 测试中使用的组件，Skynet 负责服务容器、消息、I/O 与控制通道。这样既便于验证语义，也为以后替换外围框架保留边界。

| 接入位置 | 现有入口 | 建议新增行为 |
| --- | --- | --- |
| 服务创建/加载 | `snlua_create`、`init_cb`、`loader.lua` | 安装管理器与受控加载器；在首次业务加载前确定缓存政策 |
| 模块加载 | `skynet.require` | 业务模块进入按批次解析的模块环境；框架固定模块可先保持原方式 |
| 新消息 | `raw_dispatch_message` 的普通请求分支 | 创建逻辑 TaskID，选择业务入口版本，安装执行段上下文 |
| RPC/sleep/wait 恢复 | session 表、`yield_call`、响应分支、wakeup | 按等待类型恢复上下文，保护旧栈，识别受支持的迁移检查点 |
| 定时器与 fork | `skynet.timeout`、`skynet.fork` | 登记稳定回调、捕获环境、父任务与事件种类 |
| 协程池 | `co_create` 的完成/复用路径 | 清理旧逻辑任务上下文，复用时重新初始化，避免协程永久固定旧版本 |
| 状态与函数绑定 | 新增管理组件、必要的编译/VM 扩展 | 稳定身份、版本解析、共享 upvalue 与兼容检查 |
| 运维 | `reg_debugcmd`、INFO/TASK、维护服务 | 增加 prepare/commit/explain/references/migrate 等命令 |
| 内存与回收 | 服务统计、Lua GC、必要的 VM 回收挂点 | 区分服务独占、跨版本共享、全局缓存；观测实际释放 |

这些位置是接入候选，不意味着逐个 monkey patch 公共函数就能覆盖全部调用。现有框架可能已经缓存原始函数，正式实现应从调度和加载源码的统一入口接入。

引用登记也不能只扫描业务模块表。Skynet 自身的 session 等待表、`unresponse` 延迟响应闭包、socket 等待对象都可能持有任务或函数。C 桥接的 `lcallback` 还通过 registry、userdata uservalue 和 thread 栈保存回调；这些框架根需要一并纳入诊断和归属。[调度与延迟响应源码](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/lualib/skynet.lua#L801)、[C 回调登记源码](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/lualib-src/lua-skynet.c#L123)。

### 7.2 版本上下文跟逻辑执行段走

建议至少区分以下身份：

```text
ServiceID                     服务容器
BatchID / CodeEpoch            该服务的一组模块实现
TaskID / SegmentID             一次业务任务及其执行段
FunctionID / EnvironmentID     函数定义与闭包环境身份
CallbackID / ReferenceID       待执行入口与已登记持有关系
Generation                    对象或绑定的当前世代
```

这些是建议概念，最终数据结构尚需原型决定。

必须避免三种绑定错误：

1. **绑定到 OS worker。** 服务可以换 worker，线程局部变量不能保存业务段的长期版本状态。
2. **绑定到协程终身。** Skynet 会复用协程；逻辑任务结束时必须清理版本上下文。[S11](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/lualib/skynet.lua#L370)
3. **绑定到全部后续请求链。** “源于旧请求”不能无条件阻止一个兼容、无旧栈约束的新执行段转到新版。

对 `fork` 应显式区分“旧操作的子任务”和“独立后台事件”；对定时器响应，应区分 `skynet.sleep` 的旧栈恢复与 `skynet.timeout` 的待执行回调。相同底层调度原语可以承载不同热更新语义。

### 7.3 稳定引用与执行帧分离

以原设计的缓存为例：

```lua
local b = require("b")
local handle = b.handle
```

如果 `handle` 是普通原始闭包，改变 `b.handle` 不能改变已经缓存的 `handle`。

我们的候选实现应让受管理引用保持稳定身份，调用时结合执行段选择实现。已经进入函数的帧持有其代码和环境；修改未来绑定不能改写旧帧，也不能让旧帧内部依赖在未经检查时跳到新版。

两条候选路线仍需对比：

- **源码转换/包装引用：** 容易先在原版 VM 上验证，但必须明确支持语法，以及函数类型、相等性、table key、debug、动态 load 等行为。
- **VM 原生支持：** 更便于统一函数身份、帧绑定和诊断，但需要维护编译器、调用路径、GC 与调试的补丁。

Skynet 能提供承载环境，不能代替上述选择。应先测量原型覆盖和成本，再决定哪些能力必须进入 VM。

## 8. 建议的发布、迁移与回收流程

### 8.1 Prepare：构建候选批次，不修改线上状态

1. 接收完整版本清单、内容哈希、目标服务和期望基线。
2. 编译全部模块，构建 b_v2/c_v2 一致的依赖组合和兼容元数据。
3. 准备新实现及所需的引用迁移计划，识别仍有旧栈约束的任务。
4. 对不兼容、无法确认、预计内存不足或准备失败项给出具体结果。
5. 保持线上当前版本与业务状态不变。

不能直接沿用常规 require 的模块执行过程，因为它可能执行初始化、yield、注册定时器或发送业务 RPC。单独编译只证明语法等条件，不证明初始化和环境兼容。

临时 Lua state 可以用于预编译和独立验证，但其中构造的普通业务对象/闭包不能直接搬到目标 state 并声称保留身份。最终环境实例化需要在目标 VM 的受控准备区完成，或使用另行设计的受支持传递机制。

“隔离环境表”也不能单独阻止任意代码通过捕获的宿主函数产生副作用。首期应明确受管理加载协议和支持范围，限制准备阶段可调用的能力。

### 8.2 Commit：目标服务内的短提交

1. 进入目标服务的控制操作；重新校验当前基线、目标身份与世代。
2. 重新确认 prepare 后可能变化的等待状态、绑定和迁移前提。
3. 在受控、不 yield、不执行任意业务代码的短阶段切换当前批次及必须共同生效的绑定。
4. 新业务入口进入 V2；旧活动帧和不能迁移的旧段继续持有必要 V1 实现。
5. 对允许延后的迁移单独登记和处理，不因此永久保留整个历史批次。

版本指针切换与状态迁移的失败边界必须分开设计。首期应避免在提交中运行可能任意失败的用户迁移函数；无法完成安全提交就应在生效前拒绝。代码回退也不能自动撤销已发生的数据写入和外部操作。

### 8.3 迁移、维护与实际回收

```text
发现旧引用
  -> 确认持有用途、环境与执行状态
  -> 分类：共享 / 可迁移 / 等旧帧 / 需显式迁移 / 未知
  -> 应用兼容迁移或受控维护
  -> 释放无用的版本管理保留
  -> GC 回收不可达代码与环境
  -> 观测对象实际释放并更新诊断
```

版本管理器不能因为保存历史记录就永久持有全部旧模块。对象回收记录宜用稳定 ID、摘要或弱引用，避免诊断结果自身保留对象。

GC 诊断应覆盖 Proto、闭包、upvalue、栈、表、metatable、userdata 的 Lua 引用与 registry 根，并区分弱引用和终结器情况。未知原生引用应明确标记未知，不能宣称扫描已穷尽。

普通维护控制消息也必须等待目标服务得到执行机会。Lua 死循环、长期不返回的 C 调用、外部操作已产生副作用等情况，需要分别定义观测与处理边界；监测告警和抛错中断不等于安全迁移或事务撤销。[S10](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/service-src/service_snlua.c#L36)、[S22](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/skynet-src/malloc_hook.c#L26)

## 9. 多服务和跨节点发布的边界

**单服务内 N 个模块的批次提交，不等于 N 个服务的原子发布。** Skynet 的不同 state 分别调度，消息在途，服务还可能持有长期 RPC 等待。

首期建议：

- 每服务独立、原子地提交本服务的模块批次。
- 服务之间先采用兼容协议，允许滚动升级。
- 发布协调器记录各服务的 prepare/commit 状态，但不宣称全局同时切换。

将来需要统一 release 时，再设计版本路由、消息上下文、入口屏障、故障恢复和必要的持久记录。仅执行“所有服务 prepare，再依次 commit”仍有部分提交窗口；在 RPC 依赖图上无差别暂停所有消息还可能阻断恢复和发布协调。

跨服务的发布标识也不能直接等同于本地 CodeEpoch：两个服务的本地 V2 未必属于同一个发布组合。必要时在消息信封中传递 ReleaseID/协议版本，再由目标映射到本地实现；它仍不能取代本地旧栈和环境兼容检查。

## 10. 实现语言与 Lua 内核选择

### 10.1 不必整个项目都用 C

| 层次 | 首期建议 | 理由 |
| --- | --- | --- |
| Skynet 内核、必要的 Lua 内核扩展 | C | 沿用现有对象、调用、GC 和调试实现，降低跨语言内部接口成本 |
| 版本管理、受控加载、调度适配、迁移政策 | Lua 为主 | 易于在服务内操作状态与调度，便于迭代验证 |
| 预编译、打包、管理 CLI、诊断界面 | 按团队熟悉程度选择 Go/Rust/C++/Lua 等 | 不必为了工具选择而重写服务 VM |

Rust/C++ 等也能参与内核扩展，但接入 C ABI 不会自动解决 Lua 对象生命周期、GC 屏障、异常和协程边界问题。从头用另一语言实现 Lua VM 是另一项工程，当前没有证据表明这是完成目标的必要前提。

### 10.2 官方 Lua 与 Skynet 修改版的取舍

| 选项 | 优点 | 代价与需要验证的内容 |
| --- | --- | --- |
| 官方 Lua 5.5.x + 我们的最小补丁 | 对照官方语义与 GC 更直接，避免无意继承全部共享对象行为 | Skynet 特有共享能力需关闭/替代；验证所有原生模块与调度适配 |
| 固定 Skynet 内置 Lua + 关闭业务 codecache | 接入现有框架更快，保留兼容能力 | 仍需审计其他共享对象路径；OFF 必须早于首次业务加载 |
| 完整继承默认共享缓存再扩展 | 可以延续既有共享机制 | 需先解决跨 state 所有权和真正可回收的问题，首期范围更大 |
| 从零实现 Lua 5.5 VM | 可完全控制内部结构 | 语言、库、GC、协程、C API、调试兼容工作显著增加 |

**建议先用固定的内置 5.5.1 源码、在受控业务加载前关闭 codecache，完成接入实验；并以官方 5.5.1 为对照。** 确定完整引用诊断和回收方案时，再决定长期保留哪些 Skynet Lua 补丁。早期实验路线与长期内核基线应分别记录。

如果继承或抽取 Skynet 源码，应保留其 MIT 许可与版权声明，并一并核对所带第三方组件的许可。[S25](https://github.com/cloudwu/skynet/blob/64391f732e76507ea6615f312cb71be1fd7bfbdd/LICENSE)

## 11. 建议的实施阶段与验收

### 阶段 A：单 VM 固定语义

先按原设计完成独立的 a/b/c/d 原型，不接数据库、网关或集群：明确执行段、函数/环境身份、依赖绑定、状态保留、兼容政策与准备期能力。

验收：能够逐步解释每次调用使用哪个实现；b/c 的一次准备失败不会改变线上组合；缓存引用和旧协程都纳入例子。

### 阶段 B：接入 Skynet 单服务

保留框架底座，接入受控 loader 和调度元数据；在业务首次加载前关闭共享代码缓存；通过真实消息、RPC 返回、timeout、fork 和协程池复用验证行为。

验收：一个服务内完成 N 模块批次发布，已有状态与对象身份保持；独立事件与旧 continuation 的版本行为符合定义。

### 阶段 C：兼容引用迁移与最小诊断

加入回调登记、闭包环境识别、迁移计划、upvalue 共享检查、旧任务与等待原因查询。先覆盖明确支持的对象和入口，并报告覆盖边界。

验收：兼容回调迁移；不兼容项给出原因；旧活动帧仍被保护；协程池、任务表与历史记录不意外保留旧版。

### 阶段 D：VM 引用诊断与实际回收

实现必要的对象身份、根路径、回收观测；把服务内 GC 对象与全局共享代码分开计量。覆盖弱引用、userdata 多 uservalue、原生登记与终结器。

验收：连续多代发布后，能看到哪些对象仍需保留；释放原因后观测到旧代码实际回收。共享业务状态仍可被新版使用。

### 阶段 E：服务框架完整化与成本验证

按业务需要接入网络协议、配置、数据库、流量控制和监控，再评估多服务/多节点发布和跨 state 代码共享。

验收：形成可测量的吞吐、延迟、提交暂停、准备内存、诊断扫描和多代驻留成本，而不是预先假定性能没有影响。

### 必须补充的验证场景

| 场景 | 必须验证的结果 |
| --- | --- |
| b 正确、c 编译或准备失败 | 整批拒绝，线上没有部分替换 |
| b_v2 内部访问 c | 进入同批次 c_v2 |
| b_v1 在 RPC/sleep 中挂起后发布 V2 | 恢复旧帧时保留合法依赖与状态语义 |
| a 缓存 b.handle，timer 保存旧回调 | 未来调用按规则更新，不只替换导出表 |
| 同一 PTYPE_RESPONSE 分别承载 timer 与 RPC | 根据登记用途处理，不一刀切选当前版 |
| 常驻协程处理连续独立事件 | 后续独立事件有机会进入新版 |
| coroutine_pool 复用 | 不继承上一个逻辑任务的版本上下文 |
| 多个闭包共享可变 upvalue | 更新后仍共享同一存储，不只是值相同 |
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
