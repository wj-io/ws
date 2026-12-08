# 框架内部 C 接口：Loader / 生命周期

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws_loader_destroy` — 释放全部捕获源码、声明及来源标记。（internal）

---

## ws_loader_destroy

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-loader-destroy`。

### 名称

ws_loader_destroy

### 完整签名

void ws_loader_destroy(WsLoader *loader)

### 分类

Loader / 生命周期

### 用途

释放全部捕获源码、声明及来源标记。

### 行为与约束

- 只释放 C 对象，不关闭 Lua state，不从活动 VM 中移除 require 闭包。必须由宿主先结束/关闭所有还依赖此 loader 的 Lua 执行。

### 实现状态

internal

### 适用语言/范围

C

### 参数

#### loader

##### 名称

loader

##### 类型

WsLoader * | NULL

##### 必填

true

##### 行为与约束

要销毁的捕获对象；NULL 为无操作。

### 返回值



### 失败方式



### 限制与注意

- 先销毁 loader 会让已绑定 require 闭包保留悬空原生指针。

### 具体示例

#### 安全释放顺序

##### 标题

安全释放顺序

##### 适用语言/范围

c

##### 错误码/代码

```c
lua_close(module_state);
ws_loader_destroy(loader);
```

### 实现来源

src/loader/loader.c

### 源码溯源

- `src/loader/loader.c`；SHA-256 `ed86559a6722af6d7b8fe727ad393da3473fe3ae3027daeca8a5a831a051f360`；[实现归属](http://127.0.0.1:8770/p/ws/?node=loader_provenance)。


