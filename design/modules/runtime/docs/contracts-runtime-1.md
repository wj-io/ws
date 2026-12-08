# 进程入口与启动配置：构建与发布

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `Make本机原生产物与路径查询` — 按真实本机OS/CPU隔离原生产物，并查询精确构建目录。（implemented）
- `make install` — 将本机ws与配套运行库、系统module安装到用户前缀，提供PATH中的ws入口。（implemented）
- `make all / macos / linux` — 用macOS本机与Linux builder容器生成实际双系统产物。（implemented）
- `WS统一发布版本` — 以仓库根VERSION作为WS发布版本的唯一手工维护入口。（implemented）
- `Make清理生成物` — 默认清除全项目标准生成物，并保留显式定点清理入口。（implemented）

---

## Make本机原生产物与路径查询

实现状态：**implemented**；契约来源：`docs/api/data/runtime.json`，条目 `native-build-layout`。

### 名称

Make本机原生产物与路径查询

### 完整签名

make [BUILD=DIR]; make build [BUILD=DIR]; make native [BUILD=DIR]; make -s print-platform; make -s print-build-dir; make -s print-ws-path

### 分类

构建与发布

### 用途

按真实本机OS/CPU隔离原生产物，并查询精确构建目录。

### 实现状态

implemented

### 适用语言/范围

构建配置

### 实现来源

Makefile

### 行为与约束

- 默认make等同make build，生成本机完整开发产物；显式make native仅构建原生产物。BUILD默认build/<host-platform>，平台来自当前原生构建环境；Darwin统一macos、aarch64/arm64统一arm64、amd64/x86_64统一x86_64。make all/macos/linux的多系统编排另见双系统构建条目。
- make build是本机完整开发产物的快捷入口，等同native stubs docs vscode-extension：编译ws、独立底层库及C/WS框架module，生成SDK/编辑器声明、API和WS语言HTML文档，并打包两个VSCode扩展。它使用现有增量依赖，可加-j4并行执行；BUILD仍为精确覆盖。
- bin/ws、lib/libwsio.*、原生modules、对象/归档、内部工具、VSIX及原生扩展发布包均在所选BUILD内。build/examples仍是共享的WS/Lua文本构建代，不得放原生产物；language/sdk保存统一声明。
- 本机build/native及测试目标的显式BUILD为精确路径覆盖，不额外拼接平台。路径查询传入同一BUILD时返回对应位置；print-platform只报告当前本机平台，另外两个查询返回绝对路径，均不触发构建，也不枚举all的全部目标。
- Make导出WS_BUILD_DIR=所选BUILD的绝对路径，供Python工具/测试内部透传，避免自定义BUILD或sanitizer错误回到默认目录；它不替代Make的BUILD参数，也不选择交叉编译目标。
- 本机目录使用.build-platform.json登记身份；不匹配平台、无效标记或旧未标记原生产物拒绝复用。make sanitize使用所选BUILD/sanitize；默认make clean清理全项目标准生成物，显式BUILD和clean-current用于定点清理，详见Make清理生成物条目。
- 原生子Make不会仅凭TARGET_OS/TARGET_ARCH变量改变系统；双系统构建通过tools/build_all.py在macOS本机和Linux容器内分别执行native。目标目录名、计划输出与实际二进制/运行测试分别验证。

### 参数

#### BUILD

##### 名称

BUILD

##### 类型

path

##### 必填

false

##### 默认值

build/<host-platform>

##### 行为与约束

本机build/native及测试目标的原生产物目录，精确覆盖；可使用项目build/树内的相对或绝对路径。不同系统/架构使用独立目录。

#### WS_BUILD_DIR

##### 名称

WS_BUILD_DIR

##### 类型

environment path

##### 必填

false

##### 默认值

Make选定BUILD的绝对路径

##### 行为与约束

内部Make到Python的透传值；直接工具显式--build/--binary继续优先，不能用于声明另一目标OS/CPU。

### 返回值

#### print-platform

##### 名称

print-platform

##### 类型

string

##### 行为与约束

本机规范平台名，以换行结束，例如macos-arm64或linux-x86_64。

#### print-build-dir

##### 名称

print-build-dir

##### 类型

