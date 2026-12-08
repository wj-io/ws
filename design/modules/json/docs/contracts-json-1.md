# 内嵌 JSON 类库：JSON 编解码

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `json.decode` — 严格解析一个完整的 UTF-8 JSON 值，保留空数组和 null。（implemented）
- `json.encode` — 将当前 VM 的 JSON 兼容值编码为有界 UTF-8 JSON。（implemented）

---

## json.decode

实现状态：**implemented**；契约来源：`docs/api/data/json.json`，条目 `json-decode`。

### 名称

json.decode

### 完整签名

json.decode(source: string): any

### 分类

JSON 编解码

### 用途

严格解析一个完整的 UTF-8 JSON 值，保留空数组和 null。

### 行为与约束

- 在当前 VM 同步解析，不 yield，不执行任何输入代码或应用 metatable。只接受 JSON 的空格、tab、CR、LF；不接受 BOM、注释、尾随逗号、未加引号的 key 或第二个 JSON 值。返回值中的对象/数组是新建普通 table；数组通过 VM 私有弱表记录形状，不安装 metatable。
- JSON null 统一返回本 VM 的 json.null，而不是 Lua nil，因此对象中的 null 字段和数组中的 false/null 不会丢失。重复对象 key 一律拒绝，包含不同转义写法实际表示同一 key 的情况。
- 字符串只允许合法 UTF-8 Unicode scalar；原始控制字节和非法 UTF-8 被拒绝。支持标准转义和 \uXXXX，正确合并高/低代理对；孤立、倒序或不完整代理对会失败。\u0000 合法，返回 Lua 字符串中的 NUL 字节。
- 严格检查数字语法：禁止前导零、十六进制、NaN、Infinity、不完整小数和不完整指数。没有小数/指数的整数 token 必须精确落在 signed 64-bit 范围，超界报错；带小数/指数的 token 使用有限 Lua 浮点，可能按二进制浮点精度舍入，极小值可能下溢到零。
- 每次调用最多接受 1048576 输入字节、64 层容器、50000 值节点。节点与深度定义和 json.encode 一致；解析失败不返回部分对象或部分成功结果。错误字符串以 JSON_* 开头，语法、UTF-8、重复 key、数字范围及解析中的节点/深度错误包含从 1 开始的字节位置，可能指向输入末尾之后的期望位置。

### 实现状态

implemented

### 适用语言/范围

WS / Lua 兼容

### 实现来源

lualib/json/json.lua

### 参数

#### source

##### 名称

source

##### 类型

string

##### 必填

true

##### 行为与约束

完整 JSON 文本，最多 1048576 字节，允许合法 JSON 首尾空白；不是文件名。传入非字符串抛 JSON_TYPE。

### 返回值

#### value

##### 名称

value

##### 类型

any

##### 行为与约束

boolean、string、integer/number、普通 table 或 json.null。JSON 数组为 1-based table；空数组标记和 null 身份仅在当前 VM 内保留，引用由 GC 管理。

### 失败方式

#### JSON_TYPE

##### 错误码/代码

JSON_TYPE

##### 行为与约束

source 不是 string。

#### JSON_SYNTAX

##### 错误码/代码

JSON_SYNTAX

##### 行为与约束

不符合严格 JSON 语法、无效转义/代理对、BOM、尾随数据或输入不完整。

#### JSON_UTF8

##### 错误码/代码

JSON_UTF8

##### 行为与约束

JSON 字符串中含非法原始 UTF-8 字节，不以替换字符静默修复。

#### JSON_DUPLICATE_KEY

##### 错误码/代码

JSON_DUPLICATE_KEY

##### 行为与约束

对象中出现重复的已解码 key，即使第一次的值是 false 或 json.null。

#### JSON_NUMBER_RANGE

##### 错误码/代码

JSON_NUMBER_RANGE

##### 行为与约束

整数 token 超出 signed 64-bit 或数字转换后不为有限 Lua number。

#### JSON_BYTES_LIMIT / JSON_DEPTH_LIMIT / JSON_NODES_LIMIT

##### 错误码/代码

JSON_BYTES_LIMIT / JSON_DEPTH_LIMIT / JSON_NODES_LIMIT

##### 行为与约束

超过 1 MiB 输入、64 层容器或 50000 个值节点的固定限额。

### 限制与注意

- JSON 能成功解析不代表符合业务 schema、权限、ID 安全范围或 HTTP 协议；调用者仍须逐项校验后执行副作用。
- null/数组形状不可依靠普通 table 的 MQ 序列化保持；跨 module 建议先传 JSON 文本，由接收者 VM 自己 decode。

### 具体示例

#### WS：false、null 与空数组往返

##### 标题

WS：false、null 与空数组往返

##### 适用语言/范围

ws

##### 错误码/代码

```ws
local json = require("json")
local value = json.decode('[false,null,[]]')
assert(json.encode(value) == '[false,null,[]]')
assert(json.decode("null") == json.null)
```

### 源码溯源

