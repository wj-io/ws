日志控制与配置文件样例

在仓库根目录运行：

```sh
WS=$(make -s print-ws-path)
make
python3 tools/build_examples.py --only log_controls
"$WS" examples/log_controls/runtime.ws
```

默认读取 `logging.yaml`，演示同一源码位置洪泛限流、抑制摘要、临时屏蔽到期、按名开关、运行时覆盖与恢复文件基线。看到 `LOG_CONTROLS_OK` 即完成；默认约 160 毫秒退出。日志定时器不会让已无业务任务的短进程继续运行，退出前会尝试写一次待汇总摘要。

`logging.ini` 提供同样配置；运行 `build/<platform>/bin/ws examples/log_controls/runtime_ini.ws` 即可使用。框架按 `.yaml`/`.yml` 或 `.ini`/`.conf` 扩展名选择解析器。配置文件路径相对 `runtime.ws` 所在目录；文件日志输出路径仍相对 ws 的工作目录，目录需预先创建。

观察运行中重载时，运行：

```sh
WS=$(make -s print-ws-path)
"$WS" examples/log_controls/runtime_watch.ws
```

它在短演示之后额外运行 20 秒。此时编辑 `logging.yaml` 的 `level` 或 `rate_limit` 字段，框架每 1000 毫秒检查一次文件变化。成功加载增加 `config_version`；语法、类型、范围或输出文件验证失败保留旧配置并输出诊断。修改为 `warn`/`error` 后 `audit` 的 info 记录也会被总等级过滤。退出前请将文件改回 `info`，以便下次完整运行样例。

配置顺序为内置默认 → 文件基线 → 运行时覆盖。`set_level`、其他 setter 和 `configure` 只调整运行时覆盖，文件重载保持这些覆盖；`reset()` 清全部覆盖。临时 `mute` 使用独立的单调时钟期限，不受重载和 reset 影响。所有配置均为进程共享，module VM 重启不会清除；本样例不修改配置文件本身。

`audit` 显式豁免位置限流，仍受开关、等级和临时 mute 约束。位置键由日志名、相对源码路径、行号和等级组成；容量用尽后新位置共用受限的 overflow 桶，不能通过不断更换名字绕过。`suppressed` 是累计洪泛拒绝数，`summaries` 为成功输出的汇总行数。
