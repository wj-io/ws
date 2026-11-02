# ws 语言编译与多 module RPC

在仓库根目录执行：

```sh
make
build/bin/ws check --project examples/ws_language/modules
python3 tools/build_examples.py --only ws_language
build/bin/ws examples/ws_language/runtime.ws
```

运行成功输出 `WS_LANGUAGE_RPC_OK`，其中两个工作实例分别为 `worker#1`、`worker#17`，定向 RPC 返回 `worker#17` 和结果 `42`。

`modules/` 是 `.ws` 源码项目，目录下的 `package.wd` 声明公共代码及私有 module 归属。`util.ws` 演示泛型、多返回值和 Lua 5.5 `<close>`；`client` 与两个独立 VM 中的 `worker` 通过 `ws.module.call` 通信，模块内直接调用函数。编译器自动提供与当前框架 API 同源的 SDK 类型声明。

构建生成 Lua、`.ws-build.json` 清单和行位置提示，保存在 `build/examples/ws_language/.ws-generations/<build_id>/`；`current` 在成功构建后切换到新一代。不要编辑生成文件。失败不会发布新一代或切换 `current`。`--json` 可让检查/构建输出编辑器使用的结构化诊断。

业务 `.ws` 中整条没有初始化表达式的基础类型变量默认为 `integer=0`、`number=0.0`、`boolean=false`、`string=""`，复杂类型保持 nil；可解析的基础类型别名同样适用。显式 nil、参数、返回值、record 缺失字段和泛型数组索引仍保留 Teal 的 nil 兼容行为。原有 RPC 的消息内容和返回值仍属于动态边界；示例用 `assert(value is 类型)` 做真实的运行时检查，再使用收窄后的类型，不等于远端协议已被编译证明。完整受管理 VM 热更新尚未实现，产物分代和原子切换只描述编译发布目录。
