# 扩展开发与注册流程：添加 VM 内类库

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `类库声明、SDK 与编辑器发布` — 让编译器、SDK 和 VSIX 使用与运行时同一份类库接口，不手改生成文件。（implemented）
- `添加类库（lualib）` — 从目录、清单、实现、声明到构建和 require 的完整步骤。（implemented）

---

## 类库声明、SDK 与编辑器发布

实现状态：**implemented**；契约来源：`docs/api/data/extension_guide.json`，条目 `guide-add-lualib-sdk`。

### 名称

类库声明、SDK 与编辑器发布

### 完整签名

export.declaration → language/sdk/<name>.wd；make language-sdk；make vscode-extension

### 分类

添加 VM 内类库

### 用途

让编译器、SDK 和 VSIX 使用与运行时同一份类库接口，不手改生成文件。

### 行为与约束

- 每个导出项的 declaration 指向包内真实 .wd。生成器按导出名的点分路径发布到 language/sdk，例如 example.native 对应 example/native.wd。
- SDK index.json 同时记录模块、来源和成员位置；编辑器按登记名称提供 require、成员补全、悬浮和跳转。它不等于完整 LSP，也不复制 C 源码、归档或脚本实现。
- 运行 make language-sdk 只更新声明和编辑器索引；make vscode-extension 自动包含同一批声明。make/check-language-sdk 检查版本和过期情况，不会修改源码。
- 新增、修改或删除类库后必须重新生成；catalog 管理的旧声明会被清理，未知手写生成文件继续报错。SDK 的 ws_version 必须与根 VERSION 一致。
- 声明是编译期契约：它不证明 C/Lua 实现与类型一致，也不生成 binding。实现方仍需自己校验参数、返回值和错误。

### 实现状态

implemented

### 适用语言/范围

构建配置

### 参数

#### declaration

##### 名称

declaration

##### 类型

path

##### 必填

true

##### 行为与约束

相对清单目录的 .wd 文件；不能是 package.wd，必须留在包内并真实描述导出接口。

#### make language-sdk

##### 名称

make language-sdk

##### 类型

命令

##### 必填

true

##### 行为与约束

从同一 catalog 重新生成 language/sdk 与 index.json；不执行库入口。

#### make vscode-extension

##### 名称

make vscode-extension

##### 类型

命令

##### 必填

true

##### 行为与约束

打包当前 SDK 与索引进统一 WS Language VSIX；版本必须与 VERSION 一致。

#### make check-language-sdk

##### 名称

make check-language-sdk

##### 类型

命令

##### 必填

true

##### 行为与约束

只检查声明、索引和版本是否过期/冲突，不写文件；提交前与 check-docs 一起运行。

### 返回值



### 失败方式

#### declaration must be a non-metadata .wd

##### 错误码/代码

declaration must be a non-metadata .wd

##### 行为与约束

指到 package.wd、错误后缀或包外路径；改成普通 .wd。

#### duplicate/case-colliding export

##### 错误码/代码

duplicate/case-colliding export

##### 行为与约束

SDK 路径冲突；库名必须唯一且大小写不冲突。

#### check-language-sdk 失败

##### 错误码/代码

check-language-sdk 失败

##### 行为与约束

声明过期、索引不一致或版本不匹配；重新运行生成目标并核对 VERSION。

### 限制与注意

- 不要手改 language/sdk 或生成的 index.json；它们由清单生成。
- 编辑器可以读取未保存文本做只读导航，但编译器检查仍只认保存后的磁盘输入。
- 声明不是运行时实现，也不是授权凭证；新增 .wd 不能让未注册的 C/Lua 代码变成可 require 类库。

### 具体示例

#### 声明文件

##### 标题

声明文件

##### 适用语言/范围

ws

##### 错误码/代码

```ws
local record Codec
   twice: function(value: number): number
end
return Codec
```

#### 生成与检查

##### 标题

生成与检查

##### 适用语言/范围

sh

##### 错误码/代码

