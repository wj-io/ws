# 后台源码重启与关闭回调

每 Runtime 单后台准备槽；旧 READY 继续服务，准备失败保留旧 VM，成功在调度安全边界 quiesce/close 后以原 startup_args 新建 incarnation；shutdown 可 yield，失败记录并强制旧关。

# 后台源码重启与关闭回调

每 Runtime 单后台准备槽；旧 READY 继续服务，准备失败保留旧 VM，成功在调度安全边界 quiesce/close 后以原 startup_args 新建 incarnation；shutdown 可 yield，失败记录并强制旧关。

本组件现有独立的第四层[架构节点](http://127.0.0.1:8770/p/ws/?node=restart#module-design)；本页及原有实现边界、文件索引和验证资料继续保留。