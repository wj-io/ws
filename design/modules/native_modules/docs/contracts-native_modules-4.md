# C/WS 具名 module 与 SDK：原生扩展SDK

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `WsNativeHostV1.set_field` — 把栈顶值写入指定table的字符串键并弹出；table不能跨VM引用。（implemented）
- `WsNativeHostV1.new_table` — 压入本VM普通空table。（implemented）
- `WsNativeHostV1.get_index` — 以整数key取table值压栈。（implemented）
- `WsNativeHostV1.length` — 查询适用值的长度；不等同ByteBuf容量。（implemented）
- `WsNativeHostV1.set_index` — 以整数key写入栈顶值并弹出。（implemented）
- `WsNativeHostV1.invoke_method` — 调用本VM拥有对象的受控方法；object_index指向receiver，nargs仅计方法显式参数，可yield，必须直接return。（implemented）
- `WsNativeHostV1.ref` — 建立VM-local registry引用并返回编号；直到unref或VM关闭，不能跨实例保存编号。（implemented）
- `WsNativeHostV1.get_field` — 把指定table的字符串键值压栈，索引按调用开始时解释。（implemented）
- `WsNativeHostV1.unref` — 释放该VM registry引用，不yield，不能在destroy中无call句柄调用。（implemented）
- `WsNativeHostV1` — SDK类型：WsNativeHostV1（implemented）
- `WsNativeHandler` — SDK类型：WsNativeHandler（implemented）
- `WsNativeContinuation` — SDK类型：WsNativeContinuation（implemented）
- `WsNativeMethodV1` — SDK类型：WsNativeMethodV1（implemented）
- `WsNativeCancel` — SDK类型：WsNativeCancel（implemented）
- `WsNativeRecordV1` — SDK类型：WsNativeRecordV1（implemented）
- `WsNativeEntryV1` — SDK类型：WsNativeEntryV1（implemented）
- `WsNativeFieldV1` — SDK类型：WsNativeFieldV1（implemented）

---

## WsNativeHostV1.set_field

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-host-set-field`。

### 名称

WsNativeHostV1.set_field

### 完整签名

void (*set_field)(WsNativeCall *call, int index, const char *key);

### 分类

原生扩展SDK

### 用途

把栈顶值写入指定table的字符串键并弹出；table不能跨VM引用。

### 行为与约束

- 把栈顶值写入指定table的字符串键并弹出；table不能跨VM引用。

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

#### key

##### 名称

key

##### 类型

const char *

##### 必填

true

##### 行为与约束

字符串键（NUL终止）或整数键，按本字段签名。

### 返回值



### 失败方式

#### NATIVE_* / host error

##### 错误码/代码

NATIVE_* / host error

##### 行为与约束

参数、ABI、描述符、类型或生命周期错误按对应阶段报告；原生致命错误不能在同进程安全恢复。host访问/分配错误会中止当前受保护Task。

### 限制与注意

- 所有host回调只限所属worker线程，可能分配/抛可恢复错误；C资源应先归instance或已登记cancel所有，不能依赖C栈自动析构。
- 仅接受table并使用raw访问，不执行metamethod；字符串键为NUL终止且长度<=255。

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
host->set_field(call, index, key);
```

### 源码溯源

- `src/native/ws_native.h`；SHA-256 `7482516058cccf796465c516bf00bc64d4e74e7035a6067d682d1ad637101409`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


---

## WsNativeHostV1.new_table

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-host-new-table`。

### 名称

WsNativeHostV1.new_table

### 完整签名

void (*new_table)(WsNativeCall *call);

### 分类

原生扩展SDK

### 用途

压入本VM普通空table。

### 行为与约束

- 压入本VM普通空table。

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
host->new_table(call);
```

### 源码溯源

- `src/native/ws_native.h`；SHA-256 `7482516058cccf796465c516bf00bc64d4e74e7035a6067d682d1ad637101409`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


---

## WsNativeHostV1.get_index

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-host-get-index`。

### 名称

WsNativeHostV1.get_index

### 完整签名

void (*get_index)(WsNativeCall *call, int index, int64_t key);

### 分类

原生扩展SDK

### 用途

以整数key取table值压栈。

### 行为与约束

- 以整数key取table值压栈。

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

#### key

##### 名称

key

##### 类型

int64_t

##### 必填

true

##### 行为与约束

字符串键（NUL终止）或整数键，按本字段签名。

### 返回值



### 失败方式

#### NATIVE_* / host error

##### 错误码/代码

NATIVE_* / host error

##### 行为与约束

参数、ABI、描述符、类型或生命周期错误按对应阶段报告；原生致命错误不能在同进程安全恢复。host访问/分配错误会中止当前受保护Task。

### 限制与注意

- 所有host回调只限所属worker线程，可能分配/抛可恢复错误；C资源应先归instance或已登记cancel所有，不能依赖C栈自动析构。
- 仅接受table，以raw整数键访问，不执行metamethod。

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
host->get_index(call, index, key);
```

