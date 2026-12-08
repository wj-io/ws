> 来源 `docs/api/README.md`；SHA-256 `dea79842090f3b5622ced76b291728c022133ebeda7394cd4bfc7223407e615e`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。

# API 文档维护

生成的 `index.html` 不纳入 Git；维护 `data/`、手写 `assets/` 和生成器，运行 `make docs` 后离线打开页面。

查询入口为 [index.html](index.html)。可以直接在浏览器打开，全部内容、搜索、目录、筛选和复制功能均不需要网络服务。

右侧仅挂载当前系统的 API；切换系统时替换内容，其余系统保存在离线模板中，不拼成一张长页面。搜索与状态筛选仅作用于当前系统，清除筛选不会切回全部系统。概览、通用约定和错误索引分别打开；接口固定链接会自动选中所属系统。

左侧按“入门与扩展指南、运行时/装载/管理、基础类库（`require`）、系统 module（`module.load`）、开发工具链、原生 C 接口/能力库、实验”分组。首次默认收起，支持单独或全部展开/收起。浏览器允许本地存储时会记住系统选择与各目录的展开状态，刷新后恢复；不支持存储时仍可正常浏览和切换。

文档数据位于 `data/*.json`。每个数据文件必须出现在生成器的 `GROUPS` 分类中且只出现一次；未登记的新数据文件会直接使生成失败，避免系统从导航中静默消失。每个系统可选提供 `intro` 元数据（`entry`、`when`、`requires`、`related`），生成器会在系统标题下渲染“从哪里进入 / 何时使用 / 前置条件 / 相关系统”，用于先说明用途和适用场景，再进入逐条参数表。

扩展相关的入口集中在 `data/extension_guide.json`：它把 VM 内类库（`lualib`）、具名系统 module（`modules/` + `module.load`）和纯 C 能力库（`clib/*/extension.json`）分开说明，并给出从目录、清单、声明、构建到装载验证的步骤。具体参考分别在 `lualib.json`、`native_modules.json` 和 `framework_extensions.json`。

其余系统按运行/装载、module、日志、配置、共享数据、测试/基准、诊断/报告、内部 C 接口和热更新实验模型分区。测试系统说明真实 owner/fixture、断言、benchmark 和显式报告；诊断系统说明 profile 模式、离线图表、admin socket 与在线资源限制。报告默认关闭，只有 `--report-dir` 才生成产物。每条记录含稳定锚点 ID、签名、用途、参数/默认值/单位与范围、返回字段、错误、调用限制、样例和实现来源。

```sh
# 在仓库根目录执行
make docs        # 检查数据与接口覆盖，生成 HTML
make check-docs  # 检查是否有漏写 API、缺失内容、无效锚点或过期 HTML
```

页面样式和行为位于 `assets/style.css`、`assets/app.js`，由本地相对路径引用；生成器为 `tools/build_api_docs.py`。请修改数据/样式/生成器后重新生成，不手改 `index.html`。

`make test` 包含 `check-docs`。新增或调整运行时注册、公开 C 声明、配置字段或实验模型接口时，同步修改对应数据。覆盖检查识别 ws.conf/ws.test Lua 导出，以及 main、testing runner、monitor、report 的命令选项；指纹包含 src 下 C/头文件/include片段/报告JS与可信离线Lua工具，避免只改嵌入实现却遗漏参考文档。自动检查覆盖函数清单，语义、返回字段和例子仍必须对照实现人工核对。更详细的要求见根目录 [AGENTS.md](../../AGENTS.md)。
