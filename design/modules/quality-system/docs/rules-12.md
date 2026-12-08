来源为项目协作约定快照；与当前 API/源码有时间差时，以实现功能节点的明确现状说明为准。尤其 Web 限时采集/函数指标现已实现。

## 验证与范围

- 代码变更按影响运行对应测试；纯文档变更完成文档检查和页面检查即可，不为可逆文字修改新增镜像测试。
- 保持官方 Lua vendor 基线与锁文件的可追溯性，不直接修改 vendor 或生成的 Lua 构建树。
- Lua 5.5 的外部字符串可能保存创建时的 allocator 函数和上下文，直到后续GC/VM关闭才调用。临时管理脚本预算不能把短生命周期请求指针作为allocator上下文；使用存活至VM关闭之后的稳定上下文，活动预算另用作用域帧切换。验证需覆盖脚本结束后保留字符串、正常业务GC和VM关闭，以及永久OOM下跳过Lua finalizer的原生资源回收。

- 测试统一命名`*.test.ws`，使用`ws test/bench --project DIR`自动发现/隔离构建；保留suite/case与显式报告开关。普通源码即使在test编译中也不能导入测试文件或ws.test；测试互引仍遵守module边界。配置名使用`ws.tests.ws`，避免撞上测试后缀。
- 生成工具可用`*.gen.ws`或WS源码中行首`--ws:gen COMMAND ARGS`声明，由`ws gen`显式发现执行；普通check/build/run/test和保存不得自动执行注释指令。显式`ws run FILE.gen.ws`可以运行指定生成脚本。工具使用独立严格gen profile及进程预算，允许的I/O是可信工具能力，不宣称文件系统沙箱或跨文件回滚。产物`.ws-gen`、`.ws-test`和生产代隔离。

- `--ws:gen`只识别真实代码行首（可space/tab缩进）的精确指令，不把字符串、长字符串、既有注释中的文本或整数除法`//`改成注释。扫描与编译共用`src/compiler/directives.lua`，编译仅mask并保留原始WS字节及行列；不得在check/build阶段执行命令。
- `ws run`是独立脚本模式：自动严格检查/编译指定`.ws`，提供工具标准库及arg，保持调用cwd，不解释返回table为服务配置，不启动module。独立script profile只在没有根声明时于产物合成public，不修改磁盘源码metadata；生产/test profile不得跟随放宽。

- WS编译器核心版本独立于语言版本、Lua执行内核与Teal来源版本。`compiler_core`/`core_version`标识当前维护核心，`core_origin`及兼容`teal_base/teal_commit`仅用于来源追踪；不得把继承实现描述为从零重写。维护源码可直接修改，无需改上游基线哈希；新增/删除核心文件须维护受审查的inventory与回归。
- fork迁移验收必须在实际删除`vendor/teal`后使用全新的BUILD目录构建并运行测试，避免旧bundle/对象文件掩盖残留依赖。历史研究文档的外部Teal实验保留为历史材料，不加入当前构建或测试回退。

