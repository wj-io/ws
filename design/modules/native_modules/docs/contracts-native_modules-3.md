# C/WS 具名 module 与 SDK：原生扩展SDK

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `WsNativeHostV1.set_top` — 仅截断当前可见栈，不允许增长。（implemented）
- `WsNativeHostV1.kind` — 查询枚举类型；ByteBuf单独区分，其他原生对象为OBJECT，不赋予跨MQ传递能力。（implemented）
- `WsNativeHostV1.identity` — 返回当前精确实例的借用身份；只活到实例销毁，不把名字当作incarnation。（implemented）
- `WsNativeHostV1.top` — 返回当前调用栈可见值数量。（implemented）
- `WsNativeHostV1.instance` — 返回当前实例create提供的借用指针；不转移所有权，不能借此访问其他VM。（implemented）
- `WsNativeHostV1.push_boolean` — 把0/非0压为boolean。（implemented）
- `WsNativeHostV1.get_string` — 返回带显式长度的借用二进制字符串，可含NUL；必须在yield/retaining前复制，不能保存借用指针。（implemented）
- `WsNativeHostV1.get_number` — 读取有限number；遵循schema number规则。（implemented）
- `WsNativeHostV1.push_number` — 压入有限number。（implemented）
- `WsNativeHostV1.get_boolean` — 读取boolean，返回0/非0；不是Lua任意值truthiness转换。（implemented）
- `WsNativeHostV1.push_integer` — 压入int64整数。（implemented）
- `WsNativeHostV1.push_nil` — 压入nil。（implemented）
- `WsNativeHostV1.get_integer` — 读取严格int64整数；类型/范围错误抛当前Task错误。（implemented）
- `WsNativeHostV1.push_function` — 压入由同一SDK约定调用的原生函数闭包；函数代码所属库必须保持加载。（implemented）
- `WsNativeHostV1.invoke` — 用栈顶nargs作为参数调用受控ws API，可yield；必须直接return结果。原参数栈被丢弃，k只收到结果或一个错误值。（implemented）
- `WsNativeHostV1.error` — 使用给定文本抛当前受保护任务错误；不会作为普通成功结果返回。（implemented）
- `WsNativeCall` — SDK类型：WsNativeCall（implemented）
- `WsNativeHostV1.push_value` — 复制当前栈值引用；仍在本VM，不是跨VM拷贝。（implemented）
- `WsNativeHostV1.push_ref` — 压入该VM有效引用的值，不消费引用。（implemented）
- `WsNativeHostV1.push_string` — 按length复制字节为本VM字符串；输入只在同步调用期间借用，可含NUL。（implemented）

---

## WsNativeHostV1.set_top

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-host-set-top`。

### 名称

WsNativeHostV1.set_top

### 完整签名

void (*set_top)(WsNativeCall *call, int top);

### 分类

原生扩展SDK

### 用途

仅截断当前可见栈，不允许增长。

### 行为与约束

- top范围0..当前top，负数或增长抛NATIVE_STACK；丢弃值可能影响GC，不得保留其借用指针。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/native/ws_native.h

### 参数

#### call

##### 名称

call

##### 类型

WsNativeCall *

##### 必填

true

##### 行为与约束

当前受保护调用的临时opaque句柄，不能保存、转交线程或在回调返回后使用。

#### top

##### 名称

top

##### 类型

int

##### 必填

true

##### 行为与约束

新的可见栈顶。

### 返回值



### 失败方式

#### NATIVE_* / host error

##### 错误码/代码

NATIVE_* / host error

##### 行为与约束

参数、ABI、描述符、类型或生命周期错误按对应阶段报告；原生致命错误不能在同进程安全恢复。host访问/分配错误会中止当前受保护Task。

### 限制与注意

- 所有host回调只限所属worker线程，可能分配/抛可恢复错误；C资源应先归instance或已登记cancel所有，不能依赖C栈自动析构。

### aliases



### 具体示例

#### 使用样例

##### 标题

使用样例

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 当前handler/continuation中，除call外各参数已按参数表准备。 */
host->set_top(call, top);
```

### 源码溯源

- `src/native/ws_native.h`；SHA-256 `7482516058cccf796465c516bf00bc64d4e74e7035a6067d682d1ad637101409`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


---

