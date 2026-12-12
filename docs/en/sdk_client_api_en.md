# Robot SDK — `SDKClient` API Reference

## Overview

`SDKClient` is the core class of the Robot SDK. It **only manages the connection**
(connecting, disconnecting, and auto-reconnect); commands are split by robot type across two
handlers, obtained via `sdk_client.GetDogHandler()` / `sdk_client.GetHumanoidHandler()`:

- **`DogHandler`**: dog commands, about 50 APIs covering motion & posture control, speed control,
  lights, data report configuration, charging dock pairing, control ownership, camera,
  recharge/undock tasks, peripheral power, and LED effects, plus [Lowlevel Control](#lowlevel-control);
- **`HumanoidHandler`**: humanoid commands, about 9 APIs (stand up, walk, Passive, velocity, IMU
  report configuration, software e-stop/release, etc.), also with [Lowlevel Control](#lowlevel-control).

Data/control callbacks are registered via `handler->SetDataCallback()` / `handler->SetControlCallback()`
(see [Callback Registration](#callback-registration)).

```cpp
SDKClient sdk_client;                            // connection management
auto dog = sdk_client.GetDogHandler();           // dog commands
auto humanoid = sdk_client.GetHumanoidHandler(); // humanoid commands
dog->SetDataCallback(my_data_callback);          // callbacks are registered on the handler
```

- Namespace: `robot_sdk`; headers: `robot_sdk/sdk_client.hpp` (handlers: `robot_sdk/dog_handler.hpp`,
  `robot_sdk/humanoid_handler.hpp`)
- Per-model API support: see the [API capability matrix](sdk_api_capability_en.md)
- Callbacks (data reports and command ACKs): see the [Callback Reference](sdk_callback_en.md)

## Four Things to Know Before Reading

### 1. Synchronous vs. Asynchronous Modes

Except `Connect`/`Disconnect` on `SDKClient`, every command API on the handlers shares two
common parameters:

| Parameter | Type | Default | Description |
|:--|:--|:--|:--|
| `timeout_ms` | `int` | `0` | `0`: async mode; `> 0`: sync mode — max time to wait for the send to complete (ms) |
| `handler` | `WriteHandler` | empty | Send-result callback in async mode; unused in sync mode |

- **Async mode** (`timeout_ms = 0`): the function returns immediately; the return value only indicates
  whether the command **entered the send pipeline**. The send result arrives via `handler`.
- **Sync mode** (`timeout_ms > 0`): the function blocks until the send completes or times out;
  the return value is the send result.

An accepted asynchronous write that has not completed receives
`std::errc::operation_canceled` when the user disconnects, the transport is
rebuilt, or the write belongs to an older transport generation. Every accepted
write receives exactly one completion callback. Cancellation means the command
was not reliably sent and must not be treated as a business ACK.

> **Never use sync mode inside a callback.** Write completion also depends on the current I/O thread,
> so the call cannot complete and will wait until it times out. See
> [Threading Model](sdk_callback_en.md) in the callback guide.

### 2. Two-Layer Result Semantics: "Sent" ≠ "Done"

- The returned `std::error_code` only indicates whether the command was **sent** (layer 1).
- The **business result** (layer 2) arrives through `IControlCallback` ACKs —
  e.g. whether `TakeControl()` succeeded is determined by `error_code` in `OnTakeControlAck()`.
- Most posture-command ACKs only mean "the robot received the command". Whether the action finished
  should be observed via `RobotState` / `OnTaskStateData()`.

### 3. Error Code Mechanism

All APIs return `std::error_code`: success means `!ec` is true (`ec.value() == 0`);
on failure, `ec.message()` gives a human-readable description.
Full definitions are in the [Error Code Guide](sdk_error_en.md).

Common standard error codes:

| Error Code | Meaning |
|:--|:--|
| `std::errc::success` | Operation succeeded |
| `std::errc::invalid_argument` | Invalid argument |
| `std::errc::not_connected` | Not connected |
| `std::errc::timed_out` | Operation timed out |
| `std::errc::operation_canceled` | Operation canceled |
| `std::errc::operation_in_progress` | Same operation already in progress |

SDK-specific error codes:

| Error Code | Value | Meaning |
|:--|:--:|:--|
| `robot_sdk::Errc::ShakeHandFailed` | 10000 | Handshake failed |
| `robot_sdk::Errc::ProtocolMismatch` | 10001 | Protocol version mismatch (common with older robots) |
| `robot_sdk::Errc::ControlledDenial` | 10002 | Control denied (common with multiple connected clients) |
| `robot_sdk::Errc::ConnectFailed` | 10003 | Connection failed |
| `robot_sdk::Errc::UnsupportedDeviceOperation` | 10004 | Operation not supported by this model |

### 4. Control Ownership Prerequisite

Normal control commands are executed by the robot only while the SDK owns control —
except the software e-stop. See [Control Ownership](sdk_control_ownership_en.md).

## API Overview

`SDKClient` keeps only connection management and version queries; every other command lives on
`DogHandler` (the humanoid counterparts live on `HumanoidHandler`).

| Group | APIs | Owner |
|:--|:--|:--|
| [Connection Management](#connection-management) | `Connect`, `Disconnect`, `IsConnected`, `GetConnectionState`, `SetConnectionStateHandler` | `SDKClient` |
| [Callback Registration](#callback-registration) | `SetControlCallback`, `SetDataCallback` | Each handler |
| [Safety](#safety) | `SoftEmergencyStop` | `DogHandler` |
| [Posture Control](#posture-control) | `StandUp`, `BalanceStandUp`, `LieDown`, `Stair`, `Crawl`, `CrawlWalk`, `Climb`, `Slim`, `Gait`, `Walk`, `PosControl`, `SkWalk`, `Sand`, `ReverseHeadTail`, `Locked` | `DogHandler` |
| [Motion Control](#motion-control) | `Move`, `PosMove`, `Turn`, `ControlHead`, `HighLowStance`, `SetSpeed` | `DogHandler` |
| [Lights & Perception Switches](#lights--perception-switches) | `FrontLight`, `BackLight`, `AutoModeLight`, `ObstacleAvoidance` | `DogHandler` |
| [Data Report Configuration](#data-report-configuration) | `SetImuConfig`, `SetLuxConfig`, `SetMcConfig`, `SetSpeedReportConfig`, `SetJointStateConfig` | `DogHandler` |
| [Charging Dock Pairing](#charging-dock-pairing) | `SetDockScanConfig`, `ConnectDock`, `DisconnectDock`, `GetDockInfo` | `DogHandler` |
| [Control Ownership](#control-ownership) | `TakeControl`, `ReleaseControl` | `DogHandler` |
| [Camera](#camera) | `UpdateCameraBitrate` | `DogHandler` |
| [Tasks & State Switching](#tasks--state-switching) | `StartRechargeTask`, `StopRechargeTask`, `StartUnDockTask`, `StopUnDockTask`, `SwitchRemoteState`, `SwitchIdleState` | `DogHandler` |
| [Peripheral Power](#peripheral-power) | `SetPeriphPower`, `GetPeriphPower` | `DogHandler` |
| [LED Effects](#led-effects) | `SetLedAutoMode`, `GetLedAutoMode`, `SetLedCommand` | `DogHandler` |
| [Lowlevel Control](#lowlevel-control) | `EnterLowlevel`, `QueryLowlevelState`, `ExitLowlevel`, `IsLowlevelActive`, `JointControl` | `DogHandler` / `HumanoidHandler` |
| [Version & Device Info](#version--device-info) | `Version`, `ProtocolVersion`, `SystemVersion`, `GetDeviceInfo` | `SDKClient` |

## Type Definitions

| Type | Definition | Description |
|:--|:--|:--|
| `ConnectHandler` | `std::function<void(const std::error_code&)>` | Connect completion callback |
| `DisConnectHandler` | `std::function<void(const std::error_code&)>` | Disconnect completion callback |
| `ErrorHandler` | `std::function<void(const std::error_code&)>` | Final recovery failure callback (passed to the constructor) |
| `WriteHandler` | `std::function<void(const std::error_code&, std::size_t)>` | Command send completion callback |

---

## Construction & Destruction

### Constructor

```cpp
SDKClient(ErrorHandler error_callback = [](const std::error_code&) {},
          ConnectionConfig connection_config = ConnectionConfig(),
          TransportProtocol type = TransportProtocol::Udp)
```

**Parameters:**

| Parameter | Type | Default | Description |
|:--|:--|:--|:--|
| `error_callback` | `ErrorHandler` | empty | Reports final `SessionLost` or `TransportLost` once per failed recovery episode |
| `connection_config` | `ConnectionConfig` | defaults | Connect timeout, auto-reconnect, etc. See the [Connection Guide](sdk_connection_en.md) |
| `type` | `TransportProtocol` | `Udp` | Transport: `Udp` (port 8082) or `WebSocket` (port 8081) |

### Destructor

```cpp
~SDKClient()
```

Stops the I/O threads, disconnects, and releases resources automatically. Calling `Disconnect()`
explicitly is not required, but recommended for deterministic shutdown behavior.

**Constraint on fork():** constructing an `SDKClient` starts background threads, which are not
inherited by the child process after `fork()`. Using or destroying an `SDKClient` object inherited
from the parent inside the child process is undefined behavior (crash or hang). If the child
process needs the SDK, construct a new `SDKClient` instance after the fork.

---

## Connection Management

### Connect — Connect to the Robot

```cpp
std::error_code Connect(std::string ip, std::string port,
                        bool block = false,
                        ConnectHandler handler = [](const std::error_code&) {})
```

Initiates a connection and completes the handshake. Connecting has two phases —
"establish the transport" and "handshake negotiation" — and only a successful handshake
counts as connected.

**Parameters:**

| Parameter | Type | Default | Description |
|:--|:--|:--|:--|
| `ip` | `std::string` | — | Robot IP, e.g. `"192.168.234.1"` |
| `port` | `std::string` | — | Port: `"8082"` for UDP (default), `"8081"` for WebSocket |
| `block` | `bool` | `false` | `false`: async; `true`: sync (blocks until connected or failed) |
| `handler` | `ConnectHandler` | empty | Result callback in async mode; unused in sync mode |

**Returns:**

- Async mode: only whether the request was accepted; the result arrives via `handler`
- Sync mode: the final result
- Common failures: `Errc::ShakeHandFailed`, `Errc::ProtocolMismatch`, `Errc::ControlledDenial`,
  `std::errc::operation_in_progress`

> Note: connected ≠ owning control. If the APP is already connected and controlling the robot,
> the SDK can only be an observer. See [Control Ownership](sdk_control_ownership_en.md).

---

### Disconnect — Disconnect from the Robot

```cpp
std::error_code Disconnect(bool block = false,
                           DisConnectHandler handler = [](const std::error_code&) {})
```

Disconnects from the robot (in UDP mode a wave-hand frame is sent first to notify the robot).

**Parameters:** same as `Connect`'s `block` / `handler`.

**Returns:** in async mode, whether the request was accepted; in sync mode, the final result.
Calling it when already disconnected returns an appropriate error code.

---

### IsConnected — Connection Check

```cpp
bool IsConnected() const
```

Returns `true` when the current state is `ConnectionState::CONNECTED` (handshake completed).

### GetConnectionState — Detailed Connection State

```cpp
ConnectionState GetConnectionState() const
```

Returns the `ConnectionState` enum (`DISCONNECTED` / `CONNECTING` / `HANDSHAKING` / `CONNECTED` /
`DISCONNECTING` / `RECONNECTING`). See the [Connection Guide](sdk_connection_en.md).

### SetConnectionStateHandler — Connection State Events

```cpp
void SetConnectionStateHandler(ConnectionStateHandler handler);
```

Registers a lightweight callback for connection transitions and session or
transport recovery progress. Pass an empty function to remove the callback.
Reasons include `SESSION_RECOVERY_STARTED`, `SESSION_RECOVERY_ATTEMPT`,
`SESSION_RECOVERY_SUCCEEDED`, `SESSION_RECOVERY_FAILED`, and the corresponding
`TRANSPORT_RECOVERY_*` events.

`SESSION_RECOVERY_SUCCEEDED` and `TRANSPORT_RECOVERY_SUCCEEDED` are emitted only
after a new valid RobotState arrives following the handshake. A `1000` ACK by
itself does not produce a success event.

The callback runs on an existing SDK control thread. It must not block, perform
file or network I/O, or call synchronous SDK APIs.

---

## Callback Registration

Callbacks are registered on each handler: the method names are identical, but the callback types
differ by robot type — `DogHandler` uses `IDogDataCallback` / `IDogControlCallback`, while
`HumanoidHandler` uses `IHumanoidDataCallback` / `IHumanoidControlCallback`.

### SetControlCallback — Register Command ACK Callbacks

```cpp
void DogHandler::SetControlCallback(std::shared_ptr<IDogControlCallback> control_callback)
void HumanoidHandler::SetControlCallback(std::shared_ptr<IHumanoidControlCallback> control_callback)
```

Registers callbacks for command acknowledgments ("robot received the command" confirmations
and business results). Full list: [Callback Reference](sdk_callback_en.md).

### SetDataCallback — Register Data Report Callbacks

```cpp
void DogHandler::SetDataCallback(std::shared_ptr<IDogDataCallback> data_callback)
void HumanoidHandler::SetDataCallback(std::shared_ptr<IHumanoidDataCallback> data_callback)
```

Registers callbacks for data actively reported by the robot (sensors, state, faults,
ownership events, etc.). Full list: [Callback Reference](sdk_callback_en.md).

> Register callbacks before `Connect()` to avoid missing early reports.
>
> pass `nullptr` to unregister the corresponding user callback.

---

## Safety

### SoftEmergencyStop — Software E-stop

```cpp
std::error_code SoftEmergencyStop(bool on, int timeout_ms = 0,
                                  WriteHandler handler = [](const std::error_code&, std::size_t) {})
```

Triggers or releases the software e-stop. While triggered, the robot ignores other motion
commands and forces velocity to zero. **The e-stop is not restricted by ownership** —
observers may call it too, so safety logic never has to wait for control.

**Parameters:**

| Parameter | Type | Description |
|:--|:--|:--|
| `on` | `bool` | `true`: trigger e-stop; `false`: release e-stop |

**ACK:** `OnSoftEmergencyStop(bool on)`. **State check:** `RobotState::software_emergency_status`.

---

## Posture Control

The following APIs are all posture-switch commands on `DogHandler`, taking only the common
`timeout_ms` / `handler` parameters (see [Sync vs. Async](#1-synchronous-vs-asynchronous-modes)).
Each has a one-to-one ACK callback (see the [Callback Reference](sdk_callback_en.md)).

```cpp
std::error_code StandUp(int timeout_ms = 0, WriteHandler handler = ...);        // Stand up
std::error_code BalanceStandUp(int timeout_ms = 0, WriteHandler handler = ...); // Balance stand
std::error_code LieDown(int timeout_ms = 0, WriteHandler handler = ...);        // Lie down
std::error_code Stair(int timeout_ms = 0, WriteHandler handler = ...);          // Stair posture
std::error_code Crawl(int timeout_ms = 0, WriteHandler handler = ...);          // Crawl
std::error_code CrawlWalk(int timeout_ms = 0, WriteHandler handler = ...);      // Crawl walk
std::error_code Climb(int timeout_ms = 0, WriteHandler handler = ...);          // Climb platform
std::error_code Slim(int timeout_ms = 0, WriteHandler handler = ...);           // Slim / narrow passage
std::error_code Gait(int timeout_ms = 0, WriteHandler handler = ...);           // Gait
std::error_code Walk(int timeout_ms = 0, WriteHandler handler = ...);           // Walk posture
std::error_code PosControl(int timeout_ms = 0, WriteHandler handler = ...);     // Enter position-control posture
std::error_code SkWalk(int timeout_ms = 0, WriteHandler handler = ...);         // SameKnee walk
std::error_code Sand(int timeout_ms = 0, WriteHandler handler = ...);           // Sand posture
std::error_code ReverseHeadTail(int timeout_ms = 0, WriteHandler handler = ...);// Reverse head/tail
std::error_code Locked(int timeout_ms = 0, WriteHandler handler = ...);         // Lock joints
```

Key notes:

- **StandUp**: while standing up, `RobotState::motion_status` reports `MOTION_STATUS_STAND_UP`;
  once finished, it becomes `MOTION_STATUS_WALK`.
- **Walk**: sends `action/walk` on the wire; after the switch succeeds,
  `RobotState::motion_status` reports `MOTION_STATUS_WALK`.
- **Locked**: joints hold their current positions; issuing another posture command
  (stand up / lie down / crawl...) unlocks automatically.
- **Sand**: the wire-protocol action is `action/snow`; the device-reported `snow` state is parsed
  by the SDK as `MOTION_STATUS_SAND`.
- **Model restrictions**: `Slim`, `SkWalk`, and `Sand` are not supported on the L2
  series; `ReverseHeadTail` is unsupported on the L2 series and on `DeviceType::M1_AIR` /
  `DeviceType::M1F_AIR`; `Gait` is unsupported on the L2F point-foot variants
  (`DeviceType::L2F`, `DeviceType::L2F_ULTRA`).
  On unsupported models the SDK does not send the command and returns
  `robot_sdk::Errc::UnsupportedDeviceOperation`. Full matrix: [API capability matrix](sdk_api_capability_en.md).

```cpp
auto dog = sdk_client.GetDogHandler();
auto ec = dog->SkWalk();
if (ec == robot_sdk::Errc::UnsupportedDeviceOperation) {
    // SameKnee walk is not supported on this model
}
```

---

## Motion Control

### Move — Move

```cpp
std::error_code Move(float left_right, float forward_back, float yaw,
                     int timeout_ms = 0,
                     WriteHandler handler = [](const std::error_code&, std::size_t) {})
```

Moves the robot. All three arguments are normalized ratios; the actual speed
is scaled by the current speed level (`SetSpeed`) — see the
[SpeedLevel mapping table](sdk_type_en.md#speedlevel--speed-level). The latest Move command
stays effective on the robot for 1 second, so send it periodically (10–20 Hz recommended)
for continuous motion.

> **Prerequisite:** the current posture must support locomotion. After `StandUp()`, wait for
> `RobotState::motion_status == MOTION_STATUS_WALK`; do not treat `MOTION_STATUS_STAND_UP`
> or an `OnStandUp()` ACK as proof that stand-up completed. A successful `SetSpeed()` also
> does not replace the posture-readiness check. When a business flow starts from the lying
> posture, confirm `WALK` before changing the speed level and sending the first `Move()`.
> See [Motion States and Command Delivery](sdk_state_en.md#recommended-sequence-for-moving-after-stand-up).

**Parameters:**

| Parameter | Type | Range | Description |
|:--|:--|:--|:--|
| `left_right` | `float` | [-1.0, 1.0] | Lateral speed ratio; positive = left, negative = right |
| `forward_back` | `float` | [-1.0, 1.0] | Forward speed ratio; positive = forward, negative = backward |
| `yaw` | `float` | [-1.0, 1.0] | Rotation speed ratio; positive = turn left, negative = turn right |

**Returns:** out-of-range arguments yield `std::errc::invalid_argument`;
see [Error Code Mechanism](#3-error-code-mechanism) for others.
**ACK:** none — check the `WriteHandler` send result only.

---

### MoveVelocity — Direct Velocity Control

```cpp
std::error_code MoveVelocity(float x, float y, float yaw,
                             int timeout_ms = 0,
                             WriteHandler handler = [](const std::error_code&, std::size_t) {})
```

Sends body-frame velocity in physical units, intended for a higher-level controller that already
produces velocity commands. Unlike the normalized joystick input of `Move()`, `MoveVelocity()`
does not take `[-1, 1]` ratios.
**Speed saturation is not performed on the SDK side:** the SDK applies no mapping or saturation
to `x/y/yaw` and forwards the values unchanged to the robot body; speed limiting is enforced by
the body-side module according to the current `SetSpeed()` level (see the
[SpeedLevel mapping table](sdk_type_en.md#speedlevel--speed-level)). If `SetSpeed()` has been
called, oversized velocity values are saturated on the body side and are not executed as-is.
Motion-timeout protection is retained. Send periodically for continuous motion (10–20 Hz recommended).

**Parameters:**

| Parameter | Type | Unit | Description |
|:--|:--|:--|:--|
| `x` | `float` | m/s | Longitudinal body-frame velocity; positive = forward |
| `y` | `float` | m/s | Lateral body-frame velocity; positive = left |
| `yaw` | `float` | rad/s | Yaw angular velocity; positive follows the right-hand rule |

**Returns:** non-finite arguments (`NaN`/`±Inf`) yield `std::errc::invalid_argument`;
see [Error Code Mechanism](#3-error-code-mechanism) for others.
**ACK:** none — check the `WriteHandler` send result only.

---

### PosMove — Position-Control Move

```cpp
std::error_code PosMove(PosControlCmd cmd, int timeout_ms = 0,
                        WriteHandler handler = [](const std::error_code&, std::size_t) {})
```

Sets the target body pose in position-control posture; enter the posture first via `PosControl()`.

**Parameters:**

| Parameter | Type | Description |
|:--|:--|:--|
| `cmd` | `PosControlCmd` | Target pose: `x/y/z` (m) and `roll/pitch/yaw` (rad). See [PosControlCmd](sdk_type_en.md#position-control) |

---

### Turn — Body Roll

```cpp
std::error_code Turn(int direction, int timeout_ms = 0,
                     WriteHandler handler = [](const std::error_code&, std::size_t) {})
```

Rolls the body left/right(balance standup only).

**Parameters:**

| Parameter | Type | Description |
|:--|:--|:--|
| `direction` | `int` | `0`: recover; `1`: roll left; `2`: roll right (range [0, 2]) |

**Returns:** out-of-range `direction` yields `std::errc::invalid_argument`.

---

### ControlHead — Head Control

```cpp
std::error_code ControlHead(float left_right, float up_down, int timeout_ms = 0,
                            WriteHandler handler = [](const std::error_code&, std::size_t) {})
```

Controls "lean head left/right" and "look up/down" (balance standup only).

**Parameters:**

| Parameter | Type | Range | Description |
|:--|:--|:--|:--|
| `left_right` | `float` | [-1.0, 1.0] | Positive = lean left, negative = lean right (rad/s) |
| `up_down` | `float` | [-1.0, 1.0] | Positive = look up, negative = look down (rad/s) |

**Returns:** out-of-range arguments yield `std::errc::invalid_argument`.

---

### HighLowStance — High/Low Stance

```cpp
std::error_code HighLowStance(int stance, int timeout_ms = 0,
                              WriteHandler handler = [](const std::error_code&, std::size_t) {})
```

Adjusts body height stance (balance standup only).

**Parameters:**

| Parameter | Type | Description |
|:--|:--|:--|
| `stance` | `int` | `0`: recover; `1`: high stance; `2`: low stance (range [0, 2]) |

---

### SetSpeed — Set Speed Level

```cpp
std::error_code SetSpeed(int speed_level, int timeout_ms = 0,
                         WriteHandler handler = [](const std::error_code&, std::size_t) {})
```

Sets the speed level, which scales the actual velocity limits of `Move()`
(default: low). See the [SpeedLevel mapping table](sdk_type_en.md#speedlevel--speed-level)
for how normalized values map to real speeds at each level.

**Parameters:**

| Parameter | Type | Description |
|:--|:--|:--|
| `speed_level` | `int` | `1`: low; `2`: medium; `3`: high (range [1, 3]) |

**Returns:** out-of-range level yields `std::errc::invalid_argument`.
**ACK:** `OnSpeed(int speed_level)`; the current level is also in `RobotState::speed_level`.

---

## Lights & Perception Switches

```cpp
std::error_code FrontLight(bool on, int timeout_ms = 0, WriteHandler handler = ...);        // Front fill light
std::error_code BackLight(bool on, int timeout_ms = 0, WriteHandler handler = ...);         // Back fill light
std::error_code AutoModeLight(bool on, int timeout_ms = 0, WriteHandler handler = ...);     // Auto light mode
std::error_code ObstacleAvoidance(bool on, int timeout_ms = 0, WriteHandler handler = ...); // Obstacle avoidance
```

**Parameters:**

| Parameter | Type | Description |
|:--|:--|:--|
| `on` | `bool` | `true`: enable; `false`: disable |

Key notes:

- Calling `FrontLight` / `BackLight` manually disables the auto light mode.
- **Model restrictions**: `BackLight` is unsupported on the L2 series and on
  `DeviceType::M1_AIR` / `DeviceType::M1F_AIR`; `ObstacleAvoidance` is unsupported on the L2 series.
  Both return `Errc::UnsupportedDeviceOperation`.
- Current states are available in `RobotState` (`front_fill_light`, `back_fill_light`,
  `auto_mode_light`, `obstacle_avoidance`).

---

## Data Report Configuration

By default the robot only reports `RobotState` (1 Hz) and fault data. Enable more streams on demand:

```cpp
std::error_code SetImuConfig(int freq, int timeout_ms = 0, WriteHandler handler = ...);                 // IMU
std::error_code SetLuxConfig(bool on, int timeout_ms = 0, WriteHandler handler = ...);                  // Illuminance
std::error_code SetMcConfig(bool on, int timeout_ms = 0, WriteHandler handler = ...);                   // Motion data
std::error_code SetSpeedReportConfig(bool on, uint32_t frequency, int timeout_ms = 0, WriteHandler handler = ...); // Speed
std::error_code SetJointStateConfig(bool on, int timeout_ms = 0, WriteHandler handler = ...);           // Joint states
```

| API | Parameters | Data Callback | Report Rate |
|:--|:--|:--|:--|
| `SetImuConfig` | `freq`: 0 disables, 1 enables | `OnImuData` | Fixed 200 Hz |
| `SetLuxConfig` | `on`: switch | `OnLuxData` | Fixed 1 Hz |
| `SetMcConfig` | `on`: switch | `OnMcData` | Fixed 50 Hz |
| `SetSpeedReportConfig` | `on` + `frequency`: [1, 50] Hz | `OnSpeedData` | As configured |
| `SetJointStateConfig` | `on`: switch | `OnJointStateData` | Fixed rate |

Each configuration has a matching config ACK (`OnImuConfig`, etc.). Struct definitions:
[Data Types Reference](sdk_type_en.md).

---

## Charging Dock Pairing

### SetDockScanConfig — Start or Stop Dock Scanning

```cpp
std::error_code SetDockScanConfig(
    bool on, int timeout_ms = 0,
    WriteHandler handler = [](const std::error_code&, std::size_t) {})
```

Starts or stops charging dock scanning on the robot. Protocol ID: `1008 (target=302)`.

| Parameter | Type | Description |
|:--|:--|:--|
| `on` | `bool` | `true`: start scanning; `false`: stop scanning |

**Results and callbacks:**

- `OnDockScanConfig(bool on)`: confirms that the scan setting has been applied.
- `OnDockScanResult(const DockScanResult& result)`: passively receives scan results under protocol ID `1018`; it may be called multiple times while scanning.
- Update the device list by `DockScanDevice::address`, and stop scanning after selecting a dock.

### ConnectDock — Connect to a Charging Dock

```cpp
std::error_code ConnectDock(
    const DockConnectConfig& config, int timeout_ms = 0,
    WriteHandler handler = [](const std::error_code&, std::size_t) {})
```

Connects to the specified charging dock. Protocol ID: `1022`.

```cpp
struct DockConnectConfig {
  std::string address;
};
```

| Parameter | Type | Description |
|:--|:--|:--|
| `config.address` | `std::string` | Charging dock address obtained from a scan result; must not be empty |

**Results and callbacks:**

1. `OnDockConnectionAck(const DockConnectionAck& ack)`: check `ack.accepted` to determine whether the robot accepted the connection request.
2. `OnDockConnectionResult(const DockConnectionResult& result)`: passively receives the final result under protocol ID `1024`; check `result.success` for final success.

> The return value of `ConnectDock()` and its `WriteHandler` only describe the send result. `ack.accepted == true` also does not mean that the connection succeeded; use `OnDockConnectionResult()` as the final result.

### DisconnectDock — Disconnect from a Charging Dock

```cpp
std::error_code DisconnectDock(
    int timeout_ms = 0,
    WriteHandler handler = [](const std::error_code&, std::size_t) {})
```

Disconnects the currently connected charging dock. Protocol ID: `1022`. `OnDockConnectionAck()` returns the request acknowledgment, and `OnDockConnectionResult()` passively reports the final result.

Start only one connect or disconnect operation at a time, and wait for its final result before starting another operation.

### GetDockInfo — Query Charging Dock Information

```cpp
std::error_code GetDockInfo(
    int timeout_ms = 0,
    WriteHandler handler = [](const std::error_code&, std::size_t) {})
```

Actively queries charging dock information and its connection, contact, charging, and fill-light states. Protocol ID: `1023`. The result arrives through `OnDockInfo(const DockInfo& info)`; this callback may also arrive when the dock state changes.

After connecting or disconnecting, call this API and check `DockInfo::dock_connected` to confirm the current state. See the [Charging Dock Pairing API Guide](sdk_dock_pairing_en.md) for the complete workflow and keyboard-driven example.

---

## Control Ownership

### TakeControl — Request Ownership

```cpp
std::error_code TakeControl(int timeout_ms = 0,
                            WriteHandler handler = [](const std::error_code&, std::size_t) {})
```

Requests control ownership of the robot. Note:

- The return value only indicates whether the request was sent — **whether ownership was
  acquired is determined by `error_code` in `OnTakeControlAck()`** (`0` = success;
  see `reason` on failure).
- If the APP is still connected to the robot, the request fails — wait for
  `OnControlAvailable()` before requesting.
- Full rules and the recommended handling flow: [Control Ownership](sdk_control_ownership_en.md).

### ReleaseControl — Release Ownership

```cpp
std::error_code ReleaseControl(int timeout_ms = 0,
                               WriteHandler handler = [](const std::error_code&, std::size_t) {})
```

Voluntarily releases the ownership currently held; the result is reported by
`OnReleaseControlAck()`. Call this when exiting or when control is no longer needed,
so ownership becomes available to other clients sooner.

---

## Camera

### UpdateCameraBitrate — Update Camera Bitrate

```cpp
std::error_code UpdateCameraBitrate(CameraBitrateCmd cmd, int timeout_ms = 0,
                                    WriteHandler handler = [](const std::error_code&, std::size_t) {})
```

**Parameters:**

| Parameter | Type | Description |
|:--|:--|:--|
| `cmd` | `CameraBitrateCmd` | `camera_name` (`"camera_front"` / `"camera_back"`) + `camera_bps` (50000–100000000 bps) |

**ACK:** `OnUpdateCameraBitrateAck()`; the `camera_bps` in it is the value actually applied
by the device.

---

## Tasks & State Switching

```cpp
std::error_code StartRechargeTask(int timeout_ms = 0, WriteHandler handler = ...);  // Start recharge
std::error_code StopRechargeTask(int timeout_ms = 0, WriteHandler handler = ...);   // Stop recharge
std::error_code StartUnDockTask(int timeout_ms = 0, WriteHandler handler = ...);    // Start undock
std::error_code StopUnDockTask(int timeout_ms = 0, WriteHandler handler = ...);     // Stop undock
std::error_code SwitchRemoteState(int timeout_ms = 0, WriteHandler handler = ...);  // Switch to remote state
std::error_code SwitchIdleState(int timeout_ms = 0, WriteHandler handler = ...);    // Switch to idle state
```

Key notes:

- For task APIs (recharge/undock), "entered/exited" is confirmed via `OnStartRechargeTask()` etc.;
  **task progress and final results** are reported via `OnTaskStateData()` (`TaskStateInfo`).
  Its `phase` is an extensible task-subphase string that may be empty and is only
  for progress reporting; use `task_status` for terminal outcomes.
  For the full state flow and usage tips, see [Recharge & Undock Task Guide](sdk_recharge_task_en.md);
  for failure `error_code` values, see [Recharge and Undock Task Error Codes](sdk_recharge_errorcode_en.md).
- `SwitchRemoteState` / `SwitchIdleState` switch `MachineStatus` (`REMOTE` ↔ `IDLE`);
  their ACKs are `OnSwitchRemote()` / `OnSwitchIdle()`.

---

## Peripheral Power

### SetPeriphPower — Set Peripheral Power

```cpp
std::error_code SetPeriphPower(const PowerCtrlCfg& cfg, int timeout_ms = 0,
                               WriteHandler handler = [](const std::error_code&, std::size_t) {})
```

Switches a peripheral power channel on or off.

**Parameters:**

| Parameter | Type | Description |
|:--|:--|:--|
| `cfg` | `PowerCtrlCfg` | `power`: `M1_12V` / `M1_24V` / `M1_48V`; `enable`: `true` on / `false` off |

**Returns:** invalid `power` yields `std::errc::invalid_argument`.
**ACK:** `OnSetPeriphPower()` echoes the requested channel and state.

### GetPeriphPower — Query Peripheral Power

```cpp
std::error_code GetPeriphPower(const PowerCtrlCfg& cfg, int timeout_ms = 0,
                               WriteHandler handler = [](const std::error_code&, std::size_t) {})
```

Queries the current state of a power channel (only the `power` field of `cfg` is used).
**The query result arrives via `OnGetPeriphPower()`** (`ack.enable` is the actual state);
the function itself does not return the queried value.

---

## LED Effects

```cpp
std::error_code SetLedAutoMode(bool auto_mode, int timeout_ms = 0, WriteHandler handler = ...);  // Set auto/manual mode
std::error_code GetLedAutoMode(int timeout_ms = 0, WriteHandler handler = ...);                  // Query auto/manual mode
std::error_code SetLedCommand(const LedCommand& cmd, int timeout_ms = 0, WriteHandler handler = ...); // Set LED effect
```

Key notes:

- In **auto mode**, effects are switched by the robot according to its state;
  in **manual mode**, effects are controlled by `SetLedCommand()`.
- `SetLedCommand` returns `std::errc::invalid_argument` when `cmd.id` or `cmd.effect` is `UNKNOWN`.
- Query/set results arrive via `OnGetLedAutoMode()` / `OnSetLedAutoMode()` / `OnSetLedCommand()`.
- Effect parameters (group, effect, color, period) and complete examples:
  [LED Control Guide](sdk_led_control_en.md).

```cpp
LedCommand cmd{LedId::ALL, LedEffect::BLINK, {255, 128, 0, 255}, 300};
client.GetDogHandler()->SetLedCommand(cmd);
```

---

## Version & Device Info

### Version — SDK Version

```cpp
const std::string& Version() const
```

Returns the SDK's full release version string (e.g. `"1.2.0"`, `"1.2.0-rc.1"`, or `"1.2.0-r1"`). Available at any time.

### ProtocolVersion — Protocol Version

```cpp
const std::string& ProtocolVersion() const
```

Returns the communication protocol version used by the SDK. Available at any time.
The robot validates this version during the handshake; a mismatch fails the connection
with `Errc::ProtocolMismatch`.

### SystemVersion — Robot System Version

```cpp
const std::string& SystemVersion() const
```

Returns the robot-side system version for the current connection. **Valid only
after a successful handshake**. The cache is cleared on connection failure,
session loss, or `Disconnect()`; a new successful handshake is required before
it becomes available again.

### GetDeviceInfo — Get Device Info

```cpp
DeviceInfo GetDeviceInfo() const
```

Returns the device information cached from the last successful handshake
(local read, no network request):

```cpp
struct DeviceInfo {
  DeviceType device_type = DeviceType::UNKNOWN;
  std::string sn;
};
```

The SDK converts the protocol model returned by the handshake to a `DeviceType`
enum that uses M1/L2 product names. Before connecting, after
disconnecting, when an older robot does not report its model, or when the model
is unrecognized, `device_type` is `DeviceType::UNKNOWN`; `sn` is empty. See the
complete enum in the [Data Types Reference](sdk_type_en.md#devicetype).

```cpp
auto ec = client.Connect("192.168.234.1", "8082", true);
if (!ec) {
    const auto info = client.GetDeviceInfo();
    std::cout << "device_type=" << DeviceTypeName(info.device_type)
              << ", sn=" << info.sn << std::endl;
}
```

---

## Lowlevel Control

The lowlevel session enables direct joint-level control: after entering the session, the SDK sends
joint targets (`JointControl`) over a dedicated binary UDP channel at a rate on the order of 1kHz,
and receives compound joint and IMU state frames over UDP port 8084. See the
[SDK Network Architecture](sdk_network_en.md) for port assignments and binary frame formats.

The session-management and joint-control APIs have **identical signatures** on `DogHandler` and
`HumanoidHandler`; `handler` below refers to either one.

Data flow overview:

- Once `EnterLowlevel()` succeeds (ack `status=granted`), the SDK automatically binds local port
  `8084` and starts the receive thread. `OnLowlevelStateData(const LowlevelStateData&)` delivers
  all joint and IMU states from the same compound frame.
  **These callbacks run on the receive thread and must be lightweight**: only copy/validate data
  in them, and hand time-consuming processing to application worker threads.
- When the session is exited, released by the device, or the connection is dropped, the SDK stops
  listening automatically.

### EnterLowlevel — Enter the Lowlevel Session

```cpp
std::error_code EnterLowlevel(const std::string& request_id, int timeout_ms = 0,
                              WriteHandler handler = [](const std::error_code&, std::size_t) {})
```

Enters the lowlevel session (protocol frame 1060). On success the ack reports `status=granted` and
the device assigns a `session_id`, which the SDK caches automatically; later exit/query calls reuse
it — no caller-side management needed.

**Parameters:**

| Parameter | Type | Description |
|:--|:--|:--|
| `request_id` | `std::string` | Request identifier, filled in by the caller; keep the same value throughout the enter/exit cycle |
| `timeout_ms` / `handler` | — | Common parameters, see [Sync vs. Async](#1-synchronous-vs-asynchronous-modes) |

**Returns:** only whether the command was sent; entering is confirmed by the ack — after `granted`,
`IsLowlevelActive()` becomes `true`.

> **Busy retry advice**: the device may still hold a leftover session (lease not released), causing
> the enter ack to report `busy`. Follow the pattern in `example/dog_lowlevel_control.cpp` /
> `example/humanoid_lowlevel_control.cpp`: with a total timeout of 15s, resend `EnterLowlevel` every
> 500ms until granted. For diagnosis see the [Troubleshooting Guide](sdk_troubleshooting_en.md).

### QueryLowlevelState — Query Session State

```cpp
std::error_code QueryLowlevelState(int timeout_ms = 0,
                                   WriteHandler handler = [](const std::error_code&, std::size_t) {})
```

Queries the current lowlevel session state (protocol frame 1062), automatically reusing the
`request_id` and `session_id` cached at enter time. An ack `status=granted` means the session is
running; `status=released` means it has been released (and `IsLowlevelActive()` becomes `false`).

### ExitLowlevel — Exit the Lowlevel Session

```cpp
std::error_code ExitLowlevel(int timeout_ms = 0,
                             WriteHandler handler = [](const std::error_code&, std::size_t) {})
```

Exits the lowlevel session (protocol frame 1063), automatically reusing the cached `request_id` and
`session_id`. On success the ack reports `status=accepted`; the SDK stops listening on 8084 and
clears `IsLowlevelActive()` to `false`. Call it explicitly before quitting so the device releases
the session promptly.

### IsLowlevelActive — Session Active Check

```cpp
bool IsLowlevelActive() const
```

Returns whether the lowlevel session is currently entered. **Driven by acks**: the `granted` enter
ack sets it to `true`; the `accepted` exit ack or a `released` query ack clears it to `false`. This
state is the guard condition for `JointControl`.

### JointControl — Joint Control

```cpp
std::error_code JointControl(const std::vector<JointControlTarget>& targets, int timeout_ms = 0,
                             WriteHandler handler = [](const std::error_code&, std::size_t) {})
```

Sends one frame of joint control targets over port 8083 in binary, **fire-and-forget with no
acknowledgment**; the typical usage is **continuous sending at 1kHz**.

**Guard:** when `IsLowlevelActive() == false` (not entered yet, or the session has been released),
it returns `std::errc::operation_not_permitted` immediately without sending.

**Parameters:**

| Parameter | Type | Description |
|:--|:--|:--|
| `targets` | `std::vector<JointControlTarget>` | All joint targets of this frame |

**Returns:** joint names longer than 32 bytes, or more than 255 joints in total, yield
`std::errc::invalid_argument`; see [Error Code Mechanism](#3-error-code-mechanism) for others.

`JointControlTarget` fields (definition in the [Data Types Reference](sdk_type_en.md)):

| Field | Type | Description |
|:--|:--|:--|
| `joint_name` | `std::string` | Joint name, as reported by the device (`OnLowlevelStateData`) |
| `position` | `float` | Target position (rad) |
| `velocity` | `float` | Target velocity (rad/s) |
| `effort` | `float` | Feedforward torque (N·m) |
| `kp` | `float` | Position stiffness |
| `kd` | `float` | Velocity damping |

### Typical Flow

For complete examples see `example/dog_lowlevel_control.cpp` /
`example/humanoid_lowlevel_control.cpp`. Core skeleton:

```cpp
auto handler = sdk_client.GetHumanoidHandler();
handler->SetDataCallback(data_callback);  // OnLowlevelStateData caches the first frame as the posture baseline
sdk_client.Connect(ip, port, true);

// Enter: on busy, resend every 500ms; total timeout 15s
for (int waited = 0; !handler->IsLowlevelActive() && waited < 15000; waited += 500) {
    handler->EnterLowlevel("my-lowlevel-session", 500);
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
}
// Wait for the first OnLowlevelStateData frame → baseline
while (running) {
    /* sine joint q = baseline + amp*sin(wt); other joints hold the baseline (qd=0) */
    handler->JointControl(targets);       // send continuously at 1kHz
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
}
handler->ExitLowlevel(500);
sdk_client.Disconnect(true);
```

### Joint Name Reference by Robot Model

The `joint_name` used in `JointControl` and `LowlevelJointState.joint_name` follows
the joint naming defined in the device-side robot_hal configuration:

**Humanoid (24 joints)**

| Group | Joint Names | Count |
|---|---|---|
| Left arm | `arm_left_joint_1` ~ `arm_left_joint_5` | 5 |
| Right arm | `arm_right_joint_1` ~ `arm_right_joint_5` | 5 |
| Left leg | `leg_left_joint_1` ~ `leg_left_joint_6` | 6 |
| Right leg | `leg_right_joint_1` ~ `leg_right_joint_6` | 6 |
| Waist | `waist_joint_1` ~ `waist_joint_2` | 2 |

`arm_*_joint_5` are the wrist joints (the sine excitation points used in HIL testing).

**L2 Series (16 joints)**

| Axis | Joint Name (4 per leg) | Description |
|---|---|---|
| 1 | `<leg>1_hip_roll` | Hip roll |
| 2 | `<leg>2_hip_pitch` | Hip pitch |
| 3 | `<leg>3_knee_pitch` | Knee pitch |
| 4 | `<leg>4_foot` | Distal wheel-foot |

`<leg>` is one of `fl` / `fr` / `bl` / `br` (front-left / front-right / back-left /
back-right), e.g. `fl1_hip_roll`, `br4_foot`. The M1 series uses the same naming scheme.

Position limits are mirrored left/right (e.g. L2 `fl1_hip_roll` is [-0.96, 0] rad while
`fr1_hip_roll` is [0, 0.96] rad); see the device-side `robot_hal.yaml` for the complete
limits. Sine demos already implemented in the examples: humanoid dual wrists
(`arm_left_joint_5` / `arm_right_joint_5`, 0.2 Hz ±0.5 rad) and L2/M1 four wheel-feet
(`*4_foot`, 0.5 Hz ±1.0 rad).

---

## Complete Example

```cpp
#include <iostream>
#include "robot_sdk/sdk_client.hpp"
#include "robot_sdk/dog_handler.hpp"
using namespace robot_sdk;

int main() {
    SDKClient client([](const std::error_code& ec) {
        if (ec) std::cerr << "SDK Error: " << ec.message() << std::endl;
    });

    auto ec = client.Connect("192.168.234.1", "8082", true);  // Synchronous connect
    if (ec) {
        std::cerr << "Connect failed: " << ec.message() << std::endl;
        return -1;
    }

    auto dog = client.GetDogHandler();  // Dog command handler
    dog->StandUp(2000);                 // Sync: wait for the send to complete
    dog->Move(0.0f, 0.5f, 0.0f);        // Async: half-speed forward
    client.Disconnect(true);
    return 0;
}
```

More examples in the `example/` directory: `control.cpp` (motion), `take_control.cpp` (ownership),
`led.cpp` (LED effects), `recharge.cpp` (recharge task), `dog_lowlevel_control.cpp` /
`humanoid_lowlevel_control.cpp` (lowlevel joint control), etc.

## Related Documents

- [Callback Reference](sdk_callback_en.md) — Data reports and command ACKs
- [SDK Network Architecture](sdk_network_en.md) — Port allocation and lowlevel binary frame formats
- [Data Types Reference](sdk_type_en.md) — Parameter and state struct definitions
- [Connection Guide](sdk_connection_en.md) — Connection parameters, timeouts, auto-reconnect
- [Error Code Guide](sdk_error_en.md) — Error code definitions and checks
- [Control Ownership](sdk_control_ownership_en.md) — SDK vs APP ownership rules
- [API Capability Matrix](sdk_api_capability_en.md) — Per-model API support
- [Recharge & Undock Task Guide](sdk_recharge_task_en.md) — Detailed task API usage
- [Charging Dock Pairing API Guide](sdk_dock_pairing_en.md) — Scan, connect, query, and disconnect workflow
- [Recharge, Undock, and Dock Calibration Conditions and Troubleshooting](sdk_recharge_undock_calibration_conditions_en.md) - Prerequisites and troubleshooting guidance for recharge, undock, and dock calibration
