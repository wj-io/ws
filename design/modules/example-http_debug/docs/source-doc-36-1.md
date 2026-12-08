> 来源 `examples/http_debug/README.md`；SHA-256 `9eb88564a53698693f6125685ce1d34153856357aa1e15a85b71948922b5b181`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。

# React Web Debug

本例启动业务 `app`，再通过 `module.load("ws.http_debug")` 显式加载可选的
系统调试 module。HTTP 基础能力由调试 module 自己使用 `ws.http` 提供；
不需要在业务配置里设置 `admin_modules` 或加载独立 HTTP 传输 module。

```sh
WS=$(make -s print-ws-path)
make
python3 tools/build_examples.py --only http_debug
"$WS" examples/http_debug/runtime.ws
```

浏览器打开 <http://127.0.0.1:8081/>。`runtime.ws` 通过 `conf_files` 预载
[`http_debug.yaml`](http_debug.yaml)；应用的 load args 传入 `port=0`，后台启动时
自动读取 `http_debug` section，覆盖为 `8081`，避免与 HTTP 基础组件示例的
`8080` 区分；HTTP Debug自身默认端口为`32324`。缺少该段时沿用load args（本例port=0由系统分配），再缺省才使用框架默认`32324`。
React 静态资源随系统 module 发布，不依赖 CDN，也不要求运行时再启动前端开发服务。
启动 INFO 日志提供实际监听地址和 URL；端口设为 `0` 时查看该日志。

也可直接使用同一份配置启动系统后台：

```sh
"$WS" --conf examples/http_debug/http_debug.yaml --mod http_debug
```

此命令没有运行配置文件，相对 `--conf` 路径按调用 cwd 解释，示例在仓库根执行。
有运行配置时，相对路径按运行配置所在目录解释。普通业务的成功
`conf.load/open/reload` 同样可提供全局 section。合并优先级始终是
**默认值 < 原 load args < section**；重载只更新缓存，重启后台才应用新的监听、
token、`allowed_hosts` 等设置，READY 实例重复 load 不会重新读取。

可以依次尝试这些操作：

1. 查看 `app`、`ws.http_debug` 等实例的状态和 MQ/任务信息。
2. 在Module总览右侧第4张“CPU / 内存采集”卡，或列表上方引导条点击“开启采集”；等至少两个有效样本后查看CPU与内存，查看完点击“停止采集”。该开关控制当前进程全部module。
3. 在日志页查询或修改日志等级、名称开关、临时屏蔽和输出配置。
4. 在执行页选择精确实例 `app`，直接输入下面的 WS 代码并提交。
5. 在 module 管理页加载 `ws.counter`，然后停止该实例，待停止完成后重启。 系统终端也可填写`telnet_debug`（等价`ws.telnet_debug`），返回全名；普通业务不能省略`ws.`/`c.`前缀。

```ws
local m=require("ws.module")
print("running in " .. m.self())
return 6*7
```

代码在选定业务 VM 的受管理任务中执行，使用该 VM 的受控 `require` 和全局
状态；不能自动读取已有函数的局部变量或 upvalue。本例的 `pings` 就是这样的
业务 upvalue。执行有时间、指令、内存和输出限额；失败、超时或浏览器断开不保证
已经发生的副作用被撤销，提交操作后不要因超时直接重复发送。

加载module、执行代码等操作失败会保留错误弹窗，不会被轮询或成功操作清除。查看操作/目标/错误码等详情后，点击“关闭错误”×、“关闭此错误（下一项）”或Escape关闭；可复制详情。结果不确定时先查询状态，不自动重试。

统计默认关闭，打开页面不会自动启动额外 CPU/内存采集。CPU 是任务执行片段的
区间比例，关闭统计时显示不可用；不能把 Lua 堆、MQ 与共享 ByteBuf 的计费简单
相加当作进程 RSS。火焰图的 Web 适配器和完整保留状态代码热更新当前显示为未支持；
热更新页面预留真实引擎接口，不把停止/重启显示为热更新。

默认只监听本机且不设置 token。可在 `module.load` 的 `args` 中设置 `token`；
非本机地址要求至少 16 字节 token，调试后台仍使用明文 HTTP，远程访问应使用已有
安全隧道。设置 token 后在页面输入，令牌仅保存在当前页面内存。Host/Origin、请求
头和内容类型检查仍生效，普通业务文件不能凭同名获得系统管理权限。

用 Ctrl+C 停止示例。完整参数、预算和错误行为见
[API 文档](../../docs/api/index.html)。
