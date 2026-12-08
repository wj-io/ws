# 格式解析与转换

配置解析与全局分段缓存的功能主题。逐项契约保留在所属模块文档，本节点用于按职责导航。

## 功能与契约

- [ConfigFormat](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-1#module-documents)：INI 配置语法、变量展开和转换规则；YAML 规则见 YamlConfigFormat。（implemented）
  `INI: [ENV] / [CONF] / [SETTING] / [named section]`
- [YamlConfigFormat](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-1#module-documents)：支持嵌套对象和数组的 YAML 配置子集及其与 INI 的对应关系。（implemented）
  `YAML: root mapping | CONF mapping + named sections`
- [conf.parse](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-3#module-documents)：将配置文本解析成独立普通 Lua 数据 table。（implemented）
  `conf.parse(text [, options]) -> data | nil, error`
- [conf.load](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-3#module-documents)：以对象当前值为默认配置，原地更新并接受文件全部分段到全局缓存。（implemented）
  `conf.load(filename, obj [, section1, sectionobj1, ...]) -> true, nil, ConfigFile | false, error`
- [conf.open](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-3#module-documents)：读取并接受文件全局分段，建立可显式shared发布/重载的本VM句柄。（implemented）
  `conf.open(path [, options]) -> ConfigFile | nil, error`

## 完整文档

- [配置解析与全局分段缓存：格式与转换](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-1#module-documents)
- [配置解析与全局分段缓存：解析与加载（文档 3）](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-3#module-documents)