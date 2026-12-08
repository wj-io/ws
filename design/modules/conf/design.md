# 配置解析与全局分段缓存

INI/YAML、有限转换、全局段快照、整源提交/回退、File reload/watch 和原子失败边界。

系统：配置系统；公开名称：ws.conf。

YAML/INI文件、默认对象绑定、Runtime全局section缓存及显式shared发布。业务conf.load/open和已提交reload保留文件各段，其他module用load_section按自己的默认值读取；parse仍纯解析，失败保留旧配置。兼容Lua片段不代表逐条严格WS检查。

## 实现范围

implemented：15 项；internal：6 项。完整逐项契约见本模块所附功能文档。

功能状态按当前 API 数据保留；implemented 表示该入口已存在，仍需阅读其限制（例如热更新端点可以明确返回不支持），不表示全部架构目标已落地。

## 功能目录

- [ConfigFormat](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-1#module-documents) — INI 配置语法、变量展开和转换规则；YAML 规则见 YamlConfigFormat。（implemented）
- [YamlConfigFormat](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-1#module-documents) — 支持嵌套对象和数组的 YAML 配置子集及其与 INI 的对应关系。（implemented）
- [conf.parse](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-3#module-documents) — 将配置文本解析成独立普通 Lua 数据 table。（implemented）
- [conf.load](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-3#module-documents) — 以对象当前值为默认配置，原地更新并接受文件全部分段到全局缓存。（implemented）
- [conf.open](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-3#module-documents) — 读取并接受文件全局分段，建立可显式shared发布/重载的本VM句柄。（implemented）
- [GlobalConfigSections](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-4#module-documents) — 以每来源整代和最近成功整段覆盖管理进程配置缓存。（implemented）
- [conf.load_section](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-4#module-documents) — 按调用方当前默认对象读取全局已接受分段，并原地overlay。（implemented）
- [ConfigFile:get](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-2#module-documents) — 读取最后一次成功接受的本地配置值。（implemented）
- [ConfigFile:values](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-2#module-documents) — 取得完整本地配置的独立副本。（implemented）
- [ConfigFile:publish](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-6#module-documents) — 将已接受配置原子发布为一个 shared 数据集。（implemented）
- [ConfigFile:reload](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-6#module-documents) — 重读文件并原子提交本地对象、全局section缓存和已绑定shared版本。（implemented）
- [ConfigFile:watch](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-5#module-documents) — 启动一个框架任务，定时检查并重新发布变化文件。（implemented）
- [ConfigFile:unwatch](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-5#module-documents) — 请求停止当前文件监控，保留本地及 shared 数据。（implemented）
- [ConfigFile:status](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-5#module-documents) — 查询文件对象与自动重载状态的独立快照。（implemented）
- [ConfigFile:close](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-5#module-documents) — 释放本地句柄与监控，保留shared和全局section最后接受状态。（implemented）
- [WsConfRegistry](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-7#module-documents) — Runtime私有的全局分段与来源世代registry。（internal）
- [ws_conf_registry_create](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-7#module-documents) — 创建空全局配置registry。（internal）
- [ws_conf_registry_destroy](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-7#module-documents) — 在所有绑定VM关闭后释放全局来源和控制状态。（internal）
- [ws_conf_push_registered_api](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-7#module-documents) — 为当前业务VM绑定共享registry的ws.conf。（internal）
- [ws_conf_registry_preload](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-7#module-documents) — 在module创建前按公开open/close事务接受一个配置文件。（internal）
- [ws_conf_registry_release_vm](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-7#module-documents) — 业务VM关闭后回收其遗留wire/候选，保留已提交全局配置。（internal）

## 组件与功能导航

- [格式解析与转换](http://127.0.0.1:8770/p/ws/?node=topic-conf-formats#module-design)：格式解析与转换，包含 5 项已记录接口/功能；实现状态与限制见完整契约。
- [全局分段缓存](http://127.0.0.1:8770/p/ws/?node=topic-conf-sections#module-design)：全局分段缓存，包含 2 项已记录接口/功能；实现状态与限制见完整契约。
- [配置文件读取与重载](http://127.0.0.1:8770/p/ws/?node=topic-conf-files#module-design)：配置文件读取与重载，包含 8 项已记录接口/功能；实现状态与限制见完整契约。
- [配置原生接口](http://127.0.0.1:8770/p/ws/?node=topic-conf-native#module-design)：配置原生接口，包含 6 项已记录接口/功能；实现状态与限制见完整契约。