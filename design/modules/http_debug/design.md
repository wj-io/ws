# HTTP/Web 系统管理后台

真实 HTTP handler、同源认证、精确世代管理/批量执行、业务工具、限时火焰图与函数指标。

系统：Web 调试系统；公开名称：ws.http_debug。

使用 ws.http 基础组件和离线 React 界面的按需管理module；HTTP处理位于自己的VM，不强制创建独立HTTP module；统计默认关闭，完整热更新当前未实现。

## 实现范围

implemented：16 项。完整逐项契约见本模块所附功能文档。

功能状态按当前 API 数据保留；implemented 表示该入口已存在，仍需阅读其限制（例如热更新端点可以明确返回不支持），不表示全部架构目标已落地。

现状校正：当前 src/diagnostics/web_profile.inc、HTTP profile 入口及前端 profile-page.jsx 已实现限时采样与函数 CPU/调用指标；旧 AGENTS/早期设计中“Web 函数级采集未实现”不能用于覆盖现有能力。完整保状态热更新仍未实现。

## 功能目录

- [ws.http_debug](http://127.0.0.1:8770/p/ws/?node=http_debug&document=contracts-http_debug-1#module-documents) — 启动 React Web 调试后台。（implemented）
- [http_debug 失败ERROR日志](http://127.0.0.1:8770/p/ws/?node=http_debug&document=contracts-http_debug-3#module-documents) — 以脱敏结构化日志记录管理请求、执行结果及观测到的生命周期失败。（implemented）
- [GET /api/v1/state](http://127.0.0.1:8770/p/ws/?node=http_debug&document=contracts-http_debug-1#module-documents) — 读取模块列表、统计状态和引擎能力。（implemented）
- [GET /api/v1/meta](http://127.0.0.1:8770/p/ws/?node=http_debug&document=contracts-http_debug-1#module-documents) — 读取无需认证的连接元信息。（implemented）
- [POST /api/v1/stats](http://127.0.0.1:8770/p/ws/?node=http_debug&document=contracts-http_debug-1#module-documents) — 显式开启或关闭统计。（implemented）
- [POST /api/v1/cpu](http://127.0.0.1:8770/p/ws/?node=http_debug&document=contracts-http_debug-1#module-documents) — 在有界间隔内采样CPU。（implemented）
- [GET/POST /api/v1/log](http://127.0.0.1:8770/p/ws/?node=http_debug&document=contracts-http_debug-2#module-documents) — 查询和管理日志。（implemented）
- [POST /api/v1/log/configure-file](http://127.0.0.1:8770/p/ws/?node=http_debug&document=contracts-http_debug-1#module-documents) — 读取并应用日志配置文件。（implemented）
- [POST /api/v1/modules/load](http://127.0.0.1:8770/p/ws/?node=http_debug&document=contracts-http_debug-1#module-documents) — 加载具名扩展module。（implemented）
- [POST /api/v1/modules/start|stop|restart](http://127.0.0.1:8770/p/ws/?node=http_debug&document=contracts-http_debug-1#module-documents) — 管理精确实例生命周期。（implemented）
- [POST /api/v1/exec](http://127.0.0.1:8770/p/ws/?node=http_debug&document=contracts-http_debug-2#module-documents) — 在指定实例VM中直接执行WS源码并有界捕获/回显print。（implemented）
- [POST /api/v1/exec-file](http://127.0.0.1:8770/p/ws/?node=http_debug&document=contracts-http_debug-2#module-documents) — 在指定实例VM中执行允许目录中的WS文件。（implemented）
- [WS工作台：全部module执行](http://127.0.0.1:8770/p/ws/?node=http_debug&document=contracts-http_debug-5#module-documents) — 按实例快照在全部READY module各执行一次，逐目标保留有界结果。（implemented）
- [GET /api/v1/capabilities; POST /api/v1/hot-update](http://127.0.0.1:8770/p/ws/?node=http_debug&document=contracts-http_debug-1#module-documents) — 查看真实能力并预留热更新引擎入口。（implemented）
- [HTTP debug business tools](http://127.0.0.1:8770/p/ws/?node=http_debug&document=contracts-http_debug-4#module-documents) — 业务工具自动表单和声明式页面。（implemented）
- [HTTP Web profile](http://127.0.0.1:8770/p/ws/?node=http_debug&document=contracts-http_debug-2#module-documents) — 在 Web 页面设置时长采集精确实例并查看指令样本火焰图。（implemented）

## 组件实现文档

- [React 离线管理前端](http://127.0.0.1:8770/p/ws/?node=http_debug&document=merged-web-overview#module-documents)

## 组件与功能导航

- [React 离线管理前端](http://127.0.0.1:8770/p/ws/?node=web#module-design)：Module 概览、CPU/内存开关、日志、工作台/批量执行、业务工具、持久错误队列、性能火焰图和函数指标；源码/锁文件/dist manifest 同步。