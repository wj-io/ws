# 测试运行与配置隔离

业务测试与 benchmark的功能主题。逐项契约保留在所属模块文档，本节点用于按职责导航。

## 功能与契约

- [ws test](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-2#module-documents)：自动发现WS测试，在真实框架的隔离进程中执行；默认显示终端汇总。（implemented）
  `ws test [--project DIR] [--module NAME ...] [--path PATH ...] [--config FILE] [--list] [--filter GLOB] [--timeout-ms N] [--report-dir DIR]`
- [TestPlan](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-5#module-documents)：可选测试配置，补充runtime、fixture和预算；自动发现不要求手写文件清单。（implemented）
  `return {runtime?, source_root?, seed=1, defaults={...}, files?={...}}`
- [ws bench](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-2#module-documents)：在真实框架中运行显式声明的基准场景。（implemented）
  `ws bench [--project DIR] [--module NAME ...] [--path PATH ...] [--config FILE] [--filter GLOB] [--timeout-ms N] [--report-dir DIR]`

## 完整文档

- [业务测试与 benchmark：命令行（文档 2）](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-2#module-documents)
- [业务测试与 benchmark：配置与隔离（文档 5）](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-5#module-documents)