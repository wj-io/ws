> 来源 `.github/README.md`；SHA-256 `9326816d77b5fe6cb0b7e8de342501b13a92af9f20b5b3f35b9b93eab3a23693`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。

# CI 与双系统构建

[`workflows/native.yml`](workflows/native.yml) 在 `ubuntu-latest` 与 `macos-latest` 两个独立 runner 上分别构建、测试本机产物。每个 job 记录 `make -s print-platform`，运行 `make native`，显式安装锁定的 Web Debug 测试依赖，再执行现有 `make test test-examples`。React 页面交互测试使用 jsdom；此安装不重建已提交的前端资源，普通 `make`/`make native` 不安装 npm 依赖。它们不调用双系统 `make all`，Linux runner 不需要 Apple SDK。`-latest` 标签的镜像会更新，实际平台以该次日志及产物标记为准，不能把配置存在当成 CI 已运行通过。

GitHub 允许按 `runs-on` 分配不同系统的 job，当前 runner 规格也列明托管 ARM macOS 不支持嵌套虚拟化。因此不能默认让 `macos-latest` 启动 Docker/Podman 的 Linux VM；两个系统的 native 矩阵与一台 Mac 上的 `make all` 是两种验收。[GitHub runner 官方说明](https://docs.github.com/en/actions/reference/runners/github-hosted-runners)

单 Mac 双系统编排应在有 Apple SDK、已启动容器引擎、足够磁盘和所选架构执行能力的物理 Mac 或适当自托管环境单独验证：

```sh
make all LINUX_ARCH=arm64 CONTAINER_ENGINE=podman BUILD_JOBS=4
```

`LINUX_ARCH` 默认 `arm64`，也可选 `x86_64` 或 `all`；异构容器执行能力不足时失败，不回退架构。首次 builder 镜像准备可能拉取 Debian bookworm 基础镜像和系统工具，之后实际源码构建使用无网络容器；代码和 vendor 归档从当前工作区读取。引擎与 VM 不由编排器自动启停。

`all`/`macos`/`linux` 拒绝显式 `BUILD`（包括环境变量），输出固定使用目标系统目录。自定义原生 CI 输出目录时用 `make native BUILD=...`，并向后续测试、路径查询传入同一覆盖。

macOS 产物必须来自 macOS 工具链及 Apple SDK。当前没有从 Linux 调度远程 Mac 的实现；Linux 上请求 `make all` 或 `make macos` 应失败，而不是只构建 Linux 后报告全部完成。

编排器校验二进制格式、CPU 和 `.build-platform.json`，证明生成的是所选目标的原生产物；`--plan` 只展示计划，不做该编译验收。`make all` 的编译成功也不等于全部运行时测试通过，运行验证仍由对应系统的 native CI 或实际目标环境执行。上传原生产物应以 OS/CPU 分开，保留 `bin/ws` 与 `lib/libwsio.*` 的相对布局，不合并对象目录或平台标记。

项目 clean 仅管理仓库定义的生成物，不移除用户容器镜像、VM 或引擎缓存。完整命令、参数和失败语义见 [主说明](../README.md)与 [API 手册](../docs/api/index.html#multi-system-build)。
