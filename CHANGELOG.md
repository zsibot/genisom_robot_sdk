# Changelog

This document records the feature updates, improvements, and bug fixes for each version of the Robot SDK.

---
## [v1.1.0] - 2026-11-20

### ✨ New Features
- Added configurable logical session recovery through
  `ConnectionConfig::session_recovery`.
- Added `SDKClient::SetConnectionStateHandler()` and
  `ConnectionStateEvent` for reporting connection, session recovery, and
  transport recovery progress.
- Added `Errc::SessionLost` (`10005`) and `Errc::TransportLost` (`10006`).

### 🐛 Bug Fixes
- Separated logical session invalidation from transport failure. A missing or
  rejected gateway session is repaired by sending a new `1000` handshake on the
  existing UDP transport; `auto_reconnect` is now consulted only after a
  transport failure.
- A successful session recovery now requires both a successful `1000` ACK and
  a subsequent valid `1004` RobotState.
- RobotState watchdog recovery now accepts the first `1000` ACK received by a
  read armed before the logical session generation changed, while still
  rejecting other stale session frames.
- Transport recovery keeps the public state at `RECONNECTING` after a successful
  `1000` ACK and completes only after a new valid RobotState.
- Added RobotState freshness monitoring, stale-generation rejection, bounded
  recovery attempts, and one final `SessionLost` or `TransportLost`
  notification per failure episode.
- When `auto_reconnect=false`, business write failures now mark the transport
  disconnected and report `TransportLost` instead of leaving the SDK
  permanently reporting `CONNECTED`.
- Invalid `ConnectionConfig` values are rejected by `Connect()` with
  `std::errc::invalid_argument`; the SDK no longer silently clamps them.
- Serialized all heartbeat, handshake, watchdog, recovery, and reconnect timer
  operations so user-thread disconnect and recovery-thread rearming cannot
  access the same Asio timer concurrently.
- Serialized business-write admission with the transition into session
  recovery, and rejected transport callbacks or pending writes from older
  transport generations.
- WebSocket disconnects and transport rebuilds now cancel every pending accepted
  write with `std::errc::operation_canceled`.
- Session or transport invalidation now stops local lowlevel sessions before
  recovery or terminal disconnection.
- Fixed SDK destruction when I/O callbacks still retain the implementation:
  control threads are joined and completion queues are drained before the
  object and transports are released.

### ⚠️ Compatibility
- `ConnectionConfig` now contains `SessionRecoveryConfig`, so its public layout
  and the library ABI have changed. Applications must rebuild and relink against
  this release; do not load this library into binaries built with the previous
  SDK headers.
- Session recovery is enabled by default. Applications that want the previous
  no-rehandshake behavior can set
  `ConnectionConfig::session_recovery.enabled = false`.

---
## [v0.2.3] - 2026

### 📝 Notes
- Added the `Walk()` posture interface (`action/walk`) and its `OnWalk()` ACK callback.
- Remove `DSB()`.
- Add fault code description information.
- Added charging dock scan, connect/disconnect, status query, and asynchronous
  terminal-result APIs for protocol types `1008/1018/1022/1023/1024`.

### 🐛 Bug Fixes
- Fixed failed initial connections leaving `SDKClient` permanently in
  `CONNECTING` or `HANDSHAKING`. The same client instance can now retry after
  transport, handshake, protocol, or control-denial failures.
- Fixed UDP handshakes stopping reception after a transient socket error or a
  non-handshake datagram arrives before the handshake acknowledgement.

---
## [v0.2.2] - 2026

### 📝 Notes
- Support L2 device.
- Added `GetDeviceInfo()` to expose the device type and serial number returned
  by the handshake. `DeviceInfo::device_type` now uses the `DeviceType` enum;
  its public values use M1/L2 product names without protocol-specific prefixes.
- Added internal device-type capability adaptation. `SkWalk()` now rejects all
  L2 variants with `Errc::UnsupportedDeviceOperation`.
