# C/WS 具名 module 与 SDK：启动配置

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `module_paths` — 配置目录module的两个显式搜索根。（implemented）
- `native_library` — 在可信运行配置中声明原生module。（implemented）

---

## module_paths

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-module-paths`。

### 名称

module_paths

### 完整签名

return {module_paths={c=DIR,ws=DIR}}

### 分类

启动配置

### 用途

配置目录module的两个显式搜索根。

### 行为与约束

- 相对路径基于运行配置目录，启动时规范化；默认根取当前ws二进制目录的../modules/c及../modules/ws，不从工作目录寻找。
- c.<base>只映射cRoot/base/module.dylib（Linux module.so）；ws.<base>只映射wsRoot/base/current里的已构建main入口。保留前缀避免普通定义名冲突。
- 这些搜索根只配置普通目录module；内置系统module ws.telnet_debug使用框架确定的真实WS来源，不能通过module_paths.ws替换后继承管理权限。ws.mysql/ws.redis是系统原生module，使用module_paths.c（默认BINDIR/../modules/c）定位可信原生库。
- 运行时保存最初受信的目录选择路径，重启时重新解析相应catalog/current并捕获新代，而不是永久复用首次realpath的物理目录。只更新指定实例loader；内置系统来源始终限制在固定系统根，不能因刷新取得业务覆盖代码。

### 实现状态

implemented

### 适用语言/范围

WS

### 实现来源

src/runtime.c

### 参数

#### module_paths

##### 名称

module_paths

##### 类型

table|nil

##### 必填

false

##### 行为与约束

可信运行配置子表；省略时使用可执行文件相邻 modules 目录，字段必须指向已构建产物。

##### 默认值

二进制相邻modules目录

#### module_paths.c

##### 名称

module_paths.c

##### 类型

string|nil

##### 必填

false

##### 行为与约束

C模块根目录；共享库只限显式映射。

##### 默认值

BINDIR/../modules/c

#### module_paths.ws

##### 名称

module_paths.ws

##### 类型

string|nil

##### 必填

false

##### 行为与约束

WS已构建module根目录。

##### 默认值

BINDIR/../modules/ws

### 返回值



### 失败方式

#### NATIVE_* / host error

##### 错误码/代码

NATIVE_* / host error

##### 行为与约束

参数、ABI、描述符、类型或生命周期错误按对应阶段报告；原生致命错误不能在同进程安全恢复。host访问/分配错误会中止当前受保护Task。

### 限制与注意

- 示例中的build/macos-arm64为macOS arm64本机路径；其它平台或显式BUILD请按make -s print-build-dir查询值替换。

### aliases



### 具体示例

#### 使用样例

##### 标题

使用样例

##### 适用语言/范围

ws

##### 错误码/代码

```ws
return {
 source_root="modules",
 module_paths={c="build/macos-arm64/modules/c",ws="build/macos-arm64/modules/ws"},
 modules={app={entry_script="app/main.ws"}},start={{name="app"}},
}
```

### 源码溯源

- `src/runtime.c`；SHA-256 `b703391525cdf163a20e110808c5229cec9cafed13e8ee80ed949017ede1e58e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime)。


---

## native_library

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-library-config`。

### 名称

native_library

### 完整签名

modules.NAME = {native_library=PATH, startup_args={...}}

### 分类

启动配置

### 用途

在可信运行配置中声明原生module。

### 行为与约束

- 与entry_script互斥。动态库通过唯一ws_native_module_v1入口返回版本化descriptor；每VM调用create/init，继续使用原有MQ、限额、实例模式与restart策略。
- 同一运行进程中的实例重启继续使用已接受的动态库descriptor和ABI，不换载磁盘上的.so/.dylib；旧Task/VM关闭后destroy原生实例，再以保留的startup_args create/init新实例。首版没有C代码热替换，发布新的原生库须重启宿主进程。

### 实现状态

implemented

### 适用语言/范围

WS

### 实现来源

src/runtime.c

### 参数

#### native_library

##### 名称

native_library

##### 类型

string

##### 必填

true

##### 行为与约束

相对配置目录或绝对共享库路径。

#### entry_script

##### 名称

entry_script

##### 类型

nil

##### 必填

false

##### 行为与约束

设置native_library时不得同时出现。

##### 默认值

不设置

### 返回值



### 失败方式

#### NATIVE_* / host error

##### 错误码/代码

NATIVE_* / host error

##### 行为与约束

参数、ABI、描述符、类型或生命周期错误按对应阶段报告；原生致命错误不能在同进程安全恢复。host访问/分配错误会中止当前受保护Task。

### 限制与注意

- 示例中的build/macos-arm64为macOS arm64本机路径；其它平台或显式BUILD请按make -s print-build-dir查询值替换。
- restart_sources只授权普通.ws入口，拒绝native_library/C定义；重启C实例不能把源码配置转成新的动态库加载权限。

### aliases



### 具体示例

#### 使用样例

##### 标题

使用样例

##### 适用语言/范围

ws

##### 错误码/代码

```ws
return {source_root="modules",modules={
 calc={native_library="build/macos-arm64/modules/c/counter/module.dylib",startup_args={initial=3}},
},start={{name="calc"}}}
```

### 源码溯源

- `src/runtime.c`；SHA-256 `b703391525cdf163a20e110808c5229cec9cafed13e8ee80ed949017ede1e58e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime)。


