来源为项目协作约定快照；与当前 API/源码有时间差时，以实现功能节点的明确现状说明为准。尤其 Web 限时采集/函数指标现已实现。

## 统一发布版本

- 根目录 `VERSION` 是 WS 产品发布版本的唯一来源，保存一行不带 `v` 前缀的语义版本号。升级只改该文件；构建、SDK/文档生成和打包读取同一值，不再在源码或示例中增加发布版本字面量。维护流程见 `docs/versioning.md`。
- 源码插件清单中的版本属于派生元数据，通过 `make version-sync` 同步，提交前运行 `make check-version`；不能要求维护者分别修改两个插件的版本。VSIX 文件名、包内清单、XML 元数据及 SDK 的 WS 版本必须一致，打包工具直接读取 `VERSION`。
- 运行时版本、编译器语言版本、SDK、API/语言手册与测试报告使用同一 WS 发布版本。修改版本应进入相应构建/生成身份并使旧产物检查失败；发布文档路径使用 `<VERSION>`，Shell 示例通过 `make -s print-version` 查询。
- Lua/Teal 来源、自维护 `core_version`、ABI、profile、schema、原生 provider/module 实现版本与内容哈希保留各自兼容性含义，不为统一产品发布版本而伪造这些值。

