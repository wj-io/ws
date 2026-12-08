# 内嵌 JSON 类库

当前 VM 内 JSON 编解码、数组标记、null 与受限输入处理。

系统：JSON 编解码系统；公开名称：json（VM 内嵌类库）。

由 lualib catalog 登记的有界 JSON 兼容 Lua 实现；WS 通过 require("json") 使用，提供严格解析、明确的空值/数组语义和固定资源限额。

## 实现范围

implemented：5 项。完整逐项契约见本模块所附功能文档。

功能状态按当前 API 数据保留；implemented 表示该入口已存在，仍需阅读其限制（例如热更新端点可以明确返回不支持），不表示全部架构目标已落地。

## 功能目录

- [json.encode](http://127.0.0.1:8770/p/ws/?node=json&document=contracts-json-1#module-documents) — 将当前 VM 的 JSON 兼容值编码为有界 UTF-8 JSON。（implemented）
- [json.decode](http://127.0.0.1:8770/p/ws/?node=json&document=contracts-json-1#module-documents) — 严格解析一个完整的 UTF-8 JSON 值，保留空数组和 null。（implemented）
- [json.array](http://127.0.0.1:8770/p/ws/?node=json&document=contracts-json-2#module-documents) — 给普通稠密 table 标记数组形状，使空数组保持 []。（implemented）
- [json.is_array](http://127.0.0.1:8770/p/ws/?node=json&document=contracts-json-2#module-documents) — 只查询本 VM 的显式数组标记，区分解码后的 [] 与 {}。（implemented）
- [json.null](http://127.0.0.1:8770/p/ws/?node=json&document=contracts-json-2#module-documents) — 以 VM 内唯一只读哨兵表示 JSON null。（implemented）