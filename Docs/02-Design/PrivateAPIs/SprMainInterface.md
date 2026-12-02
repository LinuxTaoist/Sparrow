# SprMainInterface

## 1. 这是做什么的
SprMainInterface 是 Sparrow 提供的主入口封装接口。

它主要做两件事：
- 通过 `SPR_MAIN(...)` 宏把用户入口函数注册到框架主流程。
- 在统一 `main()` 中完成信号处理、进程初始化和事件循环启动。

## 2. 什么时候会用到
当业务需要接入 Sparrow 运行时并使用统一启动流程时会用到。

## 3. 怎么用
**依赖**

| 类型 | 依赖项 | 说明 |
|------|--------|------|
| 头文件 | `SprMainInterface.h` | 入口宏定义 |
| 库文件 | `libsprmain.so` | 主入口封装库 |

**典型流程**

1. 在业务代码中声明入口
	- 使用 `SPR_MAIN(...)` 定义 `SprUserEntry()`。

2. 在入口函数中注册业务逻辑
	- 在 `SPR_MAIN(...)` 参数中写初始化逻辑。

3. 由框架主函数接管运行
	- 框架 `main()` 自动执行初始化，然后调用 `pSprUserEntry()`。
	- `SPR_MAIN(...)` 在同一作用域末尾自动调用 `SprRunEventLoop()`。

**简单示例**

```cpp
#include "SprMainInterface.h"

SPR_MAIN(
    // 用户业务初始化逻辑
    // 例如: 初始化模块、注册消息处理等
);
```

**生命周期说明（关键）**

- `SPR_MAIN(...)` 内声明的局部对象会在事件循环退出后才析构。
- 因为 `SprRunEventLoop()` 是由宏在同一作用域末尾自动执行的。
- 使用者只需编写业务初始化代码。

**参考代码**
- 接口定义: [SprMainInterface.h](../../../PublicAPIs/SprMainInterface.h)
- 接口实现: [SprMainInterface.cpp](../../../PublicAPIs/SprMainInterface.cpp)

## 4. 要注意什么
- 必须实现 `SPR_MAIN(...)`，否则 `SPR_MAIN_IMPLEMENT_CHECK()` 会触发 `NOT_IMPLEMENT_SPR_MAIN()` 检查失败，参考 [SprMainInterface.cpp:39](../../../PublicAPIs/SprMainInterface.cpp#L39)
- 框架主流程会先调用 `SprProcPrepare::Init(proc)` 再执行用户入口，最后进入 `EpollLoop()`，参考 [SprMainInterface.cpp:64](../../../PublicAPIs/SprMainInterface.cpp#L64)
- `SPR_MAIN(...)` 宏会在静态初始化阶段把 `SprUserEntry` 绑定到全局函数指针，参考 [SprMainInterface.h](../../../PublicAPIs/SprMainInterface.h)
- 该接口负责流程编排，业务模块不要重复实现 `main()`。
