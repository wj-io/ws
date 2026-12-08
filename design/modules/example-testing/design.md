# testing

以目录中的 runtime.ws / ws.tests.ws、业务入口与配置文件为准。

## 文件与入口

- `examples/testing/modules/__ws_test_driver/package.wd`
- `examples/testing/modules/__ws_test_driver/tests/rpc.test.ws`
- `examples/testing/modules/app/main.ws`
- `examples/testing/modules/app/package.wd`
- `examples/testing/modules/app/pricing.ws`
- `examples/testing/modules/app/repository.ws`
- `examples/testing/modules/app/tests/pricing.test.ws`
- `examples/testing/runtime.ws`
- `examples/testing/ws.tests.ws`

构建/执行验证由 tools/build_examples.py、tests/test_examples.py 及所属能力回归维护；完整必要步骤见 README。