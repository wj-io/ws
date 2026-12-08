# 内嵌 JSON 类库：JSON 数据模型

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `json.null` — 以 VM 内唯一只读哨兵表示 JSON null。（implemented）
- `json.array` — 给普通稠密 table 标记数组形状，使空数组保持 []。（implemented）
- `json.is_array` — 只查询本 VM 的显式数组标记，区分解码后的 [] 与 {}。（implemented）

---

## json.null

实现状态：**implemented**；契约来源：`docs/api/data/json.json`，条目 `json-null`。

### 名称

json.null

### 完整签名

json.null: table

### 分类

JSON 数据模型

### 用途

以 VM 内唯一只读哨兵表示 JSON null。

### 行为与约束

- 每个 VM 的 json 类库初始化创建一个稳定的哨兵；相同 VM 反复 require("json") 使用同一导出缓存。decode 的所有 null 都引用该哨兵，encode 识别真实身份后输出 null，不能通过构造同形 table 冒充。
- 普通字段赋值被 __newindex 拒绝，metatable 通过 __metatable 保护。它仍是 Lua table，可信代码使用 rawset 可绕过普通写保护，因此不是针对任意拥有底层反射权限代码的防篡改对象；编码始终按哨兵身份处理。
- 不直接通过 MQ 发送该 table 来保留 null 语义：其他 VM 有自己的哨兵，普通 table 序列化会丢失身份。先 encode 为 JSON 字符串，再在接收 VM decode；不支持把原始哨兵跨线程/VM 共享。

### 实现状态

implemented

### 适用语言/范围

WS / Lua 兼容

### 实现来源

lualib/json/json.lua

### 参数



### 返回值

#### json.null

##### 名称

json.null

##### 类型

table

##### 行为与约束

当前 VM 唯一的 JSON null 哨兵；常规 table 引用生命周期，无需显式释放，不 yield。

### 失败方式

#### JSON_NULL_READONLY

##### 错误码/代码

JSON_NULL_READONLY

##### 行为与约束

通过普通字段赋值修改哨兵时抛错。

### 限制与注意

- json.encode(nil) 同样产生 JSON null；解码时使用哨兵以避免 table 字段/数组元素被 Lua nil 删除。

### 具体示例

#### WS：显式 nullable 字段

##### 标题

WS：显式 nullable 字段

##### 适用语言/范围

ws

##### 错误码/代码

```ws
local json = require("json")
local result = {value=json.null}
assert(json.encode(result) == '{"value":null}')
assert(json.decode("null") == json.null)
```

### 源码溯源

