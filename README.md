# Plc-Simulator

Plc-Simulator 是一个基于 Qt 6 和 C++17 开发的 PLC 通信模拟与调试工具，适用于 Modbus TCP 上下位机联调、点位读写验证和控制逻辑测试。

## 功能

- 提供 Modbus TCP 服务端，模拟 PLC 寄存器和线圈数据。
- 提供 Modbus TCP 客户端，用于连接、读取和写入测试。
- 支持点位表展示、单点写入和批量写入规划。
- 内置 PLC 数据内存、控制逻辑和数值编解码模块。
- 支持通过 JSON 配置刷新周期、压力变化参数、默认设定值和服务端地址。
- 提供 Qt Widgets 图形界面，便于观察和调试上下位机通信。

## 开发环境

- Windows 10/11
- Qt 6.5 或更高版本（Core、Widgets、Network）
- CMake 3.19 或更高版本
- Ninja
- Visual Studio 2022 C++ 工具链

## 构建

项目提供 MSVC 2022 的 CMake Presets。首次使用时，请先将 `CMakePresets.json` 中的 `CMAKE_PREFIX_PATH` 修改为本机 Qt 安装路径。

在 Visual Studio Developer PowerShell 中执行：

```powershell
cmake --preset msvc2022-debug
cmake --build --preset msvc2022-debug
```

Release 构建：

```powershell
cmake --preset msvc2022-release
cmake --build --preset msvc2022-release
```

## 配置

运行参数位于 `data/simulator_config.json`，主要包括：

- `tickMs`：模拟刷新周期。
- `routePhysics`：各气路压力、充气、放气和高度变化参数。
- `defaults`：默认压力、排气压力和到位精度。
- `server`：Modbus TCP 监听地址、端口和 Unit ID。

默认监听地址为 `127.0.0.1:502`，Unit ID 为 `1`。

## 目录说明

```text
data/                 模拟器运行配置
resources/            图标和 Qt 资源
modbustcpclient.*      Modbus TCP 客户端
modbustcpserver.*      Modbus TCP 服务端
plcdatamemory.*        PLC 数据内存
plclogicengine.*       模拟控制逻辑
plcvaluecodec.*        PLC 数值编解码
pointwriteplanner.*    点位写入规划
simulatorconfig.*      配置加载与校验
```

## 使用说明

本项目用于开发和联调环境，不应替代真实设备上的安全验证、联锁测试和现场验收。

## 开源许可

本项目采用 [MIT License](LICENSE)，允许使用、复制、修改和再发布，但须保留原始版权和许可声明。
