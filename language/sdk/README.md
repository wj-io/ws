# WS language SDK

`ws/*.wd` 是编译器专用声明，wd 表示 WS declaration，不是业务代码，不生成 Lua，也不加入业务源码路径。`ws.types` 仅供 `local type T = require("ws.types")` 使用，运行时没有同名模块。旧 `.d.ws` 后缀不再接受，应改名为 `.wd`。

`.wd` 可以描述 SDK、受支持的原生绑定和项目类型，本身不是 C FFI 实现。C 库还需要已注册的 binding、匹配的目标 ABI 和受控加载支持；单独写一个 `.wd` 不能执行任意 `.so`。当前 CLI/业务 SDK 没有通用外部库加载或配置机制；内部 C 扩展有 `ws_loader_set_native` 接点，仍须宿主实现 native resolver，声明不会自动注册或加载。项目声明也不能代替缺失的 `.ws` 值实现。

数据来自 `docs/api/data/*.json` 与 `tools/lua_api_types.json`。生成器复用现有导出、字段和文档签名覆盖检查，显式翻译支持的类型语法；无法识别的类型直接失败。有限字符串值在 `tools/build_ws_language_sdk.py` 中经过实现核对后映射为 enum。`index.json` 提供相同声明的模块、API、作用域、文件位置和说明，供离线文档及编辑器使用。

更新和验证：

```sh
python3 tools/build_ws_language_sdk.py
python3 tools/build_ws_language_sdk.py --check
build/tools/lua tests/test_ws_language_sdk.lua vendor/teal/0.25.0-alpha-ws-base
```

SDK 保留几个重要边界：

- `module.call/call_timeout` 返回 `any...`，远端协议、命令与结果仍为动态约定。`as` 是类型断言，不执行返回值验证。
- `WsCodecValue` 只检查顶层类别；table 内嵌函数、环、非有限数字、深度及大小仍由运行时 codec 检查。将已有默认值对象传给 `conf.load` 时可以声明为 `local defaults: table = {...}`；Teal 对推断出的 record 与通用 map 的赋值有限制。
- 共享句柄、写句柄、快照和视图是 `is userdata` 的原生类型。`WsSharedView` 保守建模为不透明类型，使用 `handle:get` / `snapshot:get` 读取路径；没有声明任意索引或迭代，以免把原生只读视图变为静态可写 map。运行时仍支持 Lua API 文档所述操作。
- `ConfigFile` 是框架拥有的 Lua 对象，其声明只公开方法；测试对象只在测试编译模式可导入。
- Teal 默认允许 nil，并不保证 record 字段实际存在。显式 `F | nil` 在当前基线需要 `if value is F then` 缩窄；普通真值判断不会完成同样缩窄。SDK 不是严格空值或运行时 schema 验证器。
- 测试回调和 child 回调允许任意被忽略的返回值。Teal 函数有返回值时仍应显式标注返回类型，例如 `function(): integer return 2 + 3 end`。
- 可选参数来自 API 文档的 `required` 字段，不能通过类型含 nil 自动推断。动态变参的成对字段、互斥配置、范围、资源生命周期、yield 前提及跨 VM 权限仍以运行时检查为准。

Teal 原始源码采用 MIT 许可证，版权及完整许可保存在 `vendor/teal/0.25.0-alpha-ws-base/LICENSE`。这些声明由 WS 自身 API 数据生成。
