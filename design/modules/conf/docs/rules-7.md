来源为项目协作约定快照；与当前 API/源码有时间差时，以实现功能节点的明确现状说明为准。尤其 Web 限时采集/函数指标现已实现。

## 全局配置分段

- 启动必须先接受 `conf_files` / `--conf` 到Runtime全局缓存，随后日志组件通过 `conf.load_section("log", {})` 读取自己的配置，再初始化其它运行时内容与module。runtime不再支持 `logging`，移除 `--log-config/--log-watch-ms` 及独立日志文件监听；段缺失用默认，非法段启动失败。日志只在启动或管理显式reload时读取缓存，不自动跟随磁盘或缓存提交；管理 `config_status` 公开最近成功应用的段版本，不再提供 `file_status`。

- Runtime业务`conf.load/open`和已提交`File:reload`必须将文件全部分段接受到Runtime全局缓存；`conf.parse`及NULL registry内部standalone/日志工厂保留纯解析/旧分段语义。INI未绑定段、有显式CONF的YAML未绑定mapping不混入原obj；YAML无CONF仍是原根映射，同时每个顶层mapping可按段读取。缓存保留schema-neutral INI原值和YAML标签/引号/null，变量在接受时冻结；ENV只用于展开，不是可读取段。
- `conf.load_section(name,obj)`不读FS、不走MQ、不yield，用调用时obj默认值原地overlay，普通缺段/转换/配置预算失败保持obj；成功返回`true,nil,global_snapshot_version`，缺段/ENV返回`false,CONF_SECTION_NOT_FOUND`。只复制有限defaults/result到当前VM普通table，不建立live绑定，不共享业务Lua对象指针。所有module均可读取包括token的已接受段，这是用户明确选择的ambient配置写作用域，不声称秘密隔离。
- 同名段按文件最近成功整段提交优先，不逐字段跨文件拼接；同源整代替换，删除段回退其它来源最近保留段。close/GC/发布module停止或重启保留cache，Runtime销毁才释放。旧handle即使文件字节未变也先核对source世代，过期`CONF_SOURCE_STALE`；no-op reload不发布/提升优先级，force成功才重提。普通解析、校验、CAS及提交前准备失败必须共同保留File/obj/cache/shared旧值，不能在可失败缓存步骤前先发布shared。
- Registry与每来源稳定control状态持有原数据：128来源、每来源1024段；单control VM+native索引64MiB、已发布+候选总256MiB，defaults/result wire16MiB且codec100000节点/48层，独立control操作20000000指令/1000ms；普通配置4MiB输入、100000节点/32层预算仍适用。来源allocator上下文必须覆盖control VM关闭；Runtime registry必须比所有绑定业务VM长寿。
- 启动根`conf_files`和可重复CLI`--conf FILE`各最多128项，在任何module前按根列表后CLI列表顺序同步预载open/close，相对CONFIG实际目录，无CONFIG时cwd；失败终止启动，不自动watch。已全局接受的业务File可直接watch，NULLregistry兼容工厂仍要求shared writer。Telnet参数严格为默认 < load args < 全局`[telnet_debug]`，缺段沿前两层，非法值启动失败；只在init读取，监听/token不自动切，restart按最新cache和原args重新合并。文档/API/type映射与现有help均须保留并同步。

- 配置原子提交/回滚仅在有界可信内部提交区间暂停GC和Lua hooks；读取、解析、转换、用户validate及候选准备仍按原预算执行。退出必须恢复原GC状态及精确hook倒计数，不能因反复提交重置预算。外部admin/script预算hook可能在整笔事务完成、hooks恢复后才报错，外层脚本报错或pcall失败不能证明没有配置副作用，不得将该情形文档化为无条件回滚。

