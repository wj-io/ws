# 配置与动态控制

结构化日志与动态控制的功能主题。逐项契约保留在所属模块文档，本节点用于按职责导航。

## 功能与契约

- [[log] 配置：启动加载、完整字段与重载](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-2#module-documents)：先看这里：日志配置文件格式、启动顺序、全部字段默认值和显式重载流程。（implemented）
  `YAML: log: {...} / INI: [log]; runtime: conf_files={"settings.yaml"}; CLI: ws --conf settings.yaml CONFIG.ws`
- [log.set_enabled](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-8#module-documents)：立即修改进程总日志开关。（implemented）
  `log.set_enabled(enabled) -> true`
- [log.set_name_enabled](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-8#module-documents)：立即修改指定日志名的开关覆盖。（implemented）
  `log.set_name_enabled(name, enabled_or_nil) -> true`
- [log.configure](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-3#module-documents)：完整验证并原子提交一组运行时配置。（implemented）
  `log.configure(config) -> true`
- [log.get_config](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-3#module-documents)：查询有效配置和运行时覆盖快照。（implemented）
  `log.get_config() -> config`
- [log.status](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-3#module-documents)：检查累计写入/过滤/洪泛指标及有界资源占用。（implemented）
  `log.status() -> state`
- [log.reset](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-3#module-documents)：清除全部运行时覆盖，恢复[log] 配置段基线和默认值。（implemented）
  `log.reset() -> true`

## 完整文档

- [结构化日志与动态控制：日志配置（文档 2）](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-2#module-documents)
- [结构化日志与动态控制：运行时控制（文档 8）](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-8#module-documents)
- [结构化日志与动态控制：配置与查询（文档 3）](http://127.0.0.1:8770/p/ws/?node=log&document=contracts-log-3#module-documents)