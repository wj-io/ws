# 目标 VM 脚本与编译附件

管理能力与目标 VM 执行的功能主题。逐项契约保留在所属模块文档，本节点用于按职责导航。

## 功能与契约

- [admin.exec](http://127.0.0.1:8770/p/ws/?node=admin&document=contracts-admin-1#module-documents)：在指定业务module的VM中执行WS脚本并等待结果。（implemented）
  `admin.exec(instance_name, source[, options]) -> result`
- [admin.exec_file](http://127.0.0.1:8770/p/ws/?node=admin&document=contracts-admin-2#module-documents)：可选地读取允许目录中的WS文件并在目标VM执行。（implemented）
  `admin.exec_file(instance_name, filename[, options]) -> result`
- [WsAdminCompiled](http://127.0.0.1:8770/p/ws/?node=admin&document=contracts-admin-3#module-documents)：封存管理脚本编译产物、真实WS映射和诊断。（internal）
  `struct WsAdminCompiled { code, code_size, source_map, source_map_size, diagnostics_json, diagnostics_size; }`
- [ws_compiler_compile_admin](http://127.0.0.1:8770/p/ws/?node=admin&document=contracts-admin-3#module-documents)：只在隔离编译VM中编译管理脚本，不执行入口。（internal）
  `int ws_compiler_compile_admin(name, source, size, out, error, error_size)`
- [ws_compiler_admin_clear](http://127.0.0.1:8770/p/ws/?node=admin&document=contracts-admin-3#module-documents)：释放管理编译产物并清零结构。（internal）
  `void ws_compiler_admin_clear(WsAdminCompiled *result)`
- [ws_loader_load_admin](http://127.0.0.1:8770/p/ws/?node=admin&document=contracts-admin-3#module-documents)：挂接目标owner的管理来源并仅装载函数，不执行。（internal）
  `int ws_loader_load_admin(L, loader, anchor_entry, tag, code, code_size, source_map, source_map_size)`
- [ws_runtime_admin_jobs_live_for_testing](http://127.0.0.1:8770/p/ws/?node=admin&document=contracts-admin-3#module-documents)：故障测试检查原生管理请求的归属回收。（internal）
  `size_t ws_runtime_admin_jobs_live_for_testing(void)`
- [ws_loader_clear_admin](http://127.0.0.1:8770/p/ws/?node=admin&document=contracts-admin-3#module-documents)：VM关闭后释放该VM的管理来源附件并恢复额度。（internal）
  `void ws_loader_clear_admin(WsLoader *loader)`

## 完整文档

- [管理能力与目标 VM 执行：管理API](http://127.0.0.1:8770/p/ws/?node=admin&document=contracts-admin-1#module-documents)
- [管理能力与目标 VM 执行：管理API（文档 2）](http://127.0.0.1:8770/p/ws/?node=admin&document=contracts-admin-2#module-documents)
- [管理能力与目标 VM 执行：内部C接口（文档 3）](http://127.0.0.1:8770/p/ws/?node=admin&document=contracts-admin-3#module-documents)