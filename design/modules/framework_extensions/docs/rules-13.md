来源为项目协作约定快照；与当前 API/源码有时间差时，以实现功能节点的明确现状说明为准。尤其 Web 限时采集/函数指标现已实现。

## 独立 C 能力库与 ABI

- `clib/wsio`维护ByteBuf/net/reactor纯C核心，不得依赖Lua头文件、Runtime私有结构或宿主调度器。`src/buffer`与`src/net/runtime_adapter.inc`只保留VM/Task/MQ适配；ws必须通过`src/extension`版本化函数表加载，不能把核心对象或静态archive链接回ws。
- 可信能力目录为`clib/*/extension.json`，使用公开`ws_extension_entry_v1`描述符；与`modules/c`具名module及`lualib`类库分开。当前只有`wsio-v1`宿主适配器注册WS接口；任意新metadata/.wd不得授权尚不存在的API工厂。`check/build`以及编辑器不得dlopen或执行扩展。
- 同进程保持唯一同名provider实现，pool/owner/view/pin/op不得跨provider释放。每个Runtime有自己的共享池。接受的动态库驻留至进程退出，不支持热卸载；原生更新需重启。修改公开结构布局或已有表项ABI须升级major，新增末尾表项使用struct_size检查，完整维护layout校验与函数指针验证。
- 新增/修改能力库同步可信catalog、公开头文件、API数据、SDK/VSIX身份和发布哈希；运行`make framework-extensions test-framework-extensions`与独立核心测试。`build/<platform>/extensions/native/`为发布包；运行部署保留`bin/ws`与`lib/libwsio.*`相对布局。API覆盖与指纹必须包含clib公开头文件和api.def。

