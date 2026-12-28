# ProtoDump

## 1. 这是做什么的
ProtoDump 对应的命令行工具名为 `protodump`，使用 CodecX 的 JSON 配置描述协议结构，并按配置解析和展示报文字段。

当前提供以下功能：
- 检查并打印 JSON 配置中的协议结构。
- 按配置解析数据文件，显示字段偏移、原始字节及解析汇总。
- 支持十六进制文本和原始二进制数据文件。

## 2. 什么时候会用到
开发或排查 CodecX 协议配置时，需要检查字段定义，或查看报文中各字段的字节范围和解析结果时，可使用 `protodump`。

## 3. 怎么用
### 3.1 启动工具

默认平台配置开启了 `BUILD_DEBUG`，ProtoDump 对应构建目标 `BinProtoDump`，生成的可执行文件名为 `protodump`。在目标设备的 Bin 目录运行：

```text
cd Release/Default/Bin
./protodump <配置文件.json>
./protodump <配置文件.json> <数据文件>
./protodump <配置文件.json> <数据文件> --debug
```

尖括号内容是占位符，执行前替换为实际文件路径。仅传配置文件时打印结构；同时传入数据文件时按配置解析报文；`--debug` 用于输出 CodecX 调试日志。配置节点类型、长度模式等格式请参考 [CodecX README](../../../UtilModules/CodecX/README.md)。

相关实现入口：
- [CMakeLists.txt](../../../Debug/CMakeLists.txt)
- [Default_modules_config.cmake](../../../Platform/Default/Build/Options/Default_modules_config.cmake)
- [main_pdump.cpp](../../../Debug/ProtoDump/main_pdump.cpp)
- [CFactory.cpp](../../../UtilModules/CodecX/CFactory.cpp)
- [CUtils.cpp](../../../UtilModules/CodecX/CUtils.cpp)
- [CDefine.h](../../../UtilModules/CodecX/CDefine.h)

## 4. 要注意什么
- ProtoDump 解析的是 CodecX JSON 配置，不是 Protocol Buffers 的 `.proto` 文件。
- 输入类型通过字符比例启发式判断：十六进制文本要求文件中十六进制字符占比至少为 90%，可能误判格式；字节间以空格或换行分隔时可能被当作原始二进制读取，建议使用无分隔的十六进制文本或二进制文件。
- `--debug` 应放在配置文件和数据文件之后；仅配置文件加 `--debug` 会把 `--debug` 当作数据文件路径。
- 配置或数据解析失败时，错误会写入日志，但程序仍可能返回 `0`；不能只根据进程退出码判断解析是否成功。