```sh
make language-sdk
make vscode-extension
make check-language-sdk
```

### 实现来源

tools/build_ws_language_sdk.py

### 源码溯源

- `tools/build_ws_language_sdk.py`；SHA-256 `08723c19a19efae55c1fcc432dc4ed5b4a8459d8a940f3bcef6e6ab97b3622e2`；[实现归属](http://127.0.0.1:8770/p/ws/?node=sdk)。


---

## 添加类库（lualib）

实现状态：**implemented**；契约来源：`docs/api/data/extension_guide.json`，条目 `guide-add-lualib`。

### 名称

添加类库（lualib）

### 完整签名

lualib/<package>/{library.json, 实现, 声明.wd} → make

### 分类

添加 VM 内类库

### 用途

从目录、清单、实现、声明到构建和 require 的完整步骤。

### 行为与约束

- 在仓库 lualib/ 下建立独立包目录，例如 lualib/mycodec/。普通源码目录不会自动成为公共库；只有被 library.json 显式登记的导出才可用。
- library.json 的 build 只接受结构化路径和参数：sources、archives、include_dirs、cflags、ldflags、system_libraries。所有路径相对清单目录且不能越出包；不展开 shell 通配符，也不执行命令。
- exports 中每一项独立选择 kind=c/ws/lua。C 导出必须提供 entry（luaopen_* 符号）和至少一个 build.sources/archives；WS/Lua 导出提供普通源码文件，不能是 test/gen 文件或 package.lua。
- declaration 必须是真实描述接口的非元数据 .wd。.wd 只提供编译期类型，不会自动生成 C binding，也不证明实现与声明一致。
- profiles 可选 server、test、run、gen、config；省略时允许前四种，配置求值必须显式加入 config。profile 是装载规则，不是沙箱。
- 运行 make 后，C 源码/归档链接进唯一 ws 可执行文件，WS 源码检查后与 Lua 源码一起嵌入；业务用 require("导出名") 直接调用。

### 实现状态

implemented

### 适用语言/范围

构建配置

### 参数

#### 1. 目录

##### 名称

1. 目录

##### 类型

步骤

##### 必填

true

##### 行为与约束

创建 lualib/<package>/，把所有实现、头文件、声明保持在包内；不要用符号链接逃逸。

#### 2. format_version / id

##### 名称

2. format_version / id

##### 类型

步骤

##### 必填

true

##### 行为与约束

format_version 固定为整数 1；id 是 1..80 字节的包唯一标识，大小写不冲突。

#### 3. build

##### 名称

3. build

##### 类型

步骤

##### 必填

false

##### 行为与约束

可选 C 公共设置：sources（.c）、archives（自包含普通 .a）、include_dirs、cflags、ldflags、system_libraries（裸库名）。

#### 4. exports[]

##### 名称

4. exports[]

##### 类型

步骤

##### 必填

true

##### 行为与约束

非空数组。每项有 name（点分库名）、kind、declaration、可选 profiles；C 另需 entry，WS/Lua 另需 source。

#### 5. declaration

##### 名称

5. declaration

##### 类型

步骤

##### 必填

true

##### 行为与约束

指向包内 .wd 文件；不能叫 package.wd。它进入 SDK，供编译器和编辑器使用，不参与运行时装载。

#### 6. profiles

##### 名称

6. profiles

##### 类型

步骤

##### 必填

false

##### 行为与约束

允许加载的环境；省略为 server/test/run/gen。需要配置求值时显式写 config；每次解析只允许一个 profile。

#### 7. make / require

##### 名称

7. make / require

##### 类型

步骤

##### 必填

true

##### 行为与约束

运行 make（或 make native）重新发现清单、构建并合并 SDK；业务在 VM 内 require("导出名")。首次 require 惰性初始化，同 VM 后续调用复用缓存。

### 返回值

#### 导出值

##### 名称

导出值

##### 类型

any

##### 行为与约束

require 返回实现导出的值（通常是 table）；同一 VM 内重复 require 返回同一缓存。不同 module 的 VM 分别初始化，C 全局变量仍进程共享。

### 失败方式

#### reserved/invalid export name

##### 错误码/代码

reserved/invalid export name

##### 行为与约束

导出名覆盖标准库、ws.* 或格式非法；改名后重新生成。

#### duplicate/case-colliding export

##### 错误码/代码

duplicate/case-colliding export

##### 行为与约束

同一清单或跨包出现大小写冲突；库名和 SDK 路径必须唯一。

#### missing directory/file

##### 错误码/代码

missing directory/file

##### 行为与约束

build 或 export 路径不存在、越出包或是符号链接；修正清单，不要依赖未登记目录。

#### thin archive / 架构不匹配

##### 错误码/代码

thin archive / 架构不匹配

##### 行为与约束

archives 必须是自包含普通 .a，匹配目标平台、架构和当前 Lua/WS ABI。

#### LUALIB_NAME_CONFLICT

##### 错误码/代码

LUALIB_NAME_CONFLICT

##### 行为与约束

项目业务源码/声明与已登记库同名；类库不能借调用者身份覆盖业务文件。

#### 初始化失败/循环依赖

##### 错误码/代码

初始化失败/循环依赖

##### 行为与约束

首次 require 时 C luaopen_* 或嵌入脚本报错；失败会清除初始化状态，后续受保护重试仍会重新执行。

### 限制与注意

- 类库没有独立实例名、MQ、队列或自动重启；需要这些能力请改用具名 module。
- 库代码随进程存在，当前不支持在线替换；升级实现必须重新构建并发布 ws。
- C 全局/静态变量是进程共享的；需要每 VM 隔离的状态放到 userdata、闭包 upvalue 或 Lua registry。
- 编译检查只读取 catalog 和 .wd，不调用类库入口；C 全局构造器仍可能在装载时执行。

### 具体示例

#### library.json（三种实现）

##### 标题

library.json（三种实现）

##### 适用语言/范围

json

##### 错误码/代码

```json
{
  "format_version": 1,
  "id": "example",
  "build": {"sources": ["native.c"]},
  "exports": [
    {"name": "example.native", "kind": "c", "entry": "luaopen_example_native", "declaration": "native.wd"},
    {"name": "example.text", "kind": "ws", "source": "text.ws", "declaration": "text.wd"},
    {"name": "example.compat", "kind": "lua", "source": "compat.lua", "declaration": "compat.wd"}
  ]
}
```

#### C 入口使用当前内核头文件

##### 标题

C 入口使用当前内核头文件

##### 适用语言/范围

c

##### 错误码/代码

```c
#include "lua.h"
#include "lauxlib.h"

static int twice(lua_State *L) {
    lua_pushnumber(L, 2 * luaL_checknumber(L, 1));
    return 1;
}

int luaopen_mycodec_core(lua_State *L) {
    luaL_checkversion(L);
    static const luaL_Reg methods[] = {{"twice", twice}, {NULL, NULL}};
    luaL_newlib(L, methods);
    return 1;
}
```

#### 类型声明 mycodec/core.wd

##### 标题

类型声明 mycodec/core.wd

##### 适用语言/范围

ws

##### 错误码/代码

```ws
local record Codec
   twice: function(value: number): number
end
return Codec
```

#### 业务使用

##### 标题

业务使用

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local codec = require("mycodec.core")
print(codec.twice(21))
```

### 实现来源

lualib/README.md

### 源码溯源

- `README.md`；SHA-256 `36d2259c284c3ed7b00ba7989f1d116f967c5ff51c4610a37e2d37bee3ba3a6b`；[实现归属](http://127.0.0.1:8770/p/ws/?node=ws)。
- `lualib/README.md`；SHA-256 `e0cc5b226de0d72e45afb3a692d9f5e5898ccf272c115c08a934568d3121d491`；[实现归属](http://127.0.0.1:8770/p/ws/?node=lualib)。


