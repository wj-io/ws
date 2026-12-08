> 来源 `examples/log_controls/README.md`；SHA-256 `cbc1a3c5b19c237ed6aa5b3ac5cb98c044aaf82e5465fb609e1f792569f993ee`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。

日志控制与配置文件样例

在仓库根目录运行：

```sh
WS=$(make -s print-ws-path)
make
python3 tools/build_examples.py --only log_controls
"$WS" examples/log_controls/runtime.ws
```

通过 `conf_files` 预载 `logging.yaml` 的 `[log]` 段，演示同一源码位置洪泛限流、抑制摘要、临时屏蔽到期、按名开关、运行时覆盖与恢复文件基线。看到 `LOG_CONTROLS_OK` 即完成；默认约 160 毫秒退出。日志定时器不会让已无业务任务的短进程继续运行，退出前会尝试写一次待汇总摘要。

`logging.ini` 提供同样配置；运行 `build/<platform>/bin/ws examples/log_controls/runtime_ini.ws` 即可使用。框架按 `.yaml`/`.yml` 或 `.ini`/`.conf` 扩展名选择解析器。配置文件路径相对 `runtime.ws` 所在目录；文件日志输出路径仍相对 ws 的工作目录，缺失的输出目录会自动递归创建。

`runtime.ws` / `runtime_ini.ws` 使用 `conf_files` 统一预载文件，然后日志组件读取全局 `[log]` 段。YAML 使用顶层 `log:` 映射；INI 使用 `[log]`。文件路径相对运行配置目录；日志输出路径仍相对进程 cwd。段缺失采用内置默认，非法字段或输出准备失败在业务入口执行前终止启动。

`runtime_watch.ws` 是保留运行20秒的配置观察样例名称，不会自动监听文件。直接编辑文件或更新全局缓存不会自动改变日志；需要先由 `ws.conf.open/reload` 接受新配置，再通过管理后台的重载基线（`admin.log({op="reload"})`）显式应用已接受的 `[log]`。单独重载日志不读磁盘。

配置顺序为内置默认 → 已应用的 `[log]` 基线 → 运行时覆盖。setter 和 `configure` 只调整运行时覆盖；`reset()` 清除覆盖，恢复最近成功应用的基线。显式重载基线保留运行时覆盖和临时 mute 截止时间。文件/全局缓存提交与日志应用是两个操作，日志验证失败不撤销已经接受的配置段，但旧日志设置保持不变。

`audit` 显式豁免位置限流，仍受开关、等级和临时 mute 约束。位置键由日志名、相对源码路径、行号和等级组成；容量用尽后新位置共用受限的 overflow 桶，不能通过不断更换名字绕过。`suppressed` 是累计洪泛拒绝数，`summaries` 为成功输出的汇总行数。

默认把日志写入进程 cwd 下的 `logs/service/service.log`，目录自动创建。`interval=day` 在新日历日首条写入前滚动，`max_bytes=104857600` 为100 MiB分卷阈值，`max_files=100` 限归档数，`max_age_days=14` 删除mtime达到14天的数字归档；数量与年龄任一超限即清理。归档名为 `service.log.1`、`.2` 等；清理由实际写入触发，无写入时不单独定时清理。单条记录不拆分，超过阈值的单条可独占超限文件。

文件输出与附加 console 独立配置：示例设置 `console.enabled=true` 和 `console.stream=stderr`，同一条日志同时写文件及终端。设置 `console.enabled=false` 可关闭终端副本，不改变文件输出；单独使用 `output.type=file` 时附加 console 默认关闭。两边共享开关/等级/mute/限流与一次渲染；部分目标失败时另一边可能已写入，普通日志不自动重试。
