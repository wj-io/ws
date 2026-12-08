# 受控加载器与 WSMP1 来源：构建数据格式

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `WSMP1 来源映射文件` — 将生成Lua摘要、原始WS源码、行映射和绑定来源封存到不可执行sidecar。（implemented）

---

## WSMP1 来源映射文件

实现状态：**implemented**；契约来源：`docs/api/data/loader_provenance.json`，条目 `ws-source-map-format`。

### 名称

WSMP1 来源映射文件

### 完整签名

OUTPUT.lua.wsmap : WSMP1 binary data; source_map_kind="ws-source-map-v1"

### 分类

构建数据格式

### 用途

将生成Lua摘要、原始WS源码、行映射和绑定来源封存到不可执行sidecar。

### 行为与约束

- 文件头为WSMP1换行、64字节生成Lua SHA-256十六进制和换行，再是五个ASCII十进制长度/数量：原始根字节数、WS相对路径字节数、原始文本字节数、生成行数、绑定数，以空格分隔并换行。随后顺序存根、相对路径、原始WS字节。
- 生成行表按每行一个小端uint32保存原始WS行，0表示未知。绑定记录依次为小端uint32的名字字节数、生成起始行、生成终止行，一个kind字节（0=source，1=compiler），再跟名字字节；区间包含两端。
- 加载器仅将它作为数据解析，检查长度、数量、路径、行范围、重复map和生成Lua SHA-256。摘要匹配绑定实际Lua实现，原始WS字节来自同次构建快照；它不是来源授权、代码签名或稳定函数身份。 map必须是普通文件，非阻塞打开以拒绝FIFO；相对路径拒绝DEL等控制字符并验证UTF-8，加载器不执行metadata。

### 参数

#### 单map

##### 名称

单map

##### 类型

bytes

##### 必填

true

##### 行为与约束

最多8MiB；原始WS文本最多4MiB，最多1048576生成行、65536绑定，每名字最多512字节。根/相对路径在平台PATH_MAX内。

#### 所有artifacts

##### 名称

所有artifacts

##### 类型

bytes

##### 必填

true

##### 行为与约束

Lua、package.wd和map合计最多64MiB；manifest单独最多4MiB。

### 返回值

#### 加载后provenance

##### 名称

加载后provenance

##### 类型

immutable loader capture

##### 行为与约束

原始WS路径/字节/行及绑定随所属loader存活；当前磁盘变更不影响它。未知行保持0。

### 失败方式

#### INVALID_SOURCE_MAP

##### 错误码/代码

INVALID_SOURCE_MAP

##### 行为与约束

结构、路径、重复、行范围或生成Lua SHA不匹配时loader创建失败；不执行元数据，不默默降级为假来源。

#### COMPILER_OUTPUT_LIMIT / OUT_OF_MEMORY

##### 错误码/代码

COMPILER_OUTPUT_LIMIT / OUT_OF_MEMORY

##### 行为与约束

编译或捕获资源超限/分配失败；保持已有generation及运行VM。

### 限制与注意

- 单向生成行→原始行映射已实现；断点通过原始行映射存在性验证，不承诺列级或表达式级双向映射。
- sourceMap和变量显示不修改活跃栈帧、不执行用户表达式，也不等于完整热更新。

### 具体示例

#### 构建带WS来源快照的示例

##### 标题

构建带WS来源快照的示例

##### 适用语言/范围

sh

##### 错误码/代码

```sh
WS=$(make -s print-ws-path)
python3 tools/build_examples.py --only demo
# 例如 build/examples/demo/current/room/main.lua.wsmap
"$WS" examples/demo/runtime.ws
```

### 实现状态

implemented

### 适用语言/范围

Binary data

### 实现来源

src/loader/source_map.inc

### 源码溯源

- `src/loader/source_map.inc`；SHA-256 `f3a9d9f6ee70ede4858fd5ec513b0f7ebcf31e65ea3673db41e5de5d67a22d59`；[实现归属](http://127.0.0.1:8770/p/ws/?node=loader_provenance)。


