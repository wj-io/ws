来源为项目协作约定快照；与当前 API/源码有时间差时，以实现功能节点的明确现状说明为准。尤其 Web 限时采集/函数指标现已实现。

## 清理生成物

- 默认`make clean`（未显式设置`BUILD`）和`make clean-all`清理全项目标准生成物：整个根`build/`，包括legacy布局、所有平台、sanitizer、共享examples、报告和发布包；以及`clib/<library>/build`与`build-*`独立构建目录。`clean-all`忽略`BUILD`选择。
- 显式`make clean BUILD=DIR`只清理项目`build/`树内的精确DIR，环境显式设置也算覆盖；`make clean-current`只清理当前选定BUILD，默认本机平台目录。不要把定点清理误写成全项目清理。
- 全项目清理可移除仓库内`.ws-build`、`.ws-test`、`.ws-gen`、`.ws-run`，前提是其正规`.ws-build-root`标记与对应项目根匹配；同名未知目录保留。Python`__pycache__`只清直接`.pyc`和空目录，未知内容保留。
- 默认重启缓存`project/.ws-restart/<definition>`只逐叶清理：必须有正规`.ws-build-root`且精确匹配真实project根；未知/错误marker、符号链接与未知内容保留。只在清过登记叶缓存后剪除最终为空的`.ws-restart`父目录。自定义`restart_sources.build_root`不被额外扫描删除，除非它本来位于标准ROOT/build生成树；不能把可信输出配置泛化成任意路径的删除授权。
- 保留`language/sdk`、`stubs`、HTML/data/assets与所有源码，包括`ws gen`产出的业务源码和未跟踪的新扩展文件。清理不是`git clean`，不得将所有ignored/untracked文件视作可删产物，也不扫描删除任意用户`--out`、`--report-dir`或临时路径。
- 不跟随符号链接删除目标；真实删除错误必须报告并非零退出，不能用`ignore_errors`伪装清理成功。清理语义变更同步README、API文档及对应回归。

