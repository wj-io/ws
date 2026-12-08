# 进程入口与启动配置：业务回调

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `entry.dispatch` — 处理 lua 协议请求或单向消息；请求正常返回时自动回复。（implemented）
- `entry.init` — 在初次代码装载后执行一次启动任务。（implemented）

---

## entry.dispatch

实现状态：**implemented**；契约来源：`docs/api/data/runtime.json`，条目 `entry-dispatch`。

### 名称

entry.dispatch

### 完整签名

dispatch(command, ...) → ...

### 分类

业务回调

### 用途

处理 lua 协议请求或单向消息；请求正常返回时自动回复。

### 行为与约束

- command 是应用常用的第一实参约定，不是框架强制的字符串字段。module.call/send 在 protocol 之后的所有参数都按原实参数量传给处理器，保留 nil。
- 处理器等待时该 VM 可处理其他消息；开始顺序不代表完成顺序。pull 模式使用登记的 consume.handler，精确 # 消息仍只能由指定实例消费。

### 实现状态

implemented

### 适用语言/范围

Lua

### 参数

#### command

##### 名称

command

##### 类型

plain data

##### 必填

false

##### 行为与约束

通常由应用约定为命令字符串；没有传参时为 nil。

#### ...

##### 名称

...

##### 类型

plain data...

##### 必填

false

##### 行为与约束

其余已解码参数，拥有本 VM 的对象图，不包含其他VM函数或原始userdata身份；ByteBuf例外为本VM新建的只读包装，共享不可变原生字节。

### 返回值

#### ...

##### 名称

...

##### 类型

plain data...

##### 行为与约束

REQUEST：编码后自动回复调用方；EVENT/send：所有返回值被忽略。

### 失败方式

#### HANDLER_ERROR

##### 错误码/代码

HANDLER_ERROR

##### 行为与约束

处理器抛错时返回给 RPC 等待者；非字符串 Lua 错误使用固定说明。

#### BAD_PAYLOAD

##### 错误码/代码

BAD_PAYLOAD

##### 行为与约束

请求的返回值不可编码或超限时 RPC 失败。

#### INVALID_ENTRY

##### 错误码/代码

INVALID_ENTRY

##### 行为与约束

实际分发时未找到函数类型的分发导出。

### 限制与注意

- 普通处理器错误不默认触发 VM 重建；需要显式使用 module.fail。已接受的单向消息处理失败会记录框架错误。

### 具体示例

#### Lua兼容片段：命令分发并自动回复

##### 标题

Lua兼容片段：命令分发并自动回复

##### 适用语言/范围

lua

##### 错误码/代码

```lua
return {
    dispatch = function(command, value)
        if command == "double" then return value * 2 end
        if command == "notify" then print(value); return end
        error("unknown command: " .. tostring(command))
    end,
}
-- 其他模块任务中：module.call("worker#17", "lua", "double", 21) --> 42
```

### 实现来源

src/runtime.c

### 源码溯源

- `src/runtime.c`；SHA-256 `b703391525cdf163a20e110808c5229cec9cafed13e8ee80ed949017ede1e58e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime)。


---

## entry.init

实现状态：**implemented**；契约来源：`docs/api/data/runtime.json`，条目 `entry-init`。

### 名称

entry.init

### 完整签名

init(startup_args) → ignored

### 分类

业务回调

### 用途

在初次代码装载后执行一次启动任务。

### 行为与约束

- 业务入口必须返回无 metatable 的导出 table。默认 init 可省略；存在时必须是函数，允许在框架任务中调用 module.call/sleep 或 shared 发布等有副作用操作。启动任务成功结束后才进入 READY。
- 同名 VM 重建会重新运行 init；这不是保状态热更新。启动任务已执行的外部效果不由框架回滚。

### 实现状态

implemented

### 适用语言/范围

Lua

### 参数

#### startup_args

##### 名称

startup_args

##### 类型

plain data

##### 必填

false

##### 默认值

{}

##### 行为与约束

始终作为一个实参传入，由 definition.startup_args 或 module.spawn 的 options.args 编码复制而来。

### 返回值

#### 所有返回值

##### 名称

所有返回值

##### 类型

any

##### 行为与约束

框架忽略启动函数的返回值。

### 失败方式

#### INVALID_ENTRY

##### 错误码/代码

INVALID_ENTRY

##### 行为与约束

入口不是无元表 table，或指定的启动导出不是函数。

#### 启动任务错误

##### 错误码/代码

启动任务错误

##### 行为与约束

抛错或直接 coroutine.yield 导致实例失败；按 auto_restart 处理。

### 限制与注意

- require ws.module/ws.shared/ws.log/ws.conf 可放在文件顶部；module 操作、共享数据访问、配置加载及日志调用应放到 init/dispatch 等任务内。日志另允许关闭回调诊断。

### 具体示例

#### Lua兼容片段：带异步启动的入口

##### 标题

Lua兼容片段：带异步启动的入口

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local module = require "ws.module"
return {
    init = function(args)
        module.sleep(1)
        print("READY soon", module.self(), args.region)
    end,
    dispatch = function(command) return command end,
}
```

### 实现来源

src/runtime.c

### 源码溯源

- `src/runtime.c`；SHA-256 `b703391525cdf163a20e110808c5229cec9cafed13e8ee80ed949017ede1e58e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime)。