### 源码溯源

- `src/native/ws_native.h`；SHA-256 `7482516058cccf796465c516bf00bc64d4e74e7035a6067d682d1ad637101409`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


---

## WsNativeHostV1.length

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-host-length`。

### 名称

WsNativeHostV1.length

### 完整签名

size_t (*length)(WsNativeCall *call, int index);

### 分类

原生扩展SDK

### 用途

查询适用值的长度；不等同ByteBuf容量。

### 行为与约束

- 只接受table/string，返回raw长度，不执行__len；ByteBuf长度请通过invoke_method/readable_bytes查询。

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

size_t

##### 行为与约束

只接受table/string，返回raw长度，不执行__len；ByteBuf长度请通过invoke_method/readable_bytes查询。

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
size_t result = host->length(call, index);
```

### 源码溯源

- `src/native/ws_native.h`；SHA-256 `7482516058cccf796465c516bf00bc64d4e74e7035a6067d682d1ad637101409`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


---

## WsNativeHostV1.set_index

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-host-set-index`。

### 名称

WsNativeHostV1.set_index

### 完整签名

void (*set_index)(WsNativeCall *call, int index, int64_t key);

### 分类

原生扩展SDK

### 用途

以整数key写入栈顶值并弹出。

### 行为与约束

- 以整数key写入栈顶值并弹出。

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

#### key

##### 名称

key

##### 类型

int64_t

##### 必填

true

##### 行为与约束

字符串键（NUL终止）或整数键，按本字段签名。

### 返回值



### 失败方式

#### NATIVE_* / host error

##### 错误码/代码

NATIVE_* / host error

##### 行为与约束

参数、ABI、描述符、类型或生命周期错误按对应阶段报告；原生致命错误不能在同进程安全恢复。host访问/分配错误会中止当前受保护Task。

### 限制与注意

- 所有host回调只限所属worker线程，可能分配/抛可恢复错误；C资源应先归instance或已登记cancel所有，不能依赖C栈自动析构。
- 仅接受table，以raw整数键访问，不执行metamethod。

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
host->set_index(call, index, key);
```

### 源码溯源

- `src/native/ws_native.h`；SHA-256 `7482516058cccf796465c516bf00bc64d4e74e7035a6067d682d1ad637101409`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


---

## WsNativeHostV1.invoke_method

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-host-invoke-method`。

### 名称

WsNativeHostV1.invoke_method

### 完整签名

int (*invoke_method)(WsNativeCall *call, int object_index, const char *method, int nargs,
                         WsNativeContinuation k, WsNativeCancel cancel, uintptr_t context);

### 分类

原生扩展SDK

### 用途

调用本VM拥有对象的受控方法；object_index指向receiver，nargs仅计方法显式参数，可yield，必须直接return。

### 行为与约束

- 调用本VM拥有对象的受控方法；object_index指向receiver，nargs仅计方法显式参数，可yield，必须直接return。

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

#### object_index

##### 名称

object_index

##### 类型

int

##### 必填

true

##### 行为与约束

本VM方法receiver的栈索引，不能跨yield保留索引。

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
return host->invoke_method(call, object_index, method, nargs, k, cancel, context);
```

### 源码溯源

- `src/native/ws_native.h`；SHA-256 `7482516058cccf796465c516bf00bc64d4e74e7035a6067d682d1ad637101409`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


---

## WsNativeHostV1.ref

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-host-ref`。

### 名称

WsNativeHostV1.ref

### 完整签名

int (*ref)(WsNativeCall *call, int index);

### 分类

原生扩展SDK

### 用途

建立VM-local registry引用并返回编号；直到unref或VM关闭，不能跨实例保存编号。

### 行为与约束

- 建立VM-local registry引用并返回编号；直到unref或VM关闭，不能跨实例保存编号。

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

建立VM-local registry引用并返回编号；直到unref或VM关闭，不能跨实例保存编号。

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
int result = host->ref(call, index);
```

### 源码溯源

