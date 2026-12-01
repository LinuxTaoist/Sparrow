# Binder - 轻量级本地进程通信模块

Binder 是一个可独立集成的本地 IPC 模块，基于 Unix Domain Socket 和自定义二进制帧协议，提供请求-应答、单向事件推送、服务死亡通知三类能力。

## 1. 核心特性

- 纯 C++11 实现，依赖简单，适合嵌入式和边缘设备场景
- 服务端和客户端接口分离，职责清晰
- 支持同步请求-应答（Transact）
- 支持服务端主动事件推送（PostAEvent）
- 支持客户端断链重连与死亡回调
- 帧协议自带 CRC32 校验，支持坏帧重同步
- 统一错误码，便于调用侧做失败分流处理

## 2. 模块结构

Binder 目录包含三层能力。

- 协议层：Parcel
- 服务端接口层：BinderInterface
- 客户端接口层：IBinderInterface

关键文件：

- [UtilModules/Binder/Parcel.h](UtilModules/Binder/Parcel.h)
- [UtilModules/Binder/BinderInterface.h](UtilModules/Binder/BinderInterface.h)
- [UtilModules/Binder/IBinderInterface.h](UtilModules/Binder/IBinderInterface.h)
- [UtilModules/Binder/BinderDefs.h](UtilModules/Binder/BinderDefs.h)

## 3. 通信模型

### 3.1 请求-应答

1. 客户端构造 Parcel，请求数据写入 data。
2. 客户端调用 Transact(data, reply, timeoutMs)。
3. 服务端 OnTransact(data, reply) 处理并返回状态码。
4. 客户端从 reply 读取业务结果。

### 3.2 事件推送

1. 服务端调用 PostAEvent(event, args, size)。
2. 客户端通过 RegisterEventCallback 注册事件回调。
3. 回调参数为 Parcel，可按约定格式读取事件体。

### 3.3 死亡通知

1. 客户端通过 RegisterDeathCallback 注册死亡回调。
2. 连接断开或服务不可用时触发回调。
3. 客户端可在回调外部策略中重新 GetService。

## 4. 快速开始

### 4.1 服务端最小示例

```cpp
#include "BinderInterface.h"

class EchoHub : public BinderInterface {
public:
    int32_t OnTransact(Parcel& data, Parcel& reply) override {
        int32_t cmd = 0;
        if (data.ReadInt32(cmd) != BINDER_STATUS_OK) {
            return BINDER_STATUS_INVALID_DATA;
        }

        if (cmd == 1) {
            std::string text;
            if (data.ReadString(text) != BINDER_STATUS_OK) {
                return BINDER_STATUS_INVALID_DATA;
            }
            reply.WriteString(text);
            return BINDER_STATUS_OK;
        }

        return BINDER_STATUS_UNKNOWN_TRANSACTION;
    }
};

int main() {
    EchoHub hub;
    int32_t ret = hub.AddService("echo_service");
    if (ret != BINDER_STATUS_OK) {
        return -1;
    }

    while (true) {
        sleep(1);
    }

    return 0;
}
```

### 4.2 客户端最小示例

```cpp
#include "IBinderInterface.h"

int main() {
    IBinderInterface client;
    int32_t ret = client.GetService("echo_service", 1000);
    if (ret != BINDER_STATUS_OK) {
        return -1;
    }

    Parcel data;
    data.WriteInt32(1);
    data.WriteString("hello");

    Parcel reply;
    ret = client.Transact(data, reply, 3000);
    if (ret == BINDER_STATUS_OK) {
        std::string resp;
        if (reply.ReadString(resp) == BINDER_STATUS_OK) {
            // use resp
        }
    }

    client.ReleaseService();
    return 0;
}
```

## 5. Parcel 使用说明

Parcel 用于序列化和反序列化，支持基础类型、字符串、字节数组和原始数据块。

常用写接口：

- WriteBool / WriteInt32 / WriteUint64
- WriteFloat / WriteDouble
- WriteString
- WriteBytes
- WriteData

常用读接口：

- ReadBool / ReadInt32 / ReadUint64
- ReadFloat / ReadDouble
- ReadString
- ReadBytes
- ReadData

注意事项：

- 读写顺序必须严格一致
- ReadData 需要调用方提供容量，容量不足会返回错误
- Decode 支持流式输入，半包返回 BINDER_STATUS_TIMEOUT

## 6. API 约定

### 6.1 服务端 API

- AddService(name): 注册服务，name 为空或非法时返回参数错误
- DelService(): 注销服务并释放监听资源
- PostAEvent(event, args, size): 向所有已连接客户端广播事件
- OnTransact(data, reply): 业务处理入口，由子类实现

### 6.2 客户端 API

- GetService(name, retryIntervalMs): 建立连接并启动接收线程
- ReleaseService(): 停止线程、断连并清理状态
- Transact(data, reply, timeoutMs): 同步请求，timeoutMs=0 表示单向
- RegisterEventCallback / UnregisterEventCallback
- RegisterDeathCallback / UnregisterDeathCallback

### 6.3 超时机制

- 连接重试间隔：GetService 的 retryIntervalMs 用于控制断链后的重连周期，单位毫秒，必须大于 0。
- 请求等待超时：Transact 的 timeoutMs 用于等待 reply。
    - timeoutMs < 0：参数错误，返回 BINDER_STATUS_INVALID_ARGUMENT。
    - timeoutMs = 0：单向请求，不等待应答，发送完成后立即返回。
    - timeoutMs > 0：阻塞等待 reply，超时返回 BINDER_STATUS_TIMEOUT。

## 7. 错误码说明

常见返回码定义见 [UtilModules/Binder/BinderDefs.h](UtilModules/Binder/BinderDefs.h)。

- BINDER_STATUS_OK: 成功
- BINDER_STATUS_INVALID_ARGUMENT: 参数错误
- BINDER_STATUS_INVALID_DATA: 数据格式错误
- BINDER_STATUS_UNKNOWN_TRANSACTION: 未知命令
- BINDER_STATUS_DISCONNECTED: 当前未连接
- BINDER_STATUS_TIMEOUT: 超时或半包待补齐
- BINDER_STATUS_IO_ERROR: 底层 I/O 失败

## 8. 日志说明

Binder 模块提供独立日志器 BinderLog。

- 宏：BLOGD / BLOGI / BLOGW / BLOGE
- 标签：通过 BLOG_TAG 定义模块标签
- 输出：可通过 RegisterPrintCallback 转发到外部日志系统

对应文件：

- [UtilModules/Binder/BinderLog.h](UtilModules/Binder/BinderLog.h)
- [UtilModules/Binder/BinderLog.cpp](UtilModules/Binder/BinderLog.cpp)

## 9. 接入建议

- 服务端初始化阶段优先完成 BinderLog 注册
- 每个业务命令保持固定的读写顺序和回复结构
- 客户端把死亡回调和重连策略放在同一状态机中管理
- timeout 建议按命令类型分级配置，避免统一大超时

## 10. 构建信息

Binder 构建配置位于 [UtilModules/Binder/CMakeLists.txt](UtilModules/Binder/CMakeLists.txt)。

- CMake target: LibBinder
- 产物名: binder
