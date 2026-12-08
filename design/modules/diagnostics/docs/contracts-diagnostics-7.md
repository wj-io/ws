# Profiler、monitor 与离线报告：内部 C 接口

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws_profiler_select_instance` — 为新建 collector 固定一个精确实例的输出范围。（implemented）

---

## ws_profiler_select_instance

实现状态：**implemented**；契约来源：`docs/api/data/diagnostics.json`，条目 `c-profiler-select-instance`。

### 名称

ws_profiler_select_instance

### 完整签名

void ws_profiler_select_instance(WsProfiler *profiler, const char *module, uint64_t incarnation);

### 分类

内部 C 接口

### 用途

为新建 collector 固定一个精确实例的输出范围。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/diagnostics/profiler.h

### 行为与约束

- 仅 owner 线程、注册 coroutine 之前调用。其它 coroutine 仍跟踪嵌套切换，但不导出其函数帧或事件；不持有 module 字符串指针。Web会话绑定世代，换代后结束。

### 参数

#### profiler

##### 名称

profiler

##### 类型

WsProfiler *

##### 必填

true

##### 行为与约束

由 ws_profiler_create 成功创建、尚未注册的 collector，调用方继续持有并释放。

#### module

##### 名称

module

##### 类型

const char *

##### 必填

true

##### 行为与约束

1..127字节精确实例名称，复制入固定缓冲。

#### incarnation

##### 名称

incarnation

##### 类型

uint64_t

##### 必填

true

##### 行为与约束

大于0的固定VM世代。

### 返回值

#### void

##### 名称

void

##### 类型

void

##### 行为与约束

不分配内存，不执行Lua，不yield；之后由原持有者destroy。

### 失败方式

#### 内部调用前提

##### 错误码/代码

内部调用前提

##### 行为与约束

不接受NULL profiler；调用方须确保参数契约，不作为业务入口。

### 限制与注意

- Lua指令样本不是等时间CPU采样。

### 具体示例

#### 内部Web会话开始前固定身份

##### 标题

内部Web会话开始前固定身份

##### 适用语言/范围

c

##### 错误码/代码

```c
ws_profiler_select_instance(collector, "project#3", incarnation);
```

### 源码溯源

- `src/diagnostics/profiler.h`；SHA-256 `368e1d9f573ab089c108b0dca403c4ff80b2047f6f2aa714432ef24d10d69de9`；[实现归属](http://127.0.0.1:8770/p/ws/?node=diagnostics)。


