> 来源 `examples/generation/README.md`；SHA-256 `f01f22a2675d1dec2dc6ea99cb3afa408c157162dcc35708f36c104551b55379`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。

# 显式代码生成

```sh
WS=$(make -s print-ws-path)
make
"$WS" gen --project examples/generation/modules --list --json
"$WS" gen --project examples/generation/modules --check
"$WS" gen --project examples/generation/modules --module catalog
"$WS" build --project examples/generation/modules --out build/examples/generation
"$WS" examples/generation/runtime.ws
```

`schema.gen.ws` 在所属 `package.wd` 目录写入 `generated.ws`，先写临时文件再 rename。生成器在独立工具进程执行，可以读写文件；请只运行可信工具。已提交一份生成结果，普通构建可以直接使用它，且不会执行生成器。生成失败不承诺回滚已经写入的文件。

`--path catalog/schema.gen.ws -- ARG1 ARG2` 可限定入口并传递参数；脚本通过 `arg` 读取。`--timeout-ms` 和 `--memory-mb` 设置每工具的墙钟预算和 Lua 堆配额，后者不是进程 RSS 限制。

`schema.gen.ws` 首行使用 `--ws:gen ws run $WSFILE`：任务发现来自这条注释，该文件不再另外作为旧自动工具执行。也可以直接运行指定脚本：

```sh
WS=$(make -s print-ws-path)
cd examples/generation/modules/catalog
../../../../"$WS" run schema.gen.ws
```

直接 `ws run` 保留调用 cwd，所以例子先进入 catalog 目录再写入。`ws gen` 则自动把指令 cwd 设置为源文件目录。
