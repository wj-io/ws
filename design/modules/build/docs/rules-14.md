来源为项目协作约定快照；与当前 API/源码有时间差时，以实现功能节点的明确现状说明为准。尤其 Web 限时采集/函数指标现已实现。

## 按平台隔离构建

- 默认原生构建产物位于`build/<platform>/`，例如`macos-arm64`、`linux-x86_64`、`linux-arm64`；不同系统和架构的对象、内核、二进制、动态库、具名module与原生发布包不能共用目录。`make print-platform/print-build-dir/print-ws-path`可查询实际路径；显式`BUILD`仍是精确路径覆盖，平台标记必须检查复用冲突。
- 默认`make`等同`make build`，完成本机的`native stubs docs vscode-extension`，生成原生产物、SDK/声明、API/WS语言HTML和两个VSIX；显式`make native`只更新本机原生产物。显式`make all`经`tools/build_all.py`编排macOS与Linux，`make macos`/`make linux`可单选。Linux默认arm64，`LINUX_ARCH=x86_64|all`可改；各产物由真实对应构建环境生成，不允许改名或复用另一系统对象冒充目标。
- macOS构建要求macOS工具链和Apple SDK；当前Linux主机没有远程Mac builder实现，`all`/`macos`应明确失败。Linux使用Debian bookworm builder容器；首次镜像准备可联网安装系统依赖，源码不fetch，实际源码构建容器使用network none。引擎/VM由用户预先启动，编排器不自动启停，不以`--plan`或目录名冒充编译/运行验证。
- 双系统的工具链参数通过`MACOS_`/`LINUX_`前缀分别配置，不把宿主通用CC/CFLAGS或递归Make环境传给另一目标。`BUILD_JOBS`默认4；部分目标成功但另一目标失败时整体非零。容器镜像与引擎缓存不属于项目clean范围。
- `all`/`macos`/`linux`固定使用各目标平台目录，命令行或环境显式`BUILD`须拒绝，不能默默忽略或让两系统混写。默认构建、`build`、`native`、测试与清理目标仍保留精确`BUILD`覆盖。
- CI原生矩阵分别运行本机native/test，不应递归all或要求Linux runner拥有Apple SDK。单Mac的all需要已配置容器执行能力的专用环境；不假定GitHub托管ARM macOS runner支持嵌套虚拟化。
- Python工具/测试默认路径统一使用`tools/build_paths.py`，Make导出`WS_BUILD_DIR`保持自定义构建和sanitizer路径一致；编辑器与文档不回退到旧`build/bin/ws`。`make sanitize`在所选构建目录的`sanitize/`中独立编译。现有`build/examples`保存平台无关WS/Lua文本构建代，`language/sdk`保存统一声明；不得将原生库/可执行文件输出到该共享目录。

