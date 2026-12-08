# 动态纯 C 能力库：框架扩展 / C SDK

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `WsExtensionProvider` — 宿主登记的进程寿命不透明provider句柄。（implemented）

---

## WsExtensionProvider

实现状态：**implemented**；契约来源：`docs/api/data/framework_extensions.json`，条目 `extension-type-wsextensionprovider`。

### 名称

WsExtensionProvider

### 完整签名

typedef struct WsExtensionProvider WsExtensionProvider;

### 分类

框架扩展 / C SDK

### 用途

宿主登记的进程寿命不透明provider句柄。

### 行为与约束

- 由ws_extension_load借用返回，宿主保存规范路径、复制的标识/能力元数据和驻留库引用。不可按私有布局解引用、free或跨进程传输；没有卸载接口。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/extension/loader.h

### 参数



### 返回值

#### borrowed value

##### 名称

borrowed value

##### 类型

WsExtensionProvider

##### 行为与约束

遵守provider进程寿命与不可变descriptor约定，不发生Lua调用或所有权转移。

### 失败方式

#### invalid native pointer / ABI

##### 错误码/代码

invalid native pointer / ABI

##### 行为与约束

调用者必须先通过装载与ABI验证；无效原生地址不提供内存隔离或自动恢复保证。

### 具体示例

#### C用法

##### 标题

C用法

##### 适用语言/范围

c

##### 错误码/代码

```c
const WsExtensionProvider *provider=ws_extension_load(path,NULL,error,sizeof error);
if(!provider) return 1;
```

### 限制与注意

- 本项属于已实现的C宿主/框架扩展接口，不是WS业务代码可直接调用的Lua API。

### 源码溯源

- `src/extension/loader.h`；SHA-256 `fc754d216e98319686d42c8e561724f57af9c845acc48cfd7ae8dc81c3ddfe39`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions)。


