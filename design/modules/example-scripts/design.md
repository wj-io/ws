# scripts

```sh
WS=$(make -s print-ws-path)
make
"$WS" run examples/scripts/hello.ws -- Alice
# Hello, Alice
"$WS" gen --project examples/scripts --list --json
"$WS" gen --project examples/scripts
# Hello, generated
```

## 文件与入口

- `examples/scripts/README.md`
- `examples/scripts/hello.ws`

构建/执行验证由 tools/build_examples.py、tests/test_examples.py 及所属能力回归维护；完整必要步骤见 README。