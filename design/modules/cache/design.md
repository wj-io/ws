# 源码准备与不可变缓存

普通 WS 源码直接启动/加载/重启；双次捕获、独立后台准备、跨进程 pin 与有界清理。

系统：源码准备与代码缓存；公开名称：Runtime / ws.admin。

WS源代码是发行物，生成代码为宿主私有缓存；启动自动整理，管理接口按需后台整理。

## 实现范围

implemented：3 项；internal：11 项。完整逐项契约见本模块所附功能文档。

功能状态按当前 API 数据保留；implemented 表示该入口已存在，仍需阅读其限制（例如热更新端点可以明确返回不支持），不表示全部架构目标已落地。

## 功能目录

- [runtime.cache](http://127.0.0.1:8770/p/ws/?node=cache&document=contracts-cache-1#module-documents) — WS源码自动编译与启动缓存清理。（implemented）
- [WsCache / WsCacheLease / WsCachePruneOptions / WsCachePruneResult](http://127.0.0.1:8770/p/ws/?node=cache&document=contracts-cache-1#module-documents) — 底层缓存句柄、版本pin及清理参数/结果。（internal）
- [ws_cache_open](http://127.0.0.1:8770/p/ws/?node=cache&document=contracts-cache-1#module-documents) — 打开或创建私有代码缓存。（internal）
- [ws_cache_close](http://127.0.0.1:8770/p/ws/?node=cache&document=contracts-cache-1#module-documents) — 释放句柄。（internal）
- [ws_cache_directory](http://127.0.0.1:8770/p/ws/?node=cache&document=contracts-cache-1#module-documents) — 查询规范化缓存根。（internal）
- [ws_cache_acquire](http://127.0.0.1:8770/p/ws/?node=cache&document=contracts-cache-1#module-documents) — 取得已验证代码代或独占准备槽。（internal）
- [ws_cache_output](http://127.0.0.1:8770/p/ws/?node=cache&document=contracts-cache-1#module-documents) — 查询编译器内部发布目录。（internal）
- [ws_cache_generation](http://127.0.0.1:8770/p/ws/?node=cache&document=contracts-cache-1#module-documents) — 查询精确物理代码代。（internal）
- [ws_cache_publish](http://127.0.0.1:8770/p/ws/?node=cache&document=contracts-cache-1#module-documents) — 校验完整代后发布缓存并转为共享pin。（internal）
- [ws_cache_release](http://127.0.0.1:8770/p/ws/?node=cache&document=contracts-cache-1#module-documents) — 释放缓存pin/准备锁。（internal）
- [ws_cache_prune](http://127.0.0.1:8770/p/ws/?node=cache&document=contracts-cache-1#module-documents) — 有界清理未使用的缓存代码代。（internal）
- [ws_compiler_prepare_source](http://127.0.0.1:8770/p/ws/?node=cache&document=contracts-cache-1#module-documents) — 从同一WS快照透明准备server代码代。（internal）
- [admin.cache_status](http://127.0.0.1:8770/p/ws/?node=cache&document=contracts-cache-2#module-documents) — 查询当前Runtime的缓存位置与清理状态。（implemented）
- [admin.cache_prune](http://127.0.0.1:8770/p/ws/?node=cache&document=contracts-cache-2#module-documents) — 后台清理未使用的代码缓存。（implemented）