- `ReverseHeadTail()` now rejects the `DeviceType::M1_AIR` and
  `DeviceType::M1F_AIR` variants
  with `Errc::UnsupportedDeviceOperation`.
- `Gait()` now rejects the L2F point-foot variants (`DeviceType::L2F` and
  `DeviceType::L2F_ULTRA`) with
  `Errc::UnsupportedDeviceOperation`.

---
## [v0.2.1] - 2026

### 📝 Notes
- Added the **ObstacleAvoidance** interface.
- Add interfaces related to LED control.
- Added the **Sand** interface.
- Added status reporting for **charging pile connection** and **obstacle avoidance** to the unit's operational states.
- Added protocol documentation(v1.3.0).

---
## [v0.2.0] - 2026

### 📝 Notes
- Added the **Same-Knee Posture** interface.
- Added **Start Docking Charge** and **Stop Docking Charge** interfaces.
- Removed the **Mode** concept and its related interfaces.
- Added the **Position Control** interface.
- Added **Start Undocking** and **Stop Undocking** interfaces.
- Added **Set Peripheral Power** and **Get Peripheral Power Status** interfaces.
- Added **Take Photo** interfaces.

---
## [v0.1.1] - 2026

### 📝 Notes
- Improve Documentation.
- The default transport layer protocol has been changed from WebSocket to UDP.
- Add original communication protocol document.
### ✨ New Features
- Add over the mouse barrier posture.(DSB)


---
## [v0.1.0] - 2026

### ✨ New Features
- Add timestamp data to MC data.
- Add joint state reporting.

### 🐛 Bug Fixes
- Fixed the issue of empty speed data.

---
## [v0.0.9] - 2026

### ✨ New Features
- Replaced the previous motor temperature structure with a joint-indexed temperature mapping. The SDK now represents temperatures as a mapping from joint identifier to temperature in degrees Celsius, enabling flexible reporting for robots with variable joint sets.
- Add a configurable frequency speed data reporting interface.

### ⚠️ Migration Note
- This change is backward-incompatible for code that accessed fixed motor temperature fields. Applications should be updated to read from the new mapping (iterate the mapping or query by joint key).
- Example migration:
	- Old: `data.motor_temp.fl1`
	- New: `data.joint_temps["fl1"]`
- The adaptation is straightforward and typically requires only a small update in application code. No change to the communication protocol is required.

---
## [v0.0.8] - 2026

### ✨ New Features
- English documentation support added

---

## [v0.0.7] - 2026

### ✨ New Features
- Added dynamic camera bitrate adjustment interface

---

## [v0.0.6] - 2026

### ✨ New Features
- Added control ownership switching interface and related examples

### 🐛 Bug Fixes
- Fixed IMU accelerometer/gyroscope inversion issue

---

## [v0.0.5] - 2026

### ✨ New Features
- Added gait posture interface (Gait(...))
- Added slim (body compress) posture interface (Slim(...))
- Added auto-reconnection configuration interface after disconnection
- Added interface to get current connection state
- Added auto-reconnection/manual reconnection examples
- Added callback parameter to get send results in asynchronous interfaces

### 🔧 Improvements
- Optimized SDKClient destructor handling
- Optimized connection/disconnection mechanism

---

## [v0.0.4] - 2025

### ✨ New Features
- Added interface to get system version number
- Added UDP communication protocol support

### 🔧 Improvements
- Improved error message display on connection failure
- Internal adaptation to new communication protocol version

---

## [v0.0.3] - 2025

### ✨ New Features
- Added stair-climbing mode interface
- Added high platform climbing interface in motion mode
- Added mode state query interface

---

## [v0.0.2] - 2025

### ✨ New Features
- Provided basic robot control interfaces
- Supported robot state data callbacks
- Supported fault information callbacks

---

## [v0.0.1] - 2025

### 📝 Notes
- Initial pre-release version