absolute path

##### 行为与约束

所选BUILD的绝对路径。

#### print-ws-path

##### 名称

print-ws-path

##### 类型

absolute path

##### 行为与约束

所选BUILD/bin/ws的绝对路径；查询不保证文件已经构建。

### 失败方式

#### build platform mismatch

##### 错误码/代码

build platform mismatch

##### 行为与约束

所选目录已登记为其它OS/CPU，拒绝复用且不删除文件；改用新BUILD或显式清理原目录。

#### unstamped native build outputs

##### 错误码/代码

unstamped native build outputs

##### 行为与约束

旧目录已有未登记原生对象/库/可执行文件，拒绝直接接纳。

#### unsupported cross-compilation selectors

##### 错误码/代码

unsupported cross-compilation selectors

##### 行为与约束

TARGET_OS/TARGET_ARCH不改变原生子Make的系统；应使用正式all/macos/linux编排目标和LINUX_ARCH选择，而不是只改目录名。

### 具体示例

#### 一个命令更新本机全部开发产物

##### 标题

一个命令更新本机全部开发产物

##### 适用语言/范围

sh

##### 错误码/代码

```sh
make
# 可选并行：make -j4
# 显式同义入口：make build
# 若需先清理本机产物：先单独执行make clean-current，再执行make
```

#### 默认本机目录

##### 标题

默认本机目录

##### 适用语言/范围

sh

##### 错误码/代码

```sh
make -s print-platform
BUILD_DIR=$(make -s print-build-dir)
WS=$(make -s print-ws-path)
make -j4 native
"$WS" --version
# VSIX位于 "$BUILD_DIR/extensions/"；原生扩展包位于 "$BUILD_DIR/extensions/native/"
```

#### 精确覆盖与sanitizer

##### 标题

精确覆盖与sanitizer

##### 适用语言/范围

sh

##### 错误码/代码

```sh
make native BUILD=build/custom-native -j4
WS=$(make -s print-ws-path BUILD=build/custom-native)
"$WS" --version
make BUILD=build/custom-native sanitize
# sanitizer在build/custom-native/sanitize/，不会再插入平台名
```

### 限制与注意

- 平台路径是产物隔离约定；完整双系统构建与Linux容器参数见multi-system-build条目，不把--plan当作编译完成。

### 源码溯源

