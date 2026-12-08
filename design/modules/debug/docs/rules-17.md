来源为项目协作约定快照；与当前 API/源码有时间差时，以实现功能节点的明确现状说明为准。尤其 Web 限时采集/函数指标现已实现。

## 统一业务调试工具

- `ws.debug.register/unregister` 在业务所属VM登记回调与参数/声明式页面，目录独立于调试监听；不自动启动服务、不授予管理权限。每VM16工具、每工具32命令/每命令16参数，元数据128KiB，参数wire64KiB、目录查询1MiB。回调不跨VM传递；目录与参数/结果为codec快照。
- `ws.debug.list/call` 仅管理授权实例可用；call必须携带精确expected_incarnation并复用原生管理任务预算，不生成或执行拼接源码，不走业务dispatch。关闭VM自动撤销，重启重新注册；有副作用命令要求confirmed，超时不保证撤销副作用，不重试。错误日志只保留安全摘要与有界累计计数，日志失败有界宿主兜底。
- Telnet通过tools/tool使用统一功能；Web业务工具页自动表单及metrics/table/form/json布局。自定义HTML/JS资源包未实现，不向主后台注入脚本。HTTP入口继续认证与Host/Origin/请求头检查，MQ不能冒充管理HTTP；页面绑定目录快照世代，实际失败进入持久错误对话框。
- Telnet历史每连接100条/64KiB、不落盘、不保存auth与exec源码；上下键支持分包CSI/SS3、草稿恢复，history clear清理。字符模式通过ECHO/SGA协商，普通输出仍转义控制字符，固定编辑序列原样发送。注册、调用、关闭及永久OOM资源回收变更须维护对应端到端与故障注入验证。

