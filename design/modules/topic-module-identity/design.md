# 实例身份与诊断

具名实例、MQ 与生命周期的功能主题。逐项契约保留在所属模块文档，本节点用于按职责导航。

## 功能与契约

- [module.self](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-3#module-documents)：取得当前实际 module 实例的完整名称。（implemented）
  `module.self() → instance_name`
- [module.status](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-3#module-documents)：查询一个精确实例的当前状态和计数。（implemented）
  `module.status([instance_name]) → info | nil`
- [module.list](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-3#module-documents)：列出定义下保留的全部实例名称。（implemented）
  `module.list(definition_name) → instance_names`
- [module.stats](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-3#module-documents)：取得当前框架进程的消息、实例和 Call 对象统计。（implemented）
  `module.stats() → statistics`
- [module.now_ms](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-3#module-documents)：读取框架单调时钟的毫秒值。（implemented）
  `module.now_ms() -> milliseconds`
- [module.caller](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-3#module-documents)：取得当前 RPC 的真实来源名称和 VM 世代。（implemented）
  `module.caller() -> info`

## 完整文档

- [具名实例、MQ 与生命周期：实例身份与诊断（文档 3）](http://127.0.0.1:8770/p/ws/?node=module&document=contracts-module-3#module-documents)