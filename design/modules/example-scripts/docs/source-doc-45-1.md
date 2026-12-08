> 来源 `examples/scripts/README.md`；SHA-256 `0c1118115c5ab09f5872916fb81588eff5f2418c9aecfd2558a5d0f3df75a703`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。

# 独立 WS 脚本

```sh
WS=$(make -s print-ws-path)
make
"$WS" run examples/scripts/hello.ws -- Alice
# Hello, Alice
"$WS" gen --project examples/scripts --list --json
"$WS" gen --project examples/scripts
# Hello, generated
```

这个目录不需要 `package.wd`。`ws run` 自动严格检查并编译指定脚本；其工作目录保留调用命令时的目录，`arg[0]` 是源文件的绝对路径，`arg[1...]` 是参数。stdin/stdout/stderr 继承终端或调用方管道。

`hello.ws` 的第一行 `--ws:gen` 只由显式 `ws gen` 执行。这里的 `ws run $WSFILE generated` 在该源文件目录运行；直接 `ws run hello.ws` 时指令只作为注释，不会递归生成。

独立脚本可以使用有类型的 `io` 和 `os` 文件操作，但不能导入服务用的 `ws.module/shared/test`。文件返回一个 table 不会启动服务；启动服务仍用 `ws runtime.ws`。普通独立脚本的编辑器检查可将 `wsLanguage.profile` 设为 `script`，或用 `ws check --script --project examples/scripts hello.ws`。
