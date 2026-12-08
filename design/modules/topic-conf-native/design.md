# 配置原生接口

配置解析与全局分段缓存的功能主题。逐项契约保留在所属模块文档，本节点用于按职责导航。

## 功能与契约

- [WsConfRegistry](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-7#module-documents)：Runtime私有的全局分段与来源世代registry。（internal）
  `typedef struct WsConfRegistry WsConfRegistry;`
- [ws_conf_registry_create](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-7#module-documents)：创建空全局配置registry。（internal）
  `WsConfRegistry *ws_conf_registry_create(void);`
- [ws_conf_registry_destroy](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-7#module-documents)：在所有绑定VM关闭后释放全局来源和控制状态。（internal）
  `void ws_conf_registry_destroy(WsConfRegistry *registry);`
- [ws_conf_push_registered_api](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-7#module-documents)：为当前业务VM绑定共享registry的ws.conf。（internal）
  `int ws_conf_push_registered_api(lua_State *L, const char *config_directory,`
- [ws_conf_registry_preload](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-7#module-documents)：在module创建前按公开open/close事务接受一个配置文件。（internal）
  `int ws_conf_registry_preload(lua_State *L, WsConfRegistry *registry,`
- [ws_conf_registry_release_vm](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-7#module-documents)：业务VM关闭后回收其遗留wire/候选，保留已提交全局配置。（internal）
  `void ws_conf_registry_release_vm(WsConfRegistry *registry, const void *vm_identity);`

## 完整文档

- [配置解析与全局分段缓存：内部C接口（文档 7）](http://127.0.0.1:8770/p/ws/?node=conf&document=contracts-conf-7#module-documents)