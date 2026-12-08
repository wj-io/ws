# 框架内部 C 接口

运行入口、loader、共享数据、日志、配置和消息 codec 的宿主接口；内部范围明确标识。

系统：原生扩展系统；公开名称：C 内部接口。

框架内部C接口及独立wsio核心接口。标记internal的接口尚未承诺稳定宿主ABI；clib/wsio公开接口使用版本化WsIoApiV1。Lua state只能由owner线程访问，所有权/保护边界见各条目。

## 实现范围

implemented：3 项；internal：48 项。完整逐项契约见本模块所附功能文档。

功能状态按当前 API 数据保留；implemented 表示该入口已存在，仍需阅读其限制（例如热更新端点可以明确返回不支持），不表示全部架构目标已落地。

## 功能目录

- [ws_runtime_run](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-2#module-documents) — 阻塞运行一个配置驱动的单 worker 框架。（internal）
- [ws_runtime_print_version](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-2#module-documents) — 向 stdout 输出运行时与 Lua 构建标识。（internal）
- [WsSharedRegistry](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-3#module-documents) — 不透明的进程原生共享数据容器。（internal）
- [WsSharedGuardFn](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-3#module-documents) — 宿主提供的共享数据访问阶段检查回调。（internal）
- [WsSharedStats](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-3#module-documents) — 共享数据集的原生统计值结构。（internal）
- [ws_shared_create](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-1#module-documents) — 创建空共享数据 Registry 并初始化 mutex。（internal）
- [ws_shared_destroy](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-1#module-documents) — 释放 Registry、当前版本、数据集名称和同步资源。（internal）
- [ws_shared_define](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-6#module-documents) — 登记单发布者数据集及原生容量上限。（internal）
- [ws_shared_attach](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-5#module-documents) — 为实际实例的新运行世代激活其登记数据集发布权。（internal）
- [ws_shared_revoke](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-5#module-documents) — 撤销精确实例当前世代的写资格并保留数据。（internal）
- [ws_shared_push_api](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-4#module-documents) — 向当前 Lua 栈压入 ws.shared API table。（internal）
- [ws_shared_set_guard](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-4#module-documents) — 为独立 Lua state 安装访问阶段检查器。（internal）
- [ws_shared_stats](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-10#module-documents) — 以 C 值结构查询一次数据集统计。（internal）
- [WsLoader](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-8#module-documents) — 拥有一份不可变源码与目录声明捕获的不透明对象。（internal）
- [WsNativeRequire](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-8#module-documents) — 受控 require 的宿主原生库解析回调。（internal）
- [ws_loader_create](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-7#module-documents) — 扫描并固定整个源码根及有效 package.wd 声明。（internal）
- [ws_loader_destroy](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-11#module-documents) — 释放全部捕获源码、声明及来源标记。（internal）
- [ws_loader_set_native](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-9#module-documents) — 登记受控 require 的原生库解析器。（internal）
- [ws_loader_install](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-9#module-documents) — 建立 VM 私有捕获缓存，接入原生 Lua require 或安装工具用受控 require。（internal）
- [ws_loader_load_entry](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-15#module-documents) — 从已捕获集合加载当前 module 的私有入口。（internal）
- [ws_loader_error](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-14#module-documents) — 读取 loader 最近一次入口装载诊断。（internal）
- [ws_loader_root](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-14#module-documents) — 读取捕获根的规范真实路径。（internal）
- [ws_loader_source_count](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-14#module-documents) — 读取捕获文件条目数。（internal）
- [ws_loader_source_bytes](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-14#module-documents) — 读取捕获源码/声明字节总数。（internal）
- [WsPayload](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-12#module-documents) — 跨VM纯数据字节与进程内ByteBuf sidecar的拥有型payload。（internal）
- [ws_payload_encode](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-13#module-documents) — 把 Lua 栈中的参数序列编码成原生纯数据缓冲。（internal）
- [ws_payload_decode](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-13#module-documents) — 在目标 VM 栈上重建编码参数序列。（internal）
- [ws_payload_clear](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-17#module-documents) — 释放data、sidecar数组和每个pin，并把WsPayload清零。（internal）
- [WsLogger](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-18#module-documents) — 进程内共用的日志配置与输出对象。（internal）
- [WsLogContext](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-18#module-documents) — 宿主为本次写入提供的 module 与源码上下文。（internal）
- [WsLogGuard](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-21#module-documents) — 检查当前阶段是否允许日志 API。（internal）
- [WsLogContextFn](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-21#module-documents) — 延后收集当前日志调用的可信上下文。（internal）
- [ws_log_create](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-16#module-documents) — 创建默认配置的进程日志对象。（internal）
- [ws_log_destroy](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-16#module-documents) — 释放日志配置并关闭拥有的文件输出。（internal）
- [ws_log_push_api](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-16#module-documents) — 向当前 Lua 栈压入绑定到宿主的 ws.log API table。（internal）
- [ws_loader_source_path](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-19#module-documents) — 把当前捕获源码的内部 chunk 标记映射为相对文件名。（internal）
- [WsConfGuard](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-20#module-documents) — 检查当前 VM 阶段是否允许配置操作。（internal）
- [ws_conf_push_api](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-20#module-documents) — 建立带当前 VM 身份的受信任 ws.conf 库。（internal）
- [ws_conf_parse_yaml](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-20#module-documents) — 私有 YAML 解析桥：从 Lua 字符串构造保留顺序的语法树。（internal）
- [ws_loader_source_owner](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-19#module-documents) — 查询捕获源码的私有owner，用于测试计划校验。（internal）
- [ws_loader_fingerprint](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-19#module-documents) — 计算当前不可变源码捕获的确定性指纹。（internal）
- [ws_loader_mock_import](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-19#module-documents) — 鉴权后登记当前VM的canonical import替身。（internal）
- [ws_loader_create_tool](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-22#module-documents) — 创建只供显式生成工具使用的不可变源码捕获。（internal）
- [ws_loader_project_package](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-22#module-documents) — 查询源码项目中某WS文件的最近目录声明。（internal）
- [ws_loader_create_script](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-22#module-documents) — 创建独立WS脚本执行的不可变源码捕获。（internal）
- [ws_payload_encode_ex](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-23#module-documents) — 显式选择进程内ByteBuf扩展编码。（internal）
- [ws_payload_clone](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-23#module-documents) — 复制wire并retain不可变ByteBuf sidecar。（internal）
- [ws_payload_charge](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-23#module-documents) — 计算MQ/max_payload的逻辑计费。（internal）
- [ws_buf_owner](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-24#module-documents) — 获取ByteBuf的借用owner身份；不增加引用、不分配、不调用Lua。（implemented）
- [ws_buf_owner_pool](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-24#module-documents) — 获取owner的借用池身份，用于宿主池统计和共享池校验；不增加引用、不分配。（implemented）
- [ws_buf_pin_copy](http://127.0.0.1:8770/p/ws/?node=native&document=contracts-native-24#module-documents) — 复制immutable pin的指定范围到调用者缓冲区，不推进来源reader或发送游标；仅成功后累计copied_bytes。不分配、无Lua或所有权转移。（implemented）