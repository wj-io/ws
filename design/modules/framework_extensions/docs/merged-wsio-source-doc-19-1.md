> 来源 `clib/wsio/README.md`；SHA-256 `7e474b2749f9e834a740a9a0732fd989b90d6dbb7673aa6c9c83863a6224d37a`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。

# wsio C 核心

`wsio` 提供 ByteBuf、非阻塞 TCP/UDP、WCP消息协议和 reactor。核心不依赖 Lua、WS VM、业务 module 或调度器；macOS 使用 kqueue，Linux 使用 epoll。

源码与公开接口分别位于 `src/` 和 `include/wsio/`。WS 的 Lua 绑定在主工程 `src/buffer/`，协程调度桥在 `src/net/runtime_adapter.inc`。WCP桥位于 `src/wcp/runtime_adapter.inc`。业务使用 `ws.bytebuf`、`ws.net`、`ws.wcp`。

WCP核心使用同一WsNet/reactor与ByteBuf pool，通过末尾追加的版本化函数表接入；新增结构布局在接入前校验。`test`包含独立WCP握手、分片、COW、多link和重连回归。来源记录见 `src/wcp/ORIGIN.json`。

## 独立构建

在仓库根目录执行：

```sh
make -C clib/wsio
make -C clib/wsio static
make -C clib/wsio test
```

默认输出目录为 `clib/wsio/build/<platform>`，按本机操作系统和架构隔离。例如：

- Apple Silicon macOS：`clib/wsio/build/macos-arm64/lib/libwsio.dylib`。
- Linux x86_64：`clib/wsio/build/linux-x86_64/lib/libwsio.so`。
- Linux ARM64：`clib/wsio/build/linux-arm64/lib/libwsio.so`。

`aarch64` 统一命名为 `arm64`，`amd64` 统一命名为 `x86_64`。可选静态产物为同目录下的 `libwsio.a`，供独立 C 程序使用；WS 主程序使用动态 provider。

查询本机平台和最终输出目录，不触发编译：

```sh
make -s -C clib/wsio print-platform
make -s -C clib/wsio print-build-dir
```

这是本机原生构建。`TARGET_OS`、`TARGET_ARCH` 不作为目标选择器，显式设置会报错；仅修改目录名不会生成另一系统的二进制。通过高级 `CC`、`CFLAGS` 配置交叉工具链也不在当前支持范围。

纯核心与静态构建仅需 C17 编译器、系统 socket/reactor 与 pthread。共享库另编译 `src/extension.c` 描述符适配层，该文件只依赖公开 C SDK `extension/ws_extension.h`，不使用 WS 私有结构。通过 `WS_SDK_INCLUDE` 指定提供此头文件的 include 根目录，仓库中默认为 `../../src`。

支持 `CC`、`AR`、`BUILD`、`CPPFLAGS`、`CFLAGS`、`LDFLAGS`。显式 `BUILD` 是相对 `clib/wsio` 的精确路径（也可用绝对路径），不会额外追加平台名。例如 `BUILD=build/custom` 的库目录就是 `clib/wsio/build/custom/lib`。

输出目录记录原生平台标记；不同系统/架构不能复用同一显式 `BUILD`。没有标记的旧非空目录也会拒绝使用，需要选择新目录或明确清理，不能据目录名称推断旧产物平台。切换 sanitizer、编译器或编译参数时仍应使用独立的 `BUILD`；平台标记不验证这些工具链差异。例：

```sh
wsio_platform="$(make -s -C clib/wsio print-platform)"
make -C clib/wsio BUILD="build/$wsio_platform-sanitize" \
  CFLAGS='-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer' \
  LDFLAGS='-fsanitize=address,undefined' test
```

`test-unit` 检查 ByteBuf 生命周期、COW、配额、分配失败、reactor 和版本化动态入口；`test-net` 绑定本机临时 TCP/UDP 端口，检查 IPv4/IPv6、发送 pin、超时和取消。

