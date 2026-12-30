# Sparrow: Linux C++ Embedded Middleware

👉 [中文](README.md)

## 📌 What is Sparrow?
`Sparrow` is C++ middleware for Linux and embedded devices. It uses `Epoll` to handle events and provides service communication, runtime management, and debugging tools. It is suited to building reliable device-side systems that handle many tasks at once, keep modules independent, and are easy to monitor and extend.

## ✨ Features

### Core features

| Feature | Description |
| --- | --- |
| [Event handling](Docs/01-Overview/功能概览.md) | Handles I/O, timers, signals, and tasks with `Epoll`. |
| [Service management](Docs/02-Design/Components/Basics/ServiceManagerSrv.md) | Manages service lifecycles and status, with supervision, recovery, and shutdown handling. |
| [IPC](Docs/02-Design/Components/Basics/MediatorSrv.md) | Sends messages between modules using queues. Supports one-to-one messages and broadcasts. |
| [RPC](UtilModules/Binder/README.md) | Provides Binder-like communication between processes over Unix domain sockets, using a custom binary frame protocol. Supports request-response, one-way requests, event delivery, and service-death notifications. |
| [Configuration](Docs/02-Design/Components/Basics/ConfigManagerSrv.md) | Stores settings with defined types and scopes, and supports persistent storage and backup. |
| [Properties](Docs/02-Design/Components/Basics/PropertiesSrv.md) | Reads and updates properties, saves them, and notifies listeners when they change. |
| [Logging](Docs/02-Design/Components/Basics/LogManagerSrv.md) | Provides a unified logging interface and background service, with log filtering, rotation, and archiving. |
| [Timers](Docs/02-Design/Components/Basics/TimeManagerSrv.md) | Sends messages after a delay, at set intervals, or when a timeout occurs. |

### Additional features

| Feature | Description |
| --- | --- |
| [Module builds](Build/ReadMe.md) | Supports incremental builds, full rebuilds, and building selected modules with their dependencies by target. |
| [Debug commands](Docs/02-Design/Core/SprDebugNode.md) | Accepts commands through named pipes. Check process and thread-pool status, change log levels, or run custom commands. |
| [Remote shell](Docs/02-Design/Debug/RShellX.md) | Provides the device shell to a debugging client over TCP. Connect with tools such as `nc`; use only on trusted networks. |
| [Web debugging](Docs/02-Design/Debug/HttpUISrv.md) | Shows device status in a web terminal. |
| [Property tools](Docs/02-Design/Debug/Property.md) | Use `getprop` and `setprop` to view or change runtime properties. |
| [System diagnostics](Docs/02-Design/Debug/InfraWatch.md) | Query queues, status events, and configuration. Run debugging commands for power, timers, and remote shell. |
| [Protocol decoding](Docs/02-Design/Debug/ProtoDump.md) | Decode hexadecimal or binary messages by protocol structure, and view field positions and raw data. |
| [Status monitoring](Docs/02-Design/Components/Basics/StatusMonitorSrv.md) | Receives and lets you query status and error events reported by modules. Filter by module, level, error code, or text. |
| [Signal bus](Docs/02-Design/Components/Basics/SignalBusSrv.md) | Reads and writes values between processes by channel and key, and notifies subscribers of changes. |
| [Power management](Docs/02-Design/Components/Basics/PowerManagerSrv.md) | Changes device power states and sends power events to modules. |
| [Test reports](Tools/gtestreport/README.md) | Summarizes test results and creates HTML reports. Coverage reports require a coverage build and currently support Default and Ubuntu. |
| [Code scanning](Tools/README.md) | Provides `cppcheck` static analysis and Valgrind memory checks. |
| [Performance tests](TestCase/Benchmark/README.md) | Measures throughput and latency for message queues, Binder, logging, and other scenarios. |
| [Device debugging](3rdParty/README.md) | Optionally integrates target-device `GDB`, `strace`, and `i2c-tools` for debugging and diagnostics. |

