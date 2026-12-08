# WS 检查与编译：编辑器

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `VSCode源码导航与文档注释` — 按源码作用域和静态导入导航到WS函数、类型、字段及SDK声明，读取EmmyLua风格文档。（implemented）

---

## VSCode源码导航与文档注释

实现状态：**implemented**；契约来源：`docs/api/data/language_compiler.json`，条目 `vscode-code-navigation`。

### 名称

VSCode源码导航与文档注释

### 完整签名

F12 / Peek Definition; Outline; Go to Symbol; Find References; Hover; Signature Help

### 分类

编辑器

### 用途

按源码作用域和静态导入导航到WS函数、类型、字段及SDK声明，读取EmmyLua风格文档。

### 实现状态

implemented

### 适用语言/范围

VSCode

### 实现来源

extensions/ws-language/navigation.js

### 行为与约束

- WS Language统一插件为.ws/.wd注册定义跳转（F12、Ctrl/Cmd点击、Peek Definition）、文档大纲/文件符号、工作区符号搜索、引用查找、文档内高亮、悬停、成员/局部符号补全和调用参数提示。标准VSCode菜单与快捷键提供入口，不必增加运行时API。
- 词法索引识别局部函数、函数参数、表方法/静态返回表、record/interface/enum/type及字段，保留作用域与遮蔽关系。静态require可跨文件定位；SDK方法可从显式对象类型导航到.wd的成员。字符串和普通注释中的伪函数不作为代码索引。
- 导航读取当前未保存文档；文件新增/修改/删除、配置和工作区变化会失效缓存。所有操作只读源码，不启动业务、不执行require和package.wd、不触发生成器。保存后的编译器诊断仍以磁盘文件为准。
- 跨文件解析使用wsLanguage.projectRoot与最近package.wd，区分.ws实现和.wd类型导入，检查私有owner、歧义路径及测试/生成器文件角色；不能通过任意同名符号搜索绕过这些规则。
- 注释采用相邻连续---摘要与---@param、return、class、field、type、alias、generic、vararg、overload、see、deprecated、private、protected、public、async、nodiscard。补全文档标签、文档片段与---续行可帮助录入；标准SDK声明附有用途、参数、返回和限制说明。
- 显式WS类型为编译器契约，注释是编辑器元信息；注释的private/public不替代package.wd权限。动态require、动态键、无法确定的别名/类型不猜测，完整语义LSP、跨项目重命名和调用层次结构尚未实现。

### 参数

#### wsLanguage.projectRoot

##### 名称

wsLanguage.projectRoot

##### 类型

string

##### 必填

false

##### 默认值

当前文件所属工作区文件夹

##### 行为与约束

编译与静态require解析的项目根，相对路径基于所属工作区；打开仓库示例时设置为examples/ws_language/modules。

#### wsLanguage.profile

##### 名称

wsLanguage.profile

##### 类型

server|test|script

##### 必填

false

##### 默认值

server

##### 行为与约束

沿用编译模式，test互引要求调用者本身为.test.ws；.gen.ws使用工具规则，不把普通业务文件自动变为测试。

#### source document

##### 名称

source document

##### 类型

.ws|.wd

##### 必填

true

##### 行为与约束

本地文件；导航优先当前未保存文本，源码位置使用VSCode UTF-16坐标。

#### documentation

##### 名称

documentation

##### 类型

--- / ---@tag

##### 必填

false

##### 行为与约束

与声明相邻、没有空行隔开的文档块；字符串、长注释和已脱离声明的块不附着到函数。

### 返回值

#### definition / symbols / references

##### 名称

definition / symbols / references

##### 类型

VSCode locations

##### 行为与约束

定位到确定的真实声明；无法静态确定时返回无结果，不以同名猜测代替绑定。

#### hover / signature

##### 名称

hover / signature

##### 类型

VSCode Markdown / SignatureHelp

##### 行为与约束

函数的WS签名、参数说明与返回文档；文档文本不授予可信Markdown执行权限。

### 失败方式

#### no static target

##### 错误码/代码

no static target

##### 行为与约束

导入缺失、私有、路径歧义或动态值无法解析时不返回猜测位置；执行ws check获得编译器的具体诊断。

### 限制与注意

- 索引有文件数量与大小预算，跳过build、vendor、node_modules、隐藏产物和符号链接目录。它用于编辑体验，不是运行时权限或完整类型证明。
- 打包后重新安装按VERSION命名的WS Language VSIX并重新加载VSCode；不需要再安装Lua插件才能导航WS代码。

### 具体示例

#### 使用导航示例

##### 标题

使用导航示例

##### 适用语言/范围

sh

##### 错误码/代码

```sh
make vscode-extension
WS=$(make -s print-ws-path)
"$WS" check --project examples/ws_language/modules client/navigation_demo.ws
# VSCode设置wsLanguage.projectRoot为examples/ws_language/modules
# 打开client/navigation_demo.ws，在navigation.greet或finish上使用F12/Peek Definition。
```

#### EmmyLua风格的WS文档

##### 标题

EmmyLua风格的WS文档

##### 适用语言/范围

ws

##### 错误码/代码

```ws
---计算两个整数的和。
---@param a integer 第一个整数。
---@param b integer 第二个整数。
---@return integer 两数之和。
local function add(a: integer, b: integer): integer
   return a+b
end
return {add=add}
```

### 源码溯源

- `extensions/ws-language/navigation.js`；SHA-256 `f19c8adfd0d83a99a328abed58603a5009e6535dd8bd8adc90decee67248f6cd`；[实现归属](http://127.0.0.1:8770/p/ws/?node=ide)。


