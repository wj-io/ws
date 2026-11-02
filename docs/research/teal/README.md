# Teal 定向兼容与安全性实验

本目录保留fork前的历史上游对比实验；当前WS编译器已迁至`src/compiler/core`独立维护，删除`vendor/teal`不影响当前构建或测试。下面实验若重现，必须显式提供外部上游检出目录，不作为WS工具链回退。

评估日期：2026-11-02。对应结论见 [Teal 与 ws 可行性评估](../../design/teal_ws_feasibility.md)。这些脚本只做研究，不是已发布的 ws 编译功能，不加入 `make test` 或生产加载路径。

固定上游：

| 版本 | 提交 | 生成目标 |
| --- | --- | --- |
| v0.24.8 | `2b6b3c2e53249f3b910e07fc9e7cc03f6b14f3ea` | `5.4`，`gen_compat=off` |
| main，0.25.0-alpha+dev | `28b9e8148adf3aaec029c753c96034adcfd86c6b` | `5.5`，`gen_compat=off` |

两个版本均由 ws 的内部 Lua 5.5.1 解释器执行编译器；生成代码再交同一 Lua 5.5.1 解析。服务实验实际调用 `build/bin/ws`，不是系统 Lua。稳定版选择5.4目标不代表获得完整5.5兼容承诺；实验特意保留了其循环变量赋值的产物不兼容案例。

## 重现

在仓库根目录执行；上游代码下载在临时目录，不修改 vendor，不安装 LuaRocks 或系统包：

```sh
make build/tools/lua build/bin/ws
git clone https://github.com/teal-language/tl.git /tmp/ws-teal-stable
git -C /tmp/ws-teal-stable checkout --detach 2b6b3c2e53249f3b910e07fc9e7cc03f6b14f3ea
git clone https://github.com/teal-language/tl.git /tmp/ws-teal-development
git -C /tmp/ws-teal-development checkout --detach 28b9e8148adf3aaec029c753c96034adcfd86c6b
python3 docs/research/teal/run.py \
  --stable /tmp/ws-teal-stable \
  --development /tmp/ws-teal-development \
  --output /tmp/ws-teal-results.json
```

脚本检查实际HEAD必须与表中的提交一致，避免无意间用变化后的main代替评估基线。可用 `--lua`、`--ws` 指定其他构建；实际 ws 版本字段记录在结果中。

## 结果含义

- 每个版本19个语言案例：普通类型/字段/引用错误、空值、动态require、类型断言、泛型、名义ID、`<total>`、数字循环、`<close>`、命名可变参数、多返回值和协程。
- 每个版本3个真实ws案例：强类型声明下跨module RPC；标准Teal接受但ws拒绝的私有跨module导入；标准库声明接受但ws未提供的`io`。
- `generated_despite_type_errors=true` 记录 `tl.gen` 在发现类型错误后仍生成代码，不能据此视为检查通过。框架案例只有语法和类型错误均为0才写出产物并运行。
- `run_success=false` 或服务非零退出可能正是要验证的边界。研究脚本成功退出表示完成记录，不表示所有被测程序正确或兼容。
- 服务案例中的 `.d.tl` 是仅供实验的最小声明，特别把 `module.call` 缩减为本例整数RPC签名；不是完整ws SDK，也不是通用RPC类型检查已实现。

已记录数据：[results.json](results.json)，源代码：[probe.lua](probe.lua)、[run.py](run.py)。临时构建目录结束后自动移除，未修改ws运行时或默认应用目录。

这不是Teal上游完整测试、自举一致性验证、性能基准或生产可靠性认证。未测试完整Lua语义集合、LLM任务成功率、全量第三方库、LSP或真实Teal断点映射；这些是采纳前需要继续验收的项目。