- `src/native/ws_native.h`；SHA-256 `7482516058cccf796465c516bf00bc64d4e74e7035a6067d682d1ad637101409`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


---

## WsNativeHostV1.get_field

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-host-get-field`。

### 名称

WsNativeHostV1.get_field

### 完整签名

void (*get_field)(WsNativeCall *call, int index, const char *key);

### 分类

原生扩展SDK

### 用途

把指定table的字符串键值压栈，索引按调用开始时解释。

### 行为与约束

- 把指定table的字符串键值压栈，索引按调用开始时解释。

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

#### key

##### 名称

key

##### 类型

const char *

##### 必填

true

##### 行为与约束

字符串键（NUL终止）或整数键，按本字段签名。

### 返回值



### 失败方式

#### NATIVE_* / host error

##### 错误码/代码

NATIVE_* / host error

##### 行为与约束

参数、ABI、描述符、类型或生命周期错误按对应阶段报告；原生致命错误不能在同进程安全恢复。host访问/分配错误会中止当前受保护Task。

### 限制与注意

- 所有host回调只限所属worker线程，可能分配/抛可恢复错误；C资源应先归instance或已登记cancel所有，不能依赖C栈自动析构。
- 仅接受table并使用raw访问，不执行metamethod；字符串键为NUL终止且长度<=255。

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
host->get_field(call, index, key);
```

### 源码溯源

- `src/native/ws_native.h`；SHA-256 `7482516058cccf796465c516bf00bc64d4e74e7035a6067d682d1ad637101409`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


---

## WsNativeHostV1.unref

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-host-unref`。

### 名称

WsNativeHostV1.unref

### 完整签名

void (*unref)(WsNativeCall *call, int reference);

### 分类

原生扩展SDK

### 用途

释放该VM registry引用，不yield，不能在destroy中无call句柄调用。

### 行为与约束

- 释放该VM registry引用，不yield，不能在destroy中无call句柄调用。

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
host->unref(call, reference);
```

### 源码溯源

- `src/native/ws_native.h`；SHA-256 `7482516058cccf796465c516bf00bc64d4e74e7035a6067d682d1ad637101409`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


---

## WsNativeHostV1

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-type-wsnativehostv1`。

### 名称

WsNativeHostV1

### 完整签名

struct WsNativeHostV1 {
    uint32_t abi_version;
    size_t struct_size;
    void *(*instance)(WsNativeCall *call);
    const WsNativeInstanceV1 *(*identity)(WsNativeCall *call);
    int (*top)(WsNativeCall *call);
    void (*set_top)(WsNativeCall *call, int top);
    enum WsNativeValueKind (*kind)(WsNativeCall *call, int index);
    int64_t (*get_integer)(WsNativeCall *call, int index);
    double (*get_number)(WsNativeCall *call, int index);
    int (*get_boolean)(WsNativeCall *call, int index);
    const char *(*get_string)(WsNativeCall *call, int index, size_t *length);
    void (*push_nil)(WsNativeCall *call);
    void (*push_integer)(WsNativeCall *call, int64_t value);
    void (*push_number)(WsNativeCall *call, double value);
    void (*push_boolean)(WsNativeCall *call, int value);
    void (*push_string)(WsNativeCall *call, const char *bytes, size_t length);
    void (*push_value)(WsNativeCall *call, int index);
    void (*new_table)(WsNativeCall *call);
    void (*get_field)(WsNativeCall *call, int index, const char *key);
    void (*set_field)(WsNativeCall *call, int index, const char *key);
    void (*get_index)(WsNativeCall *call, int index, int64_t key);
    void (*set_index)(WsNativeCall *call, int index, int64_t key);
    size_t (*length)(WsNativeCall *call, int index);
    /* References are VM-local and automatically disappear at VM close. */
    int (*ref)(WsNativeCall *call, int index);
    void (*push_ref)(WsNativeCall *call, int reference);
    void (*unref)(WsNativeCall *call, int reference);
    void (*push_function)(WsNativeCall *call, WsNativeHandler function);
    int (*error)(WsNativeCall *call, const char *message);
    /* Pass the top nargs values. The continuation receives ONLY return values
     * (or one error value); the original argument stack is discarded. Always
     * return invoke(...) directly from your handler/continuation. k may be NULL
     * for forwarding results; then context must be0 and cancel must be NULL.
     * Cancellation transfers context ownership to cancel, success to k.
     * Only controlled ws.* APIs and methods of VM-owned values are callable. */
    int (*invoke)(WsNativeCall *call, const char *api, const char *method, int nargs,
                  WsNativeContinuation k, WsNativeCancel cancel, uintptr_t context);
    int (*invoke_method)(WsNativeCall *call, int object_index, const char *method, int nargs,
                         WsNativeContinuation k, WsNativeCancel cancel, uintptr_t context);
};

### 分类

原生扩展SDK

### 用途

SDK类型：WsNativeHostV1

### 行为与约束

- 这是公开SDK类型；ABI版本必须WS_NATIVE_ABI_V1，struct_size用于结构兼容校验；descriptor及其字符串/数组必须在库加载期间保持静态有效。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/native/ws_native.h

### 参数

#### abi_version

##### 名称

abi_version

##### 类型

uint32_t

##### 必填

true

##### 行为与约束

宿主ABI版本，当前1。

#### struct_size

##### 名称

struct_size

##### 类型

size_t

##### 必填

true

##### 行为与约束

宿主函数表实际布局字节数；插件使用前验证所需字段存在。

### 返回值



### 失败方式

#### NATIVE_* / host error

##### 错误码/代码

NATIVE_* / host error

##### 行为与约束

参数、ABI、描述符、类型或生命周期错误按对应阶段报告；原生致命错误不能在同进程安全恢复。host访问/分配错误会中止当前受保护Task。

### 限制与注意

- 结构字段是SDK布局，不是业务Lua参数；所有指针借用约定和callback线程/错误要求仍适用。
- 其余每个函数指针均在WsNativeHostV1.<name>独立条目列出完整参数、返回及生命周期。

### aliases

- WsNativeHostV1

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

## WsNativeHandler

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-type-wsnativehandler`。

