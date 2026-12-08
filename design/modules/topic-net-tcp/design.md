# TCP 监听与读写

TCP、UDP 与 reactor的功能主题。逐项契约保留在所属模块文档，本节点用于按职责导航。

## 功能与契约

- [net.tcp_listen](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-2#module-documents)：创建非阻塞TCP监听器。（implemented）
  `net.tcp_listen(host, port[, backlog]) -> listener|nil, error`
- [net.tcp_connect](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-1#module-documents)：连接数字IP的TCP端点。（implemented）
  `net.tcp_connect(host, port[, timeout_ms]) -> stream|nil, error`
- [TcpListener:accept](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-2#module-documents)：等待并接受一个TCP连接。（implemented）
  `TcpListener:accept([timeout_ms]) -> stream|nil, error, peer|nil`
- [TcpStream:read](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-4#module-documents)：读取当前可用的一段TCP字节。（implemented）
  `TcpStream:read([max_bytes[, timeout_ms]]) -> buffer|nil, error`
- [TcpStream:write](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-4#module-documents)：完整写出ByteBuf可读区。（implemented）
  `TcpStream:write(buffer[, timeout_ms]) -> count|nil, error, partial`
- [TcpStream:shutdown_write](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-1#module-documents)：关闭TCP写方向，保留读方向。（implemented）
  `TcpStream:shutdown_write() -> true|nil, error`

## 完整文档

- [TCP、UDP 与 reactor：TCP监听（文档 2）](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-2#module-documents)
- [TCP、UDP 与 reactor：TCP连接](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-1#module-documents)
- [TCP、UDP 与 reactor：TCP读写（文档 4）](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-4#module-documents)