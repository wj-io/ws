# WS language SDK

生成的 `.wd` 和 `index.json` 不纳入 Git；此 README 继续跟踪。新 checkout 运行 `make` 或 `make language-sdk`，声明与索引由 API 数据、类型映射及类库 catalog 重建。

`ws/*.wd` 是编译器专用声明，wd 表示 WS declaration，不是业务代码，不生成 Lua，也不加入业务源码路径。`ws.types` 仅供 `local type T = require("ws.types")` 使用，运行时没有同名模块。旧 `.d.ws` 后缀不再接受，应改名为 `.wd`。

`.wd` 可以描述 SDK、受支持的原生实现和项目类型，本身不是 C FFI 实现。原生 module 使用版本化`WsNativeModuleV1`与host函数表：可信配置`native_library`或`module.load("c.counter")`在运行时装载共享库，跨module仍通过MQ。显式`ws native export`从实际descriptor生成`interface.wd`、`client.ws`和schema；typed client先握手校验契约，再调用目标。普通`ws check/build`不会加载动态库。单独写一个`.wd`仍不能调用任意C ABI；普通`require`只能访问已经登记并提供实现的类库，不能任意装载外部动态库，也不提供动态卸载。内部`ws_loader_set_native`仍是宿主resolver接点，项目声明不能代替缺失的`.ws`值实现。完整用法见[原生module示例](../../examples/native_module/README.md)。

数据来自 `docs/api/data/*.json` 与 `tools/lua_api_types.json`。生成器复用现有导出、字段和文档签名覆盖检查，显式翻译支持的类型语法；无法识别的类型直接失败。有限字符串值在 `tools/build_ws_language_sdk.py` 中经过实现核对后映射为 enum。`index.json` 提供相同声明的模块、API、作用域、文件位置和说明，供离线文档及编辑器使用。

SDK 的 WS 发布版本读取根目录 [`VERSION`](../../VERSION)，与运行时、编译器、HTML 手册和 VSIX 保持一致。升级流程见 [版本号维护说明](../../docs/versioning.md)；索引中的 provider/ABI 等版本另行表示原生能力的兼容身份。

静态类库由 [`lualib/**/library.json`](../../lualib/README.md) 显式登记。C 的标准 `luaopen_*` 绑定静态链接进 `ws`，WS/Lua 包装实现随构建嵌入；业务通过登记名称直接 `require`，调用在本 VM 中执行。SDK 生成器把这些类库的 `.wd` 原样合并，例如 `codec.json` 对应 `codec/json.wd`，不向 SDK 或 VSIX 复制 C 源码、静态归档或脚本实现。

索引的类库条目标明 `origin: "lualib"`、`library_id`、实现 `kind` 和允许的 `profiles`；`catalog_digest` 与构建使用的类库目录快照相同。成员索引仅保守提取直接返回的 record/interface 的顶层字段，提供原始声明行号；复杂别名或推断导出由编译器处理，不能把索引当作完整语法树。删除类库后重新生成会清理之前索引拥有且内容未改动的声明；未知声明、被手工修改的旧声明会报错并保留。打包时要求当前 SDK 与同一目录信息一致，避免发布过期声明。

更新和验证：

```sh
BUILD_DIR=$(make -s print-build-dir)
python3 tools/build_ws_language_sdk.py
python3 tools/build_ws_language_sdk.py --check
"$BUILD_DIR/tools/lua" tests/test_ws_language_sdk.lua src/compiler/core
```

SDK 保留几个重要边界：

- 直接`module.call/call_timeout`返回`any...`，不会推断任意远端命令。显式导出的原生client提供契约类型和实际返回值检查；普通`as`仍只是类型断言，不执行验证。
- `WsCodecValue`允许纯数据及ByteBuf，后者经MQ sidecar传只读原生快照；`WsPlainDataValue`用于仍禁止userdata的启动配置等纯数据边界。table内嵌函数、环、非有限数字、深度及大小继续由运行时检查。将已有默认值对象传给`conf.load`时可声明为`local defaults: table = {...}`；当前WS核心对推断record与通用map赋值仍有限制。
- `module.load`的args运行时要求plain table；SDK为了接纳常用record字面量，保守表示为string-key table。混合键等动态形状仍须按运行时约束处理，类型声明不替代args codec验证。
- 共享句柄、写句柄、快照和视图是 `is userdata` 的原生类型。`WsSharedView` 保守建模为不透明类型，使用 `handle:get` / `snapshot:get` 读取路径；没有声明任意索引或迭代，以免把原生只读视图变为静态可写 map。运行时仍支持 Lua API 文档所述操作。
- `ConfigFile` 是框架拥有的 Lua 对象，其声明只公开方法；测试对象只在测试编译模式可导入。
- WS核心保留继承的宽松nil赋值规则，不保证record字段实际存在。显式`F | nil`需要`if value is F then`等可靠缩窄；SDK不是严格非空验证器。业务`.ws`未初始化基础变量具有WS默认值，纯`.wd`声明不注入初始化。
- 测试回调和child回调允许任意被忽略的返回值。WS函数有返回值时仍应显式标注返回类型，例如`function(): integer return 2 + 3 end`。
- 可选参数来自 API 文档的 `required` 字段，不能通过类型含 nil 自动推断。动态变参的成对字段、互斥配置、范围、资源生命周期、yield 前提及跨 VM 权限仍以运行时检查为准。

编译器由WS自维护，fork来源及MIT许可保存在`src/compiler/core/ORIGIN.json`与`src/compiler/core/LICENSE`；构建不依赖已移除的Teal vendor或外部tl。这些声明由WS自身API数据生成。
