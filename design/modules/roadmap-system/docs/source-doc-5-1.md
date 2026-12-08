> 来源 `docs/todo/todo.md`；SHA-256 `4cd7edab2a134a1c766871b2827ea1dd6acb0af8bac6355feb0e7bcbd45c21f5`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。


## 功能项目

- [x] 日志按源码位置限流，并定时写入过滤量摘要；容量和计数有界。
- [x] 日志立即屏蔽指定时长，到期自动恢复。
- [x] 运行中修改全局/具名日志开关、等级与配置，通过 `ws.log` 或 Web/Telnet 管理后台操作。
- [x] YAML/INI 日志配置文件、自动/手动重载，失败保留旧配置。
- [x] 独立 EmmyLua/LuaLS 声明，自动生成、导出覆盖和过期检查。
- [x] VSCode 统一监听，多个 ws 主动连接；独立 Lua 调试会话、断点、单步及只读变量。
- [x] 完善可恢复 Lua/C/OOM 异常边界；原生致命故障最小诊断后退出，由外部重启。

2026-10-30 已实现并验收，方案及验证记录见 [functional_plan.md](functional_plan.md)。接口见 [HTML API](../api/index.html)，样例见 [日志控制](../../examples/log_controls/README.md) 和 [多进程调试](../../examples/debugging/README.md)。

## WS 语言与自有运行时

2026-11-02 确认：业务语言和开发契约统一使用 WS，保留 Lua 兼容能力；后端沿用 Lua 执行内核，运行时由本项目维护与优化。边界、兼容范围和实施顺序见 [WS 架构决策](../design/ws_language_design.md)。

- [x] WS 首版编译器、`.ws/.wd`、显式 `ws check/build`、SDK、VSCode 语言扩展及 HTML 语言文档。
- [x] 无初始化表达式的基础类型变量默认值，复杂类型保持 nil；编译和执行回归。
- [x] 原始WS快照、WSMP1生成行/绑定来源、真实.ws入口定位、WS日志位置与统一插件WS行调试、只读变量。
- [x] 全部examples源码与配置迁移WS，统一构建，生产/测试代分离及可信配置编译。
- [ ] 完整列/表达式双向映射、稳定ScriptID/FunctionID/VarID，以及按位置控制、采集和报告全链路来源验收（Runtime profiler已接入封存WS定义行范围，完整链路验收继续维护）。
- [ ] 建立 WS 中间表示及稳定 ScriptID/FunctionID/VarID、作用域和捕获元数据；保持原始 WS 源码身份。
- [ ] 按 M2–M4 实现受管理调用、共享 Cell、旧帧/依赖保护、批次发布、兼容迁移和真实回收；热更新不重置已有持久状态。
- [ ] 设计受控 Lua 库桥接；验证兼容入口和原生扩展的具体支持范围。
- [ ] 评估直接生成 VM 执行代码的后端，以现有后端对照验证语义、版本兼容和实际性能。

## 设计项目
[ ] 独立模块 运行时由应用层加载等模块
[ ] (独立模块) 运行时web后台, 通过web查看和管理ws
[ ] 紧急维护手段,支持本机命令行工具, 支持启动时修改为远程模式 支持telnet
[ ] ws框架下 lua包管理机制 参考 go mod

## 讨论项目
[ ] 集群框架


## 待优化项目
### ws conf
[x] 所有成功的 `conf.load/open/reload` 保留原始 section 于进程缓存，其他 VM 通过 `conf.load_section(name,obj)` 按自己的默认值读取；覆盖/删除回退、失败原子性、版本及 OOM 回收已验证。

### module telnet_debug
[x] telnet_debug / http_debug 启动及重启分别自动读取 `[telnet_debug]` / `[http_debug]`，按默认值 < load args < section 覆盖；缺段沿用前两层，支持 `conf_files` / `--conf` 启动预载，运行中监听和凭证不自动切换。
[x] help按命令列出用途与语法，`help COMMAND` 提供参数、子命令、默认值、前提及使用示例；未认证主题隔离、真实WS回归及API/语言文档已同步。
