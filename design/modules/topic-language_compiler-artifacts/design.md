# 编译产物与捕获边界

WS 检查与编译的功能主题。逐项契约保留在所属模块文档，本节点用于按职责导航。

## 功能与契约

- [WS generation 与 .ws-build.json](http://127.0.0.1:8770/p/ws/?node=language_compiler&document=contracts-language_compiler-3#module-documents)：说明编译输出的目录所有权、内容身份、依赖和来源记录。（implemented）
  `OUT/{.ws-build-root,.ws-generations/BUILD_ID/.ws-build.json,current}`
- [编译资源与捕获边界](http://127.0.0.1:8770/p/ws/?node=language_compiler&document=contracts-language_compiler-1#module-documents)：给出控制 VM、源捕获与生成物的独立限制，避免将 Lua 配额误解为进程资源上限。（implemented）
  `WS compiler snapshot and control-VM budgets`

## 完整文档

- [WS 检查与编译：生成物与生命周期（文档 3）](http://127.0.0.1:8770/p/ws/?node=language_compiler&document=contracts-language_compiler-3#module-documents)
- [WS 检查与编译：构建约束](http://127.0.0.1:8770/p/ws/?node=language_compiler&document=contracts-language_compiler-1#module-documents)