# 框架内部 C 接口：Codec / 生命周期

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws_payload_clear` — 释放data、sidecar数组和每个pin，并把WsPayload清零。（internal）

---

## ws_payload_clear

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-payload-clear`。

### 名称

ws_payload_clear

### 完整签名

void ws_payload_clear(WsPayload *payload)

### 分类

Codec / 生命周期

### 用途

释放data、sidecar数组和每个pin，并把WsPayload清零。

### 行为与约束

- 对有效空结构可重复调用；逐项release所有sidecar，再释放数组与data并清零全部字段。不访问Lua，不执行回调。

### 实现状态

internal

### 适用语言/范围

C

### 参数

#### payload

##### 名称

payload

##### 类型

WsPayload *

##### 必填

true

##### 行为与约束

调用方拥有的有效结构指针；必须非 NULL，且 data 不应已由另一所有者释放。

### 返回值



### 失败方式



### 限制与注意

- 不能在其他 Task/Message 仍拥有或正在 decode 同一个 data 时清理。

### 具体示例

#### 正常和错误路径统一清理

##### 标题

正常和错误路径统一清理

##### 适用语言/范围

c

##### 错误码/代码

```c
WsPayload payload = {0};
/* fill and use payload */
ws_payload_clear(&payload);
ws_payload_clear(&payload); /* safe after clear */
```

### 实现来源

src/message/codec.c

### 源码溯源

- `src/message/codec.c`；SHA-256 `c5bd9da83bef26ba8bd9f7b55c13ca9e7b40eae88b12bd5fea15876f6cb1c7fc`；[实现归属](http://127.0.0.1:8770/p/ws/?node=codec)。


