# 一致快照与释放

原生共享只读数据的功能主题。逐项契约保留在所属模块文档，本节点用于按职责导航。

## 功能与契约

- [SharedHandle:snapshot](http://127.0.0.1:8770/p/ws/?node=shared&document=contracts-shared-4#module-documents)：固定取得时的数据版本，供多个字段或跨等待保持一致读取。（implemented）
  `handle:snapshot() -> SharedSnapshot`
- [SharedSnapshot:get](http://127.0.0.1:8770/p/ws/?node=shared&document=contracts-shared-4#module-documents)：在快照固定版本中解析路径。（implemented）
  `snapshot:get(key, ...) -> value`
- [SharedSnapshot:root](http://127.0.0.1:8770/p/ws/?node=shared&document=contracts-shared-4#module-documents)：取得快照的根只读视图。（implemented）
  `snapshot:root() -> SharedView`
- [SharedSnapshot:version](http://127.0.0.1:8770/p/ws/?node=shared&document=contracts-shared-4#module-documents)：返回快照已固定的数据版本。（implemented）
  `snapshot:version() -> data_version`
- [SharedSnapshot:close](http://127.0.0.1:8770/p/ws/?node=shared&document=contracts-shared-5#module-documents)：幂等关闭整个读取租约及其派生视图。（implemented）
  `snapshot:close() -> ()`

## 完整文档

- [原生共享只读数据：一致快照（文档 4）](http://127.0.0.1:8770/p/ws/?node=shared&document=contracts-shared-4#module-documents)
- [原生共享只读数据：资源释放（文档 5）](http://127.0.0.1:8770/p/ws/?node=shared&document=contracts-shared-5#module-documents)