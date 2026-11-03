# M0 热更新可执行语义模型

这是 [热更新内核设计](../lua_runtime_architecture.md) 的实验模型，使用普通 Lua 实现，独立于 C 框架运行。它没有在 `ws` 的业务 VM 中注册为热更新 API，不能把这些测试通过当成完整派生 VM 已实现。

在仓库根目录执行：

```sh
BUILD_DIR=$(make -s print-build-dir)
make "$BUILD_DIR/tools/lua"
"$BUILD_DIR/tools/lua" tests/test_hot_model.lua
```

默认 `make` 等同 `make build`，生成本机原生产物、SDK/声明、HTML 手册和 VSIX；显式 `make native` 只更新原生产物。上面的解释器由构建或测试流程按需生成，是内部工具，不需要随业务部署。开发时也可使用 Lua 5.4，但项目验收使用锁定的 Lua 5.5.1 构建。测试不会加载系统 `liblua`。

## 输入与接口

```lua
package.path = "lualib/?.lua;" .. package.path
local hot = require "ws.hot_model"
local realm = hot.new()

local prepared = realm:prepare({
    cells = { count = 0 },
    functions = {
        handle = {
            captures = { "count" },
            body = function(ctx)
                local cell = ctx:cell("count")
                cell.value = cell.value + 1
                return cell.value
            end,
        },
    },
    scripts = { main = { handle = "handle" } },
}, 0)
local plan = realm:plan(prepared)
realm:commit(plan, 0)

local cached = realm:script("main").handle
assert(cached() == 1)
```

- `prepare(batch, expected_publication)` 封存描述表及字面量初始化值，验证整批依赖，不执行任何 `body`。已有 Cell 的初始化值不覆盖状态。`false` 可删除函数或脚本，脚本更新替换该脚本的完整导出表。
- `plan(prepared)` 校验活引用的环境兼容性，记录引用集合世代；`commit(plan, expected_publication)` 重验基线、世代和候选状态。`abort(prepared)` 释放未提交图；消费过的句柄不会强持全部历史实现。
- `realm:ref(FunctionID, optional_environment)` 返回稳定可调用引用，`realm:script(ScriptID)` 返回稳定脚本引用。无当前段时调用创建新段；普通嵌套调用继承段。`realm:entry(ref, ...)` 总是进入一个独立新段，返回后恢复外层。
- `body(ctx, ...)` 使用 `ctx:call`、`ctx:script`、`ctx:cell` 访问模型绑定。`deps` 声明可直接调用的函数，`imports` 声明可能访问的脚本，`captures` 声明 CellID。段入口捕获这些依赖的传递闭包，包含以后第一次才访问的旧脚本导出，未声明依赖拒绝调用。
- `new_environment({ CellID = literal })` 建立不同工厂实例的真实 Cell 存储，同一环境的多个引用共享 Cell，不同环境不合并。新增捕获无法在既有环境定位时，计划拒绝。
- `scripts = { name = { state = { cell = "id" } } }` 表示初始捕获该 Cell 的值。已有导出槽保留该值；Cell 后来重新赋值不改变原导出槽，新加槽在提交时绑定当前保留的 Cell 值。
- `callback(ref)` 每次触发创建当前版本的独立段；`callback(ref, "fixed")` 显式保留旧依赖，`migrate()` 更新固定目标，`release()` 释放订阅。一般 coroutine yield 保留旧段，不能被当作迁移检查点。
- `diagnostics()` 返回当前实现、活跃段、固定回调与未消费准备项的身份摘要。实现目录和稳定引用索引使用弱值，不强持已退役实现或已经丢弃的包装引用；测试在真正 GC 后检查旧模型对象是否消失。关闭挂起的 coroutine 时，`<close>` 清理段与帧绑定。

## 覆盖的行为

测试包含缓存函数与脚本引用迁移、N 项批次失败、计划过期、封存后修改输入、独立 coroutine 版本栈、旧 b 挂起后首次访问已被新版删除的 c.f、V1 存活期间发布 V2/V3、共享 Cell、工厂隔离、函数变量重新赋值、导出值捕获、固定回调的 V3 迁移、未变实现共享、挂起 coroutine 关闭、状态重新赋值和包装引用索引的真实模型对象回收。

## 明确限制

FunctionID、CellID、依赖、导入和环境是**手工模型输入**，没有源码身份分析、受管理编译器或 VM 补丁。`body` 是宿主事先提供的 Lua 函数，其任意隐式 upvalue 不由模型迁移；业务必须通过 `ctx` 使用模型状态和依赖。模型不执行源码、不实现 `hot.prepare` 的真实源码捕获与业务初始化隔离，也不能阻止恶意宿主在模型以外改变对象。

可调用引用和脚本引用是 Lua 包装表，不满足最终原生函数的 `type`、C API、debug、table-key 等全部行为，也不构成安全沙箱。模型的提交使用普通 Lua 数据结构，不证明原生短提交的预分配、异常与 finalizer 安全。它不迁移任意旧栈或 PC，不解析原生资源持有图，也不提供跨 VM/跨进程原子发布。

诊断中的回收只针对模型实现描述对象，不能推导为原始 Lua Proto、VM GC 事件、代码段内存或 RSS 已回收。固定回调的迁移只检查显式环境与依赖，不证明任意业务语义兼容。M2–M4 需要在派生 VM 中实现这些能力，并保留本模型场景作为行为验收依据。