## WsNativeHostV1.kind

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-host-kind`。

### 名称

WsNativeHostV1.kind

### 完整签名

enum WsNativeValueKind (*kind)(WsNativeCall *call, int index);

### 分类

原生扩展SDK

### 用途

查询枚举类型；ByteBuf单独区分，其他原生对象为OBJECT，不赋予跨MQ传递能力。

### 行为与约束

- 查询枚举类型；ByteBuf单独区分，其他原生对象为OBJECT，不赋予跨MQ传递能力。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/native/ws_native.h

### 参数

#### call

##### 名称

call

##### 类型

WsNativeCall *

##### 必填

true

##### 行为与约束

当前受保护调用的临时opaque句柄，不能保存、转交线程或在回调返回后使用。

#### index

##### 名称

index

##### 类型

int

##### 必填

true

##### 行为与约束

1-based或负相对栈索引；必须指向当前可见值。

### 返回值

#### result

##### 名称

result

##### 类型

enum WsNativeValueKind

##### 行为与约束

查询枚举类型；ByteBuf单独区分，其他原生对象为OBJECT，不赋予跨MQ传递能力。

### 失败方式

#### NATIVE_* / host error

##### 错误码/代码

NATIVE_* / host error

##### 行为与约束

参数、ABI、描述符、类型或生命周期错误按对应阶段报告；原生致命错误不能在同进程安全恢复。host访问/分配错误会中止当前受保护Task。

### 限制与注意

- 所有host回调只限所属worker线程，可能分配/抛可恢复错误；C资源应先归instance或已登记cancel所有，不能依赖C栈自动析构。

### aliases



### 具体示例

#### 使用样例

##### 标题

使用样例

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 当前handler/continuation中，除call外各参数已按参数表准备。 */
enum WsNativeValueKind result = host->kind(call, index);
```

### 源码溯源

- `src/native/ws_native.h`；SHA-256 `7482516058cccf796465c516bf00bc64d4e74e7035a6067d682d1ad637101409`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


---

## WsNativeHostV1.identity

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-host-identity`。

### 名称

WsNativeHostV1.identity

### 完整签名

const WsNativeInstanceV1 *(*identity)(WsNativeCall *call);

### 分类

原生扩展SDK

### 用途

返回当前精确实例的借用身份；只活到实例销毁，不把名字当作incarnation。

### 行为与约束

- 返回当前精确实例的借用身份；只活到实例销毁，不把名字当作incarnation。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/native/ws_native.h

### 参数

#### call

##### 名称

call

##### 类型

WsNativeCall *

##### 必填

true

##### 行为与约束

当前受保护调用的临时opaque句柄，不能保存、转交线程或在回调返回后使用。

### 返回值

#### result

##### 名称

result

##### 类型

const WsNativeInstanceV1 *

##### 行为与约束

返回当前精确实例的借用身份；只活到实例销毁，不把名字当作incarnation。

### 失败方式

#### NATIVE_* / host error

##### 错误码/代码

NATIVE_* / host error

##### 行为与约束

参数、ABI、描述符、类型或生命周期错误按对应阶段报告；原生致命错误不能在同进程安全恢复。host访问/分配错误会中止当前受保护Task。

### 限制与注意

- 所有host回调只限所属worker线程，可能分配/抛可恢复错误；C资源应先归instance或已登记cancel所有，不能依赖C栈自动析构。

### aliases



### 具体示例

#### 使用样例

##### 标题

使用样例

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 当前handler/continuation中，除call外各参数已按参数表准备。 */
const WsNativeInstanceV1 * result = host->identity(call);
```

### 源码溯源

- `src/native/ws_native.h`；SHA-256 `7482516058cccf796465c516bf00bc64d4e74e7035a6067d682d1ad637101409`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


---

## WsNativeHostV1.top

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-host-top`。

### 名称

WsNativeHostV1.top

### 完整签名

int (*top)(WsNativeCall *call);

### 分类

原生扩展SDK

### 用途

返回当前调用栈可见值数量。

### 行为与约束

- 返回当前调用栈可见值数量。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/native/ws_native.h

### 参数

#### call

##### 名称

call

##### 类型

WsNativeCall *

##### 必填

true

##### 行为与约束

当前受保护调用的临时opaque句柄，不能保存、转交线程或在回调返回后使用。

### 返回值

#### result

##### 名称

result

##### 类型

int

##### 行为与约束

返回当前调用栈可见值数量。

### 失败方式

#### NATIVE_* / host error

##### 错误码/代码

NATIVE_* / host error

##### 行为与约束

参数、ABI、描述符、类型或生命周期错误按对应阶段报告；原生致命错误不能在同进程安全恢复。host访问/分配错误会中止当前受保护Task。

### 限制与注意

- 所有host回调只限所属worker线程，可能分配/抛可恢复错误；C资源应先归instance或已登记cancel所有，不能依赖C栈自动析构。

### aliases



### 具体示例

#### 使用样例

##### 标题

使用样例

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 当前handler/continuation中，除call外各参数已按参数表准备。 */
int result = host->top(call);
```

### 源码溯源

