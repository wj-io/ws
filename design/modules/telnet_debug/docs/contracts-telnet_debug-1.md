# Telnet 系统管理终端：启动与日志

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `telnet_debug 启动INFO日志` — 监听成功后通过ws.log记录实际地址和端口。（implemented）

---

## telnet_debug 启动INFO日志

实现状态：**implemented**；契约来源：`docs/api/data/telnet_debug.json`，条目 `telnet-debug-startup-log`。

### 名称

telnet_debug 启动INFO日志

### aliases

- telnet_debug listening
- Telnet监听成功日志

### 完整签名

log.info("telnet_debug", "message", "telnet_debug listening", "host", address.host, "port", bound_port)

### 分类

启动与日志

### 用途

监听成功后通过ws.log记录实际地址和端口。

### 行为与约束

- 默认CLI启动和显式module.load均在成功绑定监听器、取得local_address并建立accept子任务后记录一次INFO日志。端口参数为0时，port是系统分配的实际端口；host取监听器实际返回的地址。
- 这是终端内部对现有ws.log的调用，不是新增日志API或status返回结构。记录使用日志名telnet_debug、等级info和以下键值；输出文本/JSON形态由当前日志格式配置决定。
- 记录遵守总等级、指定日志名等级、开关、临时屏蔽、格式、终端/文件目的地和输出路由，不强制突破过滤。重复加载同一READY单例不会再次初始化或重复写这条启动日志。
- 绑定或启动监听任务失败时不写成功日志；成功记录不包含token或终端命令源码。若INFO被过滤，日志缺席不能单独作为未启动的判断，应通过module.load的READY结果或status确认。

### 实现状态

implemented

### 适用语言/范围

日志记录

### 实现来源

modules/ws/telnet_debug/main.ws

### 参数

#### name

##### 名称

name

##### 类型

string

##### 必填

true

##### 行为与约束

传给现有log.info的固定日志名telnet_debug；可按该名字设置等级、屏蔽或输出配置。

#### message

##### 名称

message

##### 类型

string

##### 必填

true

##### 行为与约束

固定键值message="telnet_debug listening"。

#### host

##### 名称

host

##### 类型

string

##### 必填

true

##### 行为与约束

监听器local_address返回的实际数字IP；不是客户端地址。

#### port

##### 名称

port

##### 类型

integer

##### 必填

true

##### 行为与约束

监听器实际端口，1..65535；请求端口0时记录系统分配值，而不是0。

### 返回值



### 失败方式



### 限制与注意

- 这些参数描述既有内部log.info调用的内容；没有新增业务调用、日志强制输出保证或可查询状态字段。

### 具体示例

#### 默认参数启动

##### 标题

默认参数启动

##### 适用语言/范围

sh

##### 错误码/代码

```sh
WS=$(make -s print-ws-path)
"$WS" --mod telnet_debug
# 若现有日志配置允许INFO，启动记录含message、host、port。
```

#### 记录内容示意，具体渲染由日志格式决定

##### 标题

记录内容示意，具体渲染由日志格式决定

##### 适用语言/范围

text

##### 错误码/代码

```text
日志名: telnet_debug
等级: info
message: telnet_debug listening
host: 127.0.0.1
port: 32323

# port=0启动时，port字段将是系统分配的实际端口。
```

### 源码溯源

- `modules/ws/telnet_debug/main.ws`；SHA-256 `04771fa475bc19067e023eda255e8fa904a380c1373bb621e0266366b277f8de`；[实现归属](http://127.0.0.1:8770/p/ws/?node=telnet_debug)。


