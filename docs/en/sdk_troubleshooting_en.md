# Robot SDK Troubleshooting Guide

This guide provides a layered path from “can the program start?” to “did the business task complete?” Diagnose in order; do not guess at business methods or task errors while an upstream layer is still failing.

## Quick Triage

| Stage | Typical symptom | Primary evidence |
| --- | --- | --- |
| Build/load | Compile failure, process will not start, `.so` missing | CMake output, `uname -m`, `file`, `ldd` |
| Network | No route, target unreachable, repeated disconnects | `ip addr`, `ip route`, physical-link state |
| Connect/handshake | `Connect()` times out or never reaches `CONNECTED` | Return error, error callback, `ConnectionState` |
| Ownership/capability | Connected but ordinary controls have no effect | `control_source`, ownership callbacks, `DeviceType` |
| Command execution | Send succeeds but posture/device state does not change | Control ACK, `RobotState`, faults |
| Long-running task | Recharge/undock does not complete | `TaskStateInfo`, task `error_code`, site conditions |
| Callback/concurrency | Stalls, timeouts, or data backlog | Callback duration, threads, location of sync calls |
| Lowlevel | Enter fails, no data on 8084, `JointControl` rejected | `IsLowlevelActive()`, device-side gateway logs, port occupation |

## 1. Check Host Architecture and Shared Library

From the SDK package root, run:

```bash
uname -m
find lib -maxdepth 2 -name 'librobot_sdk.so*' -print
file "lib/$(uname -m)/librobot_sdk.so"
```

The `uname -m` output must match the library directory, such as `x86_64` or `aarch64`. If an example reports `librobot_sdk.so: cannot open shared object file`, continue with:

```bash
ldd example/build/data
```

- `librobot_sdk.so` should resolve to `lib/<arch>/` in this package.
- Install the corresponding runtime dependency if another entry says `not found`.
- Prefer the package's `example/CMakeLists.txt`, which configures the runtime search path.

If the CMake cache came from another SDK path or architecture, remove **this example's** `example/build/` directory and configure it again. Do not reuse a build directory copied from another machine.

## 2. Check Address, Route, and Transport

The default `SDKClient` uses UDP. The standard port mapping is:

| Transport | Port |
| --- | ---: |
| UDP (default) | `8082` |
| WebSocket | `8081` |

An M1 Wi-Fi AP commonly uses `192.168.234.1:8082`. Use the site-specific network configuration for wired connections and L2-series robots.

```bash
ip addr
ip route get <robot_ip>
```

Confirm that:

1. The host uses the expected interface or robot Wi-Fi, not an unintended default route.
2. The target is the motion-control computer, not the navigation computer.
3. The port matches the `TransportProtocol` selected when constructing `SDKClient`.
4. A VPN, container network, or host firewall is not rewriting or blocking the path.

Treat `ping` as supporting evidence only. A device may disable ICMP, so a failed ping alone does not prove that the SDK service is unavailable.

## 3. Separate Connect Start, Handshake Completion, and Disconnect

A minimal synchronous check:

```cpp
robot_sdk::SDKClient client([](const std::error_code& ec) {
  std::cerr << "SDK error: " << ec.value() << ", " << ec.message() << '\n';
});

const auto ec = client.Connect(robot_ip, port, true);
if (ec) {
  std::cerr << "Connect failed: " << ec.value() << ", " << ec.message() << '\n';
  return;
}

std::cout << "state=" << static_cast<int>(client.GetConnectionState()) << '\n';
```

Keep all three types of evidence:

- the immediate `Connect()` return value;
- full `value()` and `message()` values from the constructor error callback or async connect callback; and
- transitions reported by `GetConnectionState()`.

The connection and handshake are complete only at `ConnectionState::CONNECTED`. Log these values immediately afterward:

```cpp
const auto info = client.GetDeviceInfo();
std::cout << "sdk=" << client.Version()
          << ", protocol=" << client.ProtocolVersion()
          << ", system=" << client.SystemVersion()
          << ", device=" << robot_sdk::DeviceTypeName(info.device_type)
          << ", sn=" << info.sn << '\n';
```

They quickly expose SDK/system compatibility mistakes and device-capability differences.

## 4. Connected but Unable to Control

Check in this order:

