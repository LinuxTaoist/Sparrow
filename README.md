# Sparrow：Linux C++ 嵌入式中间件

👉 [English](README.en.md)

## 📌 这是什么
`Sparrow` 是一个面向 `Linux / 嵌入式设备` 场景的 C++ 中间件框架，聚焦 `Epoll` 事件驱动、服务化通信、稳定运行与问题排查，适合构建高并发、低耦合、可观测、可扩展的设备端基础设施。

## ✨ 功能亮点

### 基础功能

| 功能 | 功能概述 |
| --- | --- |
| [事件驱动](Docs/01-Overview/功能概览.md) | 基于 `Epoll` 统一处理 IO、定时器、信号和任务事件。 |
| [服务管理](Docs/02-Design/Components/Basics/ServiceManagerSrv.md) | 管理服务生命周期与运行状态，支持服务守护、异常恢复和退出管理。 |
| [IPC 通信](Docs/02-Design/Components/Basics/MediatorSrv.md) | 通过消息队列在模块间异步传递消息，支持单播和广播。 |
| [RPC 通信](UtilModules/Binder/README.md) | 基于 Unix Domain Socket 和自定义二进制帧协议实现类 Binder 跨进程通信，支持请求-应答、单向请求、事件推送和服务死亡通知。 |
| [配置管理](Docs/02-Design/Components/Basics/ConfigManagerSrv.md) | 管理类型化配置与不同作用域，支持配置持久化和备份。 |
| [属性管理](Docs/02-Design/Components/Basics/PropertiesSrv.md) | 提供属性读写、持久化和变更通知能力。 |
| [日志管理](Docs/02-Design/Components/Basics/LogManagerSrv.md) | 提供统一日志接口与后台管理，支持日志筛选、轮转和归档。 |
| [定时服务](Docs/02-Design/Components/Basics/TimeManagerSrv.md) | 支持延迟、周期和超时消息投递。 |

### 辅助功能

| 功能 | 功能概述 |
| --- | --- |
| [模块编译](Build/ReadMe.md) | 支持增量编译、全量重编，以及按目标编译指定模块及其依赖。 |
| [调试节点](Docs/02-Design/Core/SprDebugNode.md) | 通过命名管道接收调试命令，可查询进程及线程池状态、调整日志级别并执行自定义命令。 |
| [远程终端](Docs/02-Design/Debug/RShellX.md) | 将设备 Shell 通过 TCP 提供给调试端，支持 `nc` 等工具连接（仅用于可信网络）。 |
| [网页调试](Docs/02-Design/Debug/HttpUISrv.md) | 通过网页终端显示设备状态。 |
| [属性管理](Docs/02-Design/Debug/Property.md) | 使用 `getprop` 和 `setprop` 查询或修改运行时属性。 |
| [系统诊断](Docs/02-Design/Debug/InfraWatch.md) | 在终端查询队列、状态事件和配置，执行电源、定时器及远程 Shell 等调试操作。 |
| [报文解析](Docs/02-Design/Debug/ProtoDump.md) | 按协议结构解析十六进制或二进制报文，查看字段位置和原始数据。 |
| [状态监控](Docs/02-Design/Components/Basics/StatusMonitorSrv.md) | 接收并查询模块上报的状态与错误事件，支持按模块、级别、错误码和文本筛选。 |
| [信号总线](Docs/02-Design/Components/Basics/SignalBusSrv.md) | 支持按 channel/key 跨进程读写信号值及订阅变更通知。 |
| [电源管理](Docs/02-Design/Components/Basics/PowerManagerSrv.md) | 管理设备电源状态转换，并向模块分发电源事件。 |
| [测试报告](Tools/gtestreport/README.md) | 汇总测试结果并生成 HTML 报告；覆盖率报告需启用覆盖率编译，目前支持 Default/Ubuntu。 |
| [代码扫描](Tools/README.md) | 提供 `cppcheck` 静态分析和 Valgrind 内存检查入口。 |
| [性能测试](TestCase/Benchmark/README.md) | 对消息队列、Binder、日志等场景进行吞吐量和延迟测试。 |
| [设备调试](3rdParty/README.md) | 可选集成目标设备端 `GDB`、`strace` 和 `i2c-tools`，用于调试与问题排查。 |

## 🚀 快速开始

### 1. 环境
- Linux / Ubuntu
- C++ 11及以上
- CMake / gcc / make

### 2. 编译
```bash
cd Sparrow
cd Build
./rebuild_default.sh
```

### 3. 运行
```bash
cd Release/Default/Bin
source ./env_setup.sh
./servicemanagersrv
```

### 4. 查看日志
```bash
tail -f /tmp/sprlog/main/main*.log
```

## 🧩 工程目录
```text
Sparrow/
├── Core/                  // 核心框架模块
├── Components/            // 服务组件
├── PublicAPIs/            // 对外接口
├── PrivateAPIs/           // 内部接口
├── Configs/               // 配置文件
├── Debug/                 // 调试与监控
├── Docs/                  // 文档
├── Examples/              // 示例
├── Hardware/              // 硬件适配
├── Platform/              // 平台差异
├── TestCase/              // 测试用例
├── 3rdAdapter/            // 第三方适配层
├── 3rdParty/              // 第三方依赖
├── Build/                 // 构建入口
├── Release/               // 输出目录
├── CMakeLists.txt         // 顶层构建入口
├── README.md              // 主入口
├── README.en.md           // 英文入口
├── LICENSE                // 许可证
└── version.cmake          // 版本配置
```

## 🧠 适合什么场景
- **工业**：工业网关、边缘网关、数据采集器、工控主机
- **车载**：TBOX、车载控制器、车身网关、车载终端
- **安防**：视频监控终端、门禁控制器、报警主机
- **能源**：智能电表、用电终端、变电站监测设备
- **机器人**：机器人控制器、边缘计算节点、智能设备
- **消费电子**：TV、智能音箱、手表、智能终端、盒子设备
- **嵌入式 Linux 设备平台**：长期稳定运行、业务扩展、状态监控

## 🏗️ 如何基于 Sparrow 扩展业务代码

### 基于 Sparrow 源码底座开发（推荐）

推荐按“能力边界”扩展，不要把业务逻辑直接塞进 `Core/`：

- `Components/`：放服务组件、业务模块、消息处理逻辑
- `PublicAPIs/`：放对外能力接口，供上层业务使用
- `PrivateAPIs/`：放内部协议、事件、通信基础能力
- `Core/`：保留通用框架能力，避免业务耦合
- `Hardware/`、`Platform/`：放平台差异和硬件适配

最常见的扩展方式：
1. 在 `Components/` 中新增业务服务或任务模块
2. 在 `PublicAPIs/` 中暴露接口
3. 通过 Binder / MQ / Event 方式与其他模块通信
4. 在 `Configs/` 和 `Debug/` 中接入配置、日志和调试能力

这样可以保持核心框架稳定，业务变更集中在扩展层，便于维护和复用。

### 基于版本头文件和库开发

也可以依赖指定版本编出的头文件和库，仅使用公开接口进行业务开发，无需关注 Sparrow 源码。

## 📚 文档入口

- [Docs 导航](Docs/README.md)
- [C++ 编程规范](Docs/03-Standards/C++编程规范.md)
- [Issue 提交规范](Docs/03-Standards/Issue提交规范.md)
- [版本管理](Docs/04-Development/版本管理.md)
- [疑难杂症](Docs/06-Troubleshooting/疑难杂症.md)

## 📄 许可证
本项目采用 MIT 许可证，详情见 [LICENSE](LICENSE)。

---

## 💖 鼓励支持
如果您觉得本项目有意义，可以通过以下方式给予支持：
- 三连支持：Star、Fork、Watch
- 积极参与讨论：在Issues中提出问题或建议
- 公众号：开源519，关注、转发并点赞[公众号文章](https://mp.weixin.qq.com/s/DHiZ4iQJAQVrN8z4kDTiLg)
- 微信：StopCoding，加入技术交流群

既入此行，砥砺精进；积硅步以至千里，聚小流而成江海。脚步不停，终达卓越！
