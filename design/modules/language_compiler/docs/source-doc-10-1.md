> 来源 `docs/design/ws_compiler_frontend.md`；SHA-256 `f84cfd7dc1fe103578a4b17d99a15eb7016a603d2741254a3a339d089571ddcc`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。

# ws 编译前端内部接口

本文描述 `src/compiler/frontend.lua`、映射感知生成器和纯数据驱动的实现，供编译器原生驱动、编辑器和语言文档维护者对接。它们属于编译器控制 VM 的内部接口，不是业务 VM 可以 `require` 的 `ws.*` API。

## 入口与输入

```lua
package.preload["ws.compiler.generator"] = function()
   return dofile("src/compiler/generator.lua") -- 仅受信仓库内部测试解释器
end
package.preload["ws.compiler.directives"] = function()
   return dofile("src/compiler/directives.lua")
end
local frontend = dofile("src/compiler/frontend.lua")
local result = frontend.compile(input)
```

模块本身不注册加载器；原生驱动将受信前端源码嵌入隔离的编译器 bundle，作为 chunk 加载并取得返回表。模块导出 `compile`、由根目录 `VERSION` 确定的产品 `version`、`profile="ws-0.1"`、`target="5.5"`。产品版本与 `ws --version` 一致，profile 和自维护 `core_version` 分别保留检查模式及核心兼容身份，见 [版本号维护说明](../versioning.md)。

`compile` 同步完成检查和生成，不 yield，不执行业务代码，不读写文件，不改变 `package.path`，不使用历史上游磁盘模块搜索器。原生驱动先捕获源文件快照，再传入如下普通 Lua 表：

| 字段 | 类型 | 必填/默认值 | 含义与限制 |
| --- | --- | --- | --- |
| `files` | `{[string]: string}` | 必填 | 项目相对路径到完整源码字节；仅允许 `.ws`、`.wd` 和 `package.wd`。不允许绝对路径、反斜杠、空路径段、`.`、`..`、控制字符和保留的 `@sdk/` 前缀。真实路径、符号链接、重复文件和捕获一致性由驱动检查。 |
| `entries` | `{string}` | 必填，至少一项 | 在 `files` 中存在的 `.ws` 项目入口；按入口闭包检查依赖。构建全项目时驱动应显式列出全部需要部署的可执行源码。 |
| `sdk` | `{[string]: string}` | 必填 | 受信 SDK 模块名到 `.wd` 声明文本，如 `sdk["ws.module"]`；在前端中变成 `@sdk/ws/module.wd`。用户项目不能覆盖此虚拟名字空间。 |
| `mode` | `"production" \| "test"` | `"production"` | 业务生产模式拒绝测试和gen；test仅允许.test.ws调用者引用测试和ws.test，普通源仍禁止。gen以options.profile选择，与test mode互斥；可信配置仍执行运行时禁令。 |
| `options` | `table` | 可选 | 前端选项；当前只处理下列字段。 |
| `options.target` | `string` | `"5.5"` | 当前仅支持 Lua 5.5，其他值失败；强制 `gen_compat="off"` 和实参数量检查。 |
| `options.profile` | `"business" \| "config" \| "gen"` | `"business"` | 业务使用严格检查和目录权限；`config` 仅供可信控制面，编译单份配置快照，保留标准库并使用独立宽松检查环境，不执行导入。见下文。gen为严格工具类型环境，由CLI --gen和ws gen选择。 |
| `options.allow_declaration_entries` | `boolean` | `false` | 检查器/编辑器可以直接以 `.wd` 为入口；构建器应保持 `false`。声明不生成业务 Lua 实现。 |
| `root` | `string` | 单独检查可省略；驱动生成产物时必填 | 捕获项目的规范根目录，不参与前端文件访问。驱动用于绝对诊断路径与源码映射中的原始来源。 |

示例：

```lua
local result = frontend.compile({
   files = {
      ["app/package.wd"] = 'return { module = "app" }',
      ["app/main.ws"] = [[
local log = require("ws.log")
local function init()
   log.info("", "message", "started")
end
return { init = init }
]],
   },
   entries = {"app/main.ws"},
   sdk = captured_sdk,
   mode = "production",
})
assert(result.ok)
-- 驱动解析验证 result.outputs 中的 Lua，并事务写入全新产物目录。
```

## 结果与失败方式

