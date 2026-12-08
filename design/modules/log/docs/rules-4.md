来源为项目协作约定快照；与当前 API/源码有时间差时，以实现功能节点的明确现状说明为准。尤其 Web 限时采集/函数指标现已实现。

## 日志文件输出

- `console={enabled,stream}` 为全进程独立附加终端，默认 false/stderr，与 output/具名 output 主路由并行。统一过滤和一次渲染，去重相同 stdout/stderr；一端失败仍尝试另一端，普通记录不重试，部分成功返回 nil,error。汇总按目标保存已送达计数，重试不得向成功目标重发旧计数；emitted/summaries按全部目标成功的逻辑记录/批次统计。

- `[log].output` 与 `log.set_output/configure` 使用同一文件输出规则。`filename` 相对进程 cwd，缺失父目录递归创建并遵守 umask；候选字段校验不得创建目录。`interval=day/hour` 在新本地日历周期首条写入前滚动，`max_bytes` 写入前分卷，单条记录不拆分。数字归档族由该输出独占；`max_files` 限数量，`max_age_days`（默认0关闭、最大36500）按mtime/86400秒限年龄，任一超限即清理；年龄清理由实际写入/滚动触发，不另启线程或保持进程存活。配置失败保留旧日志设置，目录创建及已发生的归档移动/删除不承诺回滚。