### 名称

WsNativeHandler

### 完整签名

typedef int (*WsNativeHandler)(const WsNativeHostV1 *host, WsNativeCall *call);

### 分类

原生扩展SDK

### 用途

SDK类型：WsNativeHandler

### 行为与约束

- 这是公开SDK类型；ABI版本必须WS_NATIVE_ABI_V1，struct_size用于结构兼容校验；descriptor及其字符串/数组必须在库加载期间保持静态有效。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/native/ws_native.h

### 参数

#### host

##### 名称

host

##### 类型

const WsNativeHostV1 *

##### 必填

true

##### 行为与约束

借用的版本化host函数表，仅当前owner线程调用。

#### call

##### 名称

call

##### 类型

WsNativeCall *

##### 必填

true

##### 行为与约束

本次临时opaque栈句柄，不能保存或跨线程/yield使用。

### 返回值

#### count

##### 名称

count

##### 类型

int

##### 行为与约束

返回栈顶结果数量，0..当前top；宿主依方法schema校验。使用invoke时必须直接return该调用。

### 失败方式

#### NATIVE_* / host error

##### 错误码/代码

NATIVE_* / host error

##### 行为与约束

参数、ABI、描述符、类型或生命周期错误按对应阶段报告；原生致命错误不能在同进程安全恢复。host访问/分配错误会中止当前受保护Task。

### 限制与注意



### aliases

- WsNativeHandler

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

## WsNativeContinuation

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-type-wsnativecontinuation`。

### 名称

WsNativeContinuation

### 完整签名

typedef int (*WsNativeContinuation)(const WsNativeHostV1 *host, WsNativeCall *call,
                                    int status, uintptr_t context);

### 分类

原生扩展SDK

### 用途

SDK类型：WsNativeContinuation

### 行为与约束

- 这是公开SDK类型；ABI版本必须WS_NATIVE_ABI_V1，struct_size用于结构兼容校验；descriptor及其字符串/数组必须在库加载期间保持静态有效。
- status为OK/ERROR；返回值数量语义与handler相同，输入栈只有被调用API结果/错误，没有原参数。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/native/ws_native.h

### 参数

#### host

##### 名称

host

##### 类型

const WsNativeHostV1 *

##### 必填

true

##### 行为与约束

借用的版本化host函数表，仅当前owner线程调用。

#### call

##### 名称

call

##### 类型

WsNativeCall *

##### 必填

true

##### 行为与约束

本次临时opaque栈句柄，不能保存或跨线程/yield使用。

#### status

##### 名称

status

##### 类型

int

##### 必填

true

##### 行为与约束

WS_NATIVE_OK=0或WS_NATIVE_ERROR=1；输入栈仅结果或单个错误。

#### context

##### 名称

context

##### 类型

uintptr_t

##### 必填

true

##### 行为与约束

invoke登记的C上下文；由continuation或cancel其中一条路径接管。

### 返回值

#### count

##### 名称

count

##### 类型

int

##### 行为与约束

返回栈顶结果数量或直接return后续invoke；status错误可host.error抛出。

### 失败方式

#### NATIVE_* / host error

##### 错误码/代码

NATIVE_* / host error

##### 行为与约束

参数、ABI、描述符、类型或生命周期错误按对应阶段报告；原生致命错误不能在同进程安全恢复。host访问/分配错误会中止当前受保护Task。

### 限制与注意



### aliases

- WsNativeContinuation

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

## WsNativeMethodV1

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-type-wsnativemethodv1`。