- `Makefile`；SHA-256 `7be7f5901816335d1a624b285924482a838194bb3d468c79c0241b59706d1b97`；[实现归属](http://127.0.0.1:8770/p/ws/?node=build)。


---

## make install

实现状态：**implemented**；契约来源：`docs/api/data/runtime.json`，条目 `make-install`。

### 名称

make install

### 完整签名

make install [PREFIX=DIR] [BUILD=DIR]; python3 tools/install_ws.py [--build DIR] [--prefix DIR]

### 分类

构建与发布

### 用途

将本机ws与配套运行库、系统module安装到用户前缀，提供PATH中的ws入口。

### 实现状态

implemented

### 适用语言/范围

Shell / 安装配置

### 实现来源

tools/install_ws.py

### 行为与约束

- make install先完成当前平台的native构建，再调用安装工具。默认前缀为$(HOME)/.local，安装命令入口为PREFIX/bin/ws，运行时存放在PREFIX/share/ws。默认make和make build只生成开发产物，不执行安装。
- 部署内容为ws可执行文件、lib/libwsio动态库及modules/c、modules/ws中的具名module，保留原有bin/lib/modules相对布局。编译器和框架SDK已嵌入ws；外置SDK、stubs、HTML及VSIX不属于运行时安装内容。
- 安装根使用.ws-install-root.json登记管理身份；快照使用.install-manifest.json记录ws_version、平台及内容身份。对外版本入口统一为releases/<VERSION>，不追加平台或哈希，安装输出也显示该版本路径。源VERSION与二进制/构建信息不一致时拒绝安装，不把另一版本或平台的旧产物包装成当前发布。
- PREFIX/share/ws/.builds/<digest>保存按内容摘要区分的隐藏不可变快照；releases/<VERSION>相对链接到../.builds/<digest>，current相对链接到releases/<VERSION>。PREFIX/bin/ws相对链接到../share/ws/launcher；POSIX launcher先取得current的稳定物理快照绝对路径，再exec其中的bin/ws，保留参数、调用cwd和PID/信号，避免运行中跨快照定位依赖。
- 同版本重装也可更新安装内容：完整快照准备并校验后，原子更新releases/<VERSION>并切换current，旧快照继续保留，不覆盖已有进程正在使用的文件。只更新安装器登记管理的入口和链接，遇到未知内容或不安全目标时拒绝覆盖；不把构建目录或源码目录作为安装后的运行依赖。
- 安装器不修改shell配置。PREFIX/bin不在PATH时提示需要加入的路径；默认前缀通常使用export PATH="$HOME/.local/bin:$PATH"。业务配置、源码项目及执行cwd仍由应用选择。

### 参数

#### PREFIX

##### 名称

PREFIX

##### 类型

filesystem path / Make variable

##### 必填

false

##### 默认值

$(HOME)/.local

##### 行为与约束

安装前缀。入口在PREFIX/bin/ws，运行时在PREFIX/share/ws；可为当前用户选择其它可写目录。不会改变Make的原生产物BUILD。

#### BUILD

##### 名称

BUILD

##### 类型

filesystem path / Make variable

##### 必填

false

##### 默认值

build/<host-platform>

##### 行为与约束

待构建并安装的本机精确构建目录；不追加平台名。须与实际平台标记、构建信息和源码VERSION一致。

#### --prefix

##### 名称

--prefix

##### 类型

filesystem path / CLI option

##### 必填

false

##### 默认值

用户主目录下.local

##### 行为与约束

独立调用tools/install_ws.py时的安装前缀，对应Make的PREFIX。

#### --build

##### 名称

--build

##### 类型

filesystem path / CLI option

##### 必填

false

##### 默认值

当前本机构建目录

##### 行为与约束

独立安装工具读取的既有产物目录；直接调用工具不会代替native构建，先生成配套产物。

### 返回值

#### PREFIX/bin/ws

##### 名称

PREFIX/bin/ws

##### 类型

relative symbolic link

##### 行为与约束

指向../share/ws/launcher的受管理命令入口；PATH包含PREFIX/bin后可直接调用ws。

#### PREFIX/share/ws/current

##### 名称

PREFIX/share/ws/current

##### 类型

relative symbolic link

##### 行为与约束

指向releases/<VERSION>的当前安装版本；版本入口再指向完整隐藏快照，更新通过原子替换链接生效。

#### PREFIX/share/ws/releases/<VERSION>

##### 名称

PREFIX/share/ws/releases/<VERSION>

##### 类型

relative symbolic link

##### 行为与约束

面向用户的版本路径，不拼接平台或哈希；相对指向../.builds/<digest>中的不可变快照，同版本重装可原子更新此链接。

#### releases/<VERSION>/.install-manifest.json.ws_version

##### 名称

releases/<VERSION>/.install-manifest.json.ws_version

##### 类型

string

##### 行为与约束

版本入口所指快照的WS版本，与安装时根VERSION、二进制和构建信息一致；同一清单保留平台及内容身份。

#### exit_code

##### 名称

exit_code

##### 类型

integer

##### 行为与约束

构建与安装成功为0；前提、内容校验或文件操作失败为非0。

### 失败方式

#### 版本、平台或产物校验失败

##### 错误码/代码

版本、平台或产物校验失败

##### 行为与约束

源码VERSION与构建信息/二进制不一致，或运行时、库、module等必需产物缺失、不合法时拒绝安装。

#### 安装路径冲突

##### 错误码/代码

安装路径冲突

##### 行为与约束

现有入口、安装根、版本链接或快照不属于可安全更新的受管理安装；拒绝覆盖未知内容。

#### 文件系统错误

##### 错误码/代码

文件系统错误

##### 行为与约束

权限不足、复制、校验、建目录或原子链接切换失败时返回非0，不伪装安装成功。

### 限制与注意

- 默认安装目录独立于项目源码/build，后续make clean不删除默认安装；自定义PREFIX的存放位置由调用方选择。
- 升级不会自动重启已有业务进程，也不是运行中代码热更新；旧快照继续保留。此前受管理的长目录名安装保持兼容，不在本接口中自动删除。
- 本接口不安装或发布VSCode插件，也不修改PATH或用户的shell启动文件。

### 具体示例

#### 安装到当前用户的默认前缀

##### 标题

安装到当前用户的默认前缀

##### 适用语言/范围

sh

##### 错误码/代码

```sh
make install
# 如果当前shell的PATH尚未包含~/.local/bin：
export PATH="$HOME/.local/bin:$PATH"
ws --version
```

#### 自定义前缀与本机构建目录

##### 标题

自定义前缀与本机构建目录

##### 适用语言/范围

sh

##### 错误码/代码

```sh
make install PREFIX="$HOME/tools/ws" BUILD=build/custom-native
"$HOME/tools/ws/bin/ws" --version
```

#### 直接安装已构建的本机产物

##### 标题

直接安装已构建的本机产物

##### 适用语言/范围

sh

##### 错误码/代码

```sh
make native
BUILD_DIR=$(make -s print-build-dir)
python3 tools/install_ws.py --build "$BUILD_DIR" --prefix "$HOME/.local"
```

### 源码溯源

- `tools/install_ws.py`；SHA-256 `699b32e27cf9d257714b46f051ffb503c5ee34358bdf6a867fc4e9cc1bc604ba`；[实现归属](http://127.0.0.1:8770/p/ws/?node=install)。


---

## make all / macos / linux

实现状态：**implemented**；契约来源：`docs/api/data/runtime.json`，条目 `multi-system-build`。

### 名称

make all / macos / linux

### 完整签名

make all|macos|linux; python3 tools/build_all.py --target all|macos|linux [options]

### 分类

构建与发布

### 用途

用macOS本机与Linux builder容器生成实际双系统产物。

### 实现状态

implemented

### 适用语言/范围

构建配置

### 实现来源

tools/build_all.py

### 行为与约束

- 默认make等同make build，生成本机完整开发产物；显式make native仅构建原生产物；显式make all编排macOS和Linux两个系统，make macos/make linux可只选一个。默认Linux为arm64，all架构选择会同时生成linux-arm64和linux-x86_64。
- Make的all/macos/linux目标固定使用各目标平台目录，拒绝命令行或环境显式设置BUILD，不默默忽略。需要自定义本机目录时使用native；native/test/clean的精确覆盖语义不变。
- macOS部分必须在macOS上使用本机工具链和Apple SDK。当前不实现远程Mac构建；Linux主机请求all或macos时明确失败，不仅构建Linux后报告全部完成。
- Linux部分始终在Debian bookworm builder容器中执行make native，映射所选linux/arm64或linux/amd64架构。容器执行或模拟能力不足时失败，不静默回退到另一架构。
- auto按Podman、Docker顺序寻找CLI；引擎及VM/daemon需要事先可用，编排器不会自动启动或停止。自动找到的CLI不可用时应修复环境或显式指定另一个引擎。
- 首次使用或builder recipe变化时可能联网拉取基础镜像并安装系统构建工具。vendor源码与归档来自当前仓库，不fetch项目源码；实际源码构建容器使用network none，以宿主UID:GID映射同一绝对工作区。Podman运行使用keep-id。
- 输出固定按目标系统与架构分目录，每个目标生成bin/ws、lib/libwsio.dylib或.so、具名module与发布包。编排器核对ELF/Mach-O格式、CPU和.build-platform.json，不能改名或复制宿主二进制冒充Linux。
- 各系统编译参数通过MACOS_/LINUX_前缀独立传递。宿主CC/AR/CFLAGS/CPPFLAGS/LDFLAGS、SDKROOT及递归Make环境不混传；外层make -j不替代BUILD_JOBS。
- 当前各目标按计划顺序构建，BUILD_JOBS控制每个目标内部的Make并行度；一次all请求包含两个系统，不承诺同时运行两个编译器。
- --plan仅返回JSON计划，不探测引擎、不拉镜像、不编译，不构成编译或测试成功。实际构建只有全部请求目标完成并通过产物校验才返回成功；部分产物可能保留，但失败不回滚或冒称全部完成。
- 项目清理规则维持make-clean-generated条目；容器镜像、VM与引擎缓存属于用户环境，不在make clean范围内。

### 参数

#### --target / Make goal

##### 名称

--target / Make goal

##### 类型

string

##### 必填

false

##### 默认值

all（Python编排CLI）；Make默认build

##### 行为与约束

编排目标all、macos或linux。all包含两个系统，不是本机目标的别名。

#### BUILD

##### 名称

BUILD

##### 类型

path

##### 必填

false

##### 默认值

all/macos/linux不允许显式设置

##### 行为与约束

Make编排目标固定按目标系统和架构分目录；命令行或环境显式设置会拒绝。此限制不改变native/test/clean的精确覆盖。

#### LINUX_ARCH / --linux-arch

##### 名称

LINUX_ARCH / --linux-arch

##### 类型

string

##### 必填

false

##### 默认值

arm64

##### 行为与约束

arm64、x86_64或all；只作用于Linux目标。对应容器平台linux/arm64、linux/amd64。

#### CONTAINER_ENGINE / --engine

##### 名称

CONTAINER_ENGINE / --engine

##### 类型

string

##### 必填

false

##### 默认值

auto

##### 行为与约束

auto、podman、docker或绝对CLI路径；不接受附带命令参数的拼接shell字符串。auto优先找到Podman，再找Docker，不负责启停引擎。

#### BUILD_JOBS / --jobs

##### 名称

BUILD_JOBS / --jobs

##### 类型

integer

##### 必填

false

##### 默认值

4

##### 行为与约束

每个目标子Make的并行度，1..1024；不继承外层Make jobserver。

#### MACOS_CC / LINUX_CC

##### 名称

MACOS_CC / LINUX_CC

##### 类型

command string

##### 必填

false

##### 默认值

cc

##### 行为与约束

分别为所属系统的C编译器；不是将宿主编译器自动映射进容器。

#### MACOS_AR / LINUX_AR

##### 名称

MACOS_AR / LINUX_AR

##### 类型

command string

##### 必填

false

##### 默认值

ar

##### 行为与约束

分别为所属系统的归档工具。

#### MACOS_CFLAGS / LINUX_CFLAGS

##### 名称

MACOS_CFLAGS / LINUX_CFLAGS

##### 类型

string

##### 必填

false

##### 默认值

-O2 -g

##### 行为与约束

所属系统附加编译选项；含空格时按一个Make变量值传入，通用宿主CFLAGS不混传。

#### MACOS_CPPFLAGS / LINUX_CPPFLAGS

##### 名称

MACOS_CPPFLAGS / LINUX_CPPFLAGS

##### 类型

string

##### 必填

false

##### 默认值

空字符串

##### 行为与约束

所属系统预处理选项。

#### MACOS_LDFLAGS / LINUX_LDFLAGS

##### 名称

MACOS_LDFLAGS / LINUX_LDFLAGS

##### 类型

string

##### 必填

false

##### 默认值

空字符串

##### 行为与约束

所属系统链接选项。

#### --plan

##### 名称

--plan

##### 类型

flag

##### 必填

false

##### 默认值

关闭

##### 行为与约束

只输出schema_version=1计划JSON，不执行引擎探测、容器构建或编译。参数、目标宿主和recipe有效性仍会检查。

### 返回值

#### exit_status

##### 名称

exit_status

##### 类型

integer

##### 行为与约束

0表示全部请求目标实际完成，或成功展示计划；非零表示参数/宿主/引擎/镜像/编译或产物验证失败。计划成功不是编译成功。

#### --plan JSON

##### 名称

--plan JSON

##### 类型

object

##### 行为与约束

含schema_version、target、workspace、host_platform、jobs、engine、images、targets，以及首次镜像联网和实际构建network=none的声明；targets含platform/build_dir/binary/provider和argv。

### 失败方式

#### explicit BUILD rejected

##### 错误码/代码

explicit BUILD rejected

##### 行为与约束

Make编排目标收到显式BUILD；应使用固定目标目录，或改用native进行精确覆盖的本机构建。

#### unsupported macOS builder

##### 错误码/代码

unsupported macOS builder

##### 行为与约束

非macOS宿主请求macos/all而没有受支持Mac构建环境；当前远程Mac未实现。

#### container engine unavailable

##### 错误码/代码

container engine unavailable

##### 行为与约束

找不到CLI、daemon/VM未启动、镜像拉取或架构probe失败；不自动切换架构或启停用户VM。

#### native build failed

##### 错误码/代码

native build failed

##### 行为与约束

目标子Make非零，整体失败；可能已留下另一目标的有效产物。

#### artifact identity mismatch

##### 错误码/代码

artifact identity mismatch

##### 行为与约束

缺失或错误的ELF/Mach-O、CPU或平台标记，拒绝报告完整成功。

### 具体示例

#### 一次请求构建两个系统

##### 标题

一次请求构建两个系统

##### 适用语言/范围

sh

##### 错误码/代码

```sh
# 先由用户启动Podman或Docker及所需VM
make all LINUX_ARCH=arm64 CONTAINER_ENGINE=auto BUILD_JOBS=4
# 只构建Linux x86_64（需要引擎具备该架构执行能力）
make linux LINUX_ARCH=x86_64
```

#### 全部Linux架构与分目标编译参数

##### 标题

全部Linux架构与分目标编译参数

##### 适用语言/范围

sh

##### 错误码/代码

```sh
make all LINUX_ARCH=all MACOS_CFLAGS="-O1 -g" LINUX_CFLAGS="-O2 -g"
make macos
```

#### 仅展示计划

##### 标题

仅展示计划

##### 适用语言/范围

sh

##### 错误码/代码

```sh
python3 tools/build_all.py --target all --linux-arch arm64 --engine podman --jobs 4 --plan
# 不执行编译，不能视作双系统产物已经生成
```

### 限制与注意

- 源码归档本地存在不等于首次准备Linux builder完全离线；离线运行需预先具备对应镜像与系统工具。
- 原生CI矩阵按各runner执行native/test，单Mac双系统编排是另一个验收环境；构建完成不自动证明完整运行时测试已经通过。
- 容器工作区使用绝对路径映射，仓库路径包含冒号、换行或NUL时拒绝计划。

### 源码溯源

- `tools/build_all.py`；SHA-256 `c8ac853566bb9a3f7a5b4d0224d388a49772e67974f01c113b822860d5164aa1`；[实现归属](http://127.0.0.1:8770/p/ws/?node=build)。


---

## WS统一发布版本

实现状态：**implemented**；契约来源：`docs/api/data/runtime.json`，条目 `ws-release-version`。

### 名称

WS统一发布版本

### 完整签名

VERSION; make version-sync; make check-version; make -s print-version; make test-version

### 分类

构建与发布

### 用途

以仓库根VERSION作为WS发布版本的唯一手工维护入口。

### 实现状态

implemented

### 适用语言/范围

构建配置

### 实现来源

VERSION

### 行为与约束

- VERSION是单行ASCII语义版本号，允许预发布和构建元数据，例如MAJOR.MINOR.PATCH-dev；当前值通过make -s print-version查询。文件缺失、空白、非法数字或多行内容会让构建与打包失败，不回退到其它版本。
- 运行时ws --version、编译器check/build --version及其language_version、SDK index.json的ws_version、两份HTML手册和两个VSCode插件使用同一发布版本。构建时将值嵌入运行时与编译器，部署运行不读取仓库VERSION。
- make native、make language-sdk、make docs和VSIX目标会同步生成的package.json版本字段；make version-sync也可单独同步，make check-version只检查不修复。发布版本不从环境变量、Git标签或旧package.json推断。
- 两个VSIX的默认文件名为ws-language-<VERSION>.vsix和ws-lua-debug-<VERSION>.vsix；ZIP内package.json、VSIX XML和VERSION快照一致。打包器直接读取VERSION，自定义输出路径不会改变包内版本，也不会在打包时修改源码。SDK版本不匹配时拒绝打包。
- 独立原生能力包的manifest.json与SDK子集写入ws_version，并携带有哈希登记的VERSION快照。provider_version继续表示独立能力库实现版本；ws_version表示本次框架发布版本。
- VERSION进入运行时VMBuildID、编译器compiler_build_id和SDK摘要输入，修改版本后增量构建会重新生成相关身份，不能把旧版本产物冒充新发布。make test-version检查读取规则、版本同步、当前二进制与VSIX打包一致性。

### 参数

#### VERSION

##### 名称

VERSION

##### 类型

ASCII text / SemVer

##### 必填

true

##### 行为与约束

仓库根文件，至多200字符；一个MAJOR.MINOR.PATCH版本，可带-prerelease及+build标识，末尾可有一个换行。数字主版本和纯数字预发布项不允许多余前导0。

#### version-sync

##### 名称

version-sync

##### 类型

Make target

##### 必填

false

##### 行为与约束

仅刷新两个扩展package.json的生成version字段，不构建、不安装或发布插件。

#### check-version

##### 名称

check-version

##### 类型

Make target

##### 必填

false

##### 行为与约束

校验VERSION格式及两个源manifest生成字段，过期时报错退出，运行make version-sync修复。

#### print-version

##### 名称

print-version

##### 类型

Make target

##### 必填

false

##### 行为与约束

仅输出VERSION值和换行，不触发编译。

#### test-version

##### 名称

test-version

##### 类型

Make target

##### 必填

false

##### 行为与约束

验证统一版本读取、生成字段、CLI和打包链路；需要本机编译器，可重建当前平台ws。

### 返回值

#### stdout / artifact metadata

##### 名称

stdout / artifact metadata

##### 类型

string / JSON

##### 行为与约束

print-version输出发布版本；--version首行ws <VERSION>；language_version和ws_version字段保留同一字符串。

#### exit_code

##### 名称

exit_code

##### 类型

integer

##### 行为与约束

合法且一致为0；格式错误、缺失或检查失败为非0。

### 失败方式

#### invalid/missing VERSION

##### 错误码/代码

invalid/missing VERSION

##### 行为与约束

版本文件不存在、无法读取或不是支持的单行SemVer时失败，不生成伪造版本。

#### stale version / SDK mismatch

##### 错误码/代码

stale version / SDK mismatch

##### 行为与约束

检查发现生成字段过期或插件SDK属于另一发布版本；先同步版本并重新生成SDK。

### 限制与注意

- LuaBase、编译器core_version/core_origin、语言profile、ABI、schema_version/format_version及独立provider_version描述各自实现或兼容性，保留实际值；它们不是WS发布版本。
- 更新发布版本时只编辑VERSION，再运行make stubs language-sdk docs、make native vscode-extension和make check-version check-stubs check-docs test-version。完整维护流程见docs/versioning.md。

### 具体示例

#### 统一升版与核对

##### 标题

统一升版与核对

##### 适用语言/范围

sh

##### 错误码/代码

```sh
# 编辑根目录VERSION，例如设置为新的语义版本
make version-sync
make -s print-version
make stubs language-sdk docs
make native vscode-extension
make check-version check-stubs check-docs test-version
WS=$(make -s print-ws-path)
"$WS" --version
"$WS" check --version --json
```

#### 按统一版本定位插件

##### 标题

按统一版本定位插件

##### 适用语言/范围

sh

##### 错误码/代码

```sh
BUILD_DIR=$(make -s print-build-dir)
WS_VERSION=$(make -s print-version)
# 安装 "$BUILD_DIR/extensions/ws-language-$WS_VERSION.vsix"
```

### 源码溯源

- `VERSION`；SHA-256 `f02880b17e4ef60ef45a1d03a6457c761f1c4e1167246f57fcb4016673cc736b`；[实现归属](http://127.0.0.1:8770/p/ws/?node=release)。


---

## Make清理生成物

实现状态：**implemented**；契约来源：`docs/api/data/runtime.json`，条目 `make-clean-generated`。

### 名称

Make清理生成物

### 完整签名

make clean; make clean BUILD=DIR; make clean-current; make clean-all

### 分类

构建与发布

### 用途

默认清除全项目标准生成物，并保留显式定点清理入口。

### 实现状态

implemented

### 适用语言/范围

构建配置

### 实现来源

tools/clean.py

### 行为与约束

- 默认make clean在没有显式BUILD覆盖时执行全项目清理；命令行或环境显式设置BUILD时，只清理项目ROOT/build树内的精确目录，不追加平台。make clean-current只清当前选中的BUILD，默认本机平台目录。make clean-all忽略BUILD选择，总是执行全项目清理。
- 全项目清理删除完整ROOT/build，包含旧未分平台布局、所有平台、sanitizer、共享WS/Lua examples、其中的报告、VSIX和原生发布包；还删除clib/<library>/build和clib/<library>/build-*独立库构建目录。
- 仓库内.ws-build/.ws-test/.ws-gen/.ws-run缓存只有具备与对应项目根匹配的正规.ws-build-root标记时才删除。默认重启缓存project/.ws-restart/<definition>逐叶检查同样标记且必须精确匹配project；未知/错误marker和符号链接保留。只有曾清除登记叶缓存且最终为空的.ws-restart父目录才被移除，不凭父目录名称删除未知内容。
- Python __pycache__只删除该目录直接包含的.pyc文件，并在目录为空时删除。未知文件和子目录保留，不泛化为删除全部ignored文件。
- language/sdk、stubs、docs/api与docs/language的HTML/data/assets及所有源码保留，包括ws gen生成的业务源码和未跟踪的新扩展源文件。任意用户--out/--report-dir目录和临时文件不会被猜测扫描删除；已位于上述明确生成目录内的内容仍随目录清理。 自定义restart_sources.build_root也不自动扫描清除，除非它位于上述ROOT/build标准生成树中。
- 符号链接目标不被递归跟随删除。真实文件系统删除错误报告并返回非零，不静默ignore_errors；清理不是跨目录事务，已经删除的生成物不会自动恢复。

### 参数

#### BUILD

##### 名称

BUILD

##### 类型

path

##### 必填

false

##### 默认值

clean未显式设置时清全项目；clean-current默认build/<host-platform>

##### 行为与约束

显式覆盖是项目ROOT/build树内的精确目标。对clean/clean-current有效；clean-all忽略该目标选择。

#### target

##### 名称

target

##### 类型

Make goal

##### 必填

true

##### 行为与约束

clean按是否显式BUILD选范围；clean-current只清所选BUILD；clean-all清全项目标准生成物。

### 返回值

#### exit_status

##### 名称

exit_status

##### 类型

integer

##### 行为与约束

0表示成功或没有符合范围的生成物；非零表示参数/路径保护、扫描或删除失败。保留的未知缓存内容不等于被授权删除。

### 失败方式

#### invalid clean target

##### 错误码/代码

invalid clean target

##### 行为与约束

定点路径为空、越出ROOT/build允许范围或指向受保护源码位置时拒绝。

#### filesystem error

##### 错误码/代码

filesystem error

##### 行为与约束

真实扫描、权限或删除错误不忽略，非零退出；不会将部分成功报告为完整成功。

### 具体示例

#### 清理全部平台及旧布局

##### 标题

清理全部平台及旧布局

##### 适用语言/范围

sh

##### 错误码/代码

```sh
make clean
# 即使选择过其它BUILD也要清全部标准生成物：
make clean-all BUILD=build/custom-native
```

#### 只清精确构建目录

##### 标题

只清精确构建目录

##### 适用语言/范围

sh

##### 错误码/代码

```sh
make clean-current
make clean BUILD=build/custom-native
make clean-current BUILD=build/custom-native
```

### 限制与注意

- 这是有明确目录和缓存所有权边界的生成物清理，不是git clean；.gitignore本身不授予删除未知文件的权限。
- ROOT/build是标准生成目录，全项目清理会移除其中的所有平台和共享文本产物；需要保留的报告应另行保存。
- 容器镜像、VM及容器引擎缓存属于用户环境，不在项目clean范围内。
- 重启默认缓存的标记必须为WS-BUILD-ROOT 1加真实project_root，与其项目目录精确匹配；清理生成缓存不会撤销进程已经捕获的loader版本，但在运行中清理与后台重新构建同时发生不构成事务。

### 源码溯源

- `tools/clean.py`；SHA-256 `9423b406c59e90d60b36a8c14e237a26093617b1ea0c5c47a92657282ea2ec99`；[实现归属](http://127.0.0.1:8770/p/ws/?node=clean)。


