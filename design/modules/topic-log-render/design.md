# 日志写入与渲染

结构化日志与动态控制的功能主题。逐项契约保留在所属模块文档，本节点用于按职责导航。

## 功能与契约

- [log.set_format](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-1#module-documents)：设置进程内各 module 共用的日志行格式。（implemented）
  `log.set_format(format) -> true`
- [log.set_limits](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-5#module-documents)：配置表深度、逐表项数、字符串、节点数和整行大小的安全上限。（implemented）
  `log.set_limits([options]) -> true`
- [log.get_limits](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-5#module-documents)：取得当前进程日志渲染限制的一致快照。（implemented）
  `log.get_limits() -> limits`
- [log.debug](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-4#module-documents)：以 debug 等级写入一条调试日志。（implemented）
  `log.debug(name, field_name1, value1, ...) -> true | false | nil, error`
- [log.info](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-4#module-documents)：以 info 等级写入一条常规信息日志。（implemented）
  `log.info(name, field_name1, value1, ...) -> true | false | nil, error`
- [log.warn](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-4#module-documents)：以 warn 等级写入一条告警日志。（implemented）
  `log.warn(name, field_name1, value1, ...) -> true | false | nil, error`
- [log.error](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-4#module-documents)：以 error 等级写入一条错误日志。（implemented）
  `log.error(name, field_name1, value1, ...) -> true | false | nil, error`

## 完整文档

- [结构化日志与动态控制：格式与上下文](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-1#module-documents)
- [结构化日志与动态控制：渲染限制（文档 5）](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-5#module-documents)
- [结构化日志与动态控制：写入日志（文档 4）](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-4#module-documents)