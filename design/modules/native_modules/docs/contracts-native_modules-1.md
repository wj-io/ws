# C/WS 具名 module 与 SDK：构建工具

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `框架module显式构建` — 显式编译C counter、构建WS counter并核对示例契约。（implemented）

---

## 框架module显式构建

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-framework-build`。

### 名称

框架module显式构建

### 完整签名

python3 tools/build_framework_modules.py [--binary WS] [--build BUILD] [--initialize-contracts]

### 分类

构建工具

### 用途

显式编译C counter、构建WS counter并核对示例契约。

### 行为与约束

- C编译仅使用WS SDK头和host函数表，不链接Lua。macOS产出.dylib，Linux产出.so；不隐式调用make，不访问网络。
- 导出缓存位于BUILD/native-contracts/<库SHA256>-<导出器SHA256前16>/；正常模式只比较authored示例契约，不覆盖。库编译使用源/头/编译器参数内容指纹缓存。
- 工具从CC/CFLAGS/CPPFLAGS/LDFLAGS环境读取argv flags，使用shell=false；不展开项目文本为shell命令。
- 导出器二进制指纹参与缓存目录，避免模板升级在同库SHA目录中触发不可覆盖冲突；authored差异仍需显式审查。

### 实现状态

implemented

### 适用语言/范围

sh

### 实现来源

tools/build_framework_modules.py

### 参数

#### --binary WS

##### 名称

--binary WS

##### 类型

path

##### 必填

false

##### 行为与约束

刚构建的ws可执行文件。

##### 默认值

build/<platform>/bin/ws

#### --build BUILD

##### 名称

--build BUILD

##### 类型

path

##### 必填

false

##### 行为与约束

仓库build/或其子目录。

##### 默认值

build

#### --initialize-contracts

##### 名称

--initialize-contracts

##### 类型

flag

##### 必填

false

##### 行为与约束

显式初始化不存在/空的examples/native_module/modules/contracts；正常构建不得写authored文件。

##### 默认值

false

### 返回值

#### exit_code

##### 名称

exit_code

##### 类型

integer

##### 行为与约束

0成功，1构建/导出/陈旧契约失败，2参数错误。

### 失败方式

#### NATIVE_* / host error

##### 错误码/代码

NATIVE_* / host error

##### 行为与约束

参数、ABI、描述符、类型或生命周期错误按对应阶段报告；原生致命错误不能在同进程安全恢复。host访问/分配错误会中止当前受保护Task。

### 限制与注意



### aliases



### 具体示例

#### 使用样例

##### 标题

使用样例

##### 适用语言/范围

sh

##### 错误码/代码

```sh
BUILD_DIR=$(make -s print-build-dir)
WS=$(make -s print-ws-path)
python3 tools/build_framework_modules.py --binary "$WS" --build "$BUILD_DIR"
```

### 源码溯源

- `tools/build_framework_modules.py`；SHA-256 `013abe4894f6f840ef791a975460c613796ba488283cf411645bf03251948f9e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


