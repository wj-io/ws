# 受控加载器与 WSMP1 来源

VM 固定源码捕获、package.wd 边界、生产测试隔离与原始 WS/生成代码 SHA-256 绑定。

系统：源码与映射系统；公开名称：WS来源快照与只读查询。

WSMP1数据、捕获源码和内部C查询；读取来源不会改变module归属或跨VM权限。

## 实现范围

implemented：1 项；internal：8 项。完整逐项契约见本模块所附功能文档。

功能状态按当前 API 数据保留；implemented 表示该入口已存在，仍需阅读其限制（例如热更新端点可以明确返回不支持），不表示全部架构目标已落地。

## 功能目录

- [ws_loader_executable_path](http://127.0.0.1:8770/p/ws/?node=loader_provenance&document=contracts-loader_provenance-1#module-documents) — 把WS显示身份或chunk标签定位到本捕获的实际Lua实现路径。（internal）
- [ws_loader_display_path](http://127.0.0.1:8770/p/ws/?node=loader_provenance&document=contracts-loader_provenance-1#module-documents) — 取得当前捕获版本供诊断和IDE显示的原始源码路径。（internal）
- [ws_loader_display_relative](http://127.0.0.1:8770/p/ws/?node=loader_provenance&document=contracts-loader_provenance-1#module-documents) — 取得原始WS根相对显示身份，兼容Lua返回其捕获相对路径。（internal）
- [ws_loader_display_content](http://127.0.0.1:8770/p/ws/?node=loader_provenance&document=contracts-loader_provenance-1#module-documents) — 取得原始WS或兼容Lua的不可变捕获源码字节。（internal）
- [ws_loader_display_line](http://127.0.0.1:8770/p/ws/?node=loader_provenance&document=contracts-loader_provenance-1#module-documents) — 将生成Lua行映射到原始WS行，未知映射返回0。（internal）
- [ws_loader_has_source_map](http://127.0.0.1:8770/p/ws/?node=loader_provenance&document=contracts-loader_provenance-1#module-documents) — 查询捕获实现是否具有已验证的WS来源映射。（internal）
- [ws_loader_source_line_exists](http://127.0.0.1:8770/p/ws/?node=loader_provenance&document=contracts-loader_provenance-1#module-documents) — 验证原始WS行是否有生成行对应，供精确断点校验。（internal）
- [ws_loader_compiler_binding](http://127.0.0.1:8770/p/ws/?node=loader_provenance&document=contracts-loader_provenance-1#module-documents) — 查询名字在生成行区间内是否属于编译器临时绑定。（internal）
- [WSMP1 来源映射文件](http://127.0.0.1:8770/p/ws/?node=loader_provenance&document=contracts-loader_provenance-2#module-documents) — 将生成Lua摘要、原始WS源码、行映射和绑定来源封存到不可执行sidecar。（implemented）