1. **Ownership:** a successful connection does not imply control ownership. Inspect `RobotState.control_source` and log `OnControlLost()`, `OnControlAvailable()`, and `OnTakeControlAck()`.
2. **Device capability:** `Errc::UnsupportedDeviceOperation` means the model identified during the handshake does not support the method. Consult the [API Capability Matrix](sdk_api_capability_en.md).
3. **Robot state:** emergency stop, faults, machine state, or current posture can prevent execution. Inspect `RobotState` and `OnFaultData()`.
4. **Result layer:** no immediate error may only mean that the command was submitted for sending. Continue with the corresponding control ACK and state transition.

If an app is connected or has taken over, implement the state machine in [Control Ownership](sdk_control_ownership_en.md). Never resume velocity commands until ownership has been confirmed again.

### No motion after stand-up

If the robot starts from the lying posture, receives `StandUp()`, and then quickly receives
`SetSpeed()` and its first `Move()` command, but the calls succeed and the robot does not move
as expected, first rule out an unfinished stand-up transition:

1. Inspect the `RobotState::motion_status` timeline. `MOTION_STATUS_STAND_UP` only means that
   stand-up is in progress; it is not a motion-ready state. Only `MOTION_STATUS_WALK` means
   that the robot has finished standing and is ready to walk.
2. A successful `StandUp()` return and an `OnStandUp()` ACK only mean that the command was
   sent or received; neither proves that stand-up completed.
3. Wait for a **newly received** `WALK` report before moving. For high-reliability flows,
   confirm two consecutive `WALK` reports and allow a brief settling period; do not rely on a
   fixed delay alone.
4. If the first `Move()` still has no effect after a stable `WALK` state has been confirmed,
   check ownership, emergency stop/faults, the active speed level, and device-side logs from
   the same period, then investigate the motion-control chain beyond the gateway.

See [Motion States and Command Delivery](sdk_state_en.md#recommended-sequence-for-moving-after-stand-up)
for the state decision and recommended call order.

## 5. Function Succeeds but the Action Does Not Complete

Record this timeline for one command:

```text
call time → function return → send callback → control ACK → RobotState/TaskStateInfo change
```

- No send callback: check whether the connection dropped during sending.
- Send result but no ACK: keep the command type, timestamp, and connection state; check the robot service and protocol version.
- ACK but no state change: check posture-transition rules, emergency stop, faults, and ownership.
- Long-running task enters failure: use the business `error_code` from task state, not an SDK send error in its place.

See [Motion States and Command Delivery](sdk_state_en.md) for posture rules. See the [Recharge and Undock Task Guide](sdk_recharge_task_en.md) and [Task Error Codes](sdk_recharge_errorcode_en.md) for terminal-state evaluation.

## 6. Recharge, Undock, or Calibration Failure

First confirm that the SDK command was received. Then check field conditions: dock power and connection, QR-code recognition, calibration data, relative robot position, and clear motion space.

A task ACK means that the request was received, not that the task completed. Continue to process `OnTaskStateData()` and retain:

- `task_type`;
- `task_status`;
- `error_code`;
- `MachineStatus`, faults, and dock connection state from the same period.

See [Recharge, Undock, and Dock Calibration Conditions and Troubleshooting](sdk_recharge_undock_calibration_conditions_en.md) for symptom-to-cause guidance.

## 7. Callback Stall, Sync Timeout, or Data Loss

SDK callbacks run on an I/O thread. File I/O, database writes, complex computation, lock waits, or synchronous SDK calls inside a callback block subsequent network events.

Recommended pattern:

1. Validate and copy data only in the callback.
2. Put it into a bounded, thread-safe queue.
3. Process slow work on application worker threads.
4. Monitor queue depth, drop policy, and per-item processing duration.

In particular, never call a `block=true` or `timeout_ms>0` SDK operation from an SDK callback. See the [Callback Reference](sdk_callback_en.md) for the complete threading model.

## 8. Restoring State After Connection Recovery

Distinguish the two recovery paths:

- `HANDSHAKING` + `SESSION_RECOVERY_*`: the logical session is invalid and the
  SDK sends a new `1000` handshake on the current socket. `CONNECTED` is
  restored only after a successful handshake and a valid `1004`.
- `RECONNECTING` + `TRANSPORT_RECOVERY_*`: the transport/socket failed and the
  SDK rebuilds it only when `auto_reconnect=true`.

During transport recovery, a successful `1000` ACK on the new socket does not
complete recovery. The SDK remains `RECONNECTING` until a new valid RobotState
arrives, then enters `CONNECTED` and emits `TRANSPORT_RECOVERY_SUCCEEDED`. If no
new RobotState arrives within `state_timeout_ms` after the ACK, another
transport reconnect is expected.

Lowlevel stops immediately on session or transport invalidation. Neither
recovery path automatically restores control ownership or re-enters lowlevel.

Neither path restores all application semantics. After the state returns to `CONNECTED`:

1. Read and log device and system version information again.
2. Re-confirm ownership; do not retain the pre-disconnect `has_control` value.
3. Restore data-reporting configuration as needed.
4. Query or wait for current robot state before restoring business behavior.
5. Never replay historical commands that may cause motion automatically.

Repeated `RECONNECTING` should trigger checks of the physical link, power, IP changes, and routing before reducing the reconnect interval.
Repeated `SESSION_RECOVERY_STARTED` means data can still traverse the transport
but session health failed; check the gateway's 3-second session timeout,
heartbeat transmission, and RobotState delivery.

## 9. Lowlevel Session and Joint Control Issues

Lowlevel diagnosis relies on two state sources: `IsLowlevelActive()` (whether the session is
entered) and the device-side logs. For the APIs and flow see the
[`SDKClient` API Reference](sdk_client_api_en.md); for ports and frame formats see the
[SDK Network Architecture](sdk_network_en.md).

### Enter failure: `[ERROR] Lowlevel session not granted`

The example did not receive the `granted` enter ack within 15s. Possible causes and checks:

1. **Leftover session / lease not released**: a previous client exited abnormally and the
   device-side session is still within its lease, so the enter ack reports `busy`. This is an
   expected scenario: keep the example's retry cadence (total timeout 15s, resending
   `EnterLowlevel` every 500ms); once the lease expires and the device releases the session
   automatically, entering succeeds.
