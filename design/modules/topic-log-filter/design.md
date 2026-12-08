# 过滤与临时屏蔽

结构化日志与动态控制的功能主题。逐项契约保留在所属模块文档，本节点用于按职责导航。

## 功能与契约

- [log.set_level](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-6#module-documents)：设置所有日志共用的最低等级。（implemented）
  `log.set_level(level) -> true`
- [log.set_name_level](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-6#module-documents)：设置或清除指定日志名的最低等级。（implemented）
  `log.set_name_level(name, level_or_nil) -> true`
- [log.is_enabled](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-6#module-documents)：检查指定日志名和等级是否会通过当前等级筛选。（implemented）
  `log.is_enabled(name, level) -> boolean`
- [log.mute](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-9#module-documents)：立即启用一条到期自动删除的日志屏蔽规则。（implemented）
  `log.mute(rule, duration_ms) -> id`
- [log.unmute](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-9#module-documents)：立即移除一条临时屏蔽规则。（implemented）
  `log.unmute(id) -> removed`
- [log.list_mutes](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-9#module-documents)：查询尚未过期的临时屏蔽规则。（implemented）
  `log.list_mutes() -> mutes`

## 完整文档

- [结构化日志与动态控制：等级过滤（文档 6）](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-6#module-documents)
- [结构化日志与动态控制：临时屏蔽（文档 9）](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-9#module-documents)