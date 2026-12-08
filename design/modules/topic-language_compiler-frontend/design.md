# 前端与编辑器接口

WS 检查与编译的功能主题。逐项契约保留在所属模块文档，本节点用于按职责导航。

## 功能与契约

- [ws_compiler_main](http://127.0.0.1:8770/p/ws/?node=language_compiler&document=contracts-language_compiler-2#module-documents)：以check/build语义调用独立的WS编译控制VM，供ws命令分发使用。（internal）
  `int ws_compiler_main(int argc, char **argv, int build);`
- [ws_compiler_print_version](http://127.0.0.1:8770/p/ws/?node=language_compiler&document=contracts-language_compiler-2#module-documents)：输出WS语言、当前核心版本和原始来源信息，不创建编译VM。（internal）
  `void ws_compiler_print_version(void);`
- [ws_compiler_loadfile](http://127.0.0.1:8770/p/ws/?node=language_compiler&document=contracts-language_compiler-2#module-documents)：将可信.ws配置隔离编译并在调用方state上装载函数，兼容Lua文本文件；不执行该函数。（internal）
  `int ws_compiler_loadfile(lua_State *L, const char *path);`
- [ws_compiler_build_project](http://127.0.0.1:8770/p/ws/?node=language_compiler&document=contracts-language_compiler-2#module-documents)：静默检查并发布隔离构建，供测试和生成命令调用。（internal）
  `int ws_compiler_build_project(const char *project, const char *out, const char *const *entries, size_t count, const char *profile, char *error, size_t error_size);`
- [ws_compiler_build_project_report](http://127.0.0.1:8770/p/ws/?node=language_compiler&document=contracts-language_compiler-2#module-documents)：隔离构建并返回由调用者释放的编译JSON报告。（internal）
  `int ws_compiler_build_project_report(const char *project, const char *out, const char *const *entries, size_t count, const char *profile, char **report_json, size_t *report_size, char *error, size_t error_size);`
- [WsGenDirectiveCallback](http://127.0.0.1:8770/p/ws/?node=language_compiler&document=contracts-language_compiler-2#module-documents)：接收源文件中真实行首--ws:gen的原始命令字节。（internal）
  `typedef int (*WsGenDirectiveCallback)(void *context, unsigned line, const char *command, size_t size);`
- [ws_compiler_scan_gen_directives](http://127.0.0.1:8770/p/ws/?node=language_compiler&document=contracts-language_compiler-2#module-documents)：通过共享有界词法扫描器发现真实--ws:gen指令。（internal）
  `int ws_compiler_scan_gen_directives(const char *source, size_t size, WsGenDirectiveCallback callback, void *context, char *error, size_t error_size);`
- [VSCode源码导航与文档注释](http://127.0.0.1:8770/p/ws/?node=language_compiler&document=contracts-language_compiler-5#module-documents)：按源码作用域和静态导入导航到WS函数、类型、字段及SDK声明，读取EmmyLua风格文档。（implemented）
  `F12 / Peek Definition; Outline; Go to Symbol; Find References; Hover; Signature Help`

## 完整文档

- [WS 检查与编译：内部 C 接口（文档 2）](http://127.0.0.1:8770/p/ws/?node=language_compiler&document=contracts-language_compiler-2#module-documents)
- [WS 检查与编译：编辑器（文档 5）](http://127.0.0.1:8770/p/ws/?node=language_compiler&document=contracts-language_compiler-5#module-documents)