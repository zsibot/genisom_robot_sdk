# Robot SDK — `SDKClient` 类接口文档

## 概述

`SDKClient` 是机器人 SDK 的核心类，**只负责连接管理**（连接、断开与自动重连）；
具体命令按机型拆分到两个处理器（Handler）上，通过 `sdk_client.GetDogHandler()` / `sdk_client.GetHumanoidHandler()` 获取：

- **`DogHandler`**：犬型命令，约 50 个接口，覆盖运动姿态控制、速度控制、灯光、数据上报配置、充电桩配对、控制权管理、相机、回充/离桩任务、外设电源与 LED 灯效，并提供 [Lowlevel 控制](#lowlevel-控制)；
- **`HumanoidHandler`**：人形命令，约 9 个接口（站立、行走、Passive、速度、IMU 上报配置、软件急停/恢复等），同样提供 [Lowlevel 控制](#lowlevel-控制)。

数据/控制回调通过 `handler->SetDataCallback()` / `handler->SetControlCallback()` 设置（见[回调设置](#回调设置)）。

```cpp
SDKClient sdk_client;                            // 连接管理
auto dog = sdk_client.GetDogHandler();           // 犬型命令
auto humanoid = sdk_client.GetHumanoidHandler(); // 人形命令
dog->SetDataCallback(my_data_callback);          // 回调注册在 Handler 上
```

- 命名空间：`robot_sdk`，头文件：`robot_sdk/sdk_client.hpp`（Handler 见 `robot_sdk/dog_handler.hpp`、`robot_sdk/humanoid_handler.hpp`）
- 各接口的机型支持情况见 [API 机型能力表](sdk_api_capability_zh.md)
- 回调接口（机器人主动上报与命令应答）见 [Callback 回调接口文档](sdk_callback_zh.md)

## 阅读本文档前必知的四件事

### 1. 同步与异步两种调用模式

除 `SDKClient` 的 `Connect`/`Disconnect` 外，各 Handler 上的所有命令接口都有两个公共参数：

| 参数名 | 类型 | 默认值 | 说明 |
|:--|:--|:--|:--|
| `timeout_ms` | `int` | `0` | `0`：异步模式；`> 0`：同步模式，等待发送完成的最长时间（毫秒） |
| `handler` | `WriteHandler` | 空回调 | 异步模式下的发送结果回调；同步模式不使用 |

- **异步模式**（`timeout_ms = 0`）：函数立即返回，返回值仅表示命令**是否进入发送流程**，发送结果通过 `handler` 通知。
- **同步模式**（`timeout_ms > 0`）：函数阻塞直到发送完成或超时，返回值即发送结果。

已经受理但尚未完成的异步写请求，在用户断开、transport 重建或旧写代际失效时会收到
`std::errc::operation_canceled`。每个已受理的写请求都会收到一次完成回调；发送取消
不代表机器人执行了业务命令，也不应据此等待业务 ACK。

> **不要在回调函数中使用同步模式**。发送完成事件也依赖当前 I/O 线程，调用将无法完成并一直等待到超时，详见 [回调文档的线程模型](sdk_callback_zh.md)。

### 2. 返回值的两层语义："发出去了" ≠ "做成了"

- 接口返回的 `std::error_code` 只表示**命令是否成功发出**（第一层）。
- 命令的**业务结果**（第二层）通过 `IControlCallback` 的应答回调返回，
  例如 `TakeControl()` 是否成功要看 `OnTakeControlAck()` 的 `error_code`。
- 大部分姿态命令的应答只表示"机器人已收到"；动作是否完成需观察 `RobotState` / `OnTaskStateData()`。

### 3. 错误码机制

所有接口返回 `std::error_code`：成功时 `!ec` 为真（`ec.value() == 0`），失败时可用 `ec.message()` 查看描述。
完整定义见 [SDK 错误码文档](sdk_error_zh.md)。

常用标准错误码：

| 错误码 | 含义 |
|:--|:--|
| `std::errc::success` | 操作成功 |
| `std::errc::invalid_argument` | 参数无效 |
| `std::errc::not_connected` | 未连接 |
| `std::errc::timed_out` | 操作超时 |
| `std::errc::operation_canceled` | 操作被取消 |
| `std::errc::operation_in_progress` | 相同操作正在进行中 |

SDK 扩展错误码：

| 错误码 | 整数值 | 含义 |
|:--|:--:|:--|
| `robot_sdk::Errc::ShakeHandFailed` | 10000 | 握手失败 |
| `robot_sdk::Errc::ProtocolMismatch` | 10001 | 协议版本不匹配（常见于旧版本机器） |
| `robot_sdk::Errc::ControlledDenial` | 10002 | 控制被拒绝（常见于多客户端连接） |
| `robot_sdk::Errc::ConnectFailed` | 10003 | 连接失败 |
| `robot_sdk::Errc::UnsupportedDeviceOperation` | 10004 | 当前机型不支持该操作 |

### 4. 控制权前提

普通控制命令只有在 SDK 拥有控制权时才会被机器人执行；软件急停除外。
详见 [控制权说明](sdk_control_ownership_zh.md)。

## 接口总览

`SDKClient` 仅保留连接管理与版本查询；其余命令均在 `DogHandler` 上（人形对应命令在 `HumanoidHandler` 上）。

| 分组 | 接口 | 所属 |
|:--|:--|:--|
| [连接管理](#连接管理) | `Connect`、`Disconnect`、`IsConnected`、`GetConnectionState` | `SDKClient` |
| [回调设置](#回调设置) | `SetControlCallback`、`SetDataCallback` | 各 Handler |
| [安全控制](#安全控制) | `SoftEmergencyStop` | `DogHandler` |
| [姿态控制](#姿态控制) | `StandUp`、`BalanceStandUp`、`LieDown`、`Stair`、`Crawl`、`CrawlWalk`、`Climb`、`Slim`、`Gait`、`Walk`、`PosControl`、`SkWalk`、`Sand`、`ReverseHeadTail`、`Locked` | `DogHandler` |
| [运动控制](#运动控制) | `Move`、`PosMove`、`Turn`、`ControlHead`、`HighLowStance`、`SetSpeed` | `DogHandler` |
| [灯光与感知开关](#灯光与感知开关) | `FrontLight`、`BackLight`、`AutoModeLight`、`ObstacleAvoidance` | `DogHandler` |
| [数据上报配置](#数据上报配置) | `SetImuConfig`、`SetLuxConfig`、`SetMcConfig`、`SetSpeedReportConfig`、`SetJointStateConfig` | `DogHandler` |
| [充电桩配对](#充电桩配对) | `SetDockScanConfig`、`ConnectDock`、`DisconnectDock`、`GetDockInfo` | `DogHandler` |
| [控制权管理](#控制权管理) | `TakeControl`、`ReleaseControl` | `DogHandler` |
| [相机](#相机) | `UpdateCameraBitrate` | `DogHandler` |
| [任务与状态切换](#任务与状态切换) | `StartRechargeTask`、`StopRechargeTask`、`StartUnDockTask`、`StopUnDockTask`、`SwitchRemoteState`、`SwitchIdleState` | `DogHandler` |
| [外设电源](#外设电源) | `SetPeriphPower`、`GetPeriphPower` | `DogHandler` |
| [LED 灯效](#led-灯效) | `SetLedAutoMode`、`GetLedAutoMode`、`SetLedCommand` | `DogHandler` |
| [Lowlevel 控制](#lowlevel-控制) | `EnterLowlevel`、`QueryLowlevelState`、`ExitLowlevel`、`IsLowlevelActive`、`JointControl` | `DogHandler` / `HumanoidHandler` |
| [版本与设备信息](#版本与设备信息) | `Version`、`ProtocolVersion`、`SystemVersion`、`GetDeviceInfo` | `SDKClient` |

## 类型定义

| 类型名 | 定义 | 说明 |
|:--|:--|:--|
| `ConnectHandler` | `std::function<void(const std::error_code&)>` | 连接完成回调 |
| `DisConnectHandler` | `std::function<void(const std::error_code&)>` | 断开完成回调 |
| `ErrorHandler` | `std::function<void(const std::error_code&)>` | 最终恢复失败回调（构造时传入） |
| `WriteHandler` | `std::function<void(const std::error_code&, std::size_t)>` | 命令发送完成回调 |

---

## 构造与析构

### 构造函数

```cpp
SDKClient(ErrorHandler error_callback = [](const std::error_code&) {},
          ConnectionConfig connection_config = ConnectionConfig(),
          TransportProtocol type = TransportProtocol::Udp)
```

**参数：**

| 参数名 | 类型 | 默认值 | 说明 |
|:--|:--|:--|:--|
| `error_callback` | `ErrorHandler` | 空回调 | 一次故障最终无法恢复时通知 `SessionLost` 或 `TransportLost`；同一故障只通知一次 |
| `connection_config` | `ConnectionConfig` | 默认配置 | 连接超时、自动重连等配置，见 [连接配置文档](sdk_connection_zh.md) |
| `type` | `TransportProtocol` | `Udp` | 传输协议：`Udp`（端口 8082）或 `WebSocket`（端口 8081） |

### 析构函数

```cpp
~SDKClient()
```

自动停止 I/O 线程并断开连接、释放资源。无需手动调用 `Disconnect()`，但建议显式断开以获得确定性的退出行为。

**fork 进程使用约束：** 构造 `SDKClient` 时会启动后台线程；`fork()` 后子进程不继承这些线程。
子进程中不得使用或析构从父进程继承的 `SDKClient` 对象（未定义行为：崩溃或挂死）。
子进程如需使用 SDK，应在 fork 之后自行构造新的 `SDKClient` 实例。

---

## 连接管理

### Connect — 连接机器人

```cpp
std::error_code Connect(std::string ip, std::string port,
                        bool block = false,
                        ConnectHandler handler = [](const std::error_code&) {})
```

发起连接并完成握手。连接过程包含"建立传输层连接 → 握手协商"两个阶段，只有握手成功才算连接成功。

**参数：**

| 参数名 | 类型 | 默认值 | 说明 |
|:--|:--|:--|:--|
| `ip` | `std::string` | — | 机器人 IP 地址，如 `"192.168.234.1"` |
| `port` | `std::string` | — | 端口：UDP 默认 `"8082"`，WebSocket 默认 `"8081"` |
| `block` | `bool` | `false` | `false`：异步；`true`：同步（阻塞直到连接成功或失败） |
| `handler` | `ConnectHandler` | 空回调 | 异步模式下的连接结果回调；同步模式不使用 |

**返回值：**

- 异步模式：仅表示连接请求是否受理，结果以 `handler` 为准
- 同步模式：返回即最终结果
- 常见失败：`Errc::ShakeHandFailed`（握手失败）、`Errc::ProtocolMismatch`（协议不匹配）、`Errc::ControlledDenial`（控制被拒绝）、`std::errc::operation_in_progress`（正在连接中）

> 注意：连接成功 ≠ 拥有控制权。若 APP 已连接并控制机器人，SDK 只能作为观察方，详见 [控制权说明](sdk_control_ownership_zh.md)。

---

### Disconnect — 断开连接

```cpp
std::error_code Disconnect(bool block = false,
                           DisConnectHandler handler = [](const std::error_code&) {})
```

断开与机器人的连接（UDP 模式下会先发送挥手命令通知机器人）。

**参数：** 同 `Connect` 的 `block` / `handler`。

**返回值：** 异步模式表示断开请求是否受理；同步模式返回即结果。连接已断开时重复调用返回相应错误码。

---

### IsConnected — 是否已连接

```cpp
bool IsConnected() const
```

返回 `true` 表示当前处于 `ConnectionState::CONNECTED`（已完成握手）。

### GetConnectionState — 获取详细连接状态

```cpp
ConnectionState GetConnectionState() const
```

返回 `ConnectionState` 枚举（`DISCONNECTED` / `CONNECTING` / `HANDSHAKING` / `CONNECTED` / `DISCONNECTING` / `RECONNECTING`），
详见 [连接配置文档](sdk_connection_zh.md)。

---

### SetConnectionStateHandler — 设置连接状态回调

```cpp
void SetConnectionStateHandler(ConnectionStateHandler handler);
```

注册连接状态变化和 session 恢复进度回调。典型事件包括：

```text
SESSION_RECOVERY_STARTED
SESSION_RECOVERY_ATTEMPT
SESSION_RECOVERY_SUCCEEDED
SESSION_RECOVERY_FAILED
TRANSPORT_RECOVERY_STARTED
TRANSPORT_RECOVERY_SUCCEEDED
TRANSPORT_RECOVERY_FAILED
```

`SESSION_RECOVERY_SUCCEEDED` 和 `TRANSPORT_RECOVERY_SUCCEEDED` 都只会在收到
握手后新的有效 RobotState 后发出。收到 `1000` ACK 本身不会触发成功事件。

传入空函数可取消注册。回调运行在 SDK 已有控制线程上，必须快速返回；
禁止执行阻塞 I/O、复杂计算或同步 SDK 接口。

---

## 回调设置

回调注册在各 Handler 上，接口名相同、回调类型随机型不同：
`DogHandler` 使用 `IDogDataCallback` / `IDogControlCallback`，
`HumanoidHandler` 使用 `IHumanoidDataCallback` / `IHumanoidControlCallback`。

### SetControlCallback — 设置控制应答回调

```cpp
void DogHandler::SetControlCallback(std::shared_ptr<IDogControlCallback> control_callback)
void HumanoidHandler::SetControlCallback(std::shared_ptr<IHumanoidControlCallback> control_callback)
```

注册控制命令的应答回调（机器人"已收到命令"的确认及业务结果），接口清单见 [回调文档](sdk_callback_zh.md)。

### SetDataCallback — 设置数据上报回调

```cpp
void DogHandler::SetDataCallback(std::shared_ptr<IDogDataCallback> data_callback)
void HumanoidHandler::SetDataCallback(std::shared_ptr<IHumanoidDataCallback> data_callback)
```

注册机器人主动上报数据的回调（传感器、状态、故障、控制权事件等），接口清单见 [回调文档](sdk_callback_zh.md)。

> 建议在 `Connect()` 之前完成注册，避免遗漏连接初期的上报数据。
>
> 传入 `nullptr` 表示取消相应的用户回调。

---

## 安全控制

### SoftEmergencyStop — 软件急停

```cpp
std::error_code SoftEmergencyStop(bool on, int timeout_ms = 0,
                                  WriteHandler handler = [](const std::error_code&, std::size_t) {})
```

触发或解除软件急停。触发后机器人不响应其他运动命令并将速度置 0。
**急停不受控制权限制**，观察方也可调用——安全逻辑无需等待获得控制权。

**参数：**

| 参数名 | 类型 | 说明 |
|:--|:--|:--|
| `on` | `bool` | `true`：触发急停；`false`：解除急停 |

**应答：** `OnSoftEmergencyStop(bool on)`。**状态确认：** `RobotState::software_emergency_status`。

---

## 姿态控制

以下均为 `DogHandler` 的姿态切换命令，参数只有公共的 `timeout_ms` / `handler`（见[同步与异步](#1-同步与异步两种调用模式)），
应答回调与命令一一对应（见 [回调文档](sdk_callback_zh.md)）。

```cpp
std::error_code StandUp(int timeout_ms = 0, WriteHandler handler = ...);        // 站立
std::error_code BalanceStandUp(int timeout_ms = 0, WriteHandler handler = ...); // 平衡站立
std::error_code LieDown(int timeout_ms = 0, WriteHandler handler = ...);        // 卧倒
std::error_code Stair(int timeout_ms = 0, WriteHandler handler = ...);          // 登阶姿态
std::error_code Crawl(int timeout_ms = 0, WriteHandler handler = ...);          // 匍匐
std::error_code CrawlWalk(int timeout_ms = 0, WriteHandler handler = ...);      // 匍匐行走
std::error_code Climb(int timeout_ms = 0, WriteHandler handler = ...);          // 爬高台
std::error_code Slim(int timeout_ms = 0, WriteHandler handler = ...);           // 瘦身过窄道
std::error_code Gait(int timeout_ms = 0, WriteHandler handler = ...);           // 步态
std::error_code Walk(int timeout_ms = 0, WriteHandler handler = ...);           // 行走姿态
std::error_code PosControl(int timeout_ms = 0, WriteHandler handler = ...);     // 切入位控姿态
std::error_code SkWalk(int timeout_ms = 0, WriteHandler handler = ...);         // 同膝行走
std::error_code Sand(int timeout_ms = 0, WriteHandler handler = ...);           // 沙地姿态
std::error_code ReverseHeadTail(int timeout_ms = 0, WriteHandler handler = ...);// 调转头尾
std::error_code Locked(int timeout_ms = 0, WriteHandler handler = ...);         // 锁定
```

要点说明：

- **StandUp**：站立过程中 `RobotState::motion_status` 为 `MOTION_STATUS_STAND_UP`，完成后变为 `MOTION_STATUS_WALK`。
- **Walk**：底层下发 `action/walk`，切换成功后 `RobotState::motion_status` 为 `MOTION_STATUS_WALK`。
- **Locked**：各关节保持当前位置不动；下发站立/卧倒/匍匐等其他姿态命令会自动解锁。
- **Sand**：底层协议动作为 `action/snow`，设备上报的 `snow` 状态在 SDK 中解析为 `MOTION_STATUS_SAND`。
- **机型限制**：`Slim`、`SkWalk`、`Sand` 不支持 L2 系列；`ReverseHeadTail` 不支持 L2 系列及 `DeviceType::M1_AIR`、`DeviceType::M1F_AIR`；`Gait` 不支持 L2F 点足系列（`DeviceType::L2F`、`DeviceType::L2F_ULTRA`）。
  在不支持的机型上调用时 SDK 不会发送命令，直接返回 `robot_sdk::Errc::UnsupportedDeviceOperation`。完整对照见 [API 机型能力表](sdk_api_capability_zh.md)。

```cpp
auto dog = sdk_client.GetDogHandler();
auto ec = dog->SkWalk();
if (ec == robot_sdk::Errc::UnsupportedDeviceOperation) {
    // 当前机型不支持同膝行走
}
```

---

## 运动控制

### Move — 移动

```cpp
std::error_code Move(float left_right, float forward_back, float yaw,
                     int timeout_ms = 0,
                     WriteHandler handler = [](const std::error_code&, std::size_t) {})
```

控制机器人移动。三个参数均为归一化比例值，实际速度由当前速度等级（`SetSpeed`）决定，
映射关系见 [SpeedLevel 限速表](sdk_type_zh.md#speedlevel--速度等级)。最新一条 Move 指令在机器人侧维持 1 秒，
持续运动需要周期发送（建议 10–20 Hz）。

> **前置条件：** 当前姿态必须支持移动。`StandUp()` 后应等待
> `RobotState::motion_status == MOTION_STATUS_WALK`，不要把 `MOTION_STATUS_STAND_UP`
> 或 `OnStandUp()` ACK 当成起立完成。`SetSpeed()` 成功也不能替代姿态就绪判断。
> 从卧倒开始业务时，建议先确认 `WALK`，再切档并发送首条 `Move()`。详见
> [运动状态与命令下发](sdk_state_zh.md#起立后开始移动的推荐顺序)。

**参数：**

| 参数名 | 类型 | 范围 | 说明 |
|:--|:--|:--|:--|
| `left_right` | `float` | [-1.0, 1.0] | 左右平移速度比例；正数左移，负数右移 |
| `forward_back` | `float` | [-1.0, 1.0] | 前后移动速度比例；正数前进，负数后退 |
| `yaw` | `float` | [-1.0, 1.0] | 旋转速度比例；正数左转，负数右转 |

**返回值：** 参数越界返回 `std::errc::invalid_argument`；其余见[错误码机制](#3-错误码机制)。
**应答：** 无对应应答回调，发送结果看 `WriteHandler`。

---

### MoveVelocity — 直接速度控制

```cpp
std::error_code MoveVelocity(float x, float y, float yaw,
                             int timeout_ms = 0,
                             WriteHandler handler = [](const std::error_code&, std::size_t) {})
```

以物理单位发送机体坐标系速度，适合上层控制器直接输出速度的场景。
它不同于 `Move()` 的归一化摇杆输入：`MoveVelocity()` 不接受 `[-1, 1]` 比例。
**速度裁剪不在 SDK 侧执行：** SDK 对传入的 `x/y/yaw` 不做任何映射或饱和处理，
数值原样透传至本体；限速映射由本体侧模块按当前 `SetSpeed()` 速度等级
（参见 [SpeedLevel 限速表](sdk_type_zh.md#speedlevel--速度等级)）统一执行。
若调用过 `SetSpeed()`，传入过大的速度值会在本体侧被映射裁剪，
不会按原值控制。同时保留移动超时保护。持续运动需要周期发送（建议 10–20 Hz）。

**参数：**

| 参数名 | 类型 | 单位 | 说明 |
|:--|:--|:--|:--|
| `x` | `float` | m/s | 机体坐标系纵向速度；正数前进 |
| `y` | `float` | m/s | 机体坐标系横向速度；正数左移 |
| `yaw` | `float` | rad/s | 偏航角速度；按右手定则为正 |

**返回值：** 非有限值（`NaN`/`±Inf`）返回 `std::errc::invalid_argument`；其余见[错误码机制](#3-错误码机制)。
**应答：** 无对应应答回调，发送结果看 `WriteHandler`。

---

### PosMove — 位控移动

```cpp
std::error_code PosMove(PosControlCmd cmd, int timeout_ms = 0,
                        WriteHandler handler = [](const std::error_code&, std::size_t) {})
```

位控姿态下设定机器人身体的目标位姿，需先通过 `PosControl()` 切入位控姿态。

**参数：**

| 参数名 | 类型 | 说明 |
|:--|:--|:--|
| `cmd` | `PosControlCmd` | 目标位姿：`x/y/z`（m）与 `roll/pitch/yaw`（rad），见 [PosControlCmd](sdk_type_zh.md#位控参数) |

---

### Turn — 机体翻滚

```cpp
std::error_code Turn(int direction, int timeout_ms = 0,
                     WriteHandler handler = [](const std::error_code&, std::size_t) {})
```

平衡站立姿态下控制机体左右翻滚。

**参数：**

| 参数名 | 类型 | 说明 |
|:--|:--|:--|
| `direction` | `int` | `0`：恢复；`1`：左翻滚；`2`：右翻滚（范围 [0, 2]） |

**返回值：** `direction` 越界返回 `std::errc::invalid_argument`。

---

### ControlHead — 控制头部

```cpp
std::error_code ControlHead(float left_right, float up_down, int timeout_ms = 0,
                            WriteHandler handler = [](const std::error_code&, std::size_t) {})
```

平衡站立姿态下控制机器人"左右探头"与"抬头/低头"。

**参数：**

| 参数名 | 类型 | 范围 | 说明 |
|:--|:--|:--|:--|
| `left_right` | `float` | [-1.0, 1.0] | 正数左探头，负数右探头 (rad/s) |
| `up_down` | `float` | [-1.0, 1.0] | 正数抬头，负数低头 (rad/s) |

**返回值：** 参数越界返回 `std::errc::invalid_argument`。

---

### HighLowStance — 高低站姿

```cpp
std::error_code HighLowStance(int stance, int timeout_ms = 0,
                              WriteHandler handler = [](const std::error_code&, std::size_t) {})
```

平衡站立姿态下调整身体高低站姿。

**参数：**

| 参数名 | 类型 | 说明 |
|:--|:--|:--|
| `stance` | `int` | `0`：恢复；`1`：高站姿；`2`：低站姿（范围 [0, 2]） |

---

### SetSpeed — 设置速度等级

```cpp
std::error_code SetSpeed(int speed_level, int timeout_ms = 0,
                         WriteHandler handler = [](const std::error_code&, std::size_t) {})
```

设置速度等级，影响 `Move()` 的实际速度上限，默认为低速。
各等级下归一化参数到实际速度的映射见 [SpeedLevel 限速表](sdk_type_zh.md#speedlevel--速度等级)。

**参数：**

| 参数名 | 类型 | 说明 |
|:--|:--|:--|
| `speed_level` | `int` | `1`：低速；`2`：中速；`3`：高速（范围 [1, 3]） |

**返回值：** 档位越界返回 `std::errc::invalid_argument`。
**应答：** `OnSpeed(int speed_level)`；当前等级也可从 `RobotState::speed_level` 读取。

---

## 灯光与感知开关

```cpp
std::error_code FrontLight(bool on, int timeout_ms = 0, WriteHandler handler = ...);        // 前补光灯
std::error_code BackLight(bool on, int timeout_ms = 0, WriteHandler handler = ...);         // 后补光灯
std::error_code AutoModeLight(bool on, int timeout_ms = 0, WriteHandler handler = ...);     // 自动补光灯模式
std::error_code ObstacleAvoidance(bool on, int timeout_ms = 0, WriteHandler handler = ...); // 停障开关
```

**参数：**

| 参数名 | 类型 | 说明 |
|:--|:--|:--|
| `on` | `bool` | `true`：开启；`false`：关闭 |

要点说明：

- 手动调用 `FrontLight` / `BackLight` 后，自动补光模式会关闭。
- **机型限制**：`BackLight` 不支持 L2 系列及 `DeviceType::M1_AIR`、`DeviceType::M1F_AIR`；`ObstacleAvoidance` 不支持 L2 系列。调用返回 `Errc::UnsupportedDeviceOperation`。
- 当前状态可从 `RobotState` 的 `front_fill_light` / `back_fill_light` / `auto_mode_light` / `obstacle_avoidance` 读取。

---

## 数据上报配置

机器人数据默认只上报 `RobotState`（1 Hz）和故障信息，以下接口按需开启更多数据流：

```cpp
std::error_code SetImuConfig(int freq, int timeout_ms = 0, WriteHandler handler = ...);                 // IMU
std::error_code SetLuxConfig(bool on, int timeout_ms = 0, WriteHandler handler = ...);                  // 光强
std::error_code SetMcConfig(bool on, int timeout_ms = 0, WriteHandler handler = ...);                   // 运动数据
std::error_code SetSpeedReportConfig(bool on, uint32_t frequency, int timeout_ms = 0, WriteHandler handler = ...); // 速度
std::error_code SetJointStateConfig(bool on, int timeout_ms = 0, WriteHandler handler = ...);           // 关节状态
```

| 接口 | 参数 | 数据回调 | 上报频率 |
|:--|:--|:--|:--|
| `SetImuConfig` | `freq`：0 表示关闭，1 表示开启 | `OnImuData` | 固定 200 Hz |
| `SetLuxConfig` | `on`：开关 | `OnLuxData` | 固定 1 Hz |
| `SetMcConfig` | `on`：开关 | `OnMcData` | 固定 50 Hz |
| `SetSpeedReportConfig` | `on` + `frequency`：[1, 50] Hz | `OnSpeedData` | 按配置 |
| `SetJointStateConfig` | `on`：开关 | `OnJointStateData` | 定频 |

各配置均有对应的配置应答回调（`OnImuConfig` 等），数据结构定义见 [数据类型文档](sdk_type_zh.md)。

---

## 充电桩配对

### SetDockScanConfig — 开启或关闭充电桩扫描

```cpp
std::error_code SetDockScanConfig(
    bool on, int timeout_ms = 0,
    WriteHandler handler = [](const std::error_code&, std::size_t) {})
```

开启或关闭机器人本体的充电桩扫描功能，对应协议号 `1008（target=302）`。

| 参数名 | 类型 | 说明 |
|:--|:--|:--|
| `on` | `bool` | `true`：开启扫描；`false`：关闭扫描 |

**结果与回调：**

- `OnDockScanConfig(bool on)`：确认扫描开关设置结果。
- `OnDockScanResult(const DockScanResult& result)`：被动接收扫描结果，对应协议号 `1018`；扫描期间可能多次触发。
- 建议按 `DockScanDevice::address` 更新设备列表，并在选定充电桩后关闭扫描。

### ConnectDock — 连接充电桩

```cpp
std::error_code ConnectDock(
    const DockConnectConfig& config, int timeout_ms = 0,
    WriteHandler handler = [](const std::error_code&, std::size_t) {})
```

连接指定充电桩，对应协议号 `1022`。

```cpp
struct DockConnectConfig {
  std::string address;
};
```

| 参数名 | 类型 | 说明 |
|:--|:--|:--|
| `config.address` | `std::string` | 扫描结果中的充电桩地址；不能为空 |

**结果与回调：**

1. `OnDockConnectionAck(const DockConnectionAck& ack)`：通过 `ack.accepted` 判断连接请求是否被机器人接受。
2. `OnDockConnectionResult(const DockConnectionResult& result)`：被动接收连接终态，对应协议号 `1024`，通过 `result.success` 判断最终是否成功。

> `ConnectDock()` 的返回值和 `WriteHandler` 只表示发送结果；`ack.accepted == true` 也不代表已经连接成功，最终结果必须以 `OnDockConnectionResult()` 为准。

### DisconnectDock — 断开充电桩

```cpp
std::error_code DisconnectDock(
    int timeout_ms = 0,
    WriteHandler handler = [](const std::error_code&, std::size_t) {})
```

断开当前连接的充电桩，对应协议号 `1022`。请求确认由 `OnDockConnectionAck()` 返回，最终结果由 `OnDockConnectionResult()` 被动推送。

同一时间只应执行一个连接或断开操作，并等待终态结果后再发起下一次操作。

### GetDockInfo — 查询充电桩信息

```cpp
std::error_code GetDockInfo(
    int timeout_ms = 0,
    WriteHandler handler = [](const std::error_code&, std::size_t) {})
```

主动查询当前充电桩的信息及连接、接触、充电和补光灯状态，对应协议号 `1023`。查询结果通过 `OnDockInfo(const DockInfo& info)` 返回；充电桩状态变化时也可能收到该回调。

连接成功或断开完成后，可调用本接口并检查 `DockInfo::dock_connected`，确认当前连接状态。完整配对流程和按键示例见 [充电桩配对接口使用指南](sdk_dock_pairing_zh.md)。

---

## 控制权管理

### TakeControl — 申请控制权

```cpp
std::error_code TakeControl(int timeout_ms = 0,
                            WriteHandler handler = [](const std::error_code&, std::size_t) {})
```

申请机器人的控制权。注意：

- 函数返回值只表示申请命令是否发出，**是否获得控制权以 `OnTakeControlAck()` 的 `error_code` 为准**（`0` 为成功，失败原因见 `reason`）。
- 若 APP 仍连接在机器人上，申请会失败——需等待收到 `OnControlAvailable()` 后再申请。
- 完整规则与推荐处理流程见 [控制权说明](sdk_control_ownership_zh.md)。

### ReleaseControl — 释放控制权

```cpp
std::error_code ReleaseControl(int timeout_ms = 0,
                               WriteHandler handler = [](const std::error_code&, std::size_t) {})
```

主动释放当前持有的控制权，结果以 `OnReleaseControlAck()` 为准。
建议在退出程序或不再需要控制时调用，让控制权尽快对其他客户端可用。

---

## 相机

### UpdateCameraBitrate — 更新摄像头码率

```cpp
std::error_code UpdateCameraBitrate(CameraBitrateCmd cmd, int timeout_ms = 0,
                                    WriteHandler handler = [](const std::error_code&, std::size_t) {})
```

**参数：**

| 参数名 | 类型 | 说明 |
|:--|:--|:--|
| `cmd` | `CameraBitrateCmd` | `camera_name`（`"camera_front"` / `"camera_back"`）+ `camera_bps`（50000–100000000 bps） |

**应答：** `OnUpdateCameraBitrateAck()`，其中 `camera_bps` 以设备实际生效值为准。

---

## 任务与状态切换

```cpp
std::error_code StartRechargeTask(int timeout_ms = 0, WriteHandler handler = ...);  // 启动回充
std::error_code StopRechargeTask(int timeout_ms = 0, WriteHandler handler = ...);   // 停止回充
std::error_code StartUnDockTask(int timeout_ms = 0, WriteHandler handler = ...);    // 启动离桩
std::error_code StopUnDockTask(int timeout_ms = 0, WriteHandler handler = ...);     // 停止离桩
std::error_code SwitchRemoteState(int timeout_ms = 0, WriteHandler handler = ...);  // 切到远程控制状态
std::error_code SwitchIdleState(int timeout_ms = 0, WriteHandler handler = ...);    // 切到空闲状态
```

要点说明：

- 任务类接口（回充/离桩）的"已进入/已退出"通过 `OnStartRechargeTask()` 等应答确认；
  **任务的过程状态与最终结果**通过 `OnTaskStateData()`（`TaskStateInfo`）上报。
  其中 `phase` 是可能为空且可扩展的任务子阶段字符串，仅用于展示进度；终态以
  `task_status` 为准。
  完整的状态流转与使用建议见 [充电与离桩任务使用说明](sdk_recharge_task_zh.md)，
  失败时的 `error_code` 见 [回充与出桩任务错误码](sdk_recharge_errorcode_zh.md)。
- `SwitchRemoteState` / `SwitchIdleState` 切换的是 `MachineStatus`（`REMOTE` ↔ `IDLE`），
  应答为 `OnSwitchRemote()` / `OnSwitchIdle()`。

---

## 外设电源

### SetPeriphPower — 设置外设电源

```cpp
std::error_code SetPeriphPower(const PowerCtrlCfg& cfg, int timeout_ms = 0,
                               WriteHandler handler = [](const std::error_code&, std::size_t) {})
```

控制指定外设电源通道的通断。

**参数：**

| 参数名 | 类型 | 说明 |
|:--|:--|:--|
| `cfg` | `PowerCtrlCfg` | `power`：`M1_12V` / `M1_24V` / `M1_48V`；`enable`：`true` 上电 / `false` 断电 |

**返回值：** `power` 非法返回 `std::errc::invalid_argument`。
**应答：** `OnSetPeriphPower()` 回显下发的通道与状态。

### GetPeriphPower — 查询外设电源状态

```cpp
std::error_code GetPeriphPower(const PowerCtrlCfg& cfg, int timeout_ms = 0,
                               WriteHandler handler = [](const std::error_code&, std::size_t) {})
```

查询指定电源通道当前状态（`cfg` 中只需填 `power` 字段）。
**查询结果通过 `OnGetPeriphPower()` 返回**（`ack.enable` 为当前实际状态），函数本身不直接返回查询值。

---

## LED 灯效

```cpp
std::error_code SetLedAutoMode(bool auto_mode, int timeout_ms = 0, WriteHandler handler = ...);  // 设置自动/手动模式
std::error_code GetLedAutoMode(int timeout_ms = 0, WriteHandler handler = ...);                  // 查询自动/手动模式
std::error_code SetLedCommand(const LedCommand& cmd, int timeout_ms = 0, WriteHandler handler = ...); // 设置灯效
```

要点说明：

- **自动模式**下灯效由机器人按自身状态切换；**手动模式**下由 `SetLedCommand()` 控制。
- `SetLedCommand`：`cmd.id` 或 `cmd.effect` 为 `UNKNOWN` 时返回 `std::errc::invalid_argument`。
- 查询与设置结果分别通过 `OnGetLedAutoMode()` / `OnSetLedAutoMode()` / `OnSetLedCommand()` 返回。
- 灯效参数（分组、效果、颜色、周期）与完整示例见 [LED 灯效控制文档](sdk_led_control_zh.md)。

```cpp
LedCommand cmd{LedId::ALL, LedEffect::BLINK, {255, 128, 0, 255}, 300};
sdk_client.GetDogHandler()->SetLedCommand(cmd);
```

---

## 版本与设备信息

### Version — SDK 版本号

```cpp
const std::string& Version() const
```

返回 SDK 自身的完整交付版本号字符串（如 `"1.2.0"`、`"1.2.0-rc.1"` 或 `"1.2.0-r1"`），任何时候可用。

### ProtocolVersion — 协议版本号

```cpp
const std::string& ProtocolVersion() const
```

返回 SDK 使用的通信协议版本号，任何时候可用。握手时机器人会校验该版本，
不匹配时连接失败并返回 `Errc::ProtocolMismatch`。

### SystemVersion — 机器人系统版本号

```cpp
const std::string& SystemVersion() const
```

返回机器人端系统版本号。**仅在当前连接握手成功后有效**。连接失败、
session 失效或调用 `Disconnect()` 后会清空缓存并返回空字符串，重新握手
成功后才能再次获取。

### GetDeviceInfo — 获取设备信息

```cpp
DeviceInfo GetDeviceInfo() const
```

返回最近一次成功握手缓存的设备信息（本地读取，不发网络请求）：

```cpp
struct DeviceInfo {
  DeviceType device_type = DeviceType::UNKNOWN;
  std::string sn;
};
```

SDK 会将握手返回的协议机型转换为使用 M1/L2 产品名称的 `DeviceType` 枚举。连接成功前、断开后、
旧版机器人未返回机型或返回未知机型时，`device_type` 为 `DeviceType::UNKNOWN`；`sn` 为空字符串。
完整枚举见 [数据类型文档](sdk_type_zh.md#devicetype)。

```cpp
auto ec = client.Connect("192.168.234.1", "8082", true);
if (!ec) {
    const auto info = client.GetDeviceInfo();
    std::cout << "device_type=" << DeviceTypeName(info.device_type)
              << ", sn=" << info.sn << std::endl;
}
```

---

## Lowlevel 控制

Lowlevel 会话用于关节级直接控制：切入会话后，SDK 经专用二进制 UDP 通道以 1kHz 量级
下发关节目标（`JointControl`），并通过 UDP 8084 接收关节与 IMU 复合状态帧。
端口分配与二进制帧格式见 [SDK 网络架构图](sdk_network_zh.md)。

会话管理与关节控制接口在 `DogHandler` 与 `HumanoidHandler` 上**签名完全相同**，下文以 `handler` 指代任一处理器。

数据流总览：

- `EnterLowlevel()` 切入成功（回包 `status=granted`）后，SDK 自动 bind 本地 8084 端口并启动接收线程，
  解析后的复合帧通过 `OnLowlevelStateData(const LowlevelStateData&)` 一次派发全部关节和 IMU
  （`LowlevelJointState` 含 `joint_name/position/velocity/effort/temp/voltage/enable/error`）。
  **回调在接收线程上调用，必须轻量**：只做数据拷贝/校验，耗时处理交给应用工作线程。
- 切出会话、会话被设备释放或断开连接时，SDK 自动停止监听。

### EnterLowlevel — 切入 lowlevel 会话

```cpp
std::error_code EnterLowlevel(const std::string& request_id, int timeout_ms = 0,
                              WriteHandler handler = [](const std::error_code&, std::size_t) {})
```

切入 lowlevel 会话（协议帧 1060）。切入成功回包 `status=granted`，设备分配 `session_id`，
SDK 自动缓存，后续切出/查询自动复用，无需调用方管理。

**参数：**

| 参数名 | 类型 | 说明 |
|:--|:--|:--|
| `request_id` | `std::string` | 请求标识，由调用方填充；切入/切出期间保持同一个 |
| `timeout_ms` / `handler` | — | 公共参数，见[同步与异步](#1-同步与异步两种调用模式) |

**返回值：** 仅表示命令是否成功发出；是否切入成功以回包为准——`granted` 后 `IsLowlevelActive()` 变为 `true`。

> **busy 重试建议**：设备侧可能存在残留会话（lease 未释放），导致切入回包 `busy`。
> 建议参考示例 `example/dog_lowlevel_control.cpp` / `example/humanoid_lowlevel_control.cpp` 的做法：
> 总超时 15s，未 granted 时每 500ms 重发一次 `EnterLowlevel`。
> 排查方法见 [故障排查指南](sdk_troubleshooting_zh.md)。

### QueryLowlevelState — 查询会话状态

```cpp
std::error_code QueryLowlevelState(int timeout_ms = 0,
                                   WriteHandler handler = [](const std::error_code&, std::size_t) {})
```

查询当前 lowlevel 会话状态（协议帧 1062），自动复用切入时缓存的 `request_id` 与 `session_id`。
回包 `status=granted` 表示会话运行中；`status=released` 表示会话已释放（`IsLowlevelActive()` 随之清为 `false`）。

### ExitLowlevel — 切出 lowlevel 会话

```cpp
std::error_code ExitLowlevel(int timeout_ms = 0,
                             WriteHandler handler = [](const std::error_code&, std::size_t) {})
```

切出 lowlevel 会话（协议帧 1063），自动复用切入时缓存的 `request_id` 与 `session_id`。
切出成功回包 `status=accepted`，SDK 停止 8084 监听并将 `IsLowlevelActive()` 清为 `false`。
建议退出前显式调用，让设备侧尽快释放会话。

### IsLowlevelActive — 是否处于切入状态

```cpp
bool IsLowlevelActive() const
```

返回当前是否处于 lowlevel 切入状态。**由回包驱动**：切入回包 `granted` 置 `true`，
切出回包 `accepted` 或查询回包 `released` 清 `false`。该状态是 `JointControl` 的门禁条件。

### JointControl — 关节控制

```cpp
std::error_code JointControl(const std::vector<JointControlTarget>& targets, int timeout_ms = 0,
                             WriteHandler handler = [](const std::error_code&, std::size_t) {})
```

发送一帧关节控制目标，经端口 8083 二进制下发，**fire-and-forget 无回执**；
典型用法是 **1kHz 持续发送**。

**门禁：** `IsLowlevelActive() == false`（未切入或会话已释放）时直接返回
`std::errc::operation_not_permitted`，不发送。

**参数：**

| 参数名 | 类型 | 说明 |
|:--|:--|:--|
| `targets` | `std::vector<JointControlTarget>` | 关节级部分更新；未提供关节沿用上一帧命令 |

**返回值：** 未知/重复关节、非法数值、负 `kp/kd` 等情况返回 `std::errc::invalid_argument`；发送帧始终为元数据中的完整关节集合。

`JointControlTarget` 字段（定义见 [数据类型文档](sdk_type_zh.md)）：

| 字段 | 类型 | 说明 |
|:--|:--|:--|
| `joint_name` | `std::string` | 关节名，以设备上报（`OnLowlevelStateData`）为准 |
| `position` | `float` | 目标位置（rad） |
| `velocity` | `float` | 目标速度（rad/s） |
| `effort` | `float` | 前馈力矩（N·m） |
| `kp` | `float` | 位置刚度 |
| `kd` | `float` | 速度阻尼 |

### 典型流程

完整示例见 `example/dog_lowlevel_control.cpp` / `example/humanoid_lowlevel_control.cpp`，核心骨架：

```cpp
auto handler = sdk_client.GetHumanoidHandler();
handler->SetDataCallback(data_callback);  // OnLowlevelStateData 缓存首帧作为姿态基线
sdk_client.Connect(ip, port, true);

// 切入：busy 时每 500ms 重发，总超时 15s
for (int waited = 0; !handler->IsLowlevelActive() && waited < 15000; waited += 500) {
    handler->EnterLowlevel("my-lowlevel-session", 500);
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
}
// 等 OnLowlevelStateData 首帧 → 得到基线
while (running) {
    /* 正弦关节 q = baseline + amp*sin(wt)；其余关节 hold 基线（qd=0） */
    handler->JointControl(targets);       // 1kHz 持续发送
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
}
handler->ExitLowlevel(500);
sdk_client.Disconnect(true);
```

### 机型关节名称一览

`JointControl` 的 `joint_name` 与 `LowlevelJointState.joint_name` 使用设备端
robot_hal 配置中的关节命名。常用机型如下：

**人形机器人（24 关节）**

| 部位 | 关节名称 | 数量 |
|---|---|---|
| 左臂 | `arm_left_joint_1` ~ `arm_left_joint_5` | 5 |
| 右臂 | `arm_right_joint_1` ~ `arm_right_joint_5` | 5 |
| 左腿 | `leg_left_joint_1` ~ `leg_left_joint_6` | 6 |
| 右腿 | `leg_right_joint_1` ~ `leg_right_joint_6` | 6 |
| 腰部 | `waist_joint_1` ~ `waist_joint_2` | 2 |

其中 `arm_*_joint_5` 为腕部关节（HIL 测试中的正弦激励点）。

**L2 系列（16 关节）**

| 轴位 | 关节名称（每腿 4 轴） | 说明 |
|---|---|---|
| 1 | `<腿>1_hip_roll` | 髋侧摆 |
| 2 | `<腿>2_hip_pitch` | 髋俯仰 |
| 3 | `<腿>3_knee_pitch` | 膝俯仰 |
| 4 | `<腿>4_foot` | 末端轮足 |

`<腿>` 为 `fl` / `fr` / `bl` / `br`（前左/前右/后左/后右），如 `fl1_hip_roll`、
`br4_foot`。M1 系列采用相同命名规则。

关节位置限位左右镜像（如 L2 的 `fl1_hip_roll` 为 [-0.96, 0] rad、`fr1_hip_roll`
为 [0, 0.96] rad），完整限位以设备端 `robot_hal.yaml` 为准。示例中已实现的正弦
演示：人形双腕（`arm_left_joint_5` / `arm_right_joint_5`，0.2Hz ±0.5rad）、
L2/M1 四轮足（`*4_foot`，0.5Hz ±1.0rad）。

---

## 完整示例

```cpp
#include <iostream>
#include "robot_sdk/sdk_client.hpp"
#include "robot_sdk/dog_handler.hpp"
using namespace robot_sdk;

int main() {
    SDKClient client([](const std::error_code& ec) {
        if (ec) std::cerr << "SDK Error: " << ec.message() << std::endl;
    });

    auto ec = client.Connect("192.168.234.1", "8082", true);  // 同步连接
    if (ec) {
        std::cerr << "Connect failed: " << ec.message() << std::endl;
        return -1;
    }

    auto dog = client.GetDogHandler();  // 犬型命令处理器
    dog->StandUp(2000);                 // 同步等待发送完成
    dog->Move(0.0f, 0.5f, 0.0f);        // 异步发送：半速前进
    client.Disconnect(true);
    return 0;
}
```

更多示例见工程 `example/` 目录：`control.cpp`（运动控制）、`take_control.cpp`（控制权）、
`led.cpp`（灯效）、`recharge.cpp`（回充任务）、`dog_lowlevel_control.cpp` /
`humanoid_lowlevel_control.cpp`（lowlevel 关节控制）等。

## 相关文档

- [Callback 回调接口](sdk_callback_zh.md) — 数据上报与命令应答
- [SDK 网络架构图](sdk_network_zh.md) — 端口分配与 lowlevel 二进制帧格式
- [数据类型文档](sdk_type_zh.md) — 接口参数与状态结构体定义
- [连接配置文档](sdk_connection_zh.md) — 连接参数、超时与自动重连
- [SDK 错误码文档](sdk_error_zh.md) — 错误码定义与判断方法
- [控制权说明](sdk_control_ownership_zh.md) — SDK 与 APP 控制权归属
- [API 机型能力表](sdk_api_capability_zh.md) — 各机型接口支持情况
- [回充与退桩任务使用说明](sdk_recharge_task_zh.md) — 任务接口详细使用说明
- [充电桩配对接口使用指南](sdk_dock_pairing_zh.md) — 扫描、连接、查询与断开流程
- [回充、退桩与基站标定使用条件和故障说明](sdk_recharge_undock_calibration_conditions_zh.md) - 回充、退桩和基站标定的使用条件及故障处理
