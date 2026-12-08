# 检查、构建与机器报告

WS 检查与编译的功能主题。逐项契约保留在所属模块文档，本节点用于按职责导航。

## 功能与契约

- [ws check](http://127.0.0.1:8770/p/ws/?node=language_compiler&document=contracts-language_compiler-4#module-documents)：在独立编译控制 VM 中检查 WS 源码和依赖，不写构建目录，不执行业务入口。（implemented）
  `ws check [--project DIR] [--test | --gen | --script] [--json] [--timeout-ms N] [--max-memory-mb N] [--] [FILE.ws|FILE.wd ...]`
- [ws build](http://127.0.0.1:8770/p/ws/?node=language_compiler&document=contracts-language_compiler-4#module-documents)：全图检查成功后发布一个内容寻址的 Lua generation，并原子更新 current 链接。（implemented）
  `ws build [--project DIR] [--out DIR] [--test | --gen | --script] [--json] [--timeout-ms N] [--max-memory-mb N] [--] [FILE.ws ...]`
- [WS 编译 JSON 报告](http://127.0.0.1:8770/p/ws/?node=language_compiler&document=contracts-language_compiler-6#module-documents)：向编辑器和构建工具输出诊断、版本、候选文件与发布位置。（implemented）
  `ws check|build --json ... → schema_version=1 JSON`

## 完整文档

- [WS 检查与编译：命令行（文档 4）](http://127.0.0.1:8770/p/ws/?node=language_compiler&document=contracts-language_compiler-4#module-documents)
- [WS 检查与编译：机器报告（文档 6）](http://127.0.0.1:8770/p/ws/?node=language_compiler&document=contracts-language_compiler-6#module-documents)