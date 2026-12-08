# 扩展开发与注册流程：先分清扩展类型

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `扩展选型清单` — 用一组是非问题确定实现放在哪个目录、走哪条构建和装载路径。（implemented）
- `类库 vs 具名 module vs C 能力库` — 三套扩展机制的装载边界、实例身份和发布方式完全不同；先选对机制，再写代码。（implemented）

---

## 扩展选型清单

实现状态：**implemented**；契约来源：`docs/api/data/extension_guide.json`，条目 `guide-choose-extension`。

### 名称

扩展选型清单

### 完整签名

5 个问题 → 类库 / WS module / C module / C 能力库

### 分类

先分清扩展类型

### 用途

用一组是非问题确定实现放在哪个目录、走哪条构建和装载路径。

### 行为与约束

- 问题 1：调用方是否只想在当前 VM 内直接调用函数，不需要独立地址？如果是，选 VM 内类库。
- 问题 2：是否需要独立 VM、精确实例名、MQ 队列、背压或 stop/restart？如果是，选具名 module，再进入问题 3。
- 问题 3：具名 module 是否需要用 WS 编写业务逻辑并复用 ws.* 基础能力？是则选 WS module；必须复用现有 C 库或需要贴近原生性能/系统调用时选 C module。
- 问题 4：是否要把一段纯 C 核心独立发布给宿主复用，而不是作为某个业务 module 的实现？如果是，选纯 C 能力库；仍需要业务可见 API 时再写宿主适配器。
- 问题 5：新代码是否需要跨 VM 传递 ByteBuf、socket 或 userdata？先确认目标机制的真实传递规则；不要假设“都是扩展”就自动获得 MQ 传递权限。

### 实现状态

implemented

### 适用语言/范围

构建配置

### 参数

#### 需要独立实例/地址吗

##### 名称

需要独立实例/地址吗

##### 类型

判断

##### 必填

true

##### 行为与约束

否 → 类库；是 → 具名 module（继续看实现语言）。

#### 需要 MQ/队列/背压/重启吗

##### 名称

需要 MQ/队列/背压/重启吗

##### 类型

判断

##### 必填

true

##### 行为与约束

是 → 具名 module；否但只是函数复用 → 类库。

#### 用 WS 还是 C 实现 module

##### 名称

用 WS 还是 C 实现 module

##### 类型

判断

##### 必填

true

##### 行为与约束

业务逻辑与 ws.* 复用优先 WS；必须使用现有 C 库、原生线程外资源或系统调用时用 C module。

#### 是否独立发布纯 C 核心

##### 名称

是否独立发布纯 C 核心

##### 类型

判断

##### 必填

true

##### 行为与约束

是 → 能力库 + 宿主适配器；否 → 留在类库或 module 的私有实现里。

#### 是否需要跨 VM 传原生对象

##### 名称

是否需要跨 VM 传原生对象

##### 类型

判断

##### 必填

true

##### 行为与约束

只有 ByteBuf 等明确登记的 MQ codec 值可跨 VM；socket/userdata/函数/原生地址默认拒绝。

### 返回值

#### recommended

##### 名称

recommended

##### 类型

string

##### 行为与约束

类库、WS module、C module 或纯 C 能力库之一；选型确定后再看对应添加指南。

### 失败方式

#### 把类库当 module 用

##### 错误码/代码

把类库当 module 用

##### 行为与约束

表现为 require 成功后没有 module.call/send、没有实例名；应改到 modules/ 并 module.load。

#### 把 module 当类库用

##### 错误码/代码

把 module 当类库用

##### 行为与约束

表现为 require 找不到实现或没有直接函数导出；应显式 module.load 后用 MQ 调用。

#### 只写 .wd / manifest

##### 错误码/代码

只写 .wd / manifest

##### 行为与约束

声明不会生成运行时绑定；C binding、module 描述符或能力库入口必须真实实现并通过构建。

### 限制与注意

- 选型不是按代码量或语言偏好决定；先看是否需要实例隔离和 MQ，再看实现语言。
- 同一份逻辑可以在类库和 module 中各有一份，但它们是两个独立产物和权限边界，不能共享实例或生命周期。
- 新增/修改扩展后必须同步清单、声明、SDK、文档和测试；只改运行时实现会留下陈旧描述。

### 具体示例

#### 选型伪代码

##### 标题

选型伪代码

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- 同一 VM、直接函数调用
local codec = require("mycodec.core")

