# 热更新语义实验模型：诊断

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `Realm:diagnostics` — 查询模型当前目录及真实模型持有摘要。（experimental）

---

## Realm:diagnostics

实现状态：**experimental**；契约来源：`docs/api/data/model.json`，条目 `model-diagnostics`。

仅内部语义实验；不作为 ws 业务生产 API。

### 名称

Realm:diagnostics

### 完整签名

realm:diagnostics() -> Diagnostics

### 分类

诊断

### 用途

查询模型当前目录及真实模型持有摘要。

### 行为与约束

- 返回按需创建的普通摘要表，不返回模型内部实现对象。当前 implementations 按 serial 排序，其余数组不承诺稳定顺序。
- 实现索引使用弱值；GC 后不再存活的模型实现会从查询中消失。段、固定回调和未消费准备项反映不同持有来源。
- 此处的可回收对象仅为模型实现描述表，不能推导为原始 Proto、原生 VM GC 事件、代码内存或 RSS 已经释放。

### 实现状态

experimental

### 适用语言/范围

Lua

### 参数



### 返回值

#### result.publication

##### 名称

result.publication

##### 类型

integer

##### 行为与约束

当前 Realm 发布号。

#### result.implementations[]

##### 名称

result.implementations[]

##### 类型

table[]

##### 行为与约束

每项含 serial、function_id、created_at、current，表示目前仍存活的模型实现。

#### result.segments[]

##### 名称

result.segments[]

##### 类型

table[]

##### 行为与约束

每项含 id、owner（coroutine 字符串标识）、publication、retained；retained 含 {id, serial}。

#### result.callbacks[]

##### 名称

result.callbacks[]

##### 类型

table[]

##### 行为与约束

每项含 mode、publication、retained；independent 的 publication 为 nil，retained 为空。

#### result.prepared[]

##### 名称

result.prepared[]

##### 类型

table[]

##### 行为与约束

尚处 PREPARED 的准备项摘要，包含 baseline 与其目标 functions ID 数组。

### 失败方式

#### INVALID_REALM

##### 错误码/代码

INVALID_REALM

##### 行为与约束

接收者不是有效模型 Realm。

### 限制与注意

- 诊断不会主动执行 GC。需要验证实际模型对象回收时，先释放业务持有，再 collectgarbage("collect") 后重新查询。
- 长期保存返回摘要本身不会保存内部模型 CodeImpl 对象，但不能代替完整 VM 引用图与逐宿主持有诊断。
- 仅为 M0 可执行语义模型；在仓库根目录通过 make build/<platform>/tools/lua 构建工具，再用 build/<platform>/tools/lua your_model_example.lua 执行。示例显式设置 package.path，不是在 ws 业务 VM 中 require。
- FunctionID、ScriptID、CellID、依赖与捕获关系均由实验输入手工提供；此接口不执行源码捕获、自动身份分析或原生 VM 热更新。

### 具体示例

#### Lua兼容片段：观察固定回调保留的旧实现

##### 标题

Lua兼容片段：观察固定回调保留的旧实现

##### 适用语言/范围

lua

##### 错误码/代码

```lua
package.path = "lualib/?.lua;" .. package.path
local hot = require "ws.hot_model"
local realm = hot.new()
local function publish(batch)
    local p = realm:prepare(batch, realm:publication())
    return realm:commit(realm:plan(p), realm:publication())
end
publish({functions = {
    f = {body = function(_, x) return x + 1 end},
}})
local event = realm:callback(realm:ref("f"), "fixed")
publish({functions = {f = {body = function(_, x) return x + 10 end}}})
collectgarbage("collect")
local before = realm:diagnostics()
assert(#before.implementations == 2)
event:release()
collectgarbage("collect")
assert(#realm:diagnostics().implementations == 1)
```

### 实现来源

lualib/ws/hot_model.lua

### aliases

- realm:diagnostics

### 源码溯源

- `lualib/ws/hot_model.lua`；SHA-256 `3680095f20f25da512e3e98d2865580052d48886aa45b5185ad974667d2255e4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=model)。


