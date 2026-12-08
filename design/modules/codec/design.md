# 消息 codec 与跨 VM 快照

src/message 实现有限载荷编码/解码与克隆；普通 Lua 对象复制，ByteBuf 通过进程内不可变 sidecar/pin 转移读取能力，计费包含实际保留字节。