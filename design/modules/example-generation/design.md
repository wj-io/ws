# generation

```sh
WS=$(make -s print-ws-path)
make
"$WS" gen --project examples/generation/modules --list --json
"$WS" gen --project examples/generation/modules --check
"$WS" gen --project examples/generation/modules --module catalog
"$WS" build --project examples/generation/modules --out build/examples/generation
"$WS" examples/generation/runtime.ws
```

## 文件与入口

- `examples/generation/README.md`
- `examples/generation/modules/catalog/generated.ws`
- `examples/generation/modules/catalog/main.ws`
- `examples/generation/modules/catalog/package.wd`
- `examples/generation/modules/catalog/schema.gen.ws`
- `examples/generation/runtime.ws`

构建/执行验证由 tools/build_examples.py、tests/test_examples.py 及所属能力回归维护；完整必要步骤见 README。