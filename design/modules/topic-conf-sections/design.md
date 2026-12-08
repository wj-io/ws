# 全局分段缓存

配置解析与全局分段缓存的功能主题。逐项契约保留在所属模块文档，本节点用于按职责导航。

## 功能与契约

- [GlobalConfigSections](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-4#module-documents)：以每来源整代和最近成功整段覆盖管理进程配置缓存。（implemented）
  `成功conf.load/open/File:reload → Runtime全局分段；conf.load_section(name,obj) → 本VM快照`
- [conf.load_section](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-4#module-documents)：按调用方当前默认对象读取全局已接受分段，并原地overlay。（implemented）
  `conf.load_section(name, obj) -> true, nil, version | false, error`

## 完整文档

- [配置解析与全局分段缓存：全局分段缓存（文档 4）](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-4#module-documents)