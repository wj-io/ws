# 采集与在线监控入口

Profiler、monitor 与离线报告的功能主题。逐项契约保留在所属模块文档，本节点用于按职责导航。

## 功能与契约

- [ws test --profile](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-1#module-documents)：按需采集测试/基准性能信息，默认关闭。（implemented）
  `ws test|bench ... [--profile runtime|lua-samples|calls] [--profile-filter GLOB] [--require-complete-profile]`
- [ws --admin-socket](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-1#module-documents)：显式启用本地在线性能诊断控制入口。（implemented）
  `ws [--admin-socket PATH] [--max-steps N] CONFIG.ws|CONFIG.lua`
- [ws monitor](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-1#module-documents)：向已启用admin socket的正常运行进程请求有界采集。（implemented）
  `ws monitor --socket PATH [--profile MODE] [--duration-ms N] [--slow-ms N] [--report-dir DIR] [resource limits]`
- [ws report](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-1#module-documents)：只读摘要、显式离线重渲染及保守性能基线比较。（implemented）
  `ws report RUN [--baseline BASE] [--report-dir DIR] [--compare-variable code|runtime] [--max-regression-percent N --min-regression-ns N]`

## 完整文档

- [Profiler、monitor 与离线报告：命令行](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-1#module-documents)