来源为项目协作约定快照；与当前 API/源码有时间差时，以实现功能节点的明确现状说明为准。尤其 Web 限时采集/函数指标现已实现。

## 安装运行时

- `make install` 先完成本机 `native` 构建，再调用 `tools/install_ws.py --build BUILD --prefix PREFIX`。`PREFIX` 默认 `$(HOME)/.local`，可显式覆盖；默认 `make`/`make build` 保持开发构建，不自动写入安装目录。
- 对外版本入口统一为 `PREFIX/share/ws/releases/<VERSION>`，不拼接平台或哈希；该入口相对链接到 `../.builds/<digest>`，内部隐藏目录保存不可变内容快照，保留 `bin/lib/modules` 相对布局。`PREFIX/share/ws/current` 相对链接到 `releases/<VERSION>`，`PREFIX/bin/ws` 相对链接到 `../share/ws/launcher`。受管理的POSIX launcher先取得 `current` 的稳定物理快照绝对路径，再exec其中的 `bin/ws`，保留参数、cwd和PID/信号。文件独立复制，不把入口或运行库链接回源码/build。
- 安装根由 `.ws-install-root.json` 登记，快照由 `.install-manifest.json` 记录版本、平台与内容身份；内容摘要同时用于内部隐藏快照路径。安装前核对源码 `VERSION`、二进制及构建信息的一致性；只切换有完整内容的已验证快照，不覆盖未知文件、目录或非本工具管理的链接。
- 同版本重装与跨版本升级均先准备完整快照，再原子更新版本入口和 `current`；保留旧快照及此前受管理的长目录名安装，避免覆盖既有进程使用的文件。安装动作不重启业务或冒充热更新。运行时依据固定物理快照中的真实可执行路径寻找配套能力库与系统 module。默认安装独立于项目生成物，清理工具不得扩展扫描到用户安装目录。
- 安装仅包含运行时、动态库和具名 module；外置 SDK/stubs/HTML/VSIX 仍由开发构建生成，不自动安装编辑器插件。安装器不得修改 shell 配置；`PREFIX/bin` 不在 `PATH` 时给出明确提示。

