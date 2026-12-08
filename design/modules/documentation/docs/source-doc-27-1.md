> 来源 `docs/language/README.md`；SHA-256 `ef2c5e53f8c0a90616a36b35dd62cf084bf8c8c2d80771c3cfbc17c47220e5bc`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。

# WS 语言参考

生成的 `index.html` 和 `assets/style.css` 不纳入 Git；维护 `data/`、`assets/extra.css`、`assets/app.js` 和生成器，运行 `make docs` 重新生成。

离线入口为 [index.html](index.html)。按语言基础、类型系统、框架规则、编译产物、SDK和编辑器分章；右侧只挂载所选章节，支持检索、状态筛选、目录折叠和样例复制。

内容来源：

- `../../VERSION`：统一的 WS 产品发布版本，维护流程见 [版本号维护说明](../versioning.md)。
- `data/language.json`：语言与框架规则、可检查样例、当前/有限/后续状态。
- `../../language/sdk/`：从运行时API生成的真实WS声明及索引，覆盖当前登记的业务API，具体数量以`index.json`为准。
- `../api/data/language_compiler.json`：编译器CLI和产物契约。
- `../../extensions/ws-language/package.json`：插件设置的真实默认值和范围。
- `assets/`与`../../tools/build_ws_language_docs.py`：交互和生成器。

修改语言、编译器、SDK或编辑器接口时，同时维护相应数据和示例。使用：

```sh
make language-sdk language-docs
make check-version check-language-sdk check-language-docs
```

示例检查包含预期失败的程序；“检查通过”只描述类型/框架检查结果，不代表不存在空值、运行时权限或资源错误。实际运行见 [WS工程样例](../../examples/ws_language/README.md)。

具名C/WS目录module通过`module.load`等待READY，调用仍走MQ。原生SDK-v1的显式`ws native export`可以生成`.wd`、typed RPC client与schema；普通编译检查不会加载动态库。见[原生module示例](../../examples/native_module/README.md)与[设计](../design/ws_native_module_design.md)。当前VM直接使用的外部类库另由`lualib/**/library.json`注册：C静态链接、WS/Lua源码嵌入，配套`.wd`自动合并至SDK及VSIX。接入见[lualib](../../lualib/README.md)。声明本身不提供任意C ABI FFI或动态库搜索。