2. **Gateway rejection**: check the device-side gateway logs for the response `status` and
   `terminate_reason` of the 1060 request to identify why it was rejected (e.g. control ownership
   not held by this SDK, or the current model does not support lowlevel).
3. **Device-side lowlevel controller fault**: when the ack reports neither `granted` nor `busy`
   for a long time, check the device-side logs to confirm whether the lowlevel service is running
   normally.

### No joint data on 8084: `[ERROR] No joint data received on port 8084`

The session was granted, but waiting for the joint baseline timed out. Check in order:

1. **Protocol version mismatch**: compare `ProtocolVersion()` with the robot system version
   (see the version-logging method in section 3).
2. **Device not pushing**: call `QueryLowlevelState()` to confirm the device-side session is still
   `granted`; once the session is released (`released`), the SDK receives no push.
3. **Port occupied**: if local `8084` are taken by other processes, the SDK cannot bind and
   listen; check with `ss -lun | grep 8084`.

### `JointControl` returns `operation_not_permitted`

Guard rejection: `IsLowlevelActive() == false`, i.e. the session was never entered or has been
released (device-side lease timeout, or the session was taken over by another client). First
confirm the session state with `QueryLowlevelState()`, re-enter with `EnterLowlevel()` if
necessary, then resume the 1kHz send loop.

### Intermittent `Connect` ShakeHand failed

Handshake timeout caused by network jitter — an intermittent link issue, not an SDK defect.
Prefer async connect plus a timeout-and-retry wait (as written in the `example/` directory
samples); if it occurs frequently, check the physical link, routing, and target address per
sections 2 and 3.

### `[ERROR] Sine joints not found in baseline`

The sine joint names hardcoded in the example were not found in the baseline. This is usually the
**wrong example running**: connected to a humanoid robot but running the dog example (the dog
baseline contains foot joints such as `fl4_foot`; the humanoid baseline has arm joints such as
`arm_left_joint_5`), or the reverse. Joint names are whatever the device reports: print the
`joint_name` values from the `OnLowlevelStateData` callback and pick the example that matches the
model.

## Issue Report Template

Copy and complete the following information (redact sensitive values if necessary):

```text
SDK version:
Protocol version:
Robot system version:
Device model / serial number:
Host OS and architecture:
Transport / target IP / port:
Auto-reconnect enabled:
Session recovery enabled / settings:
App or another SDK client connected:
Incident time:
Expected behavior:
Actual behavior:
Function return error_code:
Send callback / control ACK:
ConnectionState / RobotState / TaskStateInfo:
Faults from the same period:
Minimal reproduction steps:
```

Attach complete surrounding logs, not only the final error. For motion issues, also include the initial posture, emergency-stop state, site conditions, and dock conditions.

## Related Documents

- [Connection Guide](sdk_connection_en.md)
- [SDK Error Codes](sdk_error_en.md)
- [Control Ownership](sdk_control_ownership_en.md)
- [Callback Reference](sdk_callback_en.md)
- [API Capability Matrix](sdk_api_capability_en.md)
