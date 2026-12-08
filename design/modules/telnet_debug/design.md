# Telnet 系统管理终端

按需真实系统 module、默认回环 32323、配置合并、认证/命令/help、业务工具与有界历史。

系统：Telnet调试终端；公开名称：ws.telnet_debug内置系统module。

通过WS NIO实现的内置系统管理终端；可信内置来源自动授权，默认loopback，统计默认关闭。

## 实现范围

implemented：9 项。完整逐项契约见本模块所附功能文档。

功能状态按当前 API 数据保留；implemented 表示该入口已存在，仍需阅读其限制（例如热更新端点可以明确返回不支持），不表示全部架构目标已落地。

## 功能目录

- [ws.telnet_debug](http://127.0.0.1:8770/p/ws/?node=telnet_debug&document=contracts-telnet_debug-3#module-documents) — 按需启动内置Telnet管理终端。（implemented）
- [telnet_debug 启动INFO日志](http://127.0.0.1:8770/p/ws/?node=telnet_debug&document=contracts-telnet_debug-1#module-documents) — 监听成功后通过ws.log记录实际地址和端口。（implemented）
- [telnet_debug commands](http://127.0.0.1:8770/p/ws/?node=telnet_debug&document=contracts-telnet_debug-2#module-documents) — 通过终端查看实例并管理其生命周期。（implemented）
- [telnet_debug help](http://127.0.0.1:8770/p/ws/?node=telnet_debug&document=contracts-telnet_debug-2#module-documents) — 查看命令总览或单个命令的详细说明。（implemented）
- [telnet_debug stats](http://127.0.0.1:8770/p/ws/?node=telnet_debug&document=contracts-telnet_debug-2#module-documents) — 显式控制额外统计，默认关闭。（implemented）
- [telnet_debug log](http://127.0.0.1:8770/p/ws/?node=telnet_debug&document=contracts-telnet_debug-2#module-documents) — 在终端管理进程日志状态和配置。（implemented）
- [telnet_debug exec](http://127.0.0.1:8770/p/ws/?node=telnet_debug&document=contracts-telnet_debug-2#module-documents) — 在指定业务module VM中运行WS脚本。（implemented）
- [telnet_debug line protocol](http://127.0.0.1:8770/p/ws/?node=telnet_debug&document=contracts-telnet_debug-2#module-documents) — 支持普通Telnet客户端和有界行模式输入。（implemented）
- [telnet_debug tools/history](http://127.0.0.1:8770/p/ws/?node=telnet_debug&document=contracts-telnet_debug-4#module-documents) — 共享业务工具入口及会话命令历史。（implemented）