- `src/native/ws_native.h`；SHA-256 `7482516058cccf796465c516bf00bc64d4e74e7035a6067d682d1ad637101409`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


---

## WsNativeHostV1.instance

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-host-instance`。

### 名称

WsNativeHostV1.instance

### 完整签名

void *(*instance)(WsNativeCall *call);

### 分类

原生扩展SDK

### 用途

返回当前实例create提供的借用指针；不转移所有权，不能借此访问其他VM。

### 行为与约束

- 返回当前实例create提供的借用指针；不转移所有权，不能借此访问其他VM。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/native/ws_native.h

### 参数

#### call

##### 名称

call

##### 类型

WsNativeCall *

##### 必填

true

##### 行为与约束

当前受保护调用的临时opaque句柄，不能保存、转交线程或在回调返回后使用。

### 返回值

#### result

##### 名称

result

##### 类型

void *

##### 行为与约束

返回当前实例create提供的借用指针；不转移所有权，不能借此访问其他VM。

### 失败方式

#### NATIVE_* / host error

##### 错误码/代码

NATIVE_* / host error

##### 行为与约束

参数、ABI、描述符、类型或生命周期错误按对应阶段报告；原生致命错误不能在同进程安全恢复。host访问/分配错误会中止当前受保护Task。

### 限制与注意

- 所有host回调只限所属worker线程，可能分配/抛可恢复错误；C资源应先归instance或已登记cancel所有，不能依赖C栈自动析构。

### aliases



### 具体示例

#### 使用样例

##### 标题

使用样例

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 当前handler/continuation中，除call外各参数已按参数表准备。 */
void * result = host->instance(call);
```

### 源码溯源

- `src/native/ws_native.h`；SHA-256 `7482516058cccf796465c516bf00bc64d4e74e7035a6067d682d1ad637101409`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


---

## WsNativeHostV1.push_boolean

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-host-push-boolean`。

### 名称

WsNativeHostV1.push_boolean

### 完整签名

void (*push_boolean)(WsNativeCall *call, int value);

### 分类

原生扩展SDK

### 用途

把0/非0压为boolean。

### 行为与约束

- 把0/非0压为boolean。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/native/ws_native.h

### 参数

#### call

##### 名称

call

##### 类型

WsNativeCall *

##### 必填

true

##### 行为与约束

当前受保护调用的临时opaque句柄，不能保存、转交线程或在回调返回后使用。

#### value

##### 名称

value

##### 类型

int

##### 必填

true

##### 行为与约束

按签名类型的值，范围检查错误会raise。

### 返回值



### 失败方式

#### NATIVE_* / host error

##### 错误码/代码

NATIVE_* / host error

##### 行为与约束

参数、ABI、描述符、类型或生命周期错误按对应阶段报告；原生致命错误不能在同进程安全恢复。host访问/分配错误会中止当前受保护Task。

### 限制与注意

- 所有host回调只限所属worker线程，可能分配/抛可恢复错误；C资源应先归instance或已登记cancel所有，不能依赖C栈自动析构。

### aliases



### 具体示例

#### 使用样例

##### 标题

使用样例

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 当前handler/continuation中，除call外各参数已按参数表准备。 */
host->push_boolean(call, value);
```

### 源码溯源

- `src/native/ws_native.h`；SHA-256 `7482516058cccf796465c516bf00bc64d4e74e7035a6067d682d1ad637101409`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


---

## WsNativeHostV1.get_string

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-host-get-string`。

### 名称

WsNativeHostV1.get_string

### 完整签名

const char *(*get_string)(WsNativeCall *call, int index, size_t *length);

### 分类

原生扩展SDK

### 用途

返回带显式长度的借用二进制字符串，可含NUL；必须在yield/retaining前复制，不能保存借用指针。

### 行为与约束

- 返回带显式长度的借用二进制字符串，可含NUL；必须在yield/retaining前复制，不能保存借用指针。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/native/ws_native.h

### 参数

#### call

##### 名称

call

##### 类型

WsNativeCall *

##### 必填

true

##### 行为与约束

当前受保护调用的临时opaque句柄，不能保存、转交线程或在回调返回后使用。

#### index

##### 名称

index

##### 类型

int

##### 必填

true

##### 行为与约束

1-based或负相对栈索引；必须指向当前可见值。

#### length

##### 名称

length

##### 类型

size_t *

##### 必填

true

##### 行为与约束

字符串字节长度；get_string时为size_t输出指针。

### 返回值

#### result

##### 名称

result

##### 类型

const char *

##### 行为与约束

返回带显式长度的借用二进制字符串，可含NUL；必须在yield/retaining前复制，不能保存借用指针。

### 失败方式

#### NATIVE_* / host error

##### 错误码/代码

NATIVE_* / host error

##### 行为与约束

参数、ABI、描述符、类型或生命周期错误按对应阶段报告；原生致命错误不能在同进程安全恢复。host访问/分配错误会中止当前受保护Task。

### 限制与注意

- 所有host回调只限所属worker线程，可能分配/抛可恢复错误；C资源应先归instance或已登记cancel所有，不能依赖C栈自动析构。

### aliases



### 具体示例

#### 使用样例

##### 标题

使用样例

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 当前handler/continuation中，除call外各参数已按参数表准备。 */
const char * result = host->get_string(call, index, length);
```

