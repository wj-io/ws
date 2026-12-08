# 进程入口与启动配置：通用数据约定

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `MessageValues` — 跨VM消息、RPC与启动参数的数据和ByteBuf边界。（implemented）

---

## MessageValues

实现状态：**implemented**；契约来源：`docs/api/data/runtime.json`，条目 `message-values`。

### 名称

MessageValues

### 完整签名

MQ/RPC: nil | boolean | integer | finite float | byte string | plain table | ByteBuf

### 分类

通用数据约定

### 用途

跨VM消息、RPC与启动参数的数据和ByteBuf边界。

### 行为与约束

- 编码器独立记录实参数量，保留中间及末尾 nil，支持字符串中的二进制 NUL。普通表按值展开，接收者拥有新对象，不保留发送者的对象身份、别名或共享 Cell。
- 同 VM 普通函数调用和 module.spawn_child 传参保留本地引用；共享数据应使用 ws.shared 的专用原生只读视图。
- MQ/RPC和module.spawn显式args允许ByteBuf（包括普通表内的值）：原生sidecar pin零负载复制，接收者创建独立只读包装。源close、修改COW或源VM退出/重启不破坏已接纳快照；socket和其他userdata仍拒绝。
- 启动配置startup_args、测试报告/IPC与普通ws_payload_encode仍为纯数据，禁止所有userdata（包括ByteBuf）；ByteBuf sidecar只在当前进程内有效，data字节单独不能恢复它。

### 实现状态

implemented

### 适用语言/范围

Lua

### 参数

#### value

##### 名称

value

##### 类型

MessageValues

##### 必填

true

##### 行为与约束

标量、ByteBuf或嵌套无环无metatable普通表；表键仅整数/字符串。ByteBuf按只读快照传递，其余userdata、函数、thread、非有限数、原生指针拒绝。启动配置与测试IPC仍禁止ByteBuf。

#### size / depth / nodes

##### 名称

size / depth / nodes

##### 类型

运行时预算

##### 必填

false

##### 行为与约束

每次编码最多 65535 个顶层实参；编码大小受模块 max_payload_bytes 与目标接纳预算限制，表递归深度最多 48 层，跨所有参数累计编码值节点最多 100000（包含表键）。 ByteBuf以编码元数据、sidecar描述符与可读逻辑长度共同计费，不能仅凭小指针标记绕过max_payload/MQ预算；原生pool另保守计整个backing。

### 返回值



### 失败方式

#### BAD_PAYLOAD

##### 错误码/代码

BAD_PAYLOAD

##### 行为与约束

类型、深度、节点数、大小或编码内存不符合限制；不会用 load 反序列化。

### 限制与注意

- 这是数据约定，不是可调用函数，没有直接返回值。

### 具体示例

#### Lua兼容片段：保留 nil 和二进制字符串

##### 标题

Lua兼容片段：保留 nil 和二进制字符串

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local module = require "ws.module"
-- 前提：已 READY 的 echo 处理器返回 select("#", ...), ...。
return {init=function()
    local result = table.pack(module.call("echo", "lua", "echo", nil, false, "a\0b", nil))
    assert(result.n == 5 and result[1] == 4)
    assert(result[2] == nil and result[3] == false and result[4] == "a\0b" and result[5] == nil)
end}
```

### 实现来源

src/message/codec.c

### 源码溯源

- `src/message/codec.c`；SHA-256 `c5bd9da83bef26ba8bd9f7b55c13ca9e7b40eae88b12bd5fea15876f6cb1c7fc`；[实现归属](http://127.0.0.1:8770/p/ws/?node=codec)。


