# 日志 C 控制面

配置应用、状态、mute/限流汇总、tick 和下一期限；由运行时调度。

# 日志 C 控制面

配置应用、状态、mute/限流汇总、tick 和下一期限；由运行时调度。

系统：日志原生控制系统；公开名称：C 日志控制接口。

ws.log的内部配置与调度服务接口，供本进程runtime与受控管理入口使用；不构成稳定HostABI。Lua分配操作必须由owner线程在保护边界执行，logger不能早于绑定state销毁。

## 实现范围

internal：6 项。完整逐项契约见下属功能节点。

功能状态按当前 API 数据保留；implemented 表示该入口已存在，仍需阅读其限制（例如热更新端点可以明确返回不支持），不表示全部架构目标已落地。

## 功能目录

- [ws_log_apply_config](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-native_log_controls-1#module-documents) — 验证并原子替换[log] 配置段基线或patch运行时覆盖。（internal）
- [ws_log_push_config](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-native_log_controls-1#module-documents) — 压入有效配置与运行时覆盖快照。（internal）
- [ws_log_push_state](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-native_log_controls-1#module-documents) — 压入进程日志统计与资源占用快照。（internal）
- [ws_log_control](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-native_log_controls-1#module-documents) — 通过纯数据命令复用业务日志控制的验证。（internal）
- [ws_log_tick](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-native_log_controls-1#module-documents) — 处理mute到期与洪泛汇总，不延长runtime生命周期。（internal）
- [ws_log_next_deadline](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-native_log_controls-1#module-documents) — 查询下一次日志维护的单调时钟期限。（internal）

## 实现资料

组件作为第四层独立展示；完整文档仍保存在所属模块，保留现有稳定链接。

- [日志 C 控制面：实现与边界](http://127.0.0.1:8770/p/ws/?node=log&document=merged-native_log_controls-overview#module-documents)
- [日志 C 控制面 / 验证资产与运行示例](http://127.0.0.1:8770/p/ws/?node=log&document=merged-native_log_controls-validation-native_log_controls#module-documents)