### 源码溯源

- `src/native/ws_native.h`；SHA-256 `7482516058cccf796465c516bf00bc64d4e74e7035a6067d682d1ad637101409`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


---

## WsNativeHostV1.get_number

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-host-get-number`。

### 名称

WsNativeHostV1.get_number

### 完整签名

double (*get_number)(WsNativeCall *call, int index);

### 分类

原生扩展SDK

### 用途

读取有限number；遵循schema number规则。

### 行为与约束

- 读取有限number；遵循schema number规则。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/native/ws_native.h

### 参数

#### call

##### 名称

call

##### 类型

WsNativeCall *

##### 必填

true

##### 行为与约束

当前受保护调用的临时opaque句柄，不能保存、转交线程或在回调返回后使用。

#### index

##### 名称

index

##### 类型

int

##### 必填

true

##### 行为与约束

1-based或负相对栈索引；必须指向当前可见值。

### 返回值

#### result

##### 名称

result

##### 类型

double

##### 行为与约束

读取有限number；遵循schema number规则。

### 失败方式

#### NATIVE_* / host error

##### 错误码/代码

NATIVE_* / host error

##### 行为与约束

参数、ABI、描述符、类型或生命周期错误按对应阶段报告；原生致命错误不能在同进程安全恢复。host访问/分配错误会中止当前受保护Task。

### 限制与注意

- 所有host回调只限所属worker线程，可能分配/抛可恢复错误；C资源应先归instance或已登记cancel所有，不能依赖C栈自动析构。

### aliases



### 具体示例

#### 使用样例

##### 标题

使用样例

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 当前handler/continuation中，除call外各参数已按参数表准备。 */
double result = host->get_number(call, index);
```

### 源码溯源

- `src/native/ws_native.h`；SHA-256 `7482516058cccf796465c516bf00bc64d4e74e7035a6067d682d1ad637101409`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


---

## WsNativeHostV1.push_number

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-host-push-number`。

### 名称

WsNativeHostV1.push_number

### 完整签名

void (*push_number)(WsNativeCall *call, double value);

### 分类

原生扩展SDK

### 用途

压入有限number。

### 行为与约束

- 压入有限number。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/native/ws_native.h

### 参数

#### call

##### 名称

call

##### 类型

WsNativeCall *

##### 必填

true

##### 行为与约束

当前受保护调用的临时opaque句柄，不能保存、转交线程或在回调返回后使用。

#### value

##### 名称

value

##### 类型

double

##### 必填

true

##### 行为与约束

按签名类型的值，范围检查错误会raise。

### 返回值



### 失败方式

#### NATIVE_* / host error

##### 错误码/代码

NATIVE_* / host error

##### 行为与约束

参数、ABI、描述符、类型或生命周期错误按对应阶段报告；原生致命错误不能在同进程安全恢复。host访问/分配错误会中止当前受保护Task。

### 限制与注意

- 所有host回调只限所属worker线程，可能分配/抛可恢复错误；C资源应先归instance或已登记cancel所有，不能依赖C栈自动析构。

### aliases



### 具体示例

#### 使用样例

##### 标题

使用样例

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 当前handler/continuation中，除call外各参数已按参数表准备。 */
host->push_number(call, value);
```

### 源码溯源

- `src/native/ws_native.h`；SHA-256 `7482516058cccf796465c516bf00bc64d4e74e7035a6067d682d1ad637101409`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


---

