# 热更新语义实验模型

内部 Lua 解释器运行的 ws.hot_model；验证引用/状态/发布/回收语义，不作为生产热更新 API。

系统：热更新实验系统；公开名称：ws.hot_model（实验）。

M0 可执行语义模型，运行在独立测试解释器中，不是 ws 业务运行时的正式热更新 API。使用前在仓库根目录执行 make build/<platform>/tools/lua，示例脚本通过 package.path = "lualib/?.lua;" .. package.path 加载。 Lua兼容片段未逐条独立严格WS类型检查；完整WS业务示例与构建方式见examples/README.md。

## 实现范围

experimental：23 项。完整逐项契约见本模块所附功能文档。

功能状态按当前 API 数据保留；implemented 表示该入口已存在，仍需阅读其限制（例如热更新端点可以明确返回不支持），不表示全部架构目标已落地。

## 功能目录

- [hot_model.new](http://127.0.0.1:8770/p/ws/?node=model&document=contracts-model-1#module-documents) — 创建一个独立的实验 Realm。（experimental）
- [Realm:publication](http://127.0.0.1:8770/p/ws/?node=model&document=contracts-model-1#module-documents) — 读取当前模型发布号。（experimental）
- [Realm:new_environment](http://127.0.0.1:8770/p/ws/?node=model&document=contracts-model-1#module-documents) — 为一个工厂实例创建独立的 Cell 环境。（experimental）
- [Realm:cell](http://127.0.0.1:8770/p/ws/?node=model&document=contracts-model-1#module-documents) — 取得指定环境中的真实 Cell 存储对象。（experimental）
- [Cell.value](http://127.0.0.1:8770/p/ws/?node=model&document=contracts-model-2#module-documents) — 读取或修改 Cell 当前保存的业务值。（experimental）
- [Realm:ref](http://127.0.0.1:8770/p/ws/?node=model&document=contracts-model-3#module-documents) — 取得可调用的稳定函数引用。（experimental）
- [ModelFunctionRef(...)](http://127.0.0.1:8770/p/ws/?node=model&document=contracts-model-2#module-documents) — 以普通调用语法执行模型函数引用。（experimental）
- [Realm:script](http://127.0.0.1:8770/p/ws/?node=model&document=contracts-model-3#module-documents) — 取得稳定的模型脚本导出引用。（experimental）
- [ModelScriptRef[field]](http://127.0.0.1:8770/p/ws/?node=model&document=contracts-model-2#module-documents) — 按执行上下文读取脚本导出槽。（experimental）
- [Realm:call](http://127.0.0.1:8770/p/ws/?node=model&document=contracts-model-7#module-documents) — 执行引用，普通嵌套调用沿用当前段。（experimental）
- [Realm:entry](http://127.0.0.1:8770/p/ws/?node=model&document=contracts-model-7#module-documents) — 无条件建立当前版本的独立入口段。（experimental）
- [Context:call](http://127.0.0.1:8770/p/ws/?node=model&document=contracts-model-6#module-documents) — 在当前固定段内调用函数，字符串形式沿用当前环境。（experimental）
- [Context:script](http://127.0.0.1:8770/p/ws/?node=model&document=contracts-model-6#module-documents) — 读取本段已捕获的脚本导出。（experimental）
- [Context:cell](http://127.0.0.1:8770/p/ws/?node=model&document=contracts-model-6#module-documents) — 访问当前函数明确声明的捕获 Cell。（experimental）
- [Realm:prepare](http://127.0.0.1:8770/p/ws/?node=model&document=contracts-model-5#module-documents) — 验证并封存一个模型批次，不执行候选 body。（experimental）
- [Realm:plan](http://127.0.0.1:8770/p/ws/?node=model&document=contracts-model-5#module-documents) — 检查活引用环境并产生带世代的提交计划。（experimental）
- [Realm:commit](http://127.0.0.1:8770/p/ws/?node=model&document=contracts-model-5#module-documents) — 核验基线、引用世代和环境后发布整个模型批次。（experimental）
- [Realm:abort](http://127.0.0.1:8770/p/ws/?node=model&document=contracts-model-5#module-documents) — 中止未提交的候选并释放准备图。（experimental）
- [Realm:callback](http://127.0.0.1:8770/p/ws/?node=model&document=contracts-model-4#module-documents) — 登记独立入口或显式固定版本回调。（experimental）
- [Callback:fire](http://127.0.0.1:8770/p/ws/?node=model&document=contracts-model-4#module-documents) — 将回调作为独立执行段触发。（experimental）
- [Callback:migrate](http://127.0.0.1:8770/p/ws/?node=model&document=contracts-model-4#module-documents) — 让固定回调重新捕获当前入口依赖。（experimental）
- [Callback:release](http://127.0.0.1:8770/p/ws/?node=model&document=contracts-model-4#module-documents) — 释放回调保存的入口引用和固定依赖。（experimental）
- [Realm:diagnostics](http://127.0.0.1:8770/p/ws/?node=model&document=contracts-model-8#module-documents) — 查询模型当前目录及真实模型持有摘要。（experimental）