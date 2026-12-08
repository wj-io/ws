# 原生 module SDK

C/WS 具名 module 与 SDK的功能主题。逐项契约保留在所属模块文档，本节点用于按职责导航。

## 功能与契约

- [WsNativeHostV1.instance](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-3#module-documents)：返回当前实例create提供的借用指针；不转移所有权，不能借此访问其他VM。（implemented）
  `void *(*instance)(WsNativeCall *call);`
- [WsNativeHostV1.identity](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-3#module-documents)：返回当前精确实例的借用身份；只活到实例销毁，不把名字当作incarnation。（implemented）
  `const WsNativeInstanceV1 *(*identity)(WsNativeCall *call);`
- [WsNativeHostV1.top](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-3#module-documents)：返回当前调用栈可见值数量。（implemented）
  `int (*top)(WsNativeCall *call);`
- [WsNativeHostV1.set_top](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-3#module-documents)：仅截断当前可见栈，不允许增长。（implemented）
  `void (*set_top)(WsNativeCall *call, int top);`
- [WsNativeHostV1.kind](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-3#module-documents)：查询枚举类型；ByteBuf单独区分，其他原生对象为OBJECT，不赋予跨MQ传递能力。（implemented）
  `enum WsNativeValueKind (*kind)(WsNativeCall *call, int index);`
- [WsNativeHostV1.get_integer](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-3#module-documents)：读取严格int64整数；类型/范围错误抛当前Task错误。（implemented）
  `int64_t (*get_integer)(WsNativeCall *call, int index);`
- [WsNativeHostV1.get_number](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-3#module-documents)：读取有限number；遵循schema number规则。（implemented）
  `double (*get_number)(WsNativeCall *call, int index);`
- [WsNativeHostV1.get_boolean](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-3#module-documents)：读取boolean，返回0/非0；不是Lua任意值truthiness转换。（implemented）
  `int (*get_boolean)(WsNativeCall *call, int index);`
- [WsNativeHostV1.get_string](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-3#module-documents)：返回带显式长度的借用二进制字符串，可含NUL；必须在yield/retaining前复制，不能保存借用指针。（implemented）
  `const char *(*get_string)(WsNativeCall *call, int index, size_t *length);`
- [WsNativeHostV1.push_nil](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-3#module-documents)：压入nil。（implemented）
  `void (*push_nil)(WsNativeCall *call);`
- [WsNativeHostV1.push_integer](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-3#module-documents)：压入int64整数。（implemented）
  `void (*push_integer)(WsNativeCall *call, int64_t value);`
- [WsNativeHostV1.push_number](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-3#module-documents)：压入有限number。（implemented）
  `void (*push_number)(WsNativeCall *call, double value);`
- [WsNativeHostV1.push_boolean](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-3#module-documents)：把0/非0压为boolean。（implemented）
  `void (*push_boolean)(WsNativeCall *call, int value);`
- [WsNativeHostV1.push_string](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-3#module-documents)：按length复制字节为本VM字符串；输入只在同步调用期间借用，可含NUL。（implemented）
  `void (*push_string)(WsNativeCall *call, const char *bytes, size_t length);`
- [WsNativeHostV1.push_value](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-3#module-documents)：复制当前栈值引用；仍在本VM，不是跨VM拷贝。（implemented）
  `void (*push_value)(WsNativeCall *call, int index);`
- [WsNativeHostV1.new_table](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-4#module-documents)：压入本VM普通空table。（implemented）
  `void (*new_table)(WsNativeCall *call);`
- [WsNativeHostV1.get_field](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-4#module-documents)：把指定table的字符串键值压栈，索引按调用开始时解释。（implemented）
  `void (*get_field)(WsNativeCall *call, int index, const char *key);`
- [WsNativeHostV1.set_field](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-4#module-documents)：把栈顶值写入指定table的字符串键并弹出；table不能跨VM引用。（implemented）
  `void (*set_field)(WsNativeCall *call, int index, const char *key);`
- [WsNativeHostV1.get_index](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-4#module-documents)：以整数key取table值压栈。（implemented）
  `void (*get_index)(WsNativeCall *call, int index, int64_t key);`
- [WsNativeHostV1.set_index](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-4#module-documents)：以整数key写入栈顶值并弹出。（implemented）
  `void (*set_index)(WsNativeCall *call, int index, int64_t key);`
- [WsNativeHostV1.length](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-4#module-documents)：查询适用值的长度；不等同ByteBuf容量。（implemented）
  `size_t (*length)(WsNativeCall *call, int index);`
- [WsNativeHostV1.ref](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-4#module-documents)：建立VM-local registry引用并返回编号；直到unref或VM关闭，不能跨实例保存编号。（implemented）
  `int (*ref)(WsNativeCall *call, int index);`
- [WsNativeHostV1.push_ref](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-3#module-documents)：压入该VM有效引用的值，不消费引用。（implemented）
  `void (*push_ref)(WsNativeCall *call, int reference);`
- [WsNativeHostV1.unref](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-4#module-documents)：释放该VM registry引用，不yield，不能在destroy中无call句柄调用。（implemented）
  `void (*unref)(WsNativeCall *call, int reference);`
- [WsNativeHostV1.push_function](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-3#module-documents)：压入由同一SDK约定调用的原生函数闭包；函数代码所属库必须保持加载。（implemented）
  `void (*push_function)(WsNativeCall *call, WsNativeHandler function);`
- [WsNativeHostV1.error](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-3#module-documents)：使用给定文本抛当前受保护任务错误；不会作为普通成功结果返回。（implemented）
  `int (*error)(WsNativeCall *call, const char *message);`
- [WsNativeHostV1.invoke](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-3#module-documents)：用栈顶nargs作为参数调用受控ws API，可yield；必须直接return结果。原参数栈被丢弃，k只收到结果或一个错误值。（implemented）
  `int (*invoke)(WsNativeCall *call, const char *api, const char *method, int nargs,`
- [WsNativeHostV1.invoke_method](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-4#module-documents)：调用本VM拥有对象的受控方法；object_index指向receiver，nargs仅计方法显式参数，可yield，必须直接return。（implemented）
  `int (*invoke_method)(WsNativeCall *call, int object_index, const char *method, int nargs,`
- [WsNativeCall](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-3#module-documents)：SDK类型：WsNativeCall（implemented）
  `typedef struct WsNativeCall WsNativeCall;`
- [WsNativeHostV1](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-4#module-documents)：SDK类型：WsNativeHostV1（implemented）
  `struct WsNativeHostV1 {`
- [WsNativeHandler](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-4#module-documents)：SDK类型：WsNativeHandler（implemented）
  `typedef int (*WsNativeHandler)(const WsNativeHostV1 *host, WsNativeCall *call);`
- [WsNativeContinuation](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-4#module-documents)：SDK类型：WsNativeContinuation（implemented）
  `typedef int (*WsNativeContinuation)(const WsNativeHostV1 *host, WsNativeCall *call,`
- [WsNativeCancel](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-4#module-documents)：SDK类型：WsNativeCancel（implemented）
  `typedef void (*WsNativeCancel)(void *instance, uintptr_t context);`
- [WsNativeInstanceV1](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-5#module-documents)：SDK类型：WsNativeInstanceV1（implemented）
  `typedef struct WsNativeInstanceV1 {`
- [WsNativeFieldV1](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-4#module-documents)：SDK类型：WsNativeFieldV1（implemented）
  `typedef struct WsNativeFieldV1 {`
- [WsNativeRecordV1](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-4#module-documents)：SDK类型：WsNativeRecordV1（implemented）
  `typedef struct WsNativeRecordV1 {`
- [WsNativeMethodV1](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-4#module-documents)：SDK类型：WsNativeMethodV1（implemented）
  `typedef struct WsNativeMethodV1 {`
- [WsNativeModuleV1](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-5#module-documents)：SDK类型：WsNativeModuleV1（implemented）
  `typedef struct WsNativeModuleV1 {`
- [WsNativeEntryV1](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-4#module-documents)：SDK类型：WsNativeEntryV1（implemented）
  `typedef const WsNativeModuleV1 *(*WsNativeEntryV1)(void);`
- [ws_native_module_v1](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-5#module-documents)：动态库唯一公开入口，返回只读descriptor。（implemented）
  `WS_NATIVE_EXPORT const WsNativeModuleV1 *ws_native_module_v1(void);`
- [WsNativeStatus / WsNativeValueKind](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-5#module-documents)：continuation状态与栈值类型枚举。（implemented）
  `enum WsNativeStatus {WS_NATIVE_OK=0,WS_NATIVE_ERROR=1}; enum WsNativeValueKind {WS_NATIVE_NIL,WS_NATIVE_BOOLEAN,WS_NATIVE_INTEGER,WS_NATIVE_NUMBER,WS_NATIVE_STRING,WS_NATIVE_TABLE,WS_NATIVE_BYTEBUF,WS_NATIVE_OBJECT};`

## 完整文档

- [C/WS 具名 module 与 SDK：原生扩展SDK（文档 3）](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-3#module-documents)
- [C/WS 具名 module 与 SDK：原生扩展SDK（文档 4）](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-4#module-documents)
- [C/WS 具名 module 与 SDK：原生扩展SDK（文档 5）](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-5#module-documents)