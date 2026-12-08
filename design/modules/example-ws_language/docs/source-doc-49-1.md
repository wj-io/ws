> 来源 `examples/ws_language/README.md`；SHA-256 `354b04e4a2e73338633862d29824abed17ea96ec3223064444f914710431afda`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。

# ws 语言编译与多 module RPC

在仓库根目录执行：

```sh
WS=$(make -s print-ws-path)
make
"$WS" check --project examples/ws_language/modules
python3 tools/build_examples.py --only ws_language
"$WS" examples/ws_language/runtime.ws
```

运行成功输出 `WS_LANGUAGE_RPC_OK`，其中两个工作实例分别为 `worker#1`、`worker#17`，定向 RPC 返回 `worker#17` 和结果 `42`。

`modules/` 是 `.ws` 源码项目，目录下的 `package.wd` 声明公共代码及私有 module 归属。`util.ws` 演示泛型、多返回值和 Lua 5.5 `<close>`；`client` 与两个独立 VM 中的 `worker` 通过 `ws.module.call` 通信，模块内直接调用函数。编译器自动提供与当前框架 API 同源的 SDK 类型声明。

`modules/navigation.ws` 与 `modules/client/navigation_demo.ws` 是独立的导航和文档注释示例，不加入当前运行配置，不改变 `WS_LANGUAGE_RPC_OK` 的输出。在仓库工作区将 `wsLanguage.projectRoot` 设置为 `examples/ws_language/modules`，打开 `client/navigation_demo.ws`，可在 `navigation.make_user`、`navigation.greet` 上使用 F12 或“查看定义”，在 `finish` 上查看局部函数定义；悬停查看 `---` 文档，输入函数调用时查看参数提示。文件符号可通过“转到文件中的符号”或 Outline 查看，工作区符号通过“转到工作区中的符号”查找。

```sh
WS=$(make -s print-ws-path)
"$WS" check --project examples/ws_language/modules client/navigation_demo.ws
```

文档注释采用 EmmyLua 的 `---@param name type @说明`、`---@return type @说明`、`---@class` 和 `---@field` 形式；WS 函数与 record 仍声明真实类型。注释只补充编辑器信息，不改变编译结果、可见性或 module 权限。完整规则见[WS 语言手册](../../docs/language/index.html)和[插件使用说明](../../extensions/ws-language/README.md)。

构建生成 Lua、`.ws-build.json` 清单和行位置提示，保存在 `build/examples/ws_language/.ws-generations/<build_id>/`；`current` 在成功构建后切换到新一代。不要编辑生成文件。失败不会发布新一代或切换 `current`。`--json` 可让检查/构建输出编辑器使用的结构化诊断。

业务 `.ws` 中整条没有初始化表达式的基础类型变量默认为 `integer=0`、`number=0.0`、`boolean=false`、`string=""`，复杂类型保持 nil；可解析的基础类型别名同样适用。显式 nil、参数、返回值、record 缺失字段和泛型数组索引仍保留 Teal 的 nil 兼容行为。原有 RPC 的消息内容和返回值仍属于动态边界；示例用 `assert(value is 类型)` 做真实的运行时检查，再使用收窄后的类型，不等于远端协议已被编译证明。完整受管理 VM 热更新尚未实现，产物分代和原子切换只描述编译发布目录。
