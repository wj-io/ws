# 结构化日志与动态控制

过滤、具名规则、限流摘要、mute、进程 console、文件滚动保留以及启动段配置。

系统：日志系统；公开名称：ws.log。

结构化业务日志、启动 [log] 配置、运行时覆盖、输出与滚动、渲染限制、等级筛选和临时屏蔽；进程内所有 VM 共用同一日志配置。

## 实现范围

implemented：22 项。完整逐项契约见本模块所附功能文档。

功能状态按当前 API 数据保留；implemented 表示该入口已存在，仍需阅读其限制（例如热更新端点可以明确返回不支持），不表示全部架构目标已落地。

## 功能目录

- [[log] 配置：启动加载、完整字段与重载](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-2#module-documents) — 先看这里：日志配置文件格式、启动顺序、全部字段默认值和显式重载流程。（implemented）
- [log.set_format](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-1#module-documents) — 设置进程内各 module 共用的日志行格式。（implemented）
- [log.set_limits](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-5#module-documents) — 配置表深度、逐表项数、字符串、节点数和整行大小的安全上限。（implemented）
- [log.get_limits](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-5#module-documents) — 取得当前进程日志渲染限制的一致快照。（implemented）
- [log.set_level](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-6#module-documents) — 设置所有日志共用的最低等级。（implemented）
- [log.set_name_level](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-6#module-documents) — 设置或清除指定日志名的最低等级。（implemented）
- [log.is_enabled](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-6#module-documents) — 检查指定日志名和等级是否会通过当前等级筛选。（implemented）
- [log.set_output](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-7#module-documents) — 为默认日志或指定名字选择终端、文件及滚动保留策略。（implemented）
- [log.flush](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-7#module-documents) — 刷新一个名字或全部目标的日志库文件缓冲。（implemented）
- [log.debug](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-4#module-documents) — 以 debug 等级写入一条调试日志。（implemented）
- [log.info](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-4#module-documents) — 以 info 等级写入一条常规信息日志。（implemented）
- [log.warn](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-4#module-documents) — 以 warn 等级写入一条告警日志。（implemented）
- [log.error](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-4#module-documents) — 以 error 等级写入一条错误日志。（implemented）
- [log.set_enabled](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-8#module-documents) — 立即修改进程总日志开关。（implemented）
- [log.set_name_enabled](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-8#module-documents) — 立即修改指定日志名的开关覆盖。（implemented）
- [log.configure](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-3#module-documents) — 完整验证并原子提交一组运行时配置。（implemented）
- [log.get_config](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-3#module-documents) — 查询有效配置和运行时覆盖快照。（implemented）
- [log.status](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-3#module-documents) — 检查累计写入/过滤/洪泛指标及有界资源占用。（implemented）
- [log.reset](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-3#module-documents) — 清除全部运行时覆盖，恢复[log] 配置段基线和默认值。（implemented）
- [log.mute](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-9#module-documents) — 立即启用一条到期自动删除的日志屏蔽规则。（implemented）
- [log.unmute](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-9#module-documents) — 立即移除一条临时屏蔽规则。（implemented）
- [log.list_mutes](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-9#module-documents) — 查询尚未过期的临时屏蔽规则。（implemented）

## 组件实现文档

- [日志 C 控制面](http://127.0.0.1:8770/p/ws/?node=log&document=merged-native_log_controls-overview#module-documents)

## 组件与功能导航

- [日志 C 控制面](http://127.0.0.1:8770/p/ws/?node=native_log_controls#module-design)：配置应用、状态、mute/限流汇总、tick 和下一期限；由运行时调度。
- [日志写入与渲染](http://127.0.0.1:8770/p/ws/?node=topic-log-render#module-design)：日志写入与渲染，包含 7 项已记录接口/功能；实现状态与限制见完整契约。
- [过滤与临时屏蔽](http://127.0.0.1:8770/p/ws/?node=topic-log-filter#module-design)：过滤与临时屏蔽，包含 6 项已记录接口/功能；实现状态与限制见完整契约。
- [终端与文件输出](http://127.0.0.1:8770/p/ws/?node=topic-log-output#module-design)：终端与文件输出，包含 2 项已记录接口/功能；实现状态与限制见完整契约。
- [配置与动态控制](http://127.0.0.1:8770/p/ws/?node=topic-log-config#module-design)：配置与动态控制，包含 7 项已记录接口/功能；实现状态与限制见完整契约。