`compile` 返回普通 Lua 表。预期的输入、语法、类型与框架规则失败通过诊断返回，`ok=false`；失败结果的 `outputs` 和 `mappings` 始终为空。原生驱动仍应使用受保护调用处理 OOM、核心内部错误和资源预算终止，不能把内部异常伪装成成功结果。

| 字段 | 类型/内容 | 约定 |
| --- | --- | --- |
| `ok` | `boolean` | 完整入口依赖图没有 `error` 诊断才为 `true`；warning 不阻止生成。 |
| `diagnostics` | 诊断数组 | 每项包含 `file`、`line`、`column`、`severity`、`code`、`message`。行列从 1 开始，列按核心字节列计数；项目路径保持相对形式，SDK 路径用 `@sdk/`。结果按路径、位置、等级、代码、文本排序并去重。 |
| `outputs` | `{[relative_path]: string}` | 前端成功时包含各可达 `.ws` 的生成 Lua和有效 `package.wd` 原文；驱动 finalize 另加入二进制 `.lua.wsmap`。`.wd`、SDK 无生成实现；目录和 `.test` / `.gen` 角色后缀保留。驱动检查冲突并用实际 Lua 5.5 解析 `.lua`，不得将 `.wsmap` 当 Lua 执行。 |
| `dependencies` | 依赖边数组 | 业务项为 `{from, to, name, type_only}`；可信配置的运行时导入另有 `deferred=true`，`to` 使用 `@runtime/名字`，不代表编译期找到实现。不是运行时已完成调用的记录。 |
| `sources` | 源码描述数组 | 每项含 `path`、`declaration`、`sdk`、`owner`（公开源可能无此字段）、`public`。仅描述可达快照源，按路径排序。 |
| `mappings` | 捕获源码与映射数组 | 每项含 `source`、`output`、`kind="ws-source-map-v1"`、原始字节 `source_text`、稠密 `generated_to_source`、字符串行号索引的 `source_to_generated`、`bindings`、AST 来源范围 `ranges` 和源/生成行数。驱动将大字段转为 sidecar，清单只保留文件名、哈希和行数。 |
| `source_map_kind` | `"ws-source-map-v1"` | 基于实际输出树及原始 AST 来源的行级映射；0 表示无法证明映射。它不等于指令 PC 映射、精确列映射、Lua 寄存器槽布局或稳定 FunctionID。 |
| `default_initialization` | `"primitive-zero-v1"` | WS无RHS变量默认初始化规则版本；不是严格非空或运行时schema验证。 |
| `version`、`profile`、`target`、`core_version` | `string` | WS规则层版本、语言profile、生成目标及当前WS核心版本；原始Teal来源、SDK/核心源码/产物哈希由驱动清单分别记录。 |

## 已前移的运行时规则

1. `package.wd` 使用与运行时一致的受限字面量语法：`return { module="name" }` 或 `return { public=true }`；可有行注释、逗号/分号和尾分号，不能执行表达式、使用 Lua 转义名或长注释。所有业务源必须由最近目录声明归属。
2. `require` 必须直接调用，只有一个无转义的字面量模块名；拒绝别名、计算字符串和动态调用。解析同时检查归属目录内路径与根目录路径，多个候选产生歧义错误。只读取捕获快照。
3. 私有代码只可被同一 module 的私有代码导入；公共代码不能反向引用私有代码。类型导入也受此边界限制。
4. 项目有 `.ws` 实现时，值导入检查真实实现的返回类型，不能用同名 `.wd` 掩盖错误。没有 `.ws` 的 `.wd` 只能用 `local type T = require("name")` 导入；这不授予 `T` 的值访问权。Teal 会将被当作值使用的 type import 提升为实际 require，因此前端还核对生成 Lua，拒绝声明专用模块被提升成运行时依赖，并修正真正生成了 require 的依赖边。
5. 受信 SDK 中的 `ws.module`、`ws.log`、`ws.conf`、`ws.shared` 代表已实现的原生能力；`ws.test` 仅允许测试 profile 中的 `.test.ws` 调用者导入。`ws.types` 只有类型声明，不能值导入。
6. 在任何解析器调用前，先词法扫描全部候选源码和 SDK，拒绝 `macro`、`macroexp`、`!` 和反引号宏 token。首版将这些拼写保留给未来语言扩展，业务编译不运行 Teal 宏。
7. 类型环境删除 `io`、`os`、`package`、`debug`、`load`、`loadfile`、`dofile`、`_G`、`_ENV`，并移除 `string.dump`。每个显式入口与其 require 依赖使用独立环境，不把另一个未加载入口的 global 声明泄漏进当前入口；SDK 与标准库不会安装进业务 VM。多个入口会重复检查公共依赖；同源在不同上下文生成不一致 Lua 时拒绝构建。

