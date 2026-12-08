> 来源 `AGENTS.md`；SHA-256 `f8569695d96ef65ae0c893e15afe58e4144510d9a3bc55329fa60c34276452e0`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。

- `make install` 先完成本机 `native` 构建，再调用 `tools/install_ws.py --build BUILD --prefix PREFIX`。`PREFIX` 默认 `$(HOME)/.local`，可显式覆盖；默认 `make`/`make build` 保持开发构建，不自动写入安装目录。
- 对外版本入口统一为 `PREFIX/share/ws/releases/<VERSION>`，不拼接平台或哈希；该入口相对链接到 `../.builds/<digest>`，内部隐藏目录保存不可变内容快照，保留 `bin/lib/modules` 相对布局。`PREFIX/share/ws/current` 相对链接到 `releases/<VERSION>`，`PREFIX/bin/ws` 相对链接到 `../share/ws/launcher`。受管理的POSIX launcher先取得 `current` 的稳定物理快照绝对路径，再exec其中的 `bin/ws`，保留参数、cwd和PID/信号。文件独立复制，不把入口或运行库链接回源码/build。
- 安装根由 `.ws-install-root.json` 登记，快照由 `.install-manifest.json` 记录版本、平台与内容身份；内容摘要同时用于内部隐藏快照路径。安装前核对源码 `VERSION`、二进制及构建信息的一致性；只切换有完整内容的已验证快照，不覆盖未知文件、目录或非本工具管理的链接。
- 同版本重装与跨版本升级均先准备完整快照，再原子更新版本入口和 `current`；保留旧快照及此前受管理的长目录名安装，避免覆盖既有进程使用的文件。安装动作不重启业务或冒充热更新。运行时依据固定物理快照中的真实可执行路径寻找配套能力库与系统 module。默认安装独立于项目生成物，清理工具不得扩展扫描到用户安装目录。
- 安装仅包含运行时、动态库和具名 module；外置 SDK/stubs/HTML/VSIX 仍由开发构建生成，不自动安装编辑器插件。安装器不得修改 shell 配置；`PREFIX/bin` 不在 `PATH` 时给出明确提示。

## 清理生成物

- 默认`make clean`（未显式设置`BUILD`）和`make clean-all`清理全项目标准生成物：整个根`build/`，包括legacy布局、所有平台、sanitizer、共享examples、报告和发布包；以及`clib/<library>/build`与`build-*`独立构建目录。`clean-all`忽略`BUILD`选择。
- 显式`make clean BUILD=DIR`只清理项目`build/`树内的精确DIR，环境显式设置也算覆盖；`make clean-current`只清理当前选定BUILD，默认本机平台目录。不要把定点清理误写成全项目清理。
- 全项目清理可移除仓库内`.ws-build`、`.ws-test`、`.ws-gen`、`.ws-run`，前提是其正规`.ws-build-root`标记与对应项目根匹配；同名未知目录保留。Python`__pycache__`只清直接`.pyc`和空目录，未知内容保留。
- 默认重启缓存`project/.ws-restart/<definition>`只逐叶清理：必须有正规`.ws-build-root`且精确匹配真实project根；未知/错误marker、符号链接与未知内容保留。只在清过登记叶缓存后剪除最终为空的`.ws-restart`父目录。自定义`restart_sources.build_root`不被额外扫描删除，除非它本来位于标准ROOT/build生成树；不能把可信输出配置泛化成任意路径的删除授权。
- 保留`language/sdk`、`stubs`、HTML/data/assets与所有源码，包括`ws gen`产出的业务源码和未跟踪的新扩展文件。清理不是`git clean`，不得将所有ignored/untracked文件视作可删产物，也不扫描删除任意用户`--out`、`--report-dir`或临时路径。
- 不跟随符号链接删除目标；真实删除错误必须报告并非零退出，不能用`ignore_errors`伪装清理成功。清理语义变更同步README、API文档及对应回归。

## 统一业务调试工具

- `ws.debug.register/unregister` 在业务所属VM登记回调与参数/声明式页面，目录独立于调试监听；不自动启动服务、不授予管理权限。每VM16工具、每工具32命令/每命令16参数，元数据128KiB，参数wire64KiB、目录查询1MiB。回调不跨VM传递；目录与参数/结果为codec快照。
- `ws.debug.list/call` 仅管理授权实例可用；call必须携带精确expected_incarnation并复用原生管理任务预算，不生成或执行拼接源码，不走业务dispatch。关闭VM自动撤销，重启重新注册；有副作用命令要求confirmed，超时不保证撤销副作用，不重试。错误日志只保留安全摘要与有界累计计数，日志失败有界宿主兜底。
- Telnet通过tools/tool使用统一功能；Web业务工具页自动表单及metrics/table/form/json布局。自定义HTML/JS资源包未实现，不向主后台注入脚本。HTTP入口继续认证与Host/Origin/请求头检查，MQ不能冒充管理HTTP；页面绑定目录快照世代，实际失败进入持久错误对话框。
- Telnet历史每连接100条/64KiB、不落盘、不保存auth与exec源码；上下键支持分包CSI/SS3、草稿恢复，history clear清理。字符模式通过ECHO/SGA协商，普通输出仍转义控制字符，固定编辑序列原样发送。注册、调用、关闭及永久OOM资源回收变更须维护对应端到端与故障注入验证。

## 运行时源码准备与缓存

- 开发者发行WS/WD/package.wd与业务资源，source_root/module_paths.ws指向源码；普通启动、module.load/start/spawn与源码restart共用独立编译器和不可变代码代，不要求预构建Lua。显式编译代与Lua兼容契约保留，ws check/build仍用于可选预检/高级显式输出，普通服务不执行gen指令。
- 私有缓存优先级CLI --cache-dir > root cache.directory（相对CONFIG）> WS_CACHE_DIR > OS用户缓存。缓存与WS项目目录不相互包含；键绑定双次捕获的WS/WD/package源字节、入口、profile、编译器/SDK/catalog及VM/Host构建身份，验证代码代内容与映射后复用，损坏重建，新源码失败不回退旧缓存。
- 每Runtime单槽初始准备队列，LOADING保留名称和incarnation；工作线程不访问业务堆，只传复制路径/独立结果，提交及VM建立在调度边界。stop取消候选不得复活；源码restart仍旧READY准备失败保留、成功安全关闭后新init。测试运行器继续使用封存测试代，不走生产自动源码编译。
- 活跃VM/候选持有跨进程flock pin；清理不等待或强删使用中版本，只操作有所有权标记的条目，不跟随链接。启动日志/配置完成后有界清理，默认30天/1GiB代码内容全局估算配额、扫描128/删除16/25ms软预算，IO系统调用不可抢占，容量是全局代码内容账本估计而非实际磁盘硬限额。失败ERROR但缓存可用时不终止启动；底层ws_cache_prune保留部分结果，admin.cache_prune由管理任务yield等待后台工作，取消不回滚删除，无常驻线程。
