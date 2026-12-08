# 发布与版本监控

原生共享只读数据的功能主题。逐项契约保留在所属模块文档，本节点用于按职责导航。

## 功能与契约

- [shared.writer](http://127.0.0.1:8770/p/ws/?node=shared&document=contracts-shared-2#module-documents)：取得当前实际发布者的写句柄。（implemented）
  `shared.writer(data_name) -> WriterHandle`
- [shared.info](http://127.0.0.1:8770/p/ws/?node=shared&document=contracts-shared-1#module-documents)：查询数据集版本、原生内存和读取租约统计。（implemented）
  `shared.info(data_name) -> SharedInfo`
- [WriterHandle:version](http://127.0.0.1:8770/p/ws/?node=shared&document=contracts-shared-2#module-documents)：读取当前有效写句柄对应数据集的最新版本号。（implemented）
  `writer:version() -> data_version`
- [WriterHandle:publish](http://127.0.0.1:8770/p/ws/?node=shared&document=contracts-shared-2#module-documents)：验证并构建整棵新树，以版本比较后一次切换当前根。（implemented）
  `writer:publish(plain_table, expected_data_version) -> data_version`

## 完整文档

- [原生共享只读数据：数据集发布（文档 2）](http://127.0.0.1:8770/p/ws/?node=shared&document=contracts-shared-2#module-documents)
- [原生共享只读数据：监控与统计](http://127.0.0.1:8770/p/ws/?node=shared&document=contracts-shared-1#module-documents)