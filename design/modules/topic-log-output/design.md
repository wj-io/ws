# 终端与文件输出

结构化日志与动态控制的功能主题。逐项契约保留在所属模块文档，本节点用于按职责导航。

## 功能与契约

- [log.set_output](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-7#module-documents)：为默认日志或指定名字选择终端、文件及滚动保留策略。（implemented）
  `log.set_output(name, [options]) -> true`
- [log.flush](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-7#module-documents)：刷新一个名字或全部目标的日志库文件缓冲。（implemented）
  `log.flush([name]) -> true | nil, error`

## 完整文档

- [结构化日志与动态控制：终端与文件输出（文档 7）](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-7#module-documents)