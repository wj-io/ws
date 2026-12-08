# 模块状态与日志管理

管理能力与目标 VM 执行的功能主题。逐项契约保留在所属模块文档，本节点用于按职责导航。

## 功能与契约

- [admin.modules](http://127.0.0.1:8770/p/ws/?node=admin&document=contracts-admin-1#module-documents)：查看当前进程已创建的全部module实例和运行状态。（implemented）
  `admin.modules() -> instances`
- [admin.status](http://127.0.0.1:8770/p/ws/?node=admin&document=contracts-admin-1#module-documents)：查看指定精确实例的管理快照。（implemented）
  `admin.status(instance_name) -> info | nil`
- [admin.set_stats](http://127.0.0.1:8770/p/ws/?node=admin&document=contracts-admin-1#module-documents)：显式开启或关闭额外运行统计，默认关闭。（implemented）
  `admin.set_stats(enabled) -> enabled`
- [admin.stats_status](http://127.0.0.1:8770/p/ws/?node=admin&document=contracts-admin-1#module-documents)：读取额外统计开关及采样代次。（implemented）
  `admin.stats_status() -> stats`
- [admin.log](http://127.0.0.1:8770/p/ws/?node=admin&document=contracts-admin-1#module-documents)：从进程内管理 module 查询和调整日志状态。（implemented）
  `admin.log(request) -> response`
- [admin.runtime_info](http://127.0.0.1:8770/p/ws/?node=admin&document=contracts-admin-1#module-documents)：读取实际运行版本和当前引擎能力。（implemented）
  `admin.runtime_info() -> info`

## 完整文档

- [管理能力与目标 VM 执行：管理API](http://127.0.0.1:8770/p/ws/?node=admin&document=contracts-admin-1#module-documents)