> 来源 `docs/versioning.md`；SHA-256 `bc0b0573b3a876fbb741e89d366f9e9dc19cc5395545d0bfa88eb087ead82647`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。

# WS 版本号维护与发布

仓库根目录的 [`VERSION`](../VERSION) 是 WS 产品发布版本的唯一来源。文件只保存一行不带 `v` 前缀的语义版本号，例如 `0.1.0-dev`。正式版使用 `主版本.次版本.修订版本`；开发版可以附加 `-dev` 等预发布标识。升级 WS 发布版本时只修改这个文件，不在代码、插件或文档中手工重复填写版本号。

运行时的 `ws --version`、编译器的语言版本、SDK 索引、API/语言 HTML 手册，以及两个 VSCode 扩展的发布版本使用同一值。打包工具直接读取 `VERSION`，VSIX 的文件名、包内 `package.json` 和 VSIX 元数据保持一致。构建信息和测试报告中的 WS 版本也来自该值。SDK索引和原生能力发布清单以 `ws_version` 记录发布版本；原生包与VSIX均包含 `VERSION` 快照。

## 更新流程

1. 修改根目录 `VERSION`，保留纯文本的一行版本号。
2. 执行 `make version-sync`，同步源码中的派生版本元数据。`make native`、文档生成和 VSIX 构建也会执行同步。
3. 重新生成 SDK、声明与 HTML，重新构建本机程序和安装包。
4. 执行一致性检查和受影响的回归测试，发布同一次构建产生的文件。

在仓库根目录操作：

```sh
make -s print-version
make version-sync
make stubs language-sdk docs
make native vscode-extension
make check-version check-stubs check-docs test-version test-compiler

WS=$(make -s print-ws-path)
"$WS" --version
"$WS" check --version --json
```

版本号参与构建与生成物身份。修改后应重新构建和打包；已经发布的二进制、旧构建代、既有报告和已安装扩展保留它们生成时的版本，不会读取当前源码目录来改变自身版本。

## 查询安装包

文档中的 `<VERSION>` 表示 `make -s print-version` 的输出，`<platform>` 表示实际的目标系统与 CPU。无需在升级时修改示例路径：

```sh
WS_VERSION=$(make -s print-version)
BUILD_DIR=$(make -s print-build-dir)
make vscode-extension
printf '%s\n' "$BUILD_DIR/extensions/ws-language-$WS_VERSION.vsix"
printf '%s\n' "$BUILD_DIR/extensions/ws-lua-debug-$WS_VERSION.vsix"
```

两个包都使用 WS 发布版本；WS Language 已包含 WS 调试功能，WS Lua Debug 是可选的兼容扩展。打包过程不会自动安装或发布到扩展市场。

## 发布版本与兼容性身份

WS 发布版本统一表示这一套产品的发布批次。下面这些字段描述不同的兼容性或来源，继续保留各自的实际值：

| 字段 | 含义与维护位置 |
| --- | --- |
| Lua 基线、Teal 来源版本与提交 | 上游来源追踪，分别由 vendor 锁文件和 `src/compiler/core/ORIGIN.json` 维护。 |
| `core_version` | WS 自维护编译核心版本，由 `src/compiler/core/ORIGIN.json` 维护。 |
| VM/host/compiler ABI、原生能力 ABI | 宿主、字节码或 C 函数表的兼容性边界；破坏性变更按对应协议升级。 |
| `profile`、`schema_version`、来源映射格式 | 语言检查模式和数据格式版本，不能随普通发布任意改动。 |
| 原生 provider/module 的实现版本 | 独立能力库或 module 的兼容身份，例如 `wsio` 的 provider 版本。发布清单另外记录所属 WS 发布版本。 |
| 构建 ID、SHA256、generation | 实际源码、编译选项和产物内容的身份，不是产品版本号的替代值。 |

因此 `ws --version` 中的 WS 产品版本应与插件、SDK和手册一致，`LuaBase`、`LanguageCompilerCoreVersion` 等具有明确名称的独立字段按真实内容输出。
