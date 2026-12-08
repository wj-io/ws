# 扩展开发与注册流程：纯 C 能力库

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `添加纯 C 能力库（extension.json）` — 把不依赖 Lua 的 C 核心作为独立共享库发布，再通过宿主适配器暴露 WS 接口。（implemented）

---

## 添加纯 C 能力库（extension.json）

实现状态：**implemented**；契约来源：`docs/api/data/extension_guide.json`，条目 `guide-add-capability`。

### 名称

添加纯 C 能力库（extension.json）

### 完整签名

clib/<lib>/extension.json + ws_extension_entry_v1 → host adapter

### 分类

纯 C 能力库

### 用途

把不依赖 Lua 的 C 核心作为独立共享库发布，再通过宿主适配器暴露 WS 接口。

### 行为与约束

- 能力库位于 clib/<lib>/，维护纯 C 核心，不依赖 Lua 头文件、Runtime 私有结构或宿主调度器。它和 modules/c 的具名 module、lualib 的 VM 内类库分开管理。
- extension.json 是可信 catalog，描述 format_version、id、version、descriptor_abi、host_abi、binary、capabilities、features、exports、headers 和 api。它只登记真实存在的接口工厂，不授权任意新 API。
- 共享库使用公开 ws_extension_entry_v1 描述符；宿主校验 ABI major、struct_size 和函数指针后登记 provider。新增表项只能在末尾并做 struct_size 检查，修改已有布局必须升级 major。
- 能力库本身不自动注册 ws.* 业务接口；需要宿主适配器（例如 wsio-v1）把 C 核心桥接到 Lua。仅新增 .wd 或 metadata 不会凭空生成 API 工厂。
- 同进程保持唯一同名 provider 实现；接受的动态库驻留到进程退出，不支持热卸载；升级原生库需重启宿主。

### 实现状态

implemented

### 适用语言/范围

构建配置

### 参数

#### format_version

##### 名称

format_version

##### 类型

integer

##### 必填

true

##### 行为与约束

清单格式版本，当前为 1；未知版本拒绝。

#### id

##### 名称

id

##### 类型

string

##### 必填

true

##### 行为与约束

能力库唯一标识；与 provider 名称和产物路径一致，不允许冲突。

#### version

##### 名称

version

##### 类型

string

##### 必填

true

##### 行为与约束

能力库自身实现版本；与 WS 产品发布版本分开，不伪造兼容。

#### descriptor_abi / host_abi

##### 名称

descriptor_abi / host_abi

##### 类型

integer

##### 必填

true

##### 行为与约束

描述符和宿主函数表 ABI 版本；宿主按 major 兼容检查，不匹配拒绝装载。

#### binary

##### 名称

binary

##### 类型

string

##### 必填

true

##### 行为与约束

共享库基名，例如 libwsio；实际文件按平台生成 .dylib/.so。

#### capabilities

##### 名称

capabilities

##### 类型

object[]

##### 必填

true

##### 行为与约束

能力 id 与 abi_major/abi_minor；声明实现真正提供的能力，不登记未实现项。

#### features

##### 名称

features

##### 类型

string[]

##### 必填

false

##### 行为与约束

能力特性标签，例如 bytebuf/net/reactor/wcp；用于文档和部署检查。

#### exports

##### 名称

exports

##### 类型

object[]

##### 必填

true

##### 行为与约束

暴露名称、kind、adapter、sdk_path、profiles；host-adapter 必须指向已实现的适配器。

#### headers / api

##### 名称

headers / api

##### 类型

object[]

##### 必填

false

##### 行为与约束

对外公开头文件与 API 数据路径；进入 SDK/发布哈希和覆盖检查。

### 返回值

#### provider

##### 名称

provider

##### 类型

host provider

##### 行为与约束

宿主登记后的版本化能力实现；业务 API 仍由适配器显式暴露，不自动变成 module 或 lualib。

### 失败方式

#### ABI major 不匹配

##### 错误码/代码

ABI major 不匹配

##### 行为与约束

descriptor_abi/host_abi 或公开结构布局不兼容；按当前宿主头文件重新编译，不能靠改版本字段绕过。

#### duplicate provider

##### 错误码/代码

duplicate provider

##### 行为与约束

同进程重复登记同名实现；保持唯一 provider，不要跨 provider 释放 pool/owner/view/pin。

#### adapter/API factory 缺失

##### 错误码/代码

adapter/API factory 缺失

##### 行为与约束

清单声明了 ws.* 导出但没有已实现适配器；不会凭空注册 API。

#### 构建/部署布局错误

##### 错误码/代码

构建/部署布局错误

##### 行为与约束

运行时找不到 bin/ws 旁的 lib/libwsio.*；保留相对布局并重新发布。

### 限制与注意

- 能力库不是模块：没有 MQ 身份、实例名或自动重启；需要业务隔离时继续用 modules/c 具名 module。
- 能力库也不是 lualib 类库：不能直接 require，必须经宿主适配器暴露 ws.*。
- 新增/修改能力库同步可信 catalog、公开头文件、API 数据、SDK/VSIX 身份和发布哈希；运行 make framework-extensions test-framework-extensions。
- 原生代码仍是受信代码；ABI 检查保证结构兼容，不是安全沙箱。

### 具体示例

#### extension.json 结构

##### 标题

extension.json 结构

##### 适用语言/范围

json

##### 错误码/代码

```json
{
  "format_version": 1,
  "id": "myio",
  "version": "1.0.0",
  "descriptor_abi": 1,
  "host_abi": 1,
  "binary": "libmyio",
  "capabilities": [{"id": "myio.core", "abi_major": 1, "abi_minor": 0}],
  "features": ["bytebuf", "net"],
  "exports": [{"name": "ws.net", "kind": "host-adapter", "adapter": "myio-v1", "sdk_path": "ws/net.wd", "profiles": ["server", "test"]}],
  "headers": [{"source": "include/myio/api.h", "path": "myio/api.h"}],
  "api": [{"source": "docs/api/data/net.json", "path": "net.json"}]
}
```

#### 构建与验证

##### 标题

构建与验证

##### 适用语言/范围

sh

##### 错误码/代码

```sh
make framework-extensions
make test-framework-extensions
```

### 实现来源

clib/wsio/extension.json

### 源码溯源

- `clib/wsio/extension.json`；SHA-256 `a565a385c7ab539d64fe79c7f19ccade3072328bcdbcd33674934839411bc0a5`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


