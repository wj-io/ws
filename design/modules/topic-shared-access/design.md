# 数据集与只读视图

原生共享只读数据的功能主题。逐项契约保留在所属模块文档，本节点用于按职责导航。

## 功能与契约

- [shared.open](http://127.0.0.1:8770/p/ws/?node=shared&document=contracts-shared-3#module-documents)：取得可反复读取最新版本的只读句柄。（implemented）
  `shared.open(data_name) -> SharedHandle`
- [SharedHandle:get](http://127.0.0.1:8770/p/ws/?node=shared&document=contracts-shared-7#module-documents)：一次获取当前根，在同一版本中解析整条路径。（implemented）
  `handle:get(key, ...) -> value, data_version`
- [SharedView 索引](http://127.0.0.1:8770/p/ws/?node=shared&document=contracts-shared-6#module-documents)：在视图固定版本中读取一个字段。（implemented）
  `view[key] / view.field -> value`
- [pairs(SharedView)](http://127.0.0.1:8770/p/ws/?node=shared&document=contracts-shared-6#module-documents)：遍历该固定视图的键和值。（implemented）
  `pairs(view) -> iterator, nil, nil`
- [#SharedView](http://127.0.0.1:8770/p/ws/?node=shared&document=contracts-shared-6#module-documents)：取得连续数组视图的元素数。（implemented）
  `#view -> integer`

## 完整文档

- [原生共享只读数据：数据集访问（文档 3）](http://127.0.0.1:8770/p/ws/?node=shared&document=contracts-shared-3#module-documents)
- [原生共享只读数据：最新读取（文档 7）](http://127.0.0.1:8770/p/ws/?node=shared&document=contracts-shared-7#module-documents)
- [原生共享只读数据：只读视图（文档 6）](http://127.0.0.1:8770/p/ws/?node=shared&document=contracts-shared-6#module-documents)