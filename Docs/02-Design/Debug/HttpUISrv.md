# HttpUISrv

## 1. 这是做什么的
HttpUISrv 是独立的 HTTP 调试界面，用于查看设备运行状态并提供远程终端。

当前提供以下功能：
- 查看消息队列统计、设备信息及内存和磁盘使用情况。
- 查看 StatusMonitor 收集的状态事件。
- 通过交互式终端在设备上执行 Shell 命令。

## 2. 什么时候会用到
联调或排障时，需要通过浏览器快速查看设备状态、查询状态事件或临时执行设备命令时，可使用 HttpUISrv。

## 3. 怎么用
### 3.1 启动服务

默认平台配置开启了 `BUILD_DEBUG`，HttpUISrv 对应构建目标 `BinHttpUISrv`，生成的可执行文件名为 `huisrv`。在目标设备的 Bin 目录加载运行环境后启动：

```text
cd Release/Default/Bin
source ./env_setup.sh
./huisrv
```

不传端口时默认监听 `8888`。需要指定端口时，例如使用 `8080`：

```text
./huisrv 8080
```

启动后在浏览器访问 `http://<设备IP>:<端口>/`，例如默认端口为 `http://<设备IP>:8888/`。

### 3.2 使用页面

- `/`：设备概览，显示队列统计、设备主机名、运行时间、内核版本、内存和根文件系统磁盘信息；页面每 2 秒刷新一次。
- `/statusmonitor`：查看状态事件列表，页面每 2 秒刷新一次。
- `/terminal`：使用交互式 Shell；终端会话在服务进程内保持，点击 Ctrl+C 可中断当前命令。

相关实现入口：
- [CMakeLists.txt](../../../Debug/CMakeLists.txt)
- [Default_modules_config.cmake](../../../Platform/Default/Build/Options/Default_modules_config.cmake)
- [main.cpp](../../../Debug/HttpUISrv/main.cpp)
- [HUIServer.cpp](../../../Debug/HttpUISrv/HUIServer.cpp)
- [HUIRender.h](../../../Debug/HttpUISrv/HUIRender.h)
- [HUIShell.cpp](../../../Debug/HttpUISrv/HUIShell.cpp)

## 4. 要注意什么
- 服务默认绑定所有网络接口，当前没有身份认证或 HTTPS；终端命令以 HttpUISrv 进程所属用户的权限执行。仅应在可信、受控的调试网络中使用，不要暴露到公网。
- 该程序是独立调试工具，需手动启动；访问页面的设备必须能够连接目标设备的监听端口。
- 设备信息和资源页面依赖 Linux `/proc` 与根文件系统统计接口。
