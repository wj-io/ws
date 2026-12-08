# 词法、类型与导入检查

类型检查核心维护上下文、关系、特殊函数及 require 文件规则；当前继承 Teal 的 nil 兼容边界，不能宣称严格非空。

## 实现位置

- `src/compiler/core/check/check.lua`
- `src/compiler/core/check/context.lua`
- `src/compiler/core/check/type_checker.lua`
- `src/compiler/core/check/relations.lua`
- `src/compiler/core/check/require_file.lua`

## 完整资料

[实现索引与说明](http://127.0.0.1:8770/p/ws/?node=language_compiler&document=merged-compiler-core-inventory-compiler-core-1#module-documents)。公开契约及失败边界继续由所属模块文档维护。