### 名称

WsNativeMethodV1

### 完整签名

typedef struct WsNativeMethodV1 {
    const char *name;
    const char *description;
    const WsNativeFieldV1 *parameters;
    size_t parameter_count;
    const WsNativeFieldV1 *returns;
    size_t return_count;
    WsNativeHandler handler;
} WsNativeMethodV1;

### 分类

原生扩展SDK

### 用途

SDK类型：WsNativeMethodV1

### 行为与约束

- 这是公开SDK类型；ABI版本必须WS_NATIVE_ABI_V1，struct_size用于结构兼容校验；descriptor及其字符串/数组必须在库加载期间保持静态有效。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/native/ws_native.h

### 参数

#### name

##### 名称

name

##### 类型

const char *

##### 必填

true

##### 行为与约束

唯一WS identifier方法名，非保留名。

#### description

##### 名称

description

##### 类型

const char *

##### 必填

true

##### 行为与约束

方法用途文本。

#### parameters

##### 名称

parameters

##### 类型

const WsNativeFieldV1 *

##### 必填

true

##### 行为与约束

静态参数数组，数目为0可NULL；尾部?参数可省略。

#### parameter_count

##### 名称

parameter_count

##### 类型

size_t

##### 必填

true

##### 行为与约束

0..128，实际多传参数拒绝。

#### returns

##### 名称

returns

##### 类型

const WsNativeFieldV1 *

##### 必填

true

##### 行为与约束

静态结果schema数组，数目为0可NULL。

#### return_count

##### 名称

return_count

##### 类型

size_t

##### 必填

true

##### 行为与约束

0..128，宿主校验实际返回数量/值。

#### handler

##### 名称

handler

##### 类型

WsNativeHandler

##### 必填

true

##### 行为与约束

非NULL，同owner线程执行，返回栈顶结果个数或直接return invoke。

### 返回值



### 失败方式

#### NATIVE_* / host error

##### 错误码/代码

NATIVE_* / host error

##### 行为与约束

参数、ABI、描述符、类型或生命周期错误按对应阶段报告；原生致命错误不能在同进程安全恢复。host访问/分配错误会中止当前受保护Task。

### 限制与注意

- 结构字段是SDK布局，不是业务Lua参数；所有指针借用约定和callback线程/错误要求仍适用。

### aliases

- WsNativeMethodV1

### 具体示例

#### 使用样例

##### 标题

使用样例

##### 适用语言/范围

c

##### 错误码/代码

```c
static const WsNativeMethodV1 method={"add","Add value",parameters,1,returns,1,handler};
/* arrays/handler remain alive for descriptor loading; metadata is validated. */
```

### 源码溯源

- `src/native/ws_native.h`；SHA-256 `7482516058cccf796465c516bf00bc64d4e74e7035a6067d682d1ad637101409`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


---

## WsNativeCancel

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-type-wsnativecancel`。

### 名称

WsNativeCancel

### 完整签名

typedef void (*WsNativeCancel)(void *instance, uintptr_t context);

### 分类

原生扩展SDK

### 用途

SDK类型：WsNativeCancel

### 行为与约束

- 这是公开SDK类型；ABI版本必须WS_NATIVE_ABI_V1，struct_size用于结构兼容校验；descriptor及其字符串/数组必须在库加载期间保持静态有效。
- 仅在调用在continuation前被遗弃时执行一次；instance/context借用到回调结束，只进行原生释放。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/native/ws_native.h

### 参数

#### instance

##### 名称

instance

##### 类型

void *

##### 必填

true

##### 行为与约束

create提供的实例原生状态；只限本回调清理，不调用栈API。

#### context

##### 名称

context

##### 类型

uintptr_t

##### 必填

true

##### 行为与约束

invoke登记的C上下文；由continuation或cancel其中一条路径接管。

### 返回值



### 失败方式

#### NATIVE_* / host error

##### 错误码/代码

NATIVE_* / host error

##### 行为与约束

参数、ABI、描述符、类型或生命周期错误按对应阶段报告；原生致命错误不能在同进程安全恢复。host访问/分配错误会中止当前受保护Task。

### 限制与注意



### aliases

- WsNativeCancel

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

## WsNativeRecordV1

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-type-wsnativerecordv1`。

