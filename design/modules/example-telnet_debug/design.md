# telnet_debug

```sh
WS=$(make -s print-ws-path)
make examples
"$WS" examples/telnet_debug/runtime.ws
telnet 127.0.0.1 2323
```

## 文件与入口

- `examples/telnet_debug/README.md`
- `examples/telnet_debug/modules/app/main.ws`
- `examples/telnet_debug/modules/app/package.wd`
- `examples/telnet_debug/runtime.ws`
- `examples/telnet_debug/runtime_auto.ws`
- `examples/telnet_debug/scripts/check_app.ws`
- `examples/telnet_debug/telnet.ini`
- `examples/telnet_debug/telnet_auto.yaml`

构建/执行验证由 tools/build_examples.py、tests/test_examples.py 及所属能力回归维护；完整必要步骤见 README。