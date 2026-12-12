# Robot SDK — 连接配置文档

## 概述

本文档描述 Robot SDK 中的连接状态枚举和连接配置参数。

---

## 命名空间

```cpp
namespace robot_sdk
```

---

## 连接状态枚举

### ConnectionState

```cpp
enum class ConnectionState : uint8_t
```

**说明：**  
描述 SDK 客户端与机器人之间的连接状态。

**枚举值：**

| 枚举值 | 整数值 | 说明 |
|:--|:--|:--|
| `DISCONNECTING` | 0 | 正在断开连接 |
| `DISCONNECTED` | 1 | 已断开连接 |
| `CONNECTING` | 2 | 正在连接 |
| `HANDSHAKING` | 3 | 正在握手 |
| `CONNECTED` | 4 | 已连接 |
| `RECONNECTING` | 5 | 正在重连 |

`HANDSHAKING` 同时用于初次握手和逻辑 session 恢复握手。session 恢复时
socket 仍保持打开，但普通业务命令不可发送；`IsConnected()` 返回 `false`。
应用可通过 `ConnectionStateEvent.reason` 区分初次连接和
`SESSION_RECOVERY_*` 事件。

**使用示例：**

```cpp
#include "robot_sdk/sdk_client.hpp"
using namespace robot_sdk;

SDKClient client;
client.Connect("192.168.234.1", "8082", true);

auto state = client.GetConnectionState();
switch (state) {
    case ConnectionState::CONNECTED:
        std::cout << "已连接到机器人" << std::endl;
        break;
    case ConnectionState::CONNECTING:
        std::cout << "正在连接..." << std::endl;
        break;
    case ConnectionState::DISCONNECTED:
        std::cout << "连接已断开" << std::endl;
        break;
    default:
        break;
}
```

---

## 连接配置结构

### ConnectionConfig

```cpp
struct ConnectionConfig
```

**说明：**  
配置 SDK 客户端的连接参数和重连行为。

所有时间字段均不得小于下文规定的最小值。SDK 不会自动修正非法配置；
调用 `Connect()` 时会返回 `std::errc::invalid_argument`，连接状态保持为
`DISCONNECTED`。

**成员变量：**

| 成员名 | 类型 | 默认值 | 说明 |
|:--|:--|:--|:--|
| `connect_timeout_ms` | `int` | `5000` | 连接超时时间（毫秒），最小值 500ms |
| `auto_reconnect` | `bool` | `false` | 是否允许自动重建 transport/socket |
| `reconnect_interval_ms` | `int` | `1000` | 重连间隔时间（毫秒），最小值 500ms |
| `session_recovery` | `SessionRecoveryConfig` | 见下文 | 逻辑 session 恢复策略 |

---

### 成员详细说明

#### connect_timeout_ms

**类型：** `int`  
**默认值：** `5000`  
**说明：**  
连接操作的超时时间，单位为毫秒。如果在此时间内未能成功建立连接，连接操作将失败。

**限制：**
- 最小值：500ms
- 建议值：3000-10000ms，取决于网络环境

---

#### auto_reconnect

**类型：** `bool`  
**默认值：** `false`  
**说明：**  
是否允许 SDK 在 transport/socket 明确失败后自动重建连接。

该配置不控制逻辑 session 恢复。Session 恢复由
`session_recovery.enabled` 控制。

**行为：**
- `false`: 禁用自动重连，连接断开后需手动调用 `Connect()`
- `true`: 启用自动重连，连接断开后 SDK 自动尝试重连

**注意：**
- 自动重连仅在意外断开时触发，主动调用 `Disconnect()` 不会触发重连
- 重连期间连接状态为 `ConnectionState::RECONNECTING`
- 新 socket 建立并收到 `1000` ACK 后，SDK 仍保持 `RECONNECTING`；只有收到新的
  有效 RobotState 后才回到 `CONNECTED` 并发送 `TRANSPORT_RECOVERY_SUCCEEDED`
- 如果 ACK 成功后超过 `state_timeout_ms` 仍没有新 RobotState，SDK 会认为 transport
  尚未真正可用，并重新执行 transport reconnect

