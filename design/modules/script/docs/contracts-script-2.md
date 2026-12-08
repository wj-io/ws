# 独立脚本 ws run：内部 C 接口

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws_script_main` — 同步执行独立脚本命令的编译、子进程运行和回收。（internal）

---

## ws_script_main

实现状态：**internal**；契约来源：`docs/api/data/script.json`，条目 `c-script-main`。

### 名称

ws_script_main

### 完整签名

int ws_script_main(int argc, char **argv);

### 分类

内部 C 接口

### 用途

同步执行独立脚本命令的编译、子进程运行和回收。

### 行为与约束

- 参数不含ws程序名与run子命令；按ws run同一参数规则创建独立任务进程，返回前关闭其编译/执行资源并回收。
- 控制面函数，不yield，不是稳定HostABI；保留stdin/stdout/stderr及调用cwd，脚本返回table不会启动服务。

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

至少argc个有效NUL结尾参数；调用期间借用，不取得字符串所有权。argc=0可NULL。

##### 必填

true

### 返回值

#### result

##### 名称

result

##### 类型

int

##### 行为与约束

沿用ws run的0/1/2或128+signal；已发布内部generation与脚本文件写入不回滚。

### 失败方式

#### 调用前提/进程失败

##### 错误码/代码

调用前提/进程失败

##### 行为与约束

调用者保证指针有效、控制线程独占运行；编译、fork、资源或脚本错误转换为非零。

### 限制与注意

- 不要在业务任务或并发线程中调用；函数会管理任务信号和进程组。

### 具体示例

#### 命令分发

##### 标题

命令分发

##### 适用语言/范围

c

##### 错误码/代码

```c
return ws_script_main(argc - 2, argv + 2);
```

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/execution/script.h

### 源码溯源

- `src/execution/script.h`；SHA-256 `5f07619a45de46a77d4a358d357e73a66a72b87fec3c458e2e18642d017d7da7`；[实现归属](http://127.0.0.1:8770/p/ws/?node=script)。