## WsNativeHostV1.get_boolean

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-host-get-boolean`。

### 名称

WsNativeHostV1.get_boolean

### 完整签名

int (*get_boolean)(WsNativeCall *call, int index);

### 分类

原生扩展SDK

### 用途

读取boolean，返回0/非0；不是Lua任意值truthiness转换。

### 行为与约束

- 读取boolean，返回0/非0；不是Lua任意值truthiness转换。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/native/ws_native.h

### 参数

#### call

##### 名称

call

##### 类型

WsNativeCall *

##### 必填

true

##### 行为与约束

当前受保护调用的临时opaque句柄，不能保存、转交线程或在回调返回后使用。

#### index

##### 名称

index

##### 类型

int

##### 必填

true

##### 行为与约束

1-based或负相对栈索引；必须指向当前可见值。

### 返回值

#### result

##### 名称

result

##### 类型

int

##### 行为与约束

读取boolean，返回0/非0；不是Lua任意值truthiness转换。

### 失败方式

#### NATIVE_* / host error

##### 错误码/代码

NATIVE_* / host error

##### 行为与约束

参数、ABI、描述符、类型或生命周期错误按对应阶段报告；原生致命错误不能在同进程安全恢复。host访问/分配错误会中止当前受保护Task。

### 限制与注意

- 所有host回调只限所属worker线程，可能分配/抛可恢复错误；C资源应先归instance或已登记cancel所有，不能依赖C栈自动析构。

### aliases



### 具体示例

#### 使用样例

##### 标题

使用样例

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 当前handler/continuation中，除call外各参数已按参数表准备。 */
int result = host->get_boolean(call, index);
```

### 源码溯源

- `src/native/ws_native.h`；SHA-256 `7482516058cccf796465c516bf00bc64d4e74e7035a6067d682d1ad637101409`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


---

## WsNativeHostV1.push_integer

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-host-push-integer`。

### 名称

WsNativeHostV1.push_integer

### 完整签名

void (*push_integer)(WsNativeCall *call, int64_t value);

### 分类

原生扩展SDK

### 用途

压入int64整数。

### 行为与约束

- 压入int64整数。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/native/ws_native.h

### 参数

#### call

##### 名称

call

##### 类型

WsNativeCall *

##### 必填

true

##### 行为与约束

当前受保护调用的临时opaque句柄，不能保存、转交线程或在回调返回后使用。

#### value

##### 名称

value

##### 类型

int64_t

##### 必填

true

##### 行为与约束

按签名类型的值，范围检查错误会raise。

### 返回值



### 失败方式

#### NATIVE_* / host error

##### 错误码/代码

NATIVE_* / host error

##### 行为与约束

参数、ABI、描述符、类型或生命周期错误按对应阶段报告；原生致命错误不能在同进程安全恢复。host访问/分配错误会中止当前受保护Task。

### 限制与注意

- 所有host回调只限所属worker线程，可能分配/抛可恢复错误；C资源应先归instance或已登记cancel所有，不能依赖C栈自动析构。

### aliases



### 具体示例

#### 使用样例

##### 标题

使用样例

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 当前handler/continuation中，除call外各参数已按参数表准备。 */
host->push_integer(call, value);
```

### 源码溯源

- `src/native/ws_native.h`；SHA-256 `7482516058cccf796465c516bf00bc64d4e74e7035a6067d682d1ad637101409`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


---

## WsNativeHostV1.push_nil

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-host-push-nil`。

### 名称

WsNativeHostV1.push_nil

### 完整签名

void (*push_nil)(WsNativeCall *call);

### 分类

原生扩展SDK

### 用途

压入nil。

### 行为与约束

- 压入nil。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/native/ws_native.h

### 参数

#### call

##### 名称

call

##### 类型

WsNativeCall *

##### 必填

true

##### 行为与约束

当前受保护调用的临时opaque句柄，不能保存、转交线程或在回调返回后使用。

### 返回值



### 失败方式

#### NATIVE_* / host error

##### 错误码/代码

NATIVE_* / host error

##### 行为与约束

参数、ABI、描述符、类型或生命周期错误按对应阶段报告；原生致命错误不能在同进程安全恢复。host访问/分配错误会中止当前受保护Task。

### 限制与注意

- 所有host回调只限所属worker线程，可能分配/抛可恢复错误；C资源应先归instance或已登记cancel所有，不能依赖C栈自动析构。

### aliases



### 具体示例

#### 使用样例

##### 标题

使用样例

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 当前handler/continuation中，除call外各参数已按参数表准备。 */
host->push_nil(call);
```

### 源码溯源

- `src/native/ws_native.h`；SHA-256 `7482516058cccf796465c516bf00bc64d4e74e7035a6067d682d1ad637101409`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


---

