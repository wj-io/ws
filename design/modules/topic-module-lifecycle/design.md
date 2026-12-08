# 实例生命周期

具名实例、MQ 与生命周期的功能主题。逐项契约保留在所属模块文档，本节点用于按职责导航。

## 功能与契约

- [module.start](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-5#module-documents)：启动已登记的单例或多例定义，多例可指定全局唯一实例名。（implemented）
  `module.start(definition_name [, instance_name]) → instance_name`
- [module.spawn](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-5#module-documents)：为多例定义创建一个独立 VM 的具名实例。（implemented）
  `module.spawn(definition_name [, options]) → instance_name`
- [module.stop](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-5#module-documents)：请求精确实例停止，执行可选关闭回调，并取消其自动重启意图。（implemented）
  `module.stop(instance_name) → true`
- [module.restart](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-5#module-documents)：接纳精确实例的后台源码重启，保留名称、编号和原启动参数。（implemented）
  `module.restart(instance_name) → instance_name`
- [Module shutdown callback](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-5#module-documents)：在旧实例中执行有界退出清理，旧VM完全关闭后才启动替代实例。（implemented）
  `exports[shutdown_export or "shutdown"](reason) -> ()`
- [module.fail](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-5#module-documents)：标记当前实例发生致命业务故障，交由监督流程关闭/重建。（implemented）
  `module.fail([reason])`

## 完整文档

- [具名实例、MQ 与生命周期：实例生命周期（文档 5）](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-5#module-documents)