---

### SessionRecoveryConfig

```cpp
struct SessionRecoveryConfig {
  bool enabled = true;
  int state_timeout_ms = 2800;
  int max_attempts = 4;
  int retry_interval_ms = 500;
  int max_duration_ms = 5000;
};
```

| 成员 | 默认值 | 说明 |
|:--|--:|:--|
| `enabled` | `true` | 是否在 session 失效时于当前 socket 上重新握手 |
| `state_timeout_ms` | `2800` | 已握手后 RobotState 的最大允许间隔；也是 transport ACK 后等待新 RobotState 的上限。最小值 `500ms` |
| `max_attempts` | `4` | 单次恢复最多发送多少次 `1000`，最小值 `1` |
| `retry_interval_ms` | `500` | 重发 `1000` 的间隔，最小值 `1ms` |
| `max_duration_ms` | `5000` | 不确定恢复场景的总时长上限，最小值 `1ms`；明确拒绝以次数为准 |

Session 恢复开始和每次重试都会通过 `SetConnectionStateHandler` 通知。
恢复期间状态为 `HANDSHAKING`。恢复成功后还必须收到有效 RobotState
才恢复为 `CONNECTED`。

检测到 session 失效或 transport 失效时，SDK 会立即停止本地 lowlevel 会话。
恢复成功后不会自动恢复控制权、进入 lowlevel、重放运动命令或恢复业务任务。

即使 `session_recovery.enabled` 为 `false`，其中的数值字段仍必须是合法值。
任一字段低于最小值时，`Connect()` 返回 `std::errc::invalid_argument`。

---

### ConnectionStateEvent

```cpp
struct ConnectionStateEvent {
  ConnectionState old_state;
  ConnectionState new_state;
  ConnectionTransitionReason reason;
  uint32_t recovery_attempt;
  uint32_t recovery_max_attempts;
  std::string detail;
  std::error_code error;
};
```

该事件由 `SDKClient::SetConnectionStateHandler()` 注册的回调接收。
回调运行在 SDK 已有控制线程上，必须轻量，禁止阻塞、复杂计算和同步 SDK 调用。

---

#### reconnect_interval_ms

**类型：** `int`  
**默认值：** `1000`  
**说明：**  
自动重连的间隔时间，单位为毫秒。仅在 `auto_reconnect` 为 `true` 时有效。

**限制：**
- 最小值：500ms
- 建议值：1000-5000ms

小于 `500ms` 时 `Connect()` 返回 `std::errc::invalid_argument`，SDK 不会
自动调整该值。

---

## 传输协议类型

### TransportProtocol

```cpp
enum class TransportProtocol
```

**说明：**  
SDK 支持的传输协议类型。

**枚举值：**

| 枚举值 | 说明 |
|:--|:--|
| `WebSocket` | WebSocket 协议 |
| `Udp` | UDP 协议 |

**使用场景：**
- **WebSocket**: 适用于大多数场景，提供可靠的双向通信
- **UDP**: 适用于低延迟场景，但不保证数据可靠性

---

## 使用示例

### 示例 1：基本连接配置

```cpp
#include "robot_sdk/sdk_client.hpp"
using namespace robot_sdk;

int main() {
    // 使用默认配置
    SDKClient client;
    
    auto ec = client.Connect("192.168.234.1", "8082", true);
    if (!ec) {
        std::cout << "连接成功" << std::endl;
    }
    
    return 0;
}
```

### 示例 2：自定义连接超时

```cpp
#include "robot_sdk/sdk_client.hpp"
using namespace robot_sdk;

int main() {
    // 配置10秒连接超时
    ConnectionConfig config;
    config.connect_timeout_ms = 10000;
    
    SDKClient client([](const std::error_code& ec) {}, config);
    
    auto ec = client.Connect("192.168.234.1", "8082", true);
    if (!ec) {
        std::cout << "连接成功" << std::endl;
    }
    
    return 0;
}
```

### 示例 3：启用自动重连