Linux 普通共享构建使用 `-z defs` 检查未解析符号；sanitizer 构建省略此选项，由带相同 sanitizer 的最终程序提供运行库。这遵循 [Clang AddressSanitizer 的共享库链接要求](https://clang.llvm.org/docs/AddressSanitizer.html#usage)。不能把依赖 sanitizer 的共享库当作普通发布产物。

## 清理构建产物

```sh
make -C clib/wsio clean                          # 未设置 BUILD：清理本库 build/ 和旧 build-* 目录
make -C clib/wsio BUILD=build/custom clean        # 显式 BUILD：仅清理指定目录
make -C clib/wsio clean-current                  # 仅清理当前平台的默认 BUILD
make -C clib/wsio clean-all                      # 无论 BUILD 设置如何，清理本库所有 build/、build-* 目录
```

环境变量中的 `BUILD` 也视为显式设置。清理只允许本库 `build/` 或直接子目录 `build-*` 内的路径，也可使用位于本库物理路径下的绝对路径；其他名称的目录不会自动推断为构建产物。库外路径、源码目录、含 `..` 的路径和 symlink 祖先会拒绝，目标本身是 symlink 时仅删除链接，不跟随到目标。库外自定义输出需由使用者单独管理。

`clean-all` 先验证全部候选再开始删除，删除失败返回非零。清理不依赖平台标记，因此也可移除旧的无标记构建目录。不要同时对同一构建目录运行编译和清理。

## C 接入与 ABI

动态库只导出两个入口：

- `ws_io_get_api_v1()`：返回只读的 `WsIoApiV1` 函数表。
- `ws_extension_entry_v1()`：返回 provider `wsio`、版本 `1.1.0`、capability `wsio.core` ABI `1.0` 的只读描述符。

动态 C 调用者通过 `wsio/api.h` 的版本表调用函数。完整可运行示例见 [tests/test_api.c](tests/test_api.c)：它使用 `dlopen`，校验 ABI、指针位数、公开结构体大小和全部函数指针，并在销毁所有对象后关闭库。

版本表覆盖 `api.def` 中的原生函数。表尾新增函数可通过 `struct_size` 协商；既有函数签名或 `WsBufLimits` 等公开结构体布局改变时，需要升级 ABI major。调用者须在使用函数指针前完成尺寸和布局检查。

`ws_buf_*`、`ws_net_*`、`ws_reactor_*` 实现符号在共享库中隐藏，避免被宿主的同名转发函数插入调用链。独立静态 C 程序可以直接包含相应头文件并链接 `libwsio.a`；该 archive 不含 WS 扩展入口适配层，也不要求扩展 SDK。

## 所有权和生命周期

同一 Runtime 的网络、MQ、各 VM 必须共用同一个 provider 和 ByteBuf pool。`ws_buf_from_pin` 拒绝不同 pool 的对象；跨 VM 传递共享原始块，接收方得到自己的只读 view，发送方修改采用 COW。

pool、owner、view、pin 和网络操作均通过创建它们的同版 API 释放。调用者不得自行 `free` opaque 对象，也不得将对象交给另一版本 provider。可写 view 属于其 owner 线程；不可变 pin 的保留/释放可跨线程。

创建 pool 时提供的 allocator 函数与 context 必须覆盖所有后代对象的生命周期。关闭发送方 owner 后，MQ 或网络操作仍可能保留 pin；不能将短命 VM、请求栈帧或临时任务用作 allocator context。

`submit_*` 接纳的操作，包括立即完成的操作，通过完成队列交给宿主。`context` 是借用的 opaque 标记；core 不解引用 Task，不恢复 Lua，也不管理业务任务。宿主在取消、module 停止和 task 释放时必须调用相应 `op_release`，避免残留完成项引用旧任务。

库句柄必须晚于所有对象、完成项、Lua userdata/finalizer 和释放回调销毁。WS 的当前使用方式让 provider 驻留进程生命周期；替换磁盘库后重启进程，不支持在存活 socket、pin 或 view 存在时卸载/热替换。
