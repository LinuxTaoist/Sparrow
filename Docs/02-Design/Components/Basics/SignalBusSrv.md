# SignalBusSrv

## 1. 这是做什么的
SignalBusSrv 是 Sparrow 的轻量信号总线服务，运行在独立进程 `signalbussrv` 中，负责跨进程信号值管理与订阅通知分发。

当前实现主要包括：
- 按 `channel + key` 维度保存信号值（字节数组）。
- 提供 Set/Get 接口，支持基础类型与字节流读写。
- 支持按规则订阅信号变更并回调通知（按 key、按 channel、按 channel+key）。
- 支持订阅后增删规则（Add/DelSubscribeSignal）。
- 预留插件写入入口，允许插件通过统一写接口回灌信号值。

## 2. 什么时候会用到
- 需要在多个进程之间共享实时状态时（如状态量、开关量、数值量）。
- 需要监听某类信号变化并触发业务处理时。
- 需要统一承接来自插件或外部采集模块的信号写入时。

## 3. 怎么用
业务模块通过 PublicAPIs 的 SignalBusInterface 访问，不需要直接操作 SignalBusSrv 内部表结构或 Binder 细节。

### 3.1 基本调用流程
1. 获取单例并初始化：`SignalBusInterface::GetInstance()->Init()`。
2. 写入信号：`SetSignalValue(key, value, channel)`。
3. 读取信号：`GetSignalValue(key, value, channel)`。
4. 订阅信号：`SubscribeSignals(keys, callback, subscriptionId, channels, trigger, withSnapshot)`。
5. 退出前取消订阅并反初始化：`UnsubscribeSignals(subscriptionId)`、`Deinit()`。

`channels` 和 `keys` 的组合规则：
- `channels` 非空且 `keys` 非空：订阅所有 channel-key 组合。
- `channels` 为空且 `keys` 非空：按 key 全局订阅（跨 channel）。
- `channels` 非空且 `keys` 为空：订阅这些 channel 下的所有 key。
- 两者都为空：无效调用，返回失败。

### 3.2 预留写接口怎么用起来
SignalBusSrv 内部已提供插件写入通道：插件在加载后可拿到服务提供的统一写函数（`SignalWriter`），并通过该函数把采集到的信号写入总线。

实际接入时通常按以下方式使用：
1. 插件侧在入口函数保存 `SignalWriter`。
2. 采集到原始数据后，整理为 `key + value + channel`。
3. 调用 `SignalWriter` 写入 SignalBusSrv。
4. 业务侧继续使用 `SignalBusInterface` 读取或订阅即可，无需感知插件细节。

### 3.3 调试入口
SignalBusSrv 提供了调试命令，常用包括：
- `DebugPrint`：实时打印信号写入。
- `DumpAllSignals`：导出当前所有信号。
- `DumpSignalKeys`：按 key 查看信号。
- `DumpAllRules`：查看当前订阅规则。
- `ReloadPlugins`：重新加载插件。

相关实现入口：
- [main_signalbus.cpp](../../../../Components/Basics/SignalBusSrv/main_signalbus.cpp)
- [SignalBusManager.h](../../../../Components/Basics/SignalBusSrv/SignalBusManager.h)
- [SignalBusManager.cpp](../../../../Components/Basics/SignalBusSrv/SignalBusManager.cpp)
- [SignalBusTable.h](../../../../Components/Basics/SignalBusSrv/SignalBusTable.h)
- [SignalBusTable.cpp](../../../../Components/Basics/SignalBusSrv/SignalBusTable.cpp)
- [SignalBusHub.h](../../../../Components/Basics/SignalBusSrv/SignalBusHub.h)
- [SignalBusHub.cpp](../../../../Components/Basics/SignalBusSrv/SignalBusHub.cpp)
- [SignalPluginManager.h](../../../../Components/Basics/SignalBusSrv/SignalPluginManager.h)
- [SignalPluginManager.cpp](../../../../Components/Basics/SignalBusSrv/SignalPluginManager.cpp)
- [SignalBusInterface.h](../../../../PublicAPIs/SignalBusInterface.h)
- [SignalBusInterface.cpp](../../../../PublicAPIs/SignalBusInterface.cpp)

## 4. 要注意什么
- 信号值按字节数组保存，读取类型必须和写入类型一致，否则会解析失败。
- `SetSignalValue` 对参数有长度限制：`key` 不能为空且长度受限，`value` 长度受限；超限会直接失败。
- 默认触发策略是 `NOTIFY_TRIGGER_UPDATE`；如果使用 `NOTIFY_TRIGGER_CHANGE`，重复写入相同值不会触发通知。
- 订阅成功后返回 `subscriptionId`，后续增删规则和取消订阅都依赖该 id。
- `DelSubscribeSignal` 删除完所有规则后，该订阅 id 不可再用于 Add；需要重新 Subscribe。
- 回调在事件分发线程触发，回调实现应避免阻塞。
- 服务内通知采用批量分发（时间窗口 + 条数上限），高频写入场景下通知可能被合并到同一批次。
- 插件加载采用约定前缀（`libplugin_vcl_sig`）和固定入口符号；不满足约定时不会被加载。