```cpp
#include "robot_sdk/sdk_client.hpp"
#include <iostream>

using namespace robot_sdk;

int main() {
    // 配置自动重连
    ConnectionConfig config;
    config.auto_reconnect = true;           // 启用自动重连
    config.reconnect_interval_ms = 2000;    // 每2秒尝试重连一次
    config.connect_timeout_ms = 5000;       // 5秒连接超时
    
    // 设置错误回调，监控连接状态
    SDKClient client([](const std::error_code& ec) {
        if (ec) {
            std::cerr << "SDK 错误: " << ec.message() << std::endl;
        }
    }, config);
    
    // 连接机器人
    auto ec = client.Connect("192.168.234.1", "8082", true);
    if (ec) {
        std::cerr << "初始连接失败: " << ec.message() << std::endl;
        return -1;
    }
    
    std::cout << "已连接，自动重连已启用" << std::endl;
    
    // 程序继续运行，即使连接断开也会自动重连
    // ...
    
    return 0;
}
```

### 示例 4：使用 UDP 协议

```cpp
#include "robot_sdk/sdk_client.hpp"
using namespace robot_sdk;

int main() {
    ConnectionConfig config;
    config.connect_timeout_ms = 3000;
    
    // 使用 UDP 协议
    SDKClient client(
        [](const std::error_code& ec) {},
        config,
        TransportProtocol::Udp
    );
    
    auto ec = client.Connect("192.168.234.1", "8082", true);
    if (!ec) {
        std::cout << "通过 UDP 连接成功" << std::endl;
    }
    
    return 0;
}
```

### 示例 5：监控连接状态变化

```cpp
#include "robot_sdk/sdk_client.hpp"
#include <iostream>
#include <thread>
#include <chrono>

using namespace robot_sdk;

int main() {
    ConnectionConfig config;
    config.auto_reconnect = true;
    config.reconnect_interval_ms = 1000;
    
    SDKClient client([](const std::error_code& ec) {}, config);
    
    // 异步连接
    client.Connect("192.168.234.1", "8082", false, 
                   [](const std::error_code& ec) {
        if (!ec) {
            std::cout << "连接成功" << std::endl;
        }
    });
    
    // 定期检查连接状态
    for (int i = 0; i < 60; ++i) {
        auto state = client.GetConnectionState();
        
        std::cout << "当前状态: ";
        switch (state) {
            case ConnectionState::DISCONNECTED:
                std::cout << "已断开" << std::endl;
                break;
            case ConnectionState::CONNECTING:
                std::cout << "正在连接" << std::endl;
                break;
            case ConnectionState::CONNECTED:
                std::cout << "已连接" << std::endl;
                break;
            case ConnectionState::RECONNECTING:
                std::cout << "正在重连" << std::endl;
                break;
            default:
                std::cout << "其他状态" << std::endl;
        }
        
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
    
    return 0;
}
```

---

## 最佳实践

### 连接超时设置

- **局域网环境**: 3000-5000ms
- **无线网络**: 5000-10000ms
- **网络不稳定**: 10000-15000ms

### 自动重连配置

**推荐配置：**
```cpp
ConnectionConfig config;
config.auto_reconnect = true;
config.reconnect_interval_ms = 2000;  // 2秒重连间隔
config.connect_timeout_ms = 5000;     // 5秒连接超时
```

**注意事项：**
1. 重连间隔不宜过短（建议 ≥ 1000ms），避免频繁重连消耗资源
2. 连接超时应大于网络往返时间的 2-3 倍
3. 在生产环境建议启用自动重连以提高系统稳定性
4. 通过错误回调函数监控连接异常情况

---

## 相关文档

- [SDKClient API 文档](sdk_client_api_zh.md) - 客户端接口详细说明
- [充电与离桩任务使用说明](sdk_recharge_task_zh.md) - `StartRechargeTask`、`StopRechargeTask`、`StartUnDockTask`、`StopUnDockTask` 的使用说明
- [回充、退桩与基站标定使用条件和故障说明](sdk_recharge_undock_calibration_conditions_zh.md) - 回充、退桩和基站标定的使用条件及故障处理
- [状态定义文档](sdk_state_zh.md) - 连接状态和运动状态详解
- [类型定义文档](sdk_type_zh.md) - 数据类型和结构体定义
