# 具名 module 装载与构建

C/WS 具名 module 与 SDK的功能主题。逐项契约保留在所属模块文档，本节点用于按职责导航。

## 功能与契约

- [module.load](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-6#module-documents)：按目录按需加载C或WS框架module，并等待初始化完成。（implemented）
  `module.load(name[, options]) -> instance_name`
- [module_paths](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-2#module-documents)：配置目录module的两个显式搜索根。（implemented）
  `return {module_paths={c=DIR,ws=DIR}}`
- [native_library](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-2#module-documents)：在可信运行配置中声明原生module。（implemented）
  `modules.NAME = {native_library=PATH, startup_args={...}}`
- [ws native export](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-7#module-documents)：从实际SDK描述符显式导出类型声明与受控RPC代理。（implemented）
  `ws native export LIBRARY --out DIR`
- [框架module显式构建](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-1#module-documents)：显式编译C counter、构建WS counter并核对示例契约。（implemented）
  `python3 tools/build_framework_modules.py [--binary WS] [--build BUILD] [--initialize-contracts]`

## 完整文档

- [C/WS 具名 module 与 SDK：module装载（文档 6）](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-6#module-documents)
- [C/WS 具名 module 与 SDK：启动配置（文档 2）](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-2#module-documents)
- [C/WS 具名 module 与 SDK：命令行（文档 7）](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-7#module-documents)
- [C/WS 具名 module 与 SDK：构建工具](http://127.0.0.1:8770/p/ws/?node=native_modules&document=contracts-native_modules-1#module-documents)