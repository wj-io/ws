# 后台源码重启与关闭回调

每 Runtime 单后台准备槽；旧 READY 继续服务，准备失败保留旧 VM，成功在调度安全边界 quiesce/close 后以原 startup_args 新建 incarnation；shutdown 可 yield，失败记录并强制旧关。

# 后台源码重启与关闭回调

每 Runtime 单后台准备槽；旧 READY 继续服务，准备失败保留旧 VM，成功在调度安全边界 quiesce/close 后以原 startup_args 新建 incarnation；shutdown 可 yield，失败记录并强制旧关。

## 实现资料

组件作为第四层独立展示；完整文档仍保存在所属模块，保留现有稳定链接。

- [后台源码重启与关闭回调：实现与边界](http://127.0.0.1:8770/p/ws/?node=module&document=merged-restart-overview#module-documents)
- [后台源码重启与关闭回调 / 后台源码重启：架构与维护约定](http://127.0.0.1:8770/p/ws/?node=module&document=merged-restart-rules-10#module-documents)
- [后台源码重启与关闭回调 / 实现文件与符号索引 1](http://127.0.0.1:8770/p/ws/?node=module&document=merged-restart-inventory-restart-1#module-documents)
- [后台源码重启与关闭回调 / 验证资产与运行示例](http://127.0.0.1:8770/p/ws/?node=module&document=merged-restart-validation-restart#module-documents)