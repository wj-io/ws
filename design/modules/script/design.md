# 独立脚本 ws run

自动严格检查/编译指定 WS，保留 cwd 与 arg，不把返回 table 解释为服务配置。

系统：WS 脚本执行系统；公开名称：独立脚本命令。

显式运行指定WS源码，自动严格检查、隔离编译与进程监管；不按服务配置启动。

## 实现范围

implemented：1 项；internal：1 项。完整逐项契约见本模块所附功能文档。

功能状态按当前 API 数据保留；implemented 表示该入口已存在，仍需阅读其限制（例如热更新端点可以明确返回不支持），不表示全部架构目标已落地。

## 功能目录

- [ws run](http://127.0.0.1:8770/p/ws/?node=script&document=contracts-script-1#module-documents) — 自动严格检查并执行一个独立WS脚本，提供文件读写和命令行参数。（implemented）
- [ws_script_main](http://127.0.0.1:8770/p/ws/?node=script&document=contracts-script-2#module-documents) — 同步执行独立脚本命令的编译、子进程运行和回收。（internal）