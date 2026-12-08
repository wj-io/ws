# 框架内部 C 接口：Runtime

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws_runtime_print_version` — 向 stdout 输出运行时与 Lua 构建标识。（internal）
- `ws_runtime_run` — 阻塞运行一个配置驱动的单 worker 框架。（internal）

---

## ws_runtime_print_version

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-runtime-print-version`。

### 名称

ws_runtime_print_version

### 完整签名

void ws_runtime_print_version(void)

### 分类

Runtime

### 用途

向 stdout 输出运行时与 Lua 构建标识。

### 行为与约束

- 输出 ws 版本、LuaBase、PatchSetID、VMBuildID、VM_ABI、HostABI、CompilerABI 与实现能力标记。当前明确输出 ManagedVM=false、HotReload=experimental-model-only。

### 实现状态

internal

### 适用语言/范围

C

### 参数



### 返回值



### 失败方式



### 限制与注意

- 无 Lua 栈操作；返回 void，不解析配置也不启动 VM。

### 具体示例

#### 版本查询

##### 标题

版本查询

##### 适用语言/范围

c

##### 错误码/代码

```c
ws_runtime_print_version();
```

### 实现来源

src/runtime.c

### 源码溯源

- `src/runtime.c`；SHA-256 `b703391525cdf163a20e110808c5229cec9cafed13e8ee80ed949017ede1e58e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime)。


---

## ws_runtime_run

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-runtime-run`。

### 名称

ws_runtime_run

### 完整签名

int ws_runtime_run(const char *configuration_path, unsigned long long max_steps)

### 分类

Runtime

### 用途

阻塞运行一个配置驱动的单 worker 框架。

### 行为与约束

- 创建独立受信任配置 state、共享 Registry、进程日志对象与 module VM，读取配置并运行调度循环。任务/MQ/等待耗尽时退出；退出前关闭 VM 并销毁原生资源，日志对象存活到 VM finalizer 结束之后。
- 这是当前可执行入口使用的内部函数，不是完整的可嵌入 Runtime handle/step/post 宿主 ABI。配置会执行 Lua 启动代码，必须来自受信任来源。
- 此简化入口没有启动系统module选项；需要无配置启动内置管理终端时，使用ws_runtime_run_options并设置startup_modules/startup_module_count。

### 实现状态

internal

### 适用语言/范围

C

### 参数

#### configuration_path

##### 名称

configuration_path

##### 类型

const char *

##### 必填

true

##### 行为与约束

启动配置文件路径，按调用进程当前目录解析；配置内 source_root 另相对配置文件所在目录解释。

#### max_steps

##### 名称

max_steps

##### 类型

unsigned long long

##### 必填

true

##### 行为与约束

整个 Runtime 的最大调度轮次（含空闲等待轮次）；0 表示不限制，正数启用上限。轮次预算不抢占正在运行的长 Lua/C 调用，任务和等待资源耗尽时仍正常退出。

### 返回值

#### status

##### 名称

status

##### 类型

int

##### 行为与约束

0 表示本轮运行未记录错误；1 表示配置、启动、任务、调度或资源初始化失败。

### 失败方式

#### OUT_OF_MEMORY

##### 错误码/代码

OUT_OF_MEMORY

##### 行为与约束

初始化状态或共享 Registry 失败。

#### STEP_BUDGET_EXCEEDED

##### 错误码/代码

STEP_BUDGET_EXCEEDED

##### 行为与约束

显式设置的正数调度轮次预算耗尽。

#### NO_PROGRESS

##### 错误码/代码

NO_PROGRESS

##### 行为与约束

有待处理工作但没有可运行处理器/消费者。

#### 运行诊断

##### 错误码/代码

运行诊断

##### 行为与约束

其他配置/任务错误写入 stderr，并影响返回状态。

### 限制与注意

- 在调用线程上阻塞运行；当前为单worker，支持NIO监听和等待，资源耗尽后退出。
- CLI 自身的参数错误退出码 2 由 main.c 处理，不是此函数的返回值。

### 具体示例

#### 内部启动器

##### 标题

内部启动器

##### 适用语言/范围

c

##### 错误码/代码

```c
int main(void) {
    return ws_runtime_run("examples/demo/runtime.ws", 0);
}
```

### 实现来源

src/runtime.c

### 源码溯源

- `src/runtime.c`；SHA-256 `b703391525cdf163a20e110808c5229cec9cafed13e8ee80ed949017ede1e58e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime)。


