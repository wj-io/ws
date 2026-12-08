# Redis 原生 module

libvalkey 动态依赖、实例连接池、通用命令及字符串/hash/list/set/zset 等封装。

系统：Redis 原生 module；公开名称：ws.redis。

系统原生 module；每个实例持有自己的连接池与 worker 线程，通过 libvalkey 访问 Redis。通过 module.load("ws.redis") 直接使用，无需在 runtime 配置中定义。

## 实现范围

implemented：43 项。完整逐项契约见本模块所附功能文档。

功能状态按当前 API 数据保留；implemented 表示该入口已存在，仍需阅读其限制（例如热更新端点可以明确返回不支持），不表示全部架构目标已落地。

## 功能目录

- [module.load(ws.redis)](http://127.0.0.1:8770/p/ws/?node=redis&document=contracts-redis-1#module-documents) — 从可信系统目录装载 Redis 原生 module 实例；不需要 runtime 定义。（implemented）
- [init / 配置](http://127.0.0.1:8770/p/ws/?node=redis&document=contracts-redis-3#module-documents) — 初始化实例配置；读取单实例/Cluster、认证和池参数。（implemented）
- [module.call(instance, config)](http://127.0.0.1:8770/p/ws/?node=redis&document=contracts-redis-3#module-documents) — 读取当前非敏感连接、配置段名和池参数。（implemented）
- [module.call(instance, configure)](http://127.0.0.1:8770/p/ws/?node=redis&document=contracts-redis-3#module-documents) — 更新 Redis/Cluster 连接与池参数并重启实例 worker；Web 表单使用该入口。（implemented）
- [module.call(instance, command)](http://127.0.0.1:8770/p/ws/?node=redis&document=contracts-redis-2#module-documents) — 在一个池化连接上执行一条 Redis 命令。（implemented）
- [module.call(instance, get)](http://127.0.0.1:8770/p/ws/?node=redis&document=contracts-redis-4#module-documents) — 读取一个字符串/二进制值。（implemented）
- [module.call(instance, set)](http://127.0.0.1:8770/p/ws/?node=redis&document=contracts-redis-4#module-documents) — 写入字符串/二进制值，可带 NX/XX/EX/PX/KEEPTTL。（implemented）
- [module.call(instance, del)](http://127.0.0.1:8770/p/ws/?node=redis&document=contracts-redis-4#module-documents) — 删除一个 key。（implemented）
- [module.call(instance, exists)](http://127.0.0.1:8770/p/ws/?node=redis&document=contracts-redis-4#module-documents) — 判断 key 是否存在。（implemented）
- [module.call(instance, expire)](http://127.0.0.1:8770/p/ws/?node=redis&document=contracts-redis-4#module-documents) — 设置 key 过期时间。（implemented）
- [module.call(instance, ttl)](http://127.0.0.1:8770/p/ws/?node=redis&document=contracts-redis-4#module-documents) — 读取 key 剩余 TTL。（implemented）
- [module.call(instance, incr)](http://127.0.0.1:8770/p/ws/?node=redis&document=contracts-redis-4#module-documents) — 对整数 key 自增。（implemented）
- [module.call(instance, hget)](http://127.0.0.1:8770/p/ws/?node=redis&document=contracts-redis-5#module-documents) — 读取一个 hash 字段。（implemented）
- [module.call(instance, hset)](http://127.0.0.1:8770/p/ws/?node=redis&document=contracts-redis-5#module-documents) — 写入一个或多个 hash 字段。（implemented）
- [module.call(instance, hgetall)](http://127.0.0.1:8770/p/ws/?node=redis&document=contracts-redis-5#module-documents) — 读取全部 hash 字段。（implemented）
- [module.call(instance, hdel)](http://127.0.0.1:8770/p/ws/?node=redis&document=contracts-redis-5#module-documents) — 删除一个或多个 hash 字段。（implemented）
- [module.call(instance, hexpire)](http://127.0.0.1:8770/p/ws/?node=redis&document=contracts-redis-6#module-documents) — 设置 hash 字段的 TTL（秒）。（implemented）
- [module.call(instance, hpexpire)](http://127.0.0.1:8770/p/ws/?node=redis&document=contracts-redis-6#module-documents) — 设置 hash 字段的 TTL（毫秒）。（implemented）
- [module.call(instance, hexpireat)](http://127.0.0.1:8770/p/ws/?node=redis&document=contracts-redis-6#module-documents) — 设置 hash 字段的绝对过期时间（Unix 秒）。（implemented）
- [module.call(instance, hpexpireat)](http://127.0.0.1:8770/p/ws/?node=redis&document=contracts-redis-6#module-documents) — 设置 hash 字段的绝对过期时间（Unix 毫秒）。（implemented）
- [module.call(instance, httl)](http://127.0.0.1:8770/p/ws/?node=redis&document=contracts-redis-6#module-documents) — 读取 hash 字段剩余 TTL（秒）。（implemented）
- [module.call(instance, hpttl)](http://127.0.0.1:8770/p/ws/?node=redis&document=contracts-redis-6#module-documents) — 读取 hash 字段剩余 TTL（毫秒）。（implemented）
- [module.call(instance, hpersist)](http://127.0.0.1:8770/p/ws/?node=redis&document=contracts-redis-6#module-documents) — 移除 hash 字段的 TTL。（implemented）
- [module.call(instance, lpush)](http://127.0.0.1:8770/p/ws/?node=redis&document=contracts-redis-7#module-documents) — 从头部插入列表元素。（implemented）
- [module.call(instance, rpush)](http://127.0.0.1:8770/p/ws/?node=redis&document=contracts-redis-7#module-documents) — 从尾部插入列表元素。（implemented）
- [module.call(instance, lpop)](http://127.0.0.1:8770/p/ws/?node=redis&document=contracts-redis-7#module-documents) — 从头部弹出元素。（implemented）
- [module.call(instance, rpop)](http://127.0.0.1:8770/p/ws/?node=redis&document=contracts-redis-7#module-documents) — 从尾部弹出元素。（implemented）
- [module.call(instance, lrange)](http://127.0.0.1:8770/p/ws/?node=redis&document=contracts-redis-7#module-documents) — 读取列表区间。（implemented）
- [module.call(instance, llen)](http://127.0.0.1:8770/p/ws/?node=redis&document=contracts-redis-7#module-documents) — 读取列表长度。（implemented）
- [module.call(instance, sadd)](http://127.0.0.1:8770/p/ws/?node=redis&document=contracts-redis-8#module-documents) — 添加集合成员。（implemented）
- [module.call(instance, srem)](http://127.0.0.1:8770/p/ws/?node=redis&document=contracts-redis-8#module-documents) — 删除集合成员。（implemented）
- [module.call(instance, smembers)](http://127.0.0.1:8770/p/ws/?node=redis&document=contracts-redis-8#module-documents) — 读取全部集合成员。（implemented）
- [module.call(instance, sismember)](http://127.0.0.1:8770/p/ws/?node=redis&document=contracts-redis-8#module-documents) — 判断集合成员是否存在。（implemented）
- [module.call(instance, scard)](http://127.0.0.1:8770/p/ws/?node=redis&document=contracts-redis-8#module-documents) — 读取集合基数。（implemented）
- [module.call(instance, zadd)](http://127.0.0.1:8770/p/ws/?node=redis&document=contracts-redis-11#module-documents) — 添加有序集合成员。（implemented）
- [module.call(instance, zrem)](http://127.0.0.1:8770/p/ws/?node=redis&document=contracts-redis-11#module-documents) — 删除有序集合成员。（implemented）
- [module.call(instance, zscore)](http://127.0.0.1:8770/p/ws/?node=redis&document=contracts-redis-11#module-documents) — 读取有序集合成员分数。（implemented）
- [module.call(instance, zrange)](http://127.0.0.1:8770/p/ws/?node=redis&document=contracts-redis-11#module-documents) — 按分数顺序读取成员区间。（implemented）
- [module.call(instance, zcard)](http://127.0.0.1:8770/p/ws/?node=redis&document=contracts-redis-11#module-documents) — 读取有序集合基数。（implemented）
- [module.call(instance, ping)](http://127.0.0.1:8770/p/ws/?node=redis&document=contracts-redis-13#module-documents) — 借出连接执行 PING。（implemented）
- [module.call(instance, stats)](http://127.0.0.1:8770/p/ws/?node=redis&document=contracts-redis-10#module-documents) — 返回池计数快照。（implemented）
- [module.call(instance, close)](http://127.0.0.1:8770/p/ws/?node=redis&document=contracts-redis-9#module-documents) — 关闭实例的空闲连接/Cluster context。（implemented）
- [Reply 映射](http://127.0.0.1:8770/p/ws/?node=redis&document=contracts-redis-12#module-documents) — Redis 回复到 Lua 的映射。（implemented）