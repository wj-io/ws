> 来源 `examples/README.md`；SHA-256 `f0929030fe96134f9bab84d59a23f365ce63431de481b2c801d66d527205aa76`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。

# WS 示例

所有业务源码与运行/测试配置使用 `.ws`；`package.wd` 继续保留框架规定的受限目录元数据格式，YAML、INI 与 Python 检查器使用各自格式。

在仓库根目录构建运行时后即可运行WS源码；示例预构建仅作为可选的完整编译检查：

```sh
WS=$(make -s print-ws-path)
make
python3 tools/build_examples.py # 可选：提前检查全部示例
"$WS" examples/demo/runtime.ws
"$WS" test --project examples/testing/modules --config examples/testing/ws.tests.ws
python3 tests/test_examples.py
```

运行配置的 `source_root="modules"` 始终指向WS源码；首次运行自动检查/编译，后续复用校验后的用户缓存，开发者不部署Lua/current。`entry_script` 使用原 `.ws` 路径。`tools/build_examples.py --only demo` 可选择性做提前完整编译检查；其输出不再是运行前提。缓存位置、启动清理及管理API见离线API手册“源码准备与代码缓存”。

`ws test --project examples/testing/modules --module app` 自动发现 `*.test.ws` 并构建到源码根的 `.ws-test/current`，不要求配置和手写文件清单。测试助手同样用 `.test.ws`，可以 `require "helper.test"` 互引；普通代码不能引用它们。`--config` 只在需要 runtime、fixture 或预算配置时提供，配置名使用 `ws.tests.ws`。默认只输出终端汇总，`--report-dir` 才生成 HTML/JSON。

兼容手动构建流程时，`testing` 和 `test_loading` 还生成独立的 `build/examples/<name>-test/current`，使用 `ws build --test` 编译测试源码；`ws.tests.ws` 通过 `source_root` 选择该测试代，普通 `runtime.ws` 指向WS源码并以生产profile自动准备。生产构建排除 `.test.ws` 和 `.gen.ws` 入口，静态依赖仍完整检查；生产运行时继续拒绝测试文件及 `ws.test`。

| 示例 | 内容 | 运行入口 |
| --- | --- | --- |
| `demo` | 多实例路由、RPC、共享快照和协程等待 | `examples/demo/runtime.ws` |
| `ws_language` | 泛型、WS类型、RPC与定向实例 | `examples/ws_language/runtime.ws` |
| `logging` | 日志格式、名称、终端/文件输出 | `examples/logging/runtime.ws` |
| `log_controls` | 限流、临时屏蔽及配置重载 | `examples/log_controls/runtime.ws` |
| `config` | YAML/INI默认值覆盖、shared发布和watch | `examples/config/runtime.ws` |
| `debugging` | 多进程调试与对象观察 | `examples/debugging/runtime.ws` |
| `monitoring` | 持续工作负载供在线采集 | `examples/monitoring/runtime.ws` |
| `testing` | 单元测试、mock、真实RPC和benchmark | `ws test/bench --project examples/testing/modules --config examples/testing/ws.tests.ws` |
| `generation` | 显式发现生成脚本与文件输出 | `ws gen --project examples/generation/modules` |
| `test_loading` | 编译、生产和测试环境的加载隔离 | `python3 examples/test_loading/run.py` |
| `wcp` | 原生可靠UDP、分片消息与ByteBuf回显 | `examples/wcp/runtime.ws` |
| `http_server` | 业务 VM 内的 `ws.http` 组件、普通回调与协程等待 | `examples/http_server/runtime.ws` |
| `http_debug` | React 调试后台、module/日志管理和业务 VM 内 WS 执行 | `examples/http_debug/runtime.ws` |
| `mysql` | Web 控制台：配置连接、执行 SQL、查看池统计 | `examples/mysql/runtime.ws`（`127.0.0.1:8081`） |
| `redis` | Web 控制台：配置连接、执行 Redis 命令、查看池统计 | `examples/redis/runtime.ws`（`127.0.0.1:8082`） |

`config`、`debugging`、`monitoring` 是持续运行或观察类示例，可用 Ctrl+C 结束。调试支持原 `.ws` 的已映射行断点、栈和只读变量查看。可信 `.ws` 配置由控制面编译后执行，业务模块由运行时自动进行严格检查和代码准备。`bad_sources` 和 `bad_*.ws` 是预期失败样例，不加入成功业务构建。

Telnet裸启动默认监听本机`32323`；`examples/telnet_debug/telnet.ini`显式设置`2323`，因此该完整示例仍连接`2323`。

`http_server` 在业务 VM 内直接调用 `ws.http.listen`，默认监听本机 `8080`；
HTTP handler 是普通业务回调，不经额外 module 的 MQ。`http_debug` 通过显式加载
`ws.http_debug` 提供React管理页面，其框架默认端口为`32324`；本例显式使用本机`8081`，与基础HTTP示例的`8080`分开。
两者可用 Ctrl+C 结束，统计仍默认关闭；完整代码热更新显示当前能力状态，重启不
冒充热更新。运行与参数说明见 [HTTP 示例](http_server/README.md) 和
[Web Debug 示例](http_debug/README.md)。

`ws gen` 只在显式调用时运行 `*.gen.ws`。普通 build、test、run 和调试启动不自动执行生成工具；完整样例见 [generation](generation/README.md)。

独立脚本示例见 [scripts](scripts/README.md)：`ws run examples/scripts/hello.ws -- Alice`。支持源码内 `--ws:gen` 命令，只有显式 `ws gen` 会执行；同目录可运行 `ws gen --project examples/scripts`。

- [debug_tools](debug_tools/README.md)：一次注册业务回调，同时提供Telnet命令和Web声明式调试页面；含上下键历史说明。
- [named_instances](named_instances/README.md)：启动配置定义单/多例；module.start指定全局唯一实例名，精确调用与停止。
