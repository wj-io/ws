# Profiler、monitor 与离线报告：内部C接口

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws_monitor_create` — 创建有界本地控制socket。（internal）
- `ws_report_main` — 执行只读/显式输出的离线报告CLI。（internal）

---

## ws_monitor_create

实现状态：**internal**；契约来源：`docs/api/data/diagnostics.json`，条目 `c-monitor-create`。

### 名称

ws_monitor_create

### 完整签名

WsMonitor *ws_monitor_create(const char *path,char *error,size_t capacity)

### 分类

内部C接口

### 用途

创建有界本地控制socket。

### 行为与约束

- 拒绝任何已存在路径，bind前后按自身inode管理；监听socket0600。仅创建线程可poll/destroy或调用Lua回调。

### 参数

#### path

##### 名称

path

##### 类型

const char *

##### 必填

true

##### 行为与约束

未存在的Unix socket路径。

#### error/capacity

##### 名称

error/capacity

##### 类型

char * / size_t

##### 必填

true

##### 行为与约束

失败缓冲及容量。

### 返回值

#### monitor

##### 名称

monitor

##### 类型

WsMonitor * | NULL

##### 行为与约束

成功独占句柄，失败NULL。

### 失败方式

#### allocation / Lua error

##### 错误码/代码

allocation / Lua error

##### 行为与约束

创建/输出可能失败；调用Lua API的路径必须由owner线程在保护边界执行。

### 限制与注意

- 内部接口，不承诺稳定外部HostABI。collector及Lua state均不可跨线程并发操作。

### 具体示例

#### 内部使用

##### 标题

内部使用

##### 适用语言/范围

c

##### 错误码/代码

```c
WsMonitor *m=ws_monitor_create(path,error,sizeof error);
```

### 实现状态

internal

### 实现来源

src/diagnostics/monitor.h

### 适用语言/范围

C

### 源码溯源

- `src/diagnostics/monitor.h`；SHA-256 `0081db0376b30c3c367972276df9e662b4293a89f669ba71dc33c0b8e31eba07`；[实现归属](http://127.0.0.1:8770/p/ws/?node=diagnostics)。


---

## ws_report_main

实现状态：**internal**；契约来源：`docs/api/data/diagnostics.json`，条目 `c-report-main`。

### 名称

ws_report_main

### 完整签名

int ws_report_main(int argc, char **argv)

### 分类

内部C接口

### 用途

执行只读/显式输出的离线报告CLI。

### 行为与约束

- argv从ws report之后开始。使用可信内置report_tools解析有界JSON及比较元数据，绝不装载用户Lua代码。默认不创建文件，report-dir显式启用writer。

### 参数

#### argc

##### 名称

argc

##### 类型

int

##### 必填

true

##### 行为与约束

剩余参数数量。

#### argv

##### 名称

argv

##### 类型

char **

##### 必填

true

##### 行为与约束

借用剩余参数。

### 返回值

#### status

##### 名称

status

##### 类型

int

##### 行为与约束

0/1/2/3，具体语义见ws report。

### 失败方式

#### REPORT_* / INCONCLUSIVE / REGRESSION

##### 错误码/代码

REPORT_* / INCONCLUSIVE / REGRESSION

##### 行为与约束

读写/格式/证据/回归状态。

### 限制与注意

- 内部CLI入口，不是供业务Lua调用的接口。

### 具体示例

#### 子命令分派

##### 标题

子命令分派

##### 适用语言/范围

c

##### 错误码/代码

```c
return ws_report_main(argc-2,argv+2);
```

### 实现状态

internal

### 实现来源

src/diagnostics/report.h

### 适用语言/范围

C

### 源码溯源

- `src/diagnostics/report.h`；SHA-256 `146afa170ddd36c865d0efc66ba9f09ffa06aff7065220bbaec5e4eb6adb252b`；[实现归属](http://127.0.0.1:8770/p/ws/?node=diagnostics)。