-- 需要独立实例、MQ、重启
local module = require "ws.module"
local room = module.load("ws.room", {instance_mode = "multiple", id = 17})
module.send(room, "lua", "notify", {text = "hello"})
```

### 实现来源

docs/design/ws_native_module_design.md

### 源码溯源

- `docs/design/ws_native_module_design.md`；SHA-256 `51a138f9f76c1ba82d02b5552751547f1d3d53d4a6b903a3a11b62f8c23ba800`；[实现归属](http://127.0.0.1:8770/p/ws/?node=roadmap-system)。


---

## 类库 vs 具名 module vs C 能力库

实现状态：**implemented**；契约来源：`docs/api/data/extension_guide.json`，条目 `guide-extension-types`。

### 名称

类库 vs 具名 module vs C 能力库

### 完整签名

VM 内类库（require）｜具名 module（module.load）｜纯 C 能力库（extension.json）

### 分类

先分清扩展类型

### 用途

三套扩展机制的装载边界、实例身份和发布方式完全不同；先选对机制，再写代码。

### 行为与约束

- 类库（lualib）：实现被编译或嵌入唯一的 ws 可执行文件，在调用者自己的 VM 内通过 require("库名") 使用，函数直接调用。它没有独立 VM、实例名、MQ 信箱、队列或自动重启。
- 具名 module：由 WS 源码或 C 动态库实现，经 module.load 建立独立 VM 和精确实例名，拥有 MQ、调度任务、背压与 stop/restart 生命周期。调用方通过 module.call/module.send 路由。
- 纯 C 能力库：clib/<lib> 维护不依赖 Lua/Runtime 私有结构的 C 核心，通过 extension.json 和 ws_extension_entry_v1 由宿主显式装载，再由版本化适配器暴露 WS 接口。它不是业务 require 的类库，也不是有 MQ 身份的 module。
- 判断顺序：只要在同一 VM 内直接调用，选类库；需要隔离、精确地址、队列、重启或独立管理入口，选具名 module；只有要把纯 C 核心独立发布并复用给宿主时，才使用能力库。
- 清单和产物也不通用：类库用 lualib/**/library.json；具名 module 用 modules/{ws,c}/<base> 与 module_paths；能力库用 clib/*/extension.json。单独添加 .wd 或随手写一个 manifest 不会凭空注册运行时实现。

### 实现状态

implemented

### 适用语言/范围

构建配置

### 参数

#### 调用方式

##### 名称

调用方式

##### 类型

对比项

##### 必填

true

##### 行为与约束

类库：require("name") 后直接调用；具名 module：module.load 取得实例名，再用 module.call/send；能力库：宿主装载后经适配器暴露 ws.*，业务不直接 dlopen。

#### 执行边界

##### 名称

执行边界

##### 类型

对比项

##### 必填

true

##### 行为与约束

类库在调用者 VM 内执行；module 在自己的 VM 和框架 Task 中执行；能力库核心是纯 C，跨 VM 访问必须由宿主适配器明确桥接。

#### 实例身份

##### 名称

实例身份

##### 类型

对比项

##### 必填

true

##### 行为与约束

类库没有实例名；module 有定义名和精确实例名（如 room#17）；能力库由宿主 provider 管理，不自动成为 MQ 实例。

#### 通信与队列

##### 名称

通信与队列

##### 类型

对比项

##### 必填

true

##### 行为与约束

类库没有 MQ 身份，函数参数受同 VM 类型规则约束；module 有 MQ、背压和跨 VM codec；能力库本身不提供 MQ 路由。

#### 生命周期

##### 名称

生命周期

##### 类型

对比项

##### 必填

true

##### 行为与约束

类库首次 require 惰性初始化并缓存，VM 关闭时随 VM 清理；module 可等待 READY、stop/restart，保留原启动参数；能力库由宿主装载，当前不支持热卸载。

#### 适用场景

##### 名称

适用场景

##### 类型

对比项

##### 必填

true

##### 行为与约束

配置/日志/共享数据/ByteBuf/网络等基础能力用类库；需要独立业务隔离、路由、队列或管理的组件用具名 module；纯 C 算法或 I/O 核心且需要独立发布时才用能力库。

### 返回值

#### 选择

##### 名称

选择

##### 类型

string

##### 行为与约束

按上述维度确定唯一机制；文档中的 .wd 只描述编译期接口，不会自动生成 C binding、module 或能力库实现。

### 失败方式

#### LUALIB_NAME_CONFLICT

##### 错误码/代码

LUALIB_NAME_CONFLICT

##### 行为与约束

项目源码/声明与已登记类库同名：类库不能借调用者身份覆盖业务文件，先改名或移除冲突。

#### INVALID_EXTENSION_NAME

##### 错误码/代码

INVALID_EXTENSION_NAME

##### 行为与约束

使用 module.load 装载了未知短名或非法目录名；普通业务必须使用 c.<base> / ws.<base>。

#### ABI/描述符错误

##### 错误码/代码

ABI/描述符错误

##### 行为与约束

能力库 descriptor_abi、host_abi 或 struct_size 不匹配，宿主拒绝装载；不能靠改 .wd 绕过。

### 限制与注意

- 类库、module、能力库不是同一产品的三种叫法，而是三个装载层；混用清单不会自动获得另一层的权限或生命周期。
- profile（server/test/run/gen/config）是装载规则，不是操作系统沙箱。C 类库仍是受信原生代码，可以直接调用系统接口。
- 所有扩展实现必须与当前 WS 构建身份一致；不要在文档或 manifests 中伪造 core_version、ABI 或 provider_version 来冒充兼容。

### 具体示例

#### 类库：当前 VM 内直接调用

##### 标题

类库：当前 VM 内直接调用

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local codec = require("example.native")
print(codec.add(20, 22))
```

#### 具名 module：独立实例 + MQ 调用

##### 标题

具名 module：独立实例 + MQ 调用

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local module = require "ws.module"
return {init = function()
    local counter = module.load("c.counter", {args = {initial = 10}})
    print(module.call(counter, "lua", "add", 2))
end}
```

#### 能力库：清单片段（不是业务 require）

##### 标题

能力库：清单片段（不是业务 require）

##### 适用语言/范围

json

##### 错误码/代码

```json
{
  "format_version": 1,
  "id": "myio",
  "descriptor_abi": 1,
  "host_abi": 1,
  "capabilities": [{"id": "myio.core", "abi_major": 1, "abi_minor": 0}]
}
```

### 实现来源

README.md

### 源码溯源

- `README.md`；SHA-256 `36d2259c284c3ed7b00ba7989f1d116f967c5ff51c4610a37e2d37bee3ba3a6b`；[实现归属](http://127.0.0.1:8770/p/ws/?node=ws)。


