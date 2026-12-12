# Robot SDK — Connection Configuration Documentation

## Overview

This document describes the connection state enumeration and connection configuration parameters in Robot SDK.

---

## Namespace

```cpp
namespace robot_sdk
```

---

## Connection State Enumeration

### ConnectionState

```cpp
enum class ConnectionState : uint8_t
```

**Description:**  
Describes the connection state between the SDK client and the robot.

**Enumeration Values:**

| Enum Value | Integer Value | Description |
|:--|:--|:--|
| `DISCONNECTING` | 0 | Disconnecting |
| `DISCONNECTED` | 1 | Disconnected |
| `CONNECTING` | 2 | Connecting |
| `HANDSHAKING` | 3 | Handshaking |
| `CONNECTED` | 4 | Connected |
| `RECONNECTING` | 5 | Reconnecting |

`HANDSHAKING` is used for both the initial handshake and logical session
recovery. During session recovery the socket remains open, ordinary business
writes are rejected, and `IsConnected()` returns `false`. The
`ConnectionStateEvent.reason` field distinguishes the initial connection from
`SESSION_RECOVERY_*` events.

**Usage Example:**

```cpp
#include "robot_sdk/sdk_client.hpp"
using namespace robot_sdk;

SDKClient client;
client.Connect("192.168.234.1", "8082", true);

auto state = client.GetConnectionState();
switch (state) {
    case ConnectionState::CONNECTED:
        std::cout << "Connected to robot" << std::endl;
        break;
    case ConnectionState::CONNECTING:
        std::cout << "Connecting..." << std::endl;
        break;
    case ConnectionState::DISCONNECTED:
        std::cout << "Connection disconnected" << std::endl;
        break;
    default:
        break;
}
```

---

## Connection Configuration Structure

### ConnectionConfig

```cpp
struct ConnectionConfig
```

**Description:**  
Configures SDK client connection parameters and reconnection behavior.

All duration fields must meet the minimum values specified below. The SDK does
not automatically correct invalid configuration. `Connect()` returns
`std::errc::invalid_argument` and the connection state remains `DISCONNECTED`.

**Member Variables:**

| Member Name | Type | Default Value | Description |
|:--|:--|:--|:--|
| `connect_timeout_ms` | `int` | `5000` | Connection timeout in milliseconds, minimum value 500ms |
| `auto_reconnect` | `bool` | `false` | Whether to rebuild the transport after a transport failure |
| `reconnect_interval_ms` | `int` | `1000` | Reconnection interval in milliseconds, minimum value 500ms |
| `session_recovery` | `SessionRecoveryConfig` | See below | Logical session recovery policy |

---

### Member Detailed Description

#### connect_timeout_ms

**Type:** `int`  
**Default Value:** `5000`  
**Description:**  
The timeout duration for connection operations, measured in milliseconds. If a successful connection cannot be established within this time, the connection operation will fail.

**Limitations:**
- Minimum value: 500ms
- Recommended value: 3000-10000ms, depending on network environment

---

#### auto_reconnect

**Type:** `bool`  
**Default Value:** `false`  
**Description:**  
Whether the SDK may rebuild the transport/socket after an explicit transport
failure. This option does not control logical session recovery.

**Behavior:**
- `false`: Auto-reconnection disabled; connection must be reestablished by manually calling `Connect()`
- `true`: Auto-reconnection enabled; SDK automatically attempts to reconnect on unexpected disconnection

**Note:**
- Auto-reconnection is only triggered on unexpected disconnection, not on intentional `Disconnect()` calls
- During reconnection attempts, the connection state is `ConnectionState::RECONNECTING`
- After a new socket is established and the `1000` ACK succeeds, the SDK remains
  `RECONNECTING`. It returns to `CONNECTED` and emits
  `TRANSPORT_RECOVERY_SUCCEEDED` only after a new valid RobotState arrives.
- If no new RobotState arrives within `state_timeout_ms` after the ACK, the SDK
  treats the transport as not yet usable and starts another transport reconnect.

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

| Member | Default | Description |
|:--|--:|:--|
| `enabled` | `true` | Re-handshake an invalid logical session on the current socket |
| `state_timeout_ms` | `2800` | Maximum accepted age of a valid `1004` RobotState, and the wait limit for a fresh RobotState after a transport ACK; minimum `500ms` |
| `max_attempts` | `4` | Maximum `1000` re-handshake attempts in one recovery episode; minimum `1` |
| `retry_interval_ms` | `500` | Interval between re-handshake attempts; minimum `1ms` |
| `max_duration_ms` | `5000` | Overall budget for indeterminate or ACK-timeout recovery; minimum `1ms` |

Session recovery is independent from `auto_reconnect`. Recovery succeeds only
after both a successful `1000` ACK and a subsequent valid `1004` RobotState.

When session or transport invalidation is detected, the SDK immediately stops
the local lowlevel session. Successful recovery does not automatically restore
control ownership, re-enter lowlevel, replay motion commands, or resume business
tasks.

The numeric session recovery fields must remain valid even when
`session_recovery.enabled` is `false`. If any field is below its minimum,
`Connect()` returns `std::errc::invalid_argument`.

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

Register this event through `SDKClient::SetConnectionStateHandler()`. The
callback runs on an existing SDK control thread and must return quickly.

---

#### reconnect_interval_ms

**Type:** `int`  
**Default Value:** `1000`  
**Description:**  
The interval time for auto-reconnection attempts, measured in milliseconds. Only effective when `auto_reconnect` is `true`.

**Limitations:**
- Minimum value: 500ms
- Recommended value: 1000-5000ms