## WsNativeHostV1.get_integer

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-host-get-integer`。

### 名称

WsNativeHostV1.get_integer

### 完整签名

int64_t (*get_integer)(WsNativeCall *call, int index);

### 分类

原生扩展SDK

### 用途

读取严格int64整数；类型/范围错误抛当前Task错误。

### 行为与约束

- 读取严格int64整数；类型/范围错误抛当前Task错误。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/native/ws_native.h

### 参数

#### call

##### 名称

call

##### 类型

WsNativeCall *

##### 必填

true

##### 行为与约束

当前受保护调用的临时opaque句柄，不能保存、转交线程或在回调返回后使用。

#### index

##### 名称

index

##### 类型

int

##### 必填

true

##### 行为与约束

1-based或负相对栈索引；必须指向当前可见值。

### 返回值

#### result

##### 名称

result

##### 类型

int64_t

##### 行为与约束

读取严格int64整数；类型/范围错误抛当前Task错误。

### 失败方式

#### NATIVE_* / host error

##### 错误码/代码

NATIVE_* / host error

##### 行为与约束

参数、ABI、描述符、类型或生命周期错误按对应阶段报告；原生致命错误不能在同进程安全恢复。host访问/分配错误会中止当前受保护Task。

### 限制与注意

- 所有host回调只限所属worker线程，可能分配/抛可恢复错误；C资源应先归instance或已登记cancel所有，不能依赖C栈自动析构。

### aliases



### 具体示例

#### 使用样例

##### 标题

使用样例

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 当前handler/continuation中，除call外各参数已按参数表准备。 */
int64_t result = host->get_integer(call, index);
```

### 源码溯源

- `src/native/ws_native.h`；SHA-256 `7482516058cccf796465c516bf00bc64d4e74e7035a6067d682d1ad637101409`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


---

## WsNativeHostV1.push_function

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-host-push-function`。

### 名称

WsNativeHostV1.push_function

### 完整签名

void (*push_function)(WsNativeCall *call, WsNativeHandler function);

### 分类

原生扩展SDK

### 用途

压入由同一SDK约定调用的原生函数闭包；函数代码所属库必须保持加载。

### 行为与约束

- 压入由同一SDK约定调用的原生函数闭包；函数代码所属库必须保持加载。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/native/ws_native.h

### 参数

#### call

##### 名称

call

##### 类型

WsNativeCall *

##### 必填

true

##### 行为与约束

当前受保护调用的临时opaque句柄，不能保存、转交线程或在回调返回后使用。

#### function

##### 名称

function

##### 类型

WsNativeHandler

##### 必填

true

##### 行为与约束

库内WsNativeHandler函数指针，库必须保持加载。

### 返回值



### 失败方式

#### NATIVE_* / host error

##### 错误码/代码

NATIVE_* / host error

##### 行为与约束

参数、ABI、描述符、类型或生命周期错误按对应阶段报告；原生致命错误不能在同进程安全恢复。host访问/分配错误会中止当前受保护Task。

### 限制与注意

- 所有host回调只限所属worker线程，可能分配/抛可恢复错误；C资源应先归instance或已登记cancel所有，不能依赖C栈自动析构。

### aliases



### 具体示例

#### 使用样例

##### 标题

使用样例

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 当前handler/continuation中，除call外各参数已按参数表准备。 */
host->push_function(call, function);
```

### 源码溯源

- `src/native/ws_native.h`；SHA-256 `7482516058cccf796465c516bf00bc64d4e74e7035a6067d682d1ad637101409`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


---

## WsNativeHostV1.invoke

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-host-invoke`。

### 名称

WsNativeHostV1.invoke

### 完整签名

int (*invoke)(WsNativeCall *call, const char *api, const char *method, int nargs,
                  WsNativeContinuation k, WsNativeCancel cancel, uintptr_t context);

### 分类

原生扩展SDK

### 用途

用栈顶nargs作为参数调用受控ws API，可yield；必须直接return结果。原参数栈被丢弃，k只收到结果或一个错误值。

### 行为与约束

- 用栈顶nargs作为参数调用受控ws API，可yield；必须直接return结果。原参数栈被丢弃，k只收到结果或一个错误值。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/native/ws_native.h

### 参数

#### call

##### 名称

call

##### 类型

WsNativeCall *

##### 必填

true

##### 行为与约束

当前受保护调用的临时opaque句柄，不能保存、转交线程或在回调返回后使用。

#### api

##### 名称

api

##### 类型

const char *

##### 必填

true

##### 行为与约束

受控ws.*模块名，不能任意require其他module实现。

#### method

##### 名称

method

##### 类型

const char *

##### 必填

true

##### 行为与约束

受控方法名称，不能调用任意全局。

#### nargs

##### 名称

nargs

##### 类型

int

##### 必填

true

##### 行为与约束

栈顶参数数，不含receiver；非负且不能超过top。

#### k

##### 名称

k

##### 类型

WsNativeContinuation

##### 必填

true

##### 行为与约束

可选continuation；NULL表示转发结果，此时cancel必须NULL且context必须0。

#### cancel

##### 名称

cancel

##### 类型

WsNativeCancel

##### 必填

true

##### 行为与约束

在continuation未执行而调用被遗弃时调用一次；只释放C资源，不yield、不用栈API。

#### context

##### 名称

context

##### 类型

uintptr_t

##### 必填

true

##### 行为与约束

uintptr_t调用上下文。提交成功后由k或cancel其中之一接管；在提交前发生host错误的资源仍须由instance拥有。

### 返回值

#### result

##### 名称

result

##### 类型

int

##### 行为与约束

宿主调度/继续执行的返回值，必须直接return，不当作普通业务结果数量改写。

### 失败方式

#### NATIVE_* / host error

##### 错误码/代码

NATIVE_* / host error

##### 行为与约束

参数、ABI、描述符、类型或生命周期错误按对应阶段报告；原生致命错误不能在同进程安全恢复。host访问/分配错误会中止当前受保护Task。

### 限制与注意

- 所有host回调只限所属worker线程，可能分配/抛可恢复错误；C资源应先归instance或已登记cancel所有，不能依赖C栈自动析构。
- k与cancel互斥完成；cancel没有call句柄，只允许原生清理。调用者不得保留WsNativeCall或借用字符串跨yield。

### aliases



### 具体示例

#### 使用样例

##### 标题

使用样例

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 当前handler/continuation中，除call外各参数已按参数表准备。 */
return host->invoke(call, api, method, nargs, k, cancel, context);
```

