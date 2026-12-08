# 内部测试执行桥

业务测试与 benchmark的功能主题。逐项契约保留在所属模块文档，本节点用于按职责导航。

## 功能与契约

- [test._collect / test._run](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-6#module-documents)：可信内置Lua库与C执行器之间的内部方法。（internal）
  `test._collect(suite) / test._run(suite, name, kind)`
- [WsTestHooks](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-6#module-documents)：测试子进程到父watchdog的阶段通知。（internal）
  `struct WsTestHooks { void *context; void (*phase)(void *, const char *, uint64_t); }`
- [ws_runtime_test_execute](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-6#module-documents)：执行一份冻结测试计划并压入结构化结果。（internal）
  `int ws_runtime_test_execute(lua_State *control, int spec, const char *phase, const char *case_name, const WsTestHooks *hooks)`
- [ws_testing_main](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-6#module-documents)：分派test/bench命令的父监督器。（internal）
  `int ws_testing_main(int argc, char **argv, int benchmark)`

## 完整文档

- [业务测试与 benchmark：内部执行桥（文档 6）](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-6#module-documents)