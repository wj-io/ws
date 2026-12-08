# 显式生成 ws gen：内部 C 接口

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws_generation_main` — 同步执行生成命令的发现、检查和监管流程。（internal）

---

## ws_generation_main

实现状态：**internal**；契约来源：`docs/api/data/generation.json`，条目 `c-generation-main`。

### 名称

ws_generation_main

### 完整签名

int ws_generation_main(int argc, char **argv);

### 分类

内部 C 接口

### 用途

同步执行生成命令的发现、检查和监管流程。

### 行为与约束

- 参数不含程序名和gen子命令；创建并关闭本次编译、工具VM和进程资源。同步控制面调用，不yield，不是稳定HostABI。

### 参数

#### argc

##### 名称

argc

##### 类型

int

##### 行为与约束

非负有效参数数量。

##### 必填

true

#### argv

##### 名称

argv

##### 类型

char **

##### 行为与约束

借用至少argc个有效NUL结尾参数，调用期间存活；argc=0可为NULL。

##### 必填

true

### 返回值

#### result

##### 名称

result

##### 类型

int

##### 行为与约束

沿用ws gen退出码；返回前回收工具进程，磁盘输出保留。

### 失败方式

#### 调用前提

##### 错误码/代码

调用前提

##### 行为与约束

调用者保证参数/指针有效并独占stdout/stderr；生成失败可能已写部分输出。

### 限制与注意

- 不从业务任务或并发线程调用。

### 具体示例

#### 命令分发

##### 标题

命令分发

##### 适用语言/范围

c

##### 错误码/代码

```c
return ws_generation_main(argc - 2, argv + 2);
```

### 实现来源

src/generation/generation.h

### 适用语言/范围

C

### 实现状态

internal

### 源码溯源

- `src/generation/generation.h`；SHA-256 `47c0a8d50cf9d6a5de70f2643060e4cc845c593caa235bb351518eaf9219fd87`；[实现归属](http://127.0.0.1:8770/p/ws/?node=generation)。


