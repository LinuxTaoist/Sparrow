# RShellX

## 1. 这是做什么的
RShellX 的主要用途是在设备上开启一个 TCP 命令行入口。服务端为每个连接创建 PTY Shell，并在 TCP 连接与终端之间双向转发数据，使外部调试端可以通过网络进行命令行交互，使用方式类似远程终端。

## 2. 什么时候会用到
需要从外部调试主机通过网络进入设备 Shell，查询状态或执行调试命令时，可使用 RShellX。它是独立工具，不依赖 InfraWatch。

## 3. 怎么用
### 3.1 启动设备端服务

默认平台配置开启了 `BUILD_DEBUG`，RShellX 对应构建目标 `BinRShellX`，生成的可执行文件名为 `rshellx`。在目标设备的 Bin 目录加载运行环境后，指定监听端口启动服务：

```text
cd Release/Default/Bin
source ./env_setup.sh
./rshellx 8080
```

### 3.2 从外部连接

在可访问设备 TCP `8080` 端口的调试主机上，使用 `nc` 等 TCP 客户端连接；将尖括号内容替换为设备实际 IPv4 地址：

```text
nc <设备IPv4地址> 8080
```

连接后即可通过该 TCP 会话与设备 Shell 交互。其他 TCP 工具（如 `telnet`）也可尝试连接；RShellX 只转发 TCP 字节流，不处理 Telnet 协议协商。

相关实现入口：
- [CMakeLists.txt](../../../Debug/CMakeLists.txt)
- [Default_modules_config.cmake](../../../Platform/Default/Build/Options/Default_modules_config.cmake)
- [main_rshellx.cpp](../../../Debug/RShellX/main_rshellx.cpp)
- [SessionManager.cpp](../../../Debug/RShellX/SessionManager.cpp)
- [PtyTerminal.cpp](../../../Debug/RShellX/PtyTerminal.cpp)

## 4. 要注意什么
- 服务端默认监听所有网络接口，没有身份认证或加密；Shell 命令以服务端进程所属用户的权限执行。它虽提供类似 SSH 的命令行交互方式，但不具备 SSH 的安全保护；仅应在可信、受控的调试网络中使用，不要暴露到公网。
- Shell 程序由设备进程的环境变量 `SHELL` 指定，未设置时使用 `/bin/sh`。
- RShellX 还提供内置客户端模式 `./rshellx <服务端IPv4地址> <端口>`，但该模式会创建本地 PTY，未将当前终端标准输入接入转发链路；外部终端访问设备时应使用上述 TCP 工具连接服务端。
