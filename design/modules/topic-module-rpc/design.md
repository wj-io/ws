# 消息与 RPC

具名实例、MQ 与生命周期的功能主题。逐项契约保留在所属模块文档，本节点用于按职责导航。

## 功能与契约

- [module.call](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-1#module-documents)：投递一个请求并挂起当前框架任务，等待目标处理器的自动回复。（implemented）
  `module.call(target, protocol, ...) → ...`
- [module.call_timeout](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-1#module-documents)：使用本次指定的毫秒超时发起 RPC。（implemented）
  `module.call_timeout(timeout_ms, target, protocol, ...) → ...`
- [module.send](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-1#module-documents)：投递单向事件，只确认框架是否接纳。（implemented）
  `module.send(target, protocol, ...) → true | nil, error`

## 完整文档

- [具名实例、MQ 与生命周期：消息与 RPC](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-1#module-documents)