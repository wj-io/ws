# 采集结果与离线报告

Profiler、monitor 与离线报告的功能主题。逐项契约保留在所属模块文档，本节点用于按职责导航。

## 功能与契约

- [ProfileResult](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-2#module-documents)：描述采集容量、完整性、函数身份和时间指标。（implemented）
  `result.profile → ProfileResult`
- [PerformanceReport](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-5#module-documents)：显式生成可离线查看的测试与性能报告。（implemented）
  `--report-dir DIR → index.html + summary.json + cases/...`
- [report_tools.decode](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-6#module-documents)：严格解析有界UTF-8 JSON数据。（internal）
  `report_tools.decode(input) → data`
- [report_tools.validate](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-6#module-documents)：验证报告schema和有界结果记录。（internal）
  `report_tools.validate(summary) → has_failed_results`
- [report_tools.compare](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-6#module-documents)：计算有元数据校验的中位数/范围对比。（internal）
  `report_tools.compare(current, baseline [, options]) → comparison`

## 完整文档

- [Profiler、monitor 与离线报告：数据与语义（文档 2）](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-2#module-documents)
- [Profiler、monitor 与离线报告：报告与导出（文档 5）](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-5#module-documents)
- [Profiler、monitor 与离线报告：内部Lua工具（文档 6）](http://127.0.0.1:8770/p/ws/?node=diagnostics&document=contracts-diagnostics-6#module-documents)