- `lualib/json/json.lua`；SHA-256 `0092bf4fe8eff300be0b05ae31c548002cad2ab19b46bc62ed8fe14d90739b99`；[实现归属](http://127.0.0.1:8770/p/ws/?node=json)。


---

## json.encode

实现状态：**implemented**；契约来源：`docs/api/data/json.json`，条目 `json-encode`。

### 名称

json.encode

### 完整签名

json.encode(value: any): string

### 分类

JSON 编解码

### 用途

将当前 VM 的 JSON 兼容值编码为有界 UTF-8 JSON。

### 行为与约束

- 通过 require("json") 取得类库，在 server/test/run/gen/config profile 中均可使用；在调用者 VM 内同步执行，不 yield，不经过 MQ，也不启动具名 module。编码器是本项目维护的嵌入 Lua 兼容源码，.wd 是真实导出的编译期契约，不表示实现经过 WS 类型检查。
- nil 和 json.null 编码为 null；boolean、string、有限 number 可直接编码。普通空 table 编码为 {}，稠密 1..n 数字键 table 编码为数组；json.array 标记的空 table 编码为 []。对象只允许字符串键，按原始键字节排序，禁止混合字符串/数字键和稀疏数组。重复引用可以编码，但当前递归路径上的循环引用会失败。
- 只读取原始 table 键和值，不调用应用的 __pairs、__index、__len、__eq 或 __tostring。除本 VM 的 json.null 外，带 metatable 的 table 一律拒绝；函数、协程、userdata 等类型不能编码。
- 合法 UTF-8 原样保留；引号、反斜杠和控制字节转为 JSON 转义。非法 UTF-8 的孤立字节逐个映射为 U+00XX 转义，便于显示脚本诊断；这不是任意二进制字符串的无损传输。如果不同原始对象键在该映射后变成同一 Unicode 字符串，编码失败，避免输出重复 JSON key。
- Lua 整数以精确十进制输出，包含完整 signed 64-bit 范围；浮点数使用足够往返的有效数字，并始终使用点作为小数分隔符。JavaScript Number 不能精确表示所有 64 位整数，需由具体协议另行限制范围或改用字符串 ID。
- 每次调用固定限制为最多 1048576 输出字节、64 层容器、50000 个值节点。根容器和每个成员值分别计为节点，对象 key 不单独计节点；64 层指数组/对象层数，叶子标量不增加容器层数。拼接前检查输出额度，转义片段分批合并，超过额度直接抛错，不返回截断或部分 JSON。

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

待编码值；允许 nil、json.null、boolean、string、有限 number、满足上述键规则的普通 table。数组中的 null 应使用 json.null，Lua nil 会删除对应槽位。

### 返回值

#### source

##### 名称

source

##### 类型

string

##### 行为与约束

完整 UTF-8 JSON，最多 1048576 字节；新字符串归当前 VM 管理，不共享表对象或数组标记，生命周期由 GC 管理。

### 失败方式

#### JSON_TYPE

##### 错误码/代码

JSON_TYPE

##### 行为与约束

遇到函数、协程、userdata 等不支持的值类型。

#### JSON_METATABLE

##### 错误码/代码

JSON_METATABLE

##### 行为与约束

遇到非本 VM json.null 的带 metatable table，不执行其回调。

#### JSON_TABLE_KEYS / JSON_SPARSE_ARRAY

##### 错误码/代码

JSON_TABLE_KEYS / JSON_SPARSE_ARRAY

##### 行为与约束

对象键非字符串、数组索引不为从 1 开始的连续正整数、混合键，或数组标记后来被破坏。

#### JSON_CYCLE

##### 错误码/代码

JSON_CYCLE

##### 行为与约束

当前递归路径上重复遇到同一 table，形成循环。

#### JSON_NUMBER_RANGE

##### 错误码/代码

JSON_NUMBER_RANGE

##### 行为与约束

NaN 或正负无穷不能编码。

#### JSON_DUPLICATE_KEY

##### 错误码/代码

JSON_DUPLICATE_KEY

##### 行为与约束

非法 UTF-8 key 的 U+00XX 映射与另一个 key 重合。

#### JSON_BYTES_LIMIT / JSON_DEPTH_LIMIT / JSON_NODES_LIMIT

##### 错误码/代码

JSON_BYTES_LIMIT / JSON_DEPTH_LIMIT / JSON_NODES_LIMIT

##### 行为与约束

超过固定的 1 MiB 输出、64 层容器或 50000 值节点限制；错误字符串以对应 JSON_* 前缀开头。

### 限制与注意

- 不提供绕过预算或允许 metatable 的选项。Lua 内存分配失败仍可能抛宿主内存错误，不以 JSON_* 覆盖原有 OOM 边界。
- 编码结果可以作为普通字符串经 MQ 传递；底层 MQ 字符串复制、大小与配额规则继续适用，不构成 JSON 对象的跨 VM 零拷贝。

### 具体示例

#### 独立 WS 脚本：对象、空数组和 null

##### 标题

独立 WS 脚本：对象、空数组和 null

##### 适用语言/范围

ws

##### 错误码/代码

```ws
local json = require("json")
local text = json.encode({name="WS", empty=json.array(), value=json.null})
assert(text == '{"empty":[],"name":"WS","value":null}')
print(text)
-- 保存为 main.ws 后运行：ws run main.ws
```

### 源码溯源

- `lualib/json/json.lua`；SHA-256 `0092bf4fe8eff300be0b05ae31c548002cad2ab19b46bc62ed8fe14d90739b99`；[实现归属](http://127.0.0.1:8770/p/ws/?node=json)。


