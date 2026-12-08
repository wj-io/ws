# C/WS 具名 module 与 SDK：命令行

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws native export` — 从实际SDK描述符显式导出类型声明与受控RPC代理。（implemented）

---

## ws native export

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-export`。

### 名称

ws native export

### 完整签名

ws native export LIBRARY --out DIR

### 分类

命令行

### 用途

从实际SDK描述符显式导出类型声明与受控RPC代理。

### 行为与约束

- 此命令会加载可信C库读取descriptor，库构造器可能执行；普通ws check/build不会执行该命令、加载动态库或隐式生成接口。
- 输出固定interface.wd、client.ws、package.wd和schema.json。client.connect(target)通过__ws_native_contract MQ握手校验契约ID；生成方法使用普通dot调用并走module.call，不直接调用别的VM函数。
- 新建/空输出目录使用完整stage发布；已有四文件字节完全相同允许幂等，其余差异/额外文件拒绝且保留。更新接口须使用新的导出目录，再审查整体替换。

### 实现状态

implemented

### 适用语言/范围

sh

### 实现来源

src/native/ws_native.h

### 参数

#### LIBRARY

##### 名称

LIBRARY

##### 类型

path

##### 必填

true

##### 行为与约束

实际共享库路径；必须提供兼容WSNativeABIv1的入口。

#### --out DIR

##### 名称

--out DIR

##### 类型

path

##### 必填

true

##### 行为与约束

导出目录，不能覆盖无关/不同内容。

### 返回值

#### exit_code

##### 名称

exit_code

##### 类型

integer

##### 行为与约束

0成功；1加载/校验/导出失败；2参数错误。

### 失败方式

#### NATIVE_* / host error

##### 错误码/代码

NATIVE_* / host error

##### 行为与约束

参数、ABI、描述符、类型或生命周期错误按对应阶段报告；原生致命错误不能在同进程安全恢复。host访问/分配错误会中止当前受保护Task。

### 限制与注意

- .wd只提供声明，C binding仍由共享库实现；schema是契约而非C内存布局自动反射。
- 原生schema支持boolean/integer/number/string/ByteBuf/any/nil、具名record、T[]、{string:T}及后缀?；record值不允许未知字段，数组必须稠密，验证有深度/节点预算。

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
"$WS" native export "$BUILD_DIR/modules/c/counter/module.dylib" --out /tmp/counter-contract-v1
```

### 源码溯源

- `src/native/ws_native.h`；SHA-256 `7482516058cccf796465c516bf00bc64d4e74e7035a6067d682d1ad637101409`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


