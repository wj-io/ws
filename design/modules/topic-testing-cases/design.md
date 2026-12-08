# 用例、基准与断言

业务测试与 benchmark的功能主题。逐项契约保留在所属模块文档，本节点用于按职责导航。

## 功能与契约

- [test.suite](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-3#module-documents)：声明具名的正确性测试和基准测试。（implemented）
  `test.suite(spec) → Suite`
- [test.case](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-3#module-documents)：构造一条测试，函数在真实 managed task 中执行。（implemented）
  `test.case(name, fn [, options]) → Case`
- [test.bench](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-1#module-documents)：声明同步短操作或真实RPC闭环场景。（implemented）
  `test.bench(name, fn [, options]) → Benchmark`
- [t:eq](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-4#module-documents)：使用raw equality比较值；不调用__eq。（implemented）
  `t:eq(actual, expected [, message])`
- [t:deep_eq](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-4#module-documents)：原始数据深比较，支持环；不触发__index/__eq等元方法。（implemented）
  `t:deep_eq(actual, expected [, message])`
- [t:truthy](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-4#module-documents)：按Lua真值检查，只有false/nil失败。（implemented）
  `t:truthy(value [, message])`
- [t:raises](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-4#module-documents)：检查普通业务异常，可指定字面子串；不消除已有测试失败。（implemented）
  `t:raises(fn [, contains]) → error_value`
- [t:fail](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-4#module-documents)：显式记录sticky断言失败并抛错。（implemented）
  `t:fail(message)`
- [t:skip](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-4#module-documents)：动态跳过当前执行体，仍清理；不会覆盖此前的失败。（implemented）
  `t:skip(reason)`
- [t:defer](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-4#module-documents)：登记LIFO清理，单条清理失败不会阻止其余项。（implemented）
  `t:defer(fn)`
- [t:eventually](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-4#module-documents)：在单调时间预算内轮询不yield的状态谓词。（implemented）
  `t:eventually(predicate [, options])`
- [t:mock_import](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-4#module-documents)：unit setup首次导入前替换当前VM内可访问的源码依赖。（implemented）
  `t:mock_import(name, replacement)`
- [t:write_file](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-4#module-documents)：原子替换case临时配置目录中的文件。（implemented）
  `t:write_file(relative_path, bytes)`

## 完整文档

- [业务测试与 benchmark：用例声明（文档 3）](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-3#module-documents)
- [业务测试与 benchmark：基准声明](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-1#module-documents)
- [业务测试与 benchmark：断言与辅助（文档 4）](http://127.0.0.1:8770/p/ws/?node=testing&document=contracts-testing-4#module-documents)