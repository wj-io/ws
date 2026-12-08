# 配置文件读取与重载

配置解析与全局分段缓存的功能主题。逐项契约保留在所属模块文档，本节点用于按职责导航。

## 功能与契约

- [ConfigFile:get](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-2#module-documents)：读取最后一次成功接受的本地配置值。（implemented）
  `file:get(path1, ...) -> value | nil, error`
- [ConfigFile:values](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-2#module-documents)：取得完整本地配置的独立副本。（implemented）
  `file:values() -> table | nil, error`
- [ConfigFile:publish](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-6#module-documents)：将已接受配置原子发布为一个 shared 数据集。（implemented）
  `file:publish(data_name) -> version | nil, error`
- [ConfigFile:reload](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-6#module-documents)：重读文件并原子提交本地对象、全局section缓存和已绑定shared版本。（implemented）
  `file:reload([force]) -> changed, version | nil, error`
- [ConfigFile:watch](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-5#module-documents)：启动一个框架任务，定时检查并重新发布变化文件。（implemented）
  `file:watch([options]) -> task_id | nil, error`
- [ConfigFile:unwatch](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-5#module-documents)：请求停止当前文件监控，保留本地及 shared 数据。（implemented）
  `file:unwatch() -> boolean | nil, error`
- [ConfigFile:status](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-5#module-documents)：查询文件对象与自动重载状态的独立快照。（implemented）
  `file:status() -> table`
- [ConfigFile:close](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-5#module-documents)：释放本地句柄与监控，保留shared和全局section最后接受状态。（implemented）
  `file:close() -> boolean | nil, error`

## 完整文档

- [配置解析与全局分段缓存：本地配置读取（文档 2）](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-2#module-documents)
- [配置解析与全局分段缓存：共享发布与重载（文档 6）](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-6#module-documents)
- [配置解析与全局分段缓存：更新监控与生命周期（文档 5）](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-5#module-documents)