### 源码溯源

- `src/native/ws_native.h`；SHA-256 `7482516058cccf796465c516bf00bc64d4e74e7035a6067d682d1ad637101409`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


---

## WsNativeHostV1.error

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-host-error`。

### 名称

WsNativeHostV1.error

### 完整签名

int (*error)(WsNativeCall *call, const char *message);

### 分类

原生扩展SDK

### 用途

使用给定文本抛当前受保护任务错误；不会作为普通成功结果返回。

### 行为与约束

- 使用给定文本抛当前受保护任务错误；不会作为普通成功结果返回。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/native/ws_native.h

### 参数

#### call

##### 名称

call

##### 类型

WsNativeCall *

##### 必填

true

##### 行为与约束

当前受保护调用的临时opaque句柄，不能保存、转交线程或在回调返回后使用。

#### message

##### 名称

message

##### 类型

const char *

##### 必填

true

##### 行为与约束

错误文本，当前调用期间有效。

### 返回值

#### result

##### 名称

result

##### 类型

int

##### 行为与约束

使用给定文本抛当前受保护任务错误；不会作为普通成功结果返回。

### 失败方式

#### NATIVE_* / host error

##### 错误码/代码

NATIVE_* / host error

##### 行为与约束

参数、ABI、描述符、类型或生命周期错误按对应阶段报告；原生致命错误不能在同进程安全恢复。host访问/分配错误会中止当前受保护Task。

### 限制与注意

- 所有host回调只限所属worker线程，可能分配/抛可恢复错误；C资源应先归instance或已登记cancel所有，不能依赖C栈自动析构。

### aliases



### 具体示例

#### 使用样例

##### 标题

使用样例

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 当前handler/continuation中，除call外各参数已按参数表准备。 */
int result = host->error(call, message);
```

### 源码溯源

- `src/native/ws_native.h`；SHA-256 `7482516058cccf796465c516bf00bc64d4e74e7035a6067d682d1ad637101409`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


---

## WsNativeCall

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-type-wsnativecall`。

### 名称

WsNativeCall

### 完整签名

typedef struct WsNativeCall WsNativeCall;

### 分类

原生扩展SDK

### 用途

SDK类型：WsNativeCall

### 行为与约束

- 这是公开SDK类型；ABI版本必须WS_NATIVE_ABI_V1，struct_size用于结构兼容校验；descriptor及其字符串/数组必须在库加载期间保持静态有效。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/native/ws_native.h

### 参数



### 返回值



### 失败方式

#### NATIVE_* / host error

##### 错误码/代码

NATIVE_* / host error

##### 行为与约束

参数、ABI、描述符、类型或生命周期错误按对应阶段报告；原生致命错误不能在同进程安全恢复。host访问/分配错误会中止当前受保护Task。

### 限制与注意



### aliases

- WsNativeCall

### 具体示例

#### 使用样例

##### 标题

使用样例

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 完整SDK见头文件，插件只需此头，无Lua链接依赖。 */
#include "native/ws_native.h"
```

### 源码溯源

- `src/native/ws_native.h`；SHA-256 `7482516058cccf796465c516bf00bc64d4e74e7035a6067d682d1ad637101409`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


---