- `lualib/json/json.lua`；SHA-256 `0092bf4fe8eff300be0b05ae31c548002cad2ab19b46bc62ed8fe14d90739b99`；[实现归属](http://127.0.0.1:8770/p/ws/?node=json)。


---

## json.array

实现状态：**implemented**；契约来源：`docs/api/data/json.json`，条目 `json-array`。

### 名称

json.array

### 完整签名

json.array(values?: table | nil): table

### 分类

JSON 数据模型

### 用途

给普通稠密 table 标记数组形状，使空数组保持 []。

### 行为与约束

- nil/省略创建一个新的空 table；传 table 则检查其原始键为连续 1..n 正整数后返回同一 table，不复制元素、不安装 metatable、不 yield。最多接受 50000 个条目；encode 仍另按根容器计节点，因此包含 50000 个值的数组会超过 50000 节点总限制。
- 数组标记存在当前 VM 私有的弱键登记表中，不阻止 table 被 GC，也不随着普通 MQ table 序列化传到其他 VM。json.decode 产生的数组自动具有相同标记，可用 json.is_array 检查。非空稠密数字键 table 无需预先标记也可以编码为数组，但 encode 不会补写该标记。
- 标记不冻结 table；之后可以添加、删除或替换元素，encode 时再次验证形状。Lua nil 删除元素，不能作为数组中的 null 占位；使用 json.null。需要对象 {} 时直接使用未标记的空 table。

### 实现状态

implemented

### 适用语言/范围

WS / Lua 兼容

### 实现来源

lualib/json/json.lua

### 参数

#### values

##### 名称

values

##### 类型

table|nil

##### 必填

false

##### 默认值

nil（创建新的空 table）

##### 行为与约束

无 metatable 的普通 table，只允许连续 1..n 正整数键，n=0..50000。json.null 不可作为数组本身。

### 返回值

#### values

##### 名称

values

##### 类型

table

##### 行为与约束

已登记数组标记的原 table，或新建空 table；不转移所有权，仍由本 VM 的引用和 GC 管理。

### 失败方式

#### JSON_TYPE

##### 错误码/代码

JSON_TYPE

##### 行为与约束

传入非 table/nil 或把 json.null 当作数组。

#### JSON_METATABLE

##### 错误码/代码

JSON_METATABLE

##### 行为与约束

传入带 metatable 的 table。

#### JSON_TABLE_KEYS / JSON_SPARSE_ARRAY

##### 错误码/代码

JSON_TABLE_KEYS / JSON_SPARSE_ARRAY

##### 行为与约束

存在字符串/其他类型键、非正整数索引、混合键或空洞。

#### JSON_NODES_LIMIT

##### 错误码/代码

JSON_NODES_LIMIT

##### 行为与约束

原始条目数量超过 50000。

### 限制与注意

- 本函数只检查数组键，不递归验证各元素类型；元素类型、循环、深度与最终字节预算在 json.encode 时检查。

### 具体示例

#### WS：显式空数组

##### 标题

WS：显式空数组

##### 适用语言/范围

ws

##### 错误码/代码

```ws
local json = require("json")
local items = json.array()
assert(json.encode(items) == "[]")
assert(json.encode({}) == "{}")
local values = json.array({false, json.null})
assert(json.encode(values) == "[false,null]")
```

### 源码溯源

- `lualib/json/json.lua`；SHA-256 `0092bf4fe8eff300be0b05ae31c548002cad2ab19b46bc62ed8fe14d90739b99`；[实现归属](http://127.0.0.1:8770/p/ws/?node=json)。


---

## json.is_array

实现状态：**implemented**；契约来源：`docs/api/data/json.json`，条目 `json-is-array`。

### 名称

json.is_array

### 完整签名

json.is_array(value: any): boolean

### 分类

JSON 数据模型

### 用途

只查询本 VM 的显式数组标记，区分解码后的 [] 与 {}。

### 行为与约束

- 对 json.array 创建/标记的 table，以及 json.decode 生成的 JSON 数组返回 true。对 json.decode 生成的对象、json.null、未标记 table 和所有非 table 值返回 false。空数组与空对象均是普通 Lua table，但只有数组具有该 VM 私有弱标记。
- 本函数仅以原始查找读取私有登记表，不 yield、不遍历数据、不调用应用 metamethod，也不检查 metatable、元素类型、稠密性、深度或字节限额。已经标记的 table 后来被修改成稀疏/混合数组或添加 metatable，查询仍返回 true；完整有效性继续由 json.encode 检查。
- 普通稠密数字键 table 即使能被 encode 自动推断为数组，也仍返回 false；encode 不会隐式标记它。该接口用于读取明确的 JSON 形状身份，不是通用的 Lua 数组推断器或 JSON schema 校验器。
- 标记仅属于当前 VM 的 json 类库，普通 table 经 MQ 复制后不保留。不会增加被查询 table 的生命周期或转移所有权；要跨 VM 保留形状，传 JSON 字符串后在接收 VM decode。

### 实现状态

implemented

### 适用语言/范围

WS / Lua 兼容

### 实现来源

lualib/json/json.lua

### 参数

#### value

##### 名称

value

##### 类型

any

##### 必填

true

##### 行为与约束

任意候选值；nil、标量、函数、json.null、未知或带 metatable 的 table 均可查询，不因类型抛错。

### 返回值

#### marked

##### 名称

marked

##### 类型

boolean

##### 行为与约束

仅在本 VM 私有登记表已有显式数组标记时为 true，否则 false；不表示当前内容可成功编码为 JSON 数组。

### 失败方式



### 限制与注意

- 可先排除 json.null，再对 decode 得到的 table 使用 is_array，从而区分 JSON 对象与数组；具体字段和值类型仍需另外校验。

### 具体示例

#### WS：检查显式 JSON 数组形状

##### 标题

WS：检查显式 JSON 数组形状

##### 适用语言/范围

ws

##### 错误码/代码

```ws
local json=require("json")
assert(json.is_array(json.decode("[]")))
assert(not json.is_array(json.decode("{}")))
assert(json.is_array(json.array()))
assert(not json.is_array({1,2}))
assert(not json.is_array(json.null))
```

### 源码溯源

- `lualib/json/json.lua`；SHA-256 `0092bf4fe8eff300be0b05ae31c548002cad2ab19b46bc62ed8fe14d90739b99`；[实现归属](http://127.0.0.1:8770/p/ws/?node=json)。


