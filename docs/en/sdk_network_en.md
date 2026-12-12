# SDK Network Architecture

> Scope: **M1 series (medium dog)**. The network architecture of the L2 series (small dog) will be documented in a future release.

![SDK Network Architecture (M1 Series)](images/SDK-Network.svg)

## Onboard Network Components

| Component | Responsibilities | Wired IP |
|:--|:--|:--|
| Motion Control Host | Motion control and system status monitoring; all SDK control commands and status data are exchanged with it | `192.168.168.168` |
| Navigation Host | Mapping, localization & navigation, and obstacle avoidance | `192.168.168.100` |
| Switch | Internal interconnect between the two hosts and the external Ethernet ports | — |
| Ethernet ×2 | External wired network access | Assigned by the LAN |

## Connecting the SDK Host

- **Wireless**: join the robot's WiFi-AP; the motion control host's AP address is `192.168.234.1`.
- **Wired**: connect through the robot's Ethernet port, on the same LAN as the robot.
- **Communication ports** (motion control host): UDP `8082`, WebSocket `8081`; dedicated lowlevel
  channels UDP `8083`/`8084`, see below.

A wired connection is recommended for lower latency and better stability.

## Lowlevel Data Channels (Ports 8083/8084)

Dog and humanoid robots use the same V2 lowlevel protocol. The joint and IMU layouts are supplied by the `1060` or `1062` `granted` response. Realtime frames contain no names and follow that metadata order.

| Port | Direction | Purpose | Frame format |
|:--|:--|:--|:--|
| `8083` | SDK → device | Joint control, typically 1kHz, no per-frame acknowledgment | `16B header + N × 20B` |
| `8084` | device → SDK | Compound joint and IMU state, typically 500Hz | `16B header + N × 24B + M × 40B` |

All multi-byte fields are little-endian.

### 16-byte Header

| Offset | Size | Field | Description |
|:--|:--|:--|:--|
| 0 | 4B | `magic_number` | `0x50414C4C` (`4C 4C 41 50` on the wire) |
| 4 | 2B | `seq_num` | `uint16`, starts at 0 per session and wraps |
| 6 | 1B | `joint_count` | Number of joints in this frame |
| 7 | 1B | `imu_count` | Always 0 for control frames |
| 8 | 8B | `reserved` | Currently zero and ignored by receivers |

### 8083 Control Joint Block

Each joint occupies 20 bytes: `position`, `velocity`, `effort`, `kp`, and `kd`, all `float32`. Values must be finite and `kp/kd` must be non-negative.

Every UDP frame contains the complete `joint_names` set. `JointControl()` accepts joint-level partial updates and keeps the previous command for omitted joints, but the transmitted frame is always complete.

### 8084 Compound State Frame

Each joint state block is 24 bytes: five `float32` values (`position`, `velocity`, `effort`, `temp`, `voltage`), one `status` byte, and three reserved bytes. Status bit 0 is the enable flag; bits 1-7 carry the raw error code.

Each IMU block is 40 bytes: acceleration XYZ, angular velocity XYZ, and quaternion XYZW. The SDK exposes both sections in one `LowlevelStateData` object through `OnLowlevelStateData()`.
