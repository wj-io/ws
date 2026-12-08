# 扩展开发与注册流程：注册、构建与验证

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `扩展的构建、注册与验证` — 把清单、实现、声明、SDK、文档和测试放进同一次可重复构建。（implemented）

---

## 扩展的构建、注册与验证

实现状态：**implemented**；契约来源：`docs/api/data/extension_guide.json`，条目 `guide-build-verify`。

### 名称

扩展的构建、注册与验证

### 完整签名

make；make lualib；make framework-modules；make test-lualib；make test-framework-extensions；make docs；make check-docs

### 分类

注册、构建与验证

### 用途

把清单、实现、声明、SDK、文档和测试放进同一次可重复构建。

### 行为与约束

- 类库由 make/native 自动发现 lualib/**/library.json，编译/嵌入并合并 SDK；不需要额外注册文件。构建失败会阻止发布，不能只手动拷一个 .wd 冒充类库。
- WS具名module可直接从源码catalog加载，C具名module仍需显式构建平台库；普通check/build不编译C、不dlopen、不运行导出工具。
- 原生能力库由 make framework-extensions 构建到 build/<platform>/extensions/native/；运行部署保留 bin/ws 与 lib/libwsio.* 相对布局。
- 新增或修改公开接口必须同步 .wd、API 数据、SDK 和文档：依次运行 make stubs language-sdk docs，再运行 make check-stubs check-docs。
- 按影响运行回归：类库改动用 make test-lualib；原生 module/能力库用 make framework-extensions test-framework-extensions；编译/语言改动用 make test-compiler。

### 实现状态

implemented

### 适用语言/范围

构建配置

### 参数

#### make

##### 名称

make

##### 类型

命令

##### 必填

true

##### 行为与约束

默认完整构建本机 native、stubs、docs、vscode-extension；自动发现并链接/嵌入 lualib 清单。

#### make lualib

##### 名称

make lualib

##### 类型

命令

##### 必填

false

##### 行为与约束

只更新类库构建产物与声明；依赖当前 ws 构建。

#### make framework-modules

##### 名称

make framework-modules

##### 类型

命令

##### 必填

false

##### 行为与约束

显式构建 modules/c 与 modules/ws 具名扩展，不递归 make、不联网。

#### make framework-extensions

##### 名称

make framework-extensions

##### 类型

命令

##### 必填

false

##### 行为与约束

构建 clib/* 能力库及其宿主适配器，产出独立原生发布包。

#### make test-lualib

##### 名称

make test-lualib

##### 类型

命令

##### 必填

false

##### 行为与约束

类库构建、运行、VM 缓存和 SDK/VSIX 发布回归。

#### make test-framework-extensions

##### 名称

make test-framework-extensions

##### 类型

命令

##### 必填

false

##### 行为与约束

能力库 catalog、ABI、宿主适配和独立核心测试。

#### make docs / check-docs

##### 名称

make docs / check-docs

##### 类型

命令

##### 必填

true

##### 行为与约束

生成或校验离线 API 文档；新增/修改/删除 API 时同一次修改必须更新数据并运行检查。

#### make stubs / check-stubs

##### 名称

make stubs / check-stubs

##### 类型

命令

##### 必填

true

##### 行为与约束

生成或校验编辑器声明；与 language-sdk 一起保持类型映射同步。

### 返回值



### 失败方式

#### 构建目标缺失

##### 错误码/代码

构建目标缺失

##### 行为与约束

BUILD 平台/架构与源码或归档不匹配；使用对应平台目录，不要复用另一系统对象。

#### check-docs / check-stubs 失败

##### 错误码/代码

check-docs / check-stubs 失败

##### 行为与约束

数据、SDK 或生成 HTML 过期；运行生成目标后核对差异，不要手改生成文件。

#### SDK/VSIX 版本不一致

##### 错误码/代码

SDK/VSIX 版本不一致

##### 行为与约束

VERSION、package.json、VSIX 清单或 SDK index 不一致；运行 version-sync 并重新打包。

#### 扩展未注册

##### 错误码/代码

扩展未注册

##### 行为与约束

运行时找不到类库/module：检查清单是否被构建发现、module_paths 是否正确、是否只改了源码未重新构建。

### 限制与注意

- 普通 check/build 不执行扩展入口，也不 dlopen 扩展；显式构建/导出命令才可能加载原生库。
- BUILD 目录按平台隔离；不同系统/架构的对象、动态库和发布包不能共用。
- 测试统一使用 *.test.ws 与 ws test/bench --project DIR；不要手工把测试文件塞进生产搜索路径。
- 清理生成物不得误删业务源码、SDK 或用户自定义输出目录。

### 具体示例

#### 完整验证链路

##### 标题

完整验证链路

##### 适用语言/范围

sh

##### 错误码/代码

```sh
make
make language-sdk
make stubs docs
make check-stubs check-docs
make test-lualib
make test-framework-extensions
```

#### 只构建原生扩展

##### 标题

只构建原生扩展

##### 适用语言/范围

sh

##### 错误码/代码

```sh
WS=$(make -s print-ws-path)
python3 tools/build_framework_modules.py --binary "$WS" --build "$(make -s print-build-dir)"
```

### 实现来源

Makefile

### 源码溯源

- `Makefile`；SHA-256 `7be7f5901816335d1a624b285924482a838194bb3d468c79c0241b59706d1b97`；[实现归属](http://127.0.0.1:8770/p/ws/?node=build)。


