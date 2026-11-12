# 一份业务调试功能，两种交互

从仓库根执行（默认使用端口32323、32324）：

```sh
make native
WS=$(make -s print-ws-path)
"$WS" build --project examples/debug_tools/modules --out build/examples/debug_tools app/main.ws
"$WS" examples/debug_tools/runtime.ws
```

Telnet连接 `telnet 127.0.0.1 32323`：

```text
tools app
tool app cache stats
tool app cache items
tool app cache evict --key hello --confirm
history clear
```

上下键浏览当前连接历史，选中后可修改，Enter执行；历史最多100条、64KiB，断开释放，不写磁盘。认证命令与exec源码不保存。

浏览器打开 http://127.0.0.1:32324 ，选择“业务工具”。点击stats显示指标卡，items显示表格，evict填写key并确认执行。页面与Telnet调用同一个所属业务VM回调。

注册不要求调试服务已经启动，不赋予业务管理权限。关闭或重启app后旧注册项撤销，新VM重新注册。Web操作绑定目录快照中的incarnation，换代后刷新目录再操作；超时不代表撤销副作用，不自动重试。

这里只提供声明式页面：metrics、table、form、json。没有自定义HTML/JS资源注入能力。查询也需要主动点击，不自动执行业务回调。
