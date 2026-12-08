# C/WS 具名 module 与 SDK

目录 catalog、module.load、WsNativeModuleV1/host 函数表、可 yield 调用和显式声明导出。

系统：原生module系统；公开名称：动态库、目录module与C扩展SDK。

版本化host函数表的原生module，与WS module共享VM/MQ/监督生命周期；外部库仅显式导出元数据和运行时装载，不在普通编译中加载。

## 实现范围

implemented：46 项；internal：10 项。完整逐项契约见本模块所附功能文档。

功能状态按当前 API 数据保留；implemented 表示该入口已存在，仍需阅读其限制（例如热更新端点可以明确返回不支持），不表示全部架构目标已落地。

## 功能目录

- [module.load](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-6#module-documents) — 按目录按需加载C或WS框架module，并等待初始化完成。（implemented）
- [module_paths](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-2#module-documents) — 配置目录module的两个显式搜索根。（implemented）
- [native_library](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-2#module-documents) — 在可信运行配置中声明原生module。（implemented）
- [ws native export](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-7#module-documents) — 从实际SDK描述符显式导出类型声明与受控RPC代理。（implemented）
- [框架module显式构建](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-1#module-documents) — 显式编译C counter、构建WS counter并核对示例契约。（implemented）
- [WsNativeHostV1.instance](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-3#module-documents) — 返回当前实例create提供的借用指针；不转移所有权，不能借此访问其他VM。（implemented）
- [WsNativeHostV1.identity](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-3#module-documents) — 返回当前精确实例的借用身份；只活到实例销毁，不把名字当作incarnation。（implemented）
- [WsNativeHostV1.top](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-3#module-documents) — 返回当前调用栈可见值数量。（implemented）
- [WsNativeHostV1.set_top](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-3#module-documents) — 仅截断当前可见栈，不允许增长。（implemented）
- [WsNativeHostV1.kind](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-3#module-documents) — 查询枚举类型；ByteBuf单独区分，其他原生对象为OBJECT，不赋予跨MQ传递能力。（implemented）
- [WsNativeHostV1.get_integer](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-3#module-documents) — 读取严格int64整数；类型/范围错误抛当前Task错误。（implemented）
- [WsNativeHostV1.get_number](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-3#module-documents) — 读取有限number；遵循schema number规则。（implemented）
- [WsNativeHostV1.get_boolean](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-3#module-documents) — 读取boolean，返回0/非0；不是Lua任意值truthiness转换。（implemented）
- [WsNativeHostV1.get_string](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-3#module-documents) — 返回带显式长度的借用二进制字符串，可含NUL；必须在yield/retaining前复制，不能保存借用指针。（implemented）
- [WsNativeHostV1.push_nil](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-3#module-documents) — 压入nil。（implemented）
- [WsNativeHostV1.push_integer](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-3#module-documents) — 压入int64整数。（implemented）
- [WsNativeHostV1.push_number](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-3#module-documents) — 压入有限number。（implemented）
- [WsNativeHostV1.push_boolean](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-3#module-documents) — 把0/非0压为boolean。（implemented）
- [WsNativeHostV1.push_string](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-3#module-documents) — 按length复制字节为本VM字符串；输入只在同步调用期间借用，可含NUL。（implemented）
- [WsNativeHostV1.push_value](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-3#module-documents) — 复制当前栈值引用；仍在本VM，不是跨VM拷贝。（implemented）
- [WsNativeHostV1.new_table](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-4#module-documents) — 压入本VM普通空table。（implemented）
- [WsNativeHostV1.get_field](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-4#module-documents) — 把指定table的字符串键值压栈，索引按调用开始时解释。（implemented）
- [WsNativeHostV1.set_field](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-4#module-documents) — 把栈顶值写入指定table的字符串键并弹出；table不能跨VM引用。（implemented）
- [WsNativeHostV1.get_index](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-4#module-documents) — 以整数key取table值压栈。（implemented）
- [WsNativeHostV1.set_index](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-4#module-documents) — 以整数key写入栈顶值并弹出。（implemented）
- [WsNativeHostV1.length](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-4#module-documents) — 查询适用值的长度；不等同ByteBuf容量。（implemented）
- [WsNativeHostV1.ref](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-4#module-documents) — 建立VM-local registry引用并返回编号；直到unref或VM关闭，不能跨实例保存编号。（implemented）
- [WsNativeHostV1.push_ref](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-3#module-documents) — 压入该VM有效引用的值，不消费引用。（implemented）
- [WsNativeHostV1.unref](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-4#module-documents) — 释放该VM registry引用，不yield，不能在destroy中无call句柄调用。（implemented）
- [WsNativeHostV1.push_function](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-3#module-documents) — 压入由同一SDK约定调用的原生函数闭包；函数代码所属库必须保持加载。（implemented）
- [WsNativeHostV1.error](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-3#module-documents) — 使用给定文本抛当前受保护任务错误；不会作为普通成功结果返回。（implemented）
- [WsNativeHostV1.invoke](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-3#module-documents) — 用栈顶nargs作为参数调用受控ws API，可yield；必须直接return结果。原参数栈被丢弃，k只收到结果或一个错误值。（implemented）
- [WsNativeHostV1.invoke_method](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-4#module-documents) — 调用本VM拥有对象的受控方法；object_index指向receiver，nargs仅计方法显式参数，可yield，必须直接return。（implemented）
- [WsNativeCall](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-3#module-documents) — SDK类型：WsNativeCall（implemented）
- [WsNativeHostV1](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-4#module-documents) — SDK类型：WsNativeHostV1（implemented）
- [WsNativeHandler](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-4#module-documents) — SDK类型：WsNativeHandler（implemented）
- [WsNativeContinuation](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-4#module-documents) — SDK类型：WsNativeContinuation（implemented）
- [WsNativeCancel](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-4#module-documents) — SDK类型：WsNativeCancel（implemented）
- [WsNativeInstanceV1](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-5#module-documents) — SDK类型：WsNativeInstanceV1（implemented）
- [WsNativeFieldV1](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-4#module-documents) — SDK类型：WsNativeFieldV1（implemented）
- [WsNativeRecordV1](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-4#module-documents) — SDK类型：WsNativeRecordV1（implemented）
- [WsNativeMethodV1](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-4#module-documents) — SDK类型：WsNativeMethodV1（implemented）
- [WsNativeModuleV1](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-5#module-documents) — SDK类型：WsNativeModuleV1（implemented）
- [WsNativeEntryV1](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-4#module-documents) — SDK类型：WsNativeEntryV1（implemented）
- [ws_native_module_v1](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-5#module-documents) — 动态库唯一公开入口，返回只读descriptor。（implemented）
- [ws_native_library_open](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-8#module-documents) — 显式dlopen并验证/复制descriptor，返回一个拥有型library引用；失败NULL。普通check/build不得调用。（internal）
- [ws_native_library_release](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-8#module-documents) — 释放library拥有引用，必须晚于所有plugin实例/VM/回调/终结器。（internal）
- [ws_native_library_path](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-8#module-documents) — 返回规范库路径借用文本。（internal）
- [ws_native_library_descriptor](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-8#module-documents) — 返回宿主保存的不可变descriptor快照，借用到library release。（internal）
- [ws_native_method_find](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-8#module-documents) — 查找方法，返回descriptor内借用指针，缺失NULL。（internal）
- [ws_native_validate_values](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-8#module-documents) — 严格验证实际参数/结果；1接受/0拒绝，保留正常返回时Lua栈。深度48/节点100000，拒循环、未知record字段、稀疏数组、非有限数及不支持userdata。栈增长仍可能raise，需保护。（internal）
- [ws_native_contract_id](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-8#module-documents) — 返回非加密fnv1a64契约标识借用文本；包含name/version/规范schema，不含description。（internal）
- [ws_native_push_schema](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-8#module-documents) — 压入一个schema元数据table，返回1；不执行create/init/handler，但可能Lua分配raise。（internal）
- [WsNativeLibrary](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-8#module-documents) — 已验证原生库的拥有型句柄。（internal）
- [ws_native_main](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-8#module-documents) — 显式原生元数据导出的CLI调度入口。（internal）
- [WsNativeStatus / WsNativeValueKind](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-5#module-documents) — continuation状态与栈值类型枚举。（implemented）

## 组件与功能导航

- [具名 module 装载与构建](http://127.0.0.1:8770/p/ws/?node=topic-native_modules-load#module-design)：具名 module 装载与构建，包含 5 项已记录接口/功能；实现状态与限制见完整契约。
- [原生 module SDK](http://127.0.0.1:8770/p/ws/?node=topic-native_modules-sdk#module-design)：原生 module SDK，包含 41 项已记录接口/功能；实现状态与限制见完整契约。
- [原生 module 宿主接口](http://127.0.0.1:8770/p/ws/?node=topic-native_modules-internal#module-design)：原生 module 宿主接口，包含 10 项已记录接口/功能；实现状态与限制见完整契约。