## 🚀 Quick start

### 1. Requirements
- Linux / Ubuntu
- C++ 11 or later
- CMake / gcc / make

### 2. Build
```bash
cd Sparrow
cd Build
./rebuild_default.sh
```

### 3. Run
```bash
cd Release/Default/Bin
source ./env_setup.sh
./servicemanagersrv
```

### 4. View logs
```bash
tail -f /tmp/sprlog/main/main*.log
```

## 🧩 Project structure
```text
Sparrow/
├── Core/                  // Core framework modules
├── Components/            // Service components
├── PublicAPIs/            // Public interfaces
├── PrivateAPIs/           // Internal interfaces
├── Configs/               // Configuration files
├── Debug/                 // Debugging and monitoring
├── Docs/                  // Documentation
├── Examples/              // Examples
├── Hardware/              // Hardware adaptation
├── Platform/              // Platform-specific code
├── TestCase/              // Test cases
├── 3rdAdapter/            // Third-party adapters
├── 3rdParty/              // Third-party dependencies
├── Build/                 // Build entry point
├── Release/               // Build output
├── CMakeLists.txt         // Top-level build entry point
├── README.md              // Chinese README
├── README.en.md           // English README
├── LICENSE                // License
└── version.cmake          // Version configuration
```

## 🧠 Use cases
- **Industrial**: industrial gateways, edge gateways, data collection devices, and industrial control computers
- **Automotive**: TBOX, vehicle controllers, body gateways, and in-vehicle terminals
- **Security**: video surveillance devices, access controllers, and alarm systems
- **Energy**: smart meters, power terminals, and substation monitoring devices
- **Robotics**: robot controllers, edge computing nodes, and smart devices
- **Consumer electronics**: TVs, smart speakers, watches, smart terminals, and set-top boxes
- **Embedded Linux platforms**: long-term stable operation, business expansion, and status monitoring

## 🏗️ Extending Sparrow

### Develop on the Sparrow source tree (recommended)

Organize extensions by function. Keep business logic out of `Core/`:

- `Components/`: service components, business modules, and message-handling logic
- `PublicAPIs/`: public interfaces for upper-layer business code
- `PrivateAPIs/`: internal protocols, events, and communication infrastructure
- `Core/`: general framework features, without business-specific coupling
- `Hardware/` and `Platform/`: hardware and platform-specific code

Typical steps:
1. Add a service or task under `Components/`.
2. Add its public interface under `PublicAPIs/`.
3. Communicate with other modules through Binder, MQ, or events.
4. Add configuration, logging, and debugging through `Configs/` and `Debug/`.

This keeps the core framework stable and places business changes in the extension layer, making the code easier to maintain and reuse.

### Develop with versioned headers and libraries

You can also build business applications with the headers and libraries built for a specific Sparrow version. Use only the public APIs; you do not need the Sparrow source code.

## 📚 Documentation

- [Documentation index](Docs/README.md)
- [C++ programming standards](Docs/03-Standards/C++编程规范.md)
- [Issue submission guidelines](Docs/03-Standards/Issue提交规范.md)
- [Version management](Docs/04-Development/版本管理.md)
- [Troubleshooting](Docs/06-Troubleshooting/疑难杂症.md)

## 📄 License
This project is licensed under the MIT License. See [LICENSE](LICENSE) for details.

---

## 💖 Support
If you find this project useful, you can support it by:
- Starring, forking, and watching the project
- Joining discussions and sharing issues or suggestions
- Following the Open Source 519 WeChat account and sharing and liking the [official article](https://mp.weixin.qq.com/s/DHiZ4iQJAQVrN8z4kDTiLg)
- Joining the StopCoding WeChat technical discussion group

Once on this journey, strive unceasingly. A thousand miles come of small steps; great rivers from rills. Press onward, and greatness will be achieved.