上述权限与标准库限制针对 `business`。可信配置使用不同环境，不能把其宽松规则带入业务编译。

## 可信配置 profile

`options.profile="config"` 一次只编译一个捕获的可执行 `.ws` 源文件；没有 `package.wd` 时按配置源码处理，不要求伪造业务 module 归属。它保留 `io/os/debug/package/loadfile/dofile` 等 Teal 标准库声明，使用 Teal 的独立宽松检查模式以兼容动态配置操作，仍报告明确标注类型的已知错误，仍在解析前禁止宏，不执行源码或编译期 require。

字面量 require 的类型为宽松 unknown，记录为 deferred 依赖，不跟进磁盘、SDK 或其他候选文件。配置中的 `require("ws.test")` 也不在编译期执行；生产配置加载器必须在运行时先执行禁令，缓存与 preload 不能绕过。`loadfile/dofile/searcher` 后续加载的每份配置由受保护的配置加载器单独捕获和编译。业务模式的 `ws.test` 编译禁令保持不变。原生配置字段、资源和启动约束检查仍是运行时权威，不能用此 profile 检查通过代替配置有效性。

## 生成工具 profile

`options.profile="gen"` 仍使用严格 WS 检查、静态 require、目录所有权和宏禁令，输出 profile=`ws-gen-0.1`。只允许 `.gen.ws` 作为工具入口，不能导入其他 gen 或测试；允许本包/public 的普通纯 helper。提供有类型的 io/os 文件操作与 arg，不开放外部进程、动态装载或业务原生 ws 模块。检查/构建不执行工具，`ws gen` 在全部选中入口检查成功后才启动独立受监管工具进程。

`package.wd` 是保留的受限元数据，不按一般声明解析；可以单独 `ws check package.wd` 验证，但不能 build、require 或类型导入。旧 `package.lua` 给迁移错误。末尾 `.test`、`.gen` 在静态导入解析时保留为角色后缀，不转换成目录；与同名目录候选冲突时报歧义。

## 源码映射与二进制 sidecar

`src/compiler/generator.lua` 是WS自维护的映射生成器，源自Teal并保留MIT归属。前端在检查和兼容降级前记录原始节点来源；生成器在实际 Output 树拼接时传播位置。擦除的类型行不伪装成可执行行，无法唯一归属的生成行标为0。多行字符串按实际 token 换行映射；默认值与 Lua 5.5 for 控制变量降级不会被当作原始 WS 声明猜测。AST 范围用于说明来源，当前持久化调试协议以行级映射为准。

`bindings` 每项包含 `name`、`kind="source" | "compiler"`、闭区间 `generated_start_line/generated_end_line`，前端还提供辅助 `source_line`。for 控制变量被降级为同名内层 local 时，源绑定和编译辅助绑定都有记录；调试器应保留最内层实际源变量，而不是按名字隐藏全部同名变量。绑定范围不是寄存器/局部槽编号；Lua 折叠为常量且未向原生调试接口暴露的变量，不由映射凭空重建。不能据此迁移 upvalue 或承诺完整热更新。

`src/compiler/driver.lua` 的 `finalize(frontend, input, result, hash)` 为每个 Lua 输出增加 `output .. ".wsmap"`，将其计入输出 SHA-256 与 build ID，然后生成清单。sidecar 不包含可执行 Lua；格式为：

```text
WSMP1\n
<生成Lua的64位小写SHA-256>\n
<root字节数> <相对源码路径字节数> <源码字节数> <生成行数> <binding数>\n
<规范root原始字节><相对源码路径原始字节><捕获WS源码原始字节>
<每生成行一个little-endian uint32：原始WS行号或0>
<逐binding：uint32名字字节数、uint32起行、uint32止行、uint8种类、名字原始字节>
```

binding 种类0表示 source，1表示 compiler。无尾随数据；保留二进制字符串源码的原始字节，避免 JSON 编码改变源码。每个 sidecar 最多8MiB，源码最多4MiB，生成行数最多1,048,576，bindings最多65,536，每个名字最多512字节；Lua产物和映射合计最多64MiB，轻量清单最多4MiB，超限构建失败。原生加载器必须校验结构、界限、生成Lua哈希和映射来源；声明文件不产生 sidecar。旧执行版本使用其捕获的原文，不回读已修改的源码文件。

