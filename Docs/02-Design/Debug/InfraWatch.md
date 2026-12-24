# InfraWatch

## 1. 这是做什么的
InfraWatch 是 Sparrow 的交互式终端调试工具，用于查询运行状态和执行调试操作。

当前提供以下功能：
- 查看消息队列统计，并按 signal ID 查询名称。
- 查看 StatusMonitor 事件；通过 ConfigManager 查询、修改和备份配置。
- 调用 PowerManager 的开关机操作。
- 添加或删除测试定时器，并启用或禁用远程 Shell。

## 2. 什么时候会用到
联调或排障时，需要在设备终端查看队列和状态事件、检查配置，或临时执行电源及定时器调试操作时，可使用 InfraWatch。

## 3. 怎么用
### 3.1 启动工具

默认平台配置开启了 `BUILD_DEBUG`，InfraWatch 对应构建目标 `BinInfraWatch`，生成的可执行文件名为 `infrawatch`。在目标设备的 Bin 目录加载运行环境后启动：

```text
cd Release/Default/Bin
source ./env_setup.sh
./infrawatch
```

启动后按屏幕菜单提示选择消息队列、管理器或自定义调试入口；工具通过当前终端交互，不接收命令行参数。

相关实现入口：
- [CMakeLists.txt](../../../Debug/CMakeLists.txt)
- [Default_modules_config.cmake](../../../Platform/Default/Build/Options/Default_modules_config.cmake)
- [init.conf](../../../Platform/Default/Configs/init.conf)
- [main_watch.cpp](../../../Debug/InfraWatch/main_watch.cpp)
- [MainMenu.cpp](../../../Debug/InfraWatch/MainMenu.cpp)
- [MediatorWatch.cpp](../../../Debug/InfraWatch/MediatorWatch.cpp)
- [ManagersWatch.cpp](../../../Debug/InfraWatch/ManagersWatch.cpp)
- [ConfigManagerWatch.cpp](../../../Debug/InfraWatch/ConfigManagerWatch.cpp)
- [StatusMonitorWatch.cpp](../../../Debug/InfraWatch/StatusMonitorWatch.cpp)
- [CustomDebugWatch.cpp](../../../Debug/InfraWatch/CustomDebugWatch.cpp)

## 4. 要注意什么
- 工具不会自动启动依赖服务；各管理器功能需对应服务正常运行。Default 的 `init.conf` 未配置 `debugsrv`，因此定时器和远程 Shell 等自定义调试功能使用前，需确认 DebugSrv 已启动。
- 启用远程 Shell 后，DebugSrv 会在 TCP `8080` 端口监听所有网络接口，且没有身份认证或 TLS；远程命令以 DebugSrv 进程所属用户的权限执行。退出 InfraWatch 不会自动禁用远程 Shell，应在使用后显式禁用；仅可在可信、受控的调试网络中使用。
- PowerManager 操作会改变设备电源状态；ConfigManager 写入会修改配置，备份会创建备份数据。操作前请确认目标设备及操作范围。
- InfraWatch 使用终端按键输入和 ANSI 转义序列，需在交互式终端中运行。
