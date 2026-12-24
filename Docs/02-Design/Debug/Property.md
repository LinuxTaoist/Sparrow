# Property

## 1. 这是做什么的
Property 是一组命令行调试工具，通过 PropertyInterface 访问运行中的 PropertiesSrv。

当前提供以下功能：
- `getprop`：查询单个属性或列出全部属性。
- `setprop`：修改指定属性，并显示操作结果。

## 2. 什么时候会用到
联调或排障时，需要检查设备当前属性值，或临时修改运行时属性时，可使用 Property 工具。

## 3. 怎么用
### 3.1 启动和使用

默认平台配置开启了 `BUILD_DEBUG`，对应构建目标为 `BinGetProp` 和 `BinSetProp`，生成的可执行文件名为 `getprop` 和 `setprop`。在目标设备的 Bin 目录加载运行环境后使用：

```text
cd Release/Default/Bin
source ./env_setup.sh
./getprop
./getprop <属性名>
./setprop <属性名> <属性值>
```

命令中的尖括号内容是占位符，执行前替换为实际属性名和属性值。不带属性名时，`getprop` 按 `key=value` 格式列出全部属性；带一个属性名时查询该属性。`setprop` 的属性值作为一个命令行参数传入，含空格时需使用 Shell 引号。

相关实现入口：
- [CMakeLists.txt](../../../Debug/CMakeLists.txt)
- [Default_modules_config.cmake](../../../Platform/Default/Build/Options/Default_modules_config.cmake)
- [init.conf](../../../Platform/Default/Configs/init.conf)
- [GetProperty.cpp](../../../Debug/Property/GetProperty.cpp)
- [SetProperty.cpp](../../../Debug/Property/SetProperty.cpp)
- [PropertyInterface.cpp](../../../PublicAPIs/PropertyInterface.cpp)
- [PropertyManager.cpp](../../../Components/Basics/PropertiesSrv/PropertyManager.cpp)
- [SprPropertyMacros.h](../../../Core/SprPropertyMacros.h)

## 4. 要注意什么
- 新增属性名时应遵循 [Property 命名规范](../../03-Standards/Property命名规范.md)。
- 工具依赖 PropertiesSrv 正常运行；Default 的 `init.conf` 已配置该服务。
- 不存在的属性通过 `getprop` 查询时显示 `null`。当前实现对两个位置参数的 `getprop` 调用会列出全部属性；单属性查询只传一个属性名。
- 已存在的 `ro.` 属性不可改为不同值；`persist.` 属性会写入持久存储。修改 `system.log.level` 或 `system.log.length` 会影响日志行为。
- `setprop` 会打印 `success` 或 `failed`；属性写入失败时，程序仍返回成功的进程退出码，脚本应检查输出结果。
