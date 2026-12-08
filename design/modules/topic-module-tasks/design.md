# 协程与调度

具名实例、MQ 与生命周期的功能主题。逐项契约保留在所属模块文档，本节点用于按职责导航。

## 功能与契约

- [module.sleep](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-2#module-documents)：挂起当前框架任务至指定毫秒延迟到期。（implemented）
  `module.sleep(delay_ms)`
- [module.spawn_child](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-2#module-documents)：在当前 VM 中创建一个独立调度的子任务。（implemented）
  `module.spawn_child(fn, ...) → task_id`

## 完整文档

- [具名实例、MQ 与生命周期：协程与调度（文档 2）](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-2#module-documents)