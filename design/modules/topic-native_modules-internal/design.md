# 原生 module 宿主接口

C/WS 具名 module 与 SDK的功能主题。逐项契约保留在所属模块文档，本节点用于按职责导航。

## 功能与契约

- [ws_native_library_open](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-8#module-documents)：显式dlopen并验证/复制descriptor，返回一个拥有型library引用；失败NULL。普通check/build不得调用。（internal）
  `WsNativeLibrary * ws_native_library_open(const char *path, char *error, size_t capacity);`
- [ws_native_library_release](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-8#module-documents)：释放library拥有引用，必须晚于所有plugin实例/VM/回调/终结器。（internal）
  `void ws_native_library_release(WsNativeLibrary *library);`
- [ws_native_library_path](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-8#module-documents)：返回规范库路径借用文本。（internal）
  `const char * ws_native_library_path(const WsNativeLibrary *library);`
- [ws_native_library_descriptor](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-8#module-documents)：返回宿主保存的不可变descriptor快照，借用到library release。（internal）
  `const WsNativeModuleV1 * ws_native_library_descriptor(const WsNativeLibrary *library);`
- [ws_native_method_find](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-8#module-documents)：查找方法，返回descriptor内借用指针，缺失NULL。（internal）
  `const WsNativeMethodV1 * ws_native_method_find(const WsNativeLibrary *library, const char *name);`
- [ws_native_validate_values](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-8#module-documents)：严格验证实际参数/结果；1接受/0拒绝，保留正常返回时Lua栈。深度48/节点100000，拒循环、未知record字段、稀疏数组、非有限数及不支持userdata。栈增长仍可能raise，需保护。（internal）
  `int ws_native_validate_values(const WsNativeLibrary *library, const WsNativeMethodV1 *method, lua_State *L, int first, int count, int returns, char *error, size_t capacity);`
- [ws_native_contract_id](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-8#module-documents)：返回非加密fnv1a64契约标识借用文本；包含name/version/规范schema，不含description。（internal）
  `const char * ws_native_contract_id(const WsNativeLibrary *library);`
- [ws_native_push_schema](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-8#module-documents)：压入一个schema元数据table，返回1；不执行create/init/handler，但可能Lua分配raise。（internal）
  `int ws_native_push_schema(lua_State *L, const WsNativeLibrary *library);`
- [WsNativeLibrary](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-8#module-documents)：已验证原生库的拥有型句柄。（internal）
  `typedef struct WsNativeLibrary WsNativeLibrary;`
- [ws_native_main](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-8#module-documents)：显式原生元数据导出的CLI调度入口。（internal）
  `int ws_native_main(int argc,char **argv);`

## 完整文档

- [C/WS 具名 module 与 SDK：内部C接口（文档 8）](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-8#module-documents)