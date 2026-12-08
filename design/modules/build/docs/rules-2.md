来源为项目协作约定快照；与当前 API/源码有时间差时，以实现功能节点的明确现状说明为准。尤其 Web 限时采集/函数指标现已实现。

## 生成文件的 Git 范围

- SDK声明/索引、编辑器stubs、API/语言HTML及合成CSS、Web嵌入assets.ws为本地生成物，由.gitignore排除，不提交；生成器、API/语言JSON、类型映射、手写assets及README继续跟踪。新checkout先运行make（或make native stubs docs）；检查命令仍负责识别缺失/过期产物，不把生成文件移出索引当作删除源码。
- HTTP Web的dist离线资源及manifest继续提交，保证普通make/native无npm/网络依赖；assets.ws可由这些已校验离线字节自动嵌入。编译核心inventory内的precompiled/default_env.lua和显式gen示例generated.ws作为固定构建/回归输入保留，不按文件名或Generated标记全局忽略源码。