## WsNativeHostV1.push_value

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-host-push-value`。

### 名称

WsNativeHostV1.push_value

### 完整签名

void (*push_value)(WsNativeCall *call, int index);

### 分类

原生扩展SDK

### 用途

复制当前栈值引用；仍在本VM，不是跨VM拷贝。

### 行为与约束

- 复制当前栈值引用；仍在本VM，不是跨VM拷贝。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/native/ws_native.h

### 参数

#### call

##### 名称

call

##### 类型

WsNativeCall *

##### 必填

true

##### 行为与约束

当前受保护调用的临时opaque句柄，不能保存、转交线程或在回调返回后使用。

#### index

##### 名称

index

##### 类型

int

##### 必填

true

##### 行为与约束

1-based或负相对栈索引；必须指向当前可见值。

### 返回值



### 失败方式

#### NATIVE_* / host error

##### 错误码/代码

NATIVE_* / host error

##### 行为与约束

参数、ABI、描述符、类型或生命周期错误按对应阶段报告；原生致命错误不能在同进程安全恢复。host访问/分配错误会中止当前受保护Task。

### 限制与注意

- 所有host回调只限所属worker线程，可能分配/抛可恢复错误；C资源应先归instance或已登记cancel所有，不能依赖C栈自动析构。

### aliases



### 具体示例

#### 使用样例

##### 标题

使用样例

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 当前handler/continuation中，除call外各参数已按参数表准备。 */
host->push_value(call, index);
```

### 源码溯源

- `src/native/ws_native.h`；SHA-256 `7482516058cccf796465c516bf00bc64d4e74e7035a6067d682d1ad637101409`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


---

## WsNativeHostV1.push_ref

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-host-push-ref`。

### 名称

WsNativeHostV1.push_ref

### 完整签名

void (*push_ref)(WsNativeCall *call, int reference);

### 分类

原生扩展SDK

### 用途

压入该VM有效引用的值，不消费引用。

### 行为与约束

- 压入该VM有效引用的值，不消费引用。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/native/ws_native.h

### 参数

#### call

##### 名称

call

##### 类型

WsNativeCall *

##### 必填

true

##### 行为与约束

当前受保护调用的临时opaque句柄，不能保存、转交线程或在回调返回后使用。

#### reference

##### 名称

reference

##### 类型

int

##### 必填

true

##### 行为与约束

只在当前VM有效的registry编号。

### 返回值



### 失败方式

#### NATIVE_* / host error

##### 错误码/代码

NATIVE_* / host error

##### 行为与约束

参数、ABI、描述符、类型或生命周期错误按对应阶段报告；原生致命错误不能在同进程安全恢复。host访问/分配错误会中止当前受保护Task。

### 限制与注意

- 所有host回调只限所属worker线程，可能分配/抛可恢复错误；C资源应先归instance或已登记cancel所有，不能依赖C栈自动析构。

### aliases



### 具体示例

#### 使用样例

##### 标题

使用样例

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 当前handler/continuation中，除call外各参数已按参数表准备。 */
host->push_ref(call, reference);
```

### 源码溯源

- `src/native/ws_native.h`；SHA-256 `7482516058cccf796465c516bf00bc64d4e74e7035a6067d682d1ad637101409`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


---

## WsNativeHostV1.push_string

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-host-push-string`。

### 名称

WsNativeHostV1.push_string

### 完整签名

void (*push_string)(WsNativeCall *call, const char *bytes, size_t length);

### 分类

原生扩展SDK

### 用途

按length复制字节为本VM字符串；输入只在同步调用期间借用，可含NUL。

### 行为与约束

- 按length复制字节为本VM字符串；输入只在同步调用期间借用，可含NUL。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/native/ws_native.h

### 参数

#### call

##### 名称

call

##### 类型

WsNativeCall *

##### 必填

true

##### 行为与约束

当前受保护调用的临时opaque句柄，不能保存、转交线程或在回调返回后使用。

#### bytes

##### 名称

bytes

##### 类型

const char *

##### 必填

true

##### 行为与约束

本次同步调用借用的二进制字节。

#### length

##### 名称

length

##### 类型

size_t

##### 必填

true

##### 行为与约束

字符串字节长度；get_string时为size_t输出指针。

### 返回值



### 失败方式

#### NATIVE_* / host error

##### 错误码/代码

NATIVE_* / host error

##### 行为与约束

参数、ABI、描述符、类型或生命周期错误按对应阶段报告；原生致命错误不能在同进程安全恢复。host访问/分配错误会中止当前受保护Task。

### 限制与注意

- 所有host回调只限所属worker线程，可能分配/抛可恢复错误；C资源应先归instance或已登记cancel所有，不能依赖C栈自动析构。

### aliases



### 具体示例

#### 使用样例

##### 标题

使用样例

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 当前handler/continuation中，除call外各参数已按参数表准备。 */
host->push_string(call, bytes, length);
```

### 源码溯源

- `src/native/ws_native.h`；SHA-256 `7482516058cccf796465c516bf00bc64d4e74e7035a6067d682d1ad637101409`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