### 名称

WsNativeRecordV1

### 完整签名

typedef struct WsNativeRecordV1 {
    const char *name;
    const char *description;
    const WsNativeFieldV1 *fields;
    size_t field_count;
} WsNativeRecordV1;

### 分类

原生扩展SDK

### 用途

SDK类型：WsNativeRecordV1

### 行为与约束

- 这是公开SDK类型；ABI版本必须WS_NATIVE_ABI_V1，struct_size用于结构兼容校验；descriptor及其字符串/数组必须在库加载期间保持静态有效。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/native/ws_native.h

### 参数

#### name

##### 名称

name

##### 类型

const char *

##### 必填

true

##### 行为与约束

唯一record名称，不能覆盖primitive/ByteBuf/保留名。

#### description

##### 名称

description

##### 类型

const char *

##### 必填

true

##### 行为与约束

record用途文本。

#### fields

##### 名称

fields

##### 类型

const WsNativeFieldV1 *

##### 必填

true

##### 行为与约束

静态字段数组，field_count=0可NULL。

#### field_count

##### 名称

field_count

##### 类型

size_t

##### 必填

true

##### 行为与约束

0..128个字段，名字唯一。

### 返回值



### 失败方式

#### NATIVE_* / host error

##### 错误码/代码

NATIVE_* / host error

##### 行为与约束

参数、ABI、描述符、类型或生命周期错误按对应阶段报告；原生致命错误不能在同进程安全恢复。host访问/分配错误会中止当前受保护Task。

### 限制与注意

- 结构字段是SDK布局，不是业务Lua参数；所有指针借用约定和callback线程/错误要求仍适用。

### aliases

- WsNativeRecordV1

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

## WsNativeEntryV1

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-type-wsnativeentryv1`。

### 名称

WsNativeEntryV1

### 完整签名

typedef const WsNativeModuleV1 *(*WsNativeEntryV1)(void);

### 分类

原生扩展SDK

### 用途

SDK类型：WsNativeEntryV1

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

- WsNativeEntryV1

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

## WsNativeFieldV1

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `native-type-wsnativefieldv1`。

### 名称

WsNativeFieldV1

### 完整签名

typedef struct WsNativeFieldV1 {
    const char *name;
    const char *type;
    const char *description;
} WsNativeFieldV1;

### 分类

原生扩展SDK

### 用途

SDK类型：WsNativeFieldV1

### 行为与约束

- 这是公开SDK类型；ABI版本必须WS_NATIVE_ABI_V1，struct_size用于结构兼容校验；descriptor及其字符串/数组必须在库加载期间保持静态有效。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

src/native/ws_native.h

### 参数

#### name

##### 名称

name

##### 类型

const char *

##### 必填

true

##### 行为与约束

WS identifier参数/字段名；不得保留字或__ws_内部名前缀。

#### type

##### 名称

type

##### 类型

const char *

##### 必填

true

##### 行为与约束

schema类型表达式，最大1024字节；不是任意C类型或可执行WS。

#### description

##### 名称

description

##### 类型

const char *

##### 必填

true

##### 行为与约束

字段用途文本，最大4096字节。

### 返回值



### 失败方式

#### NATIVE_* / host error

##### 错误码/代码

NATIVE_* / host error

##### 行为与约束

参数、ABI、描述符、类型或生命周期错误按对应阶段报告；原生致命错误不能在同进程安全恢复。host访问/分配错误会中止当前受保护Task。

### 限制与注意

- 结构字段是SDK布局，不是业务Lua参数；所有指针借用约定和callback线程/错误要求仍适用。

### aliases

- WsNativeFieldV1

### 具体示例

#### 使用样例

##### 标题

使用样例

##### 适用语言/范围

c

##### 错误码/代码

```c
static const WsNativeFieldV1 fields[]={{"amount","integer","Signed increment."}};
```

### 源码溯源

- `src/native/ws_native.h`；SHA-256 `7482516058cccf796465c516bf00bc64d4e74e7035a6067d682d1ad637101409`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


