# 组队列与消费

具名实例、MQ 与生命周期的功能主题。逐项契约保留在所属模块文档，本节点用于按职责导航。

## 功能与契约

- [module.consume](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-4#module-documents)：为当前实例登记 pull 消费处理器及并发领取额度。（implemented）
  `module.consume(options)`
- [module.pause_consumer](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-4#module-documents)：暂停当前实例开始新的消费者任务。（implemented）
  `module.pause_consumer()`
- [module.resume_consumer](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-4#module-documents)：恢复当前实例领取/执行新的消费消息。（implemented）
  `module.resume_consumer()`

## 完整文档

- [具名实例、MQ 与生命周期：队列消费（文档 4）](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-4#module-documents)