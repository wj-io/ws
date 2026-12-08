> 来源 `examples/named_instances/README.md`；SHA-256 `6d24a4f3d41eddb86565d3184beb77ae8e09a25ece08a9b18c96f7faafe5163c`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。

# 已登记定义与自定义多例名称

从仓库根运行：

```sh
make native
WS=$(make -s print-ws-path)
"$WS" examples/named_instances/runtime.ws
```

输出 `worker-east`、`worker-west`，两个实例各有独立VM；示例最后停止它们并自然退出。

- `runtime.ws` 的 `modules.worker` 定义运行时定义名 `worker`；`instance_mode="multiple"` 控制多例，缺省为 `singleton`。
- `entry_script` 选择入口，相对启动配置的 `source_root`；这里指向显式构建的发布代。`package.wd` 的 `module="worker"` 管编译期归属与导入权限，不会自动登记运行时定义。
- `module.start("worker","worker-east")` 查已登记定义并创建指定名称实例；不搜索目录、不自动load。省略第二项时多例生成 `worker#N`，单例沿原名称/去重规则。
- 名称全Runtime唯一，包括已关闭/失败记录。普通名称沿ASCII字母、数字、下划线、横线、点和80字节规则；兼容现有 `base#正整数` 名称。不能重用保留名，重建旧实例用 `module.restart(name)`。
- 名称无需带 `worker` 前缀；数字number为内部独立身份，不从自定义名称推导。call/send/status/stop/restart和debug工具均使用返回的精确名称。
- 精确自定义实例名优先于同名Definition的组路由；建议名称与定义名区分，例如worker定义与worker-east实例。没有精确自定义命中时，原多例定义名继续组路由。
- 返回名称只表示接纳，init可能仍在执行；先查询READY再发送请求。init参数仍是定义的startup_args。

动态目录加载是另一条路径：先 `module.load("ws.worker",{instance_mode="multiple"})` 按module_paths/catalog登记定义并等待首个实例READY，之后可以 `module.start("ws.worker","another-worker")`。业务目录必须真实存在并满足WS项目/package归属规则，运行时自动检查编译；内置系统catalog有自己固定的单/多例模式。