If the value is below `500ms`, `Connect()` returns
`std::errc::invalid_argument`; the SDK does not adjust it automatically.

---

## Transport Protocol Type

### TransportProtocol

```cpp
enum class TransportProtocol
```

**Description:**  
Transport protocol types supported by the SDK.

**Enumeration Values:**

| Enum Value | Description |
|:--|:--|
| `WebSocket` | WebSocket protocol |
| `Udp` | UDP protocol |

**Use Cases:**
- **WebSocket**: Suitable for most scenarios, providing reliable bidirectional communication
- **UDP**: Suitable for low-latency scenarios, but does not guarantee data reliability

---

## Usage Examples

### Example 1: Basic Connection Configuration

```cpp
#include "robot_sdk/sdk_client.hpp"
using namespace robot_sdk;

int main() {
    // Using default configuration
    SDKClient client;
    
    auto ec = client.Connect("192.168.234.1", "8082", true);
    if (!ec) {
        std::cout << "Connection successful" << std::endl;
    }
    
    return 0;
}
```

### Example 2: Custom Connection Timeout

```cpp
#include "robot_sdk/sdk_client.hpp"
using namespace robot_sdk;

int main() {
    // Configure 10-second connection timeout
    ConnectionConfig config;
    config.connect_timeout_ms = 10000;
    
    SDKClient client([](const std::error_code& ec) {}, config);
    
    auto ec = client.Connect("192.168.234.1", "8082", true);
    if (!ec) {
        std::cout << "Connection successful" << std::endl;
    }
    
    return 0;
}
```

### Example 3: Enable Auto-Reconnection

```cpp
#include "robot_sdk/sdk_client.hpp"
#include <iostream>

using namespace robot_sdk;

int main() {
    // Configure auto-reconnection
    ConnectionConfig config;
    config.auto_reconnect = true;           // Enable auto-reconnection
    config.reconnect_interval_ms = 2000;    // Attempt to reconnect every 2 seconds
    config.connect_timeout_ms = 5000;       // 5-second connection timeout
    
    // Set error callback to monitor connection status
    SDKClient client([](const std::error_code& ec) {
        if (ec) {
            std::cerr << "SDK Error: " << ec.message() << std::endl;
        }
    }, config);
    
    // Connect to robot
    auto ec = client.Connect("192.168.234.1", "8082", true);
    if (ec) {
        std::cerr << "Initial connection failed: " << ec.message() << std::endl;
        return -1;
    }
    
    std::cout << "Connected with auto-reconnection enabled" << std::endl;
    
    // Program continues running, connection will auto-reconnect on disconnection
    // ...
    
    return 0;
}
```

### Example 4: Use UDP Protocol

```cpp
#include "robot_sdk/sdk_client.hpp"
using namespace robot_sdk;

int main() {
    ConnectionConfig config;
    config.connect_timeout_ms = 3000;
    
    // Use UDP protocol
    SDKClient client(
        [](const std::error_code& ec) {},
        config,
        TransportProtocol::Udp
    );
    
    auto ec = client.Connect("192.168.234.1", "8082", true);
    if (!ec) {
        std::cout << "Connected via UDP successfully" << std::endl;
    }
    
    return 0;
}
```

### Example 5: Monitor Connection State Changes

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
    
    // Asynchronous connection
    client.Connect("192.168.234.1", "8082", false, 
                   [](const std::error_code& ec) {
        if (!ec) {
            std::cout << "Connection successful" << std::endl;
        }
    });
    
    // Check connection status periodically
    for (int i = 0; i < 60; ++i) {
        auto state = client.GetConnectionState();
        
        std::cout << "Current state: ";
        switch (state) {
            case ConnectionState::DISCONNECTED:
                std::cout << "Disconnected" << std::endl;
                break;
            case ConnectionState::CONNECTING:
                std::cout << "Connecting" << std::endl;
                break;
            case ConnectionState::CONNECTED:
                std::cout << "Connected" << std::endl;
                break;
            case ConnectionState::RECONNECTING:
                std::cout << "Reconnecting" << std::endl;
                break;
            default:
                std::cout << "Other state" << std::endl;
        }
        
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
    
    return 0;
}
```

---

## Best Practices

### Connection Timeout Configuration

- **LAN environment**: 3000-5000ms
- **Wireless network**: 5000-10000ms
- **Unstable network**: 10000-15000ms

### Auto-Reconnection Configuration

**Recommended Configuration:**
```cpp
ConnectionConfig config;
config.auto_reconnect = true;
config.reconnect_interval_ms = 2000;  // 2-second reconnection interval
config.connect_timeout_ms = 5000;     // 5-second connection timeout
```

**Notes:**
1. Reconnection interval should not be too short (recommended ≥ 1000ms) to avoid excessive resource consumption
2. Connection timeout should be 2-3 times the network round-trip time
3. It is recommended to enable auto-reconnection in production environments to improve system stability
4. Monitor connection exceptions through error callback functions

---

## Related Documentation

- [SDKClient API Documentation](sdk_client_api_en.md) - Detailed client interface documentation
- [Recharge and Undock Task Usage Guide](sdk_recharge_task_en.md) - Usage guide for `StartRechargeTask`, `StopRechargeTask`, `StartUnDockTask`, and `StopUnDockTask`
- [Recharge, Undock, and Dock Calibration Conditions and Troubleshooting](sdk_recharge_undock_calibration_conditions_en.md) - Prerequisites and troubleshooting guidance for recharge, undock, and dock calibration
- [State Definition Documentation](sdk_state_en.md) - Connection state and motion state details
- [Type Definition Documentation](sdk_type_en.md) - Data types and structure definitions
