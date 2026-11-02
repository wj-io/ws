# WS 语言参考

离线入口为 [index.html](index.html)。按语言基础、类型系统、框架规则、编译产物、SDK和编辑器分章；右侧只挂载所选章节，支持检索、状态筛选、目录折叠和样例复制。

内容来源：

- `data/language.json`：语言与框架规则、可检查样例、当前/有限/后续状态。
- `../../language/sdk/`：从运行时API生成的真实WS声明及索引，覆盖75个API。
- `../api/data/language_compiler.json`：编译器CLI和产物契约。
- `../../extensions/ws-language/package.json`：插件设置的真实默认值和范围。
- `assets/`与`../../tools/build_ws_language_docs.py`：交互和生成器。

修改语言、编译器、SDK或编辑器接口时，同时维护相应数据和示例。使用：

```sh
make language-sdk language-docs
make check-language-sdk check-language-docs
```

示例检查包含预期失败的程序；“检查通过”只描述类型/框架检查结果，不代表不存在空值、运行时权限或资源错误。实际运行见 [WS工程样例](../../examples/ws_language/README.md)。