这些检查提前发现可证明的误用，运行时对应边界仍保留。它们不证明所有动态输入正确，不提供 RPC 协议一致性、深只读、资源所有权或完整热更新。WS兼容Teal的nil赋值语义，并增加下述变量默认值规则；类型断言和动态边界仍需实际校验。

## WS变量默认值规则

业务`.ws`的`local`或`global`变量声明**完全没有右侧表达式**时，前端在类型检查后、代码生成前按已解析的静态类型改写声明AST：`integer`为0，`number`为0.0，`boolean`为false，`string`为空字符串。能解析到这些具体类型的别名采用相同默认值。

其他类别保持nil，包括table、数组、映射、record、interface、function、thread、userdata、enum、union、any和未具体化泛型T。不会为复杂类型自动构造空表或对象，不会将enum替换成一个任意基础值。`.wd`与`@sdk/`保持纯声明，不应用默认初始化。

业务`.ws`的无RHS `global`会在执行到声明时实际写入默认值，复杂类型写nil，而不是只说明已有外部全局的类型。纯外部全局注解应放在`.wd`中；声明文件和SDK不执行这次初始化。

只要整条声明已有任一RHS，就保留原有Lua多赋值规则，缺失槽仍可能为nil；显式nil赋值不改。函数参数/可选参数、返回值、record字段声明、空对象缺字段和map/数组索引缺项不参与这次改写。变量属性继续接受原有const/close等检查，不能因为补默认值引入一个不支持关闭的复杂资源。

默认值只影响变量声明的初始状态，不是严格非空、数据schema或资源所有权证明。语法和类型检查之外仍须验证默认值的真实生成/执行，并确认默认初始化没有进入声明文件或更改显式赋值与多返回语义。

## 适配层与验证

上游内部耦合集中为：`ws.compiler.core.compiler` / `compiler.env`、`ws.compiler.core.lexer`、`ws.compiler.core.parser.parse_program`、`ws.compiler.core.check.check`、`ws.compiler.core.types.a_type`、`ws.compiler.core.gen.lua_compat.apply`、AST traversal 与私有映射生成器。每次上游升级须对照原生成器复核适配差异，验证标准库类型树形状、降级节点来源、宏预扫描边界和所有编译回归。生产 bundle 必须预加载 `ws.compiler.generator`。

专用测试入口：

```sh
BUILD_DIR=$(make -s print-build-dir)
"$BUILD_DIR/tools/lua" tests/test_compiler_frontend.lua
# 可显式指定另一WS核心检出用于开发验证（不会回退到Teal）：
WS_COMPILER_CORE_ROOT=/tmp/ws-core-evaluation "$BUILD_DIR/tools/lua" tests/test_compiler_frontend.lua
```

测试覆盖生成 Lua 5.5 解析、泛型、完整依赖错误门禁、宏预拒绝、元数据非执行、权限、歧义、SDK、隐藏标准库、声明/实现边界和生产/测试隔离。业务执行、清单事务、路径捕获安全、编译资源上限和 CLI 行为由驱动集成测试负责。

## 生成指令与独立脚本

共享词法helper `src/compiler/directives.lua` 识别真实行首 `--ws:gen`，允许space/tab缩进，前缀后需空白或行尾；字符串、长字符串、其他注释内标记不产生任务。旧 `//ws:gen` 不兼容，整数除法 `//` 不变。编译仅对真实指令做等长mask，保留原始WS字节/行列/WSMP1；编译器不执行指令。

`options.profile="run"` 是严格独立脚本环境，CLI由 `--script` 选择；`ws run` 自动用该profile构建指定入口并执行固定代。允许普通WS或显式gen入口，不允许测试、声明或metadata；依赖不能包含test/gen。工具 `ws.*` 保留，只接受type-only的 `ws.types`。没有根声明时在结果里合成public package.wd，不写入源目录，不改server/test行为。

`ws run` 不解释配置table、不启动module。脚本cwd与标准流来自调用方，参数arg[0]为原WS绝对路径；源码编译失败不执行。生成器指令中调用 `ws run` 时，cwd先由 `ws gen` 设置为源文件目录。具体参数、上限和生命周期见HTML API。
