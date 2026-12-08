# UDP 通信

TCP、UDP 与 reactor的功能主题。逐项契约保留在所属模块文档，本节点用于按职责导航。

## 功能与契约

- [net.udp_bind](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-3#module-documents)：创建绑定本地地址的UDP对象。（implemented）
  `net.udp_bind(host, port) -> socket|nil, error`
- [net.udp_connect](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-3#module-documents)：创建已连接UDP对象。（implemented）
  `net.udp_connect(host, port) -> socket|nil, error`
- [UdpSocket:recvfrom](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-3#module-documents)：等待一条UDP报文。（implemented）
  `UdpSocket:recvfrom([max_bytes[, timeout_ms]]) -> buffer|nil, error, peer|nil, truncated`
- [UdpSocket:send](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-3#module-documents)：发送一条UDP报文。（implemented）
  `UdpSocket:send(buffer[, timeout_ms]) -> count|nil, error`
- [UdpSocket:sendto](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-3#module-documents)：发送一条UDP报文。（implemented）
  `UdpSocket:sendto(buffer, host, port[, timeout_ms]) -> count|nil, error`

## 完整文档

- [TCP、UDP 与 reactor：UDP（文档 3）](http://127.0.0.1:8770/p/ws/?node=net&document=contracts-net-3#module-documents)