# SDK Motion States and Command Delivery

## What Is a Motion State (MotionStatus)

Think of a "posture" as the robot body's **current state**: standing, lying down, crawling,
position control... The robot is in exactly one posture at a time, and the posture determines
**which motion commands it can respond to**.

- **Switch postures**: call posture control APIs such as `StandUp()`, `LieDown()`, `PosControl()`
- **Observe the posture**: read `RobotState::motion_status` (actively reported by the robot
  at 1 Hz after connecting, no configuration needed)

> **Key insight: a command ACK ≠ the posture change completed.**
> Receiving `OnStandUp()` only means the robot "received the stand-up command".
> Whether the posture actually changed is determined by `RobotState::motion_status`.
> For example, once the robot finishes standing, the reported state is `MOTION_STATUS_WALK`
> ("standing and ready to walk"), not `MOTION_STATUS_STAND_UP`.

> **User note: do not send locomotion commands while the robot is standing up.**
> `MOTION_STATUS_STAND_UP` means that the stand-up action is still in progress, so the robot
> is not yet ready to move. A successful `StandUp()` or `SetSpeed()` return value or ACK only
> confirms that the command was sent or received; it does not mean that `Move()` can already
> be executed. When starting a business flow from the lying posture, wait for a new
> `RobotState::motion_status == MOTION_STATUS_WALK` report before changing the speed level
> or sending motion commands. Do not replace state confirmation with a fixed sleep. For
> applications that require high first-command reliability, confirm two consecutive `WALK`
> reports and wait briefly for the state to settle before sending the first motion command.

![SDK motion posture overview](images/SDK-Motion-States.svg)

## Posture Capability Matrix

| Posture | Switch API | Reported MotionStatus | Mobility | Exclusive Capabilities / Notes |
|:--|:--|:--|:--|:--|
| Stand up | `StandUp()` | `STAND_UP` → `WALK` | `Move()` after `WALK` | `STAND_UP` means stand-up is in progress and motion is not ready |
| Walk posture | `Walk()` | `WALK` | `Move()` | Wire command: `action/walk` |
| Balance stand | `BalanceStandUp()` | `BALANCE_STAND` | — | `ControlHead()` / `Turn()` / `HighLowStance()` |
| Lie down | `LieDown()` | `LIE_DOWN` | — | — |
| Stair | `Stair()` | `STAIR` | `Move()` | — |
| Crawl | `Crawl()` | `CRAWL` | — | — |
| Crawl walk | `CrawlWalk()` | `CRAWL_WALK` | `Move()` | — |
| Climb | `Climb()` | `CLIMB` | `Move()` | — |
| Gait | `Gait()` | `GAIT` | `Move()` | — |
| Slim (narrow passage) | `Slim()` | `SLIM` | `Move()` | — |
| Position control | `PosControl()` | `POS_CONTROL` | `PosMove()` | Cannot switch from position control to locked |
| SameKnee walk | `SkWalk()` | `SK_WALK` | `Move()` | **Can only switch back to `Walk`** |
| Sand | `Sand()` | `SAND` | `Move()` | — |
| Locked | `Locked()` | `LOCKED` | — | Switching to any other posture unlocks automatically |

> Calling an unsupported API on an L2-series robot does not send any command; the SDK returns
> `robot_sdk::Errc::UnsupportedDeviceOperation` immediately. Per-model support is listed in the
> [API capability matrix](sdk_api_capability_en.md).

## Posture Switching Rules

1. **Any posture can switch directly to any other** — no need to return to Walk first.
   The only exception is `SkWalk`, which can only switch back to `Walk`.
2. **Locked**: switching to any other posture unlocks automatically; no separate unlock command exists.
3. **Standing up reports `WALK` when done**: `STAND_UP` only appears while the robot is
   still in the standing-up process and must not be treated as proof that motion is ready.
   To move immediately after standing up, wait for `WALK` before calling `SetSpeed()` / `Move()`.
4. **`ReverseHeadTail` model restriction**: unsupported on the L2 series and on
   `DeviceType::M1_AIR` / `DeviceType::M1F_AIR`.
5. **Sand posture protocol note**: the wire action is `action/snow`; when the device reports
   the `snow` state, the SDK parses it as `MOTION_STATUS_SAND`.

## Recommended Sequence for Moving After Stand-Up

When a business flow starts from the lying posture, use this order:

```text
StandUp()
  → wait for a new RobotState report with motion_status == WALK
  → (high-reliability flows) confirm WALK in two consecutive reports
  → SetSpeed(target level)
  → Move(...)
```

- `OnStandUp()` only confirms that the robot received the stand-up command; the action may
  still be in progress.
- A successful `SetSpeed()` only confirms that the speed-level command was sent. It does not
  replace the motion-posture readiness check.
- `RobotState` is reported at 1 Hz. Base the decision on a newly received state frame rather
  than an old value captured just after connection.
- If the first motion command still has no effect after a stable `WALK` state is confirmed,
  continue with the [Troubleshooting Guide](sdk_troubleshooting_en.md#no-motion-after-stand-up)
  and check ownership, faults, and the motion-control chain beyond the gateway.

## Command Delivery and Result Confirmation

Every command API selects its working mode through a single parameter, `timeout_ms`:

![Command delivery flow](images/SDK-SendCmd.svg)

| | Async Mode | Sync Mode |
|:--|:--|:--|
| Parameter | `timeout_ms = 0` (default) | `timeout_ms > 0` |
| Behavior | Returns immediately, never blocks | Blocks until the send completes or times out |
| Return value means | Whether the command passed pre-checks and was accepted | The send result itself |
| Send-result notification | `WriteHandler` callback | The return value |
| Typical use | High-frequency commands (e.g. periodic `Move`), inside callbacks | Low-frequency key commands (e.g. posture switches) |

Result confirmation has four layers — **the lower, the closer to "actually done"**:

1. **Return value `error_code`**: whether the command passed SDK pre-checks (connection state,
   argument validity, model capability) and was sent.
2. **`WriteHandler` callback**: async-mode send completion notification — still only means "sent".
3. **`IControlCallback` ACK**: the robot confirmed it "received the command" — not that the
   action finished executing.
4. **`RobotState` / `OnTaskStateData()`**: actual changes in posture and task state —
   the action truly completed.

> **Never use sync mode inside a callback**: the synchronous wait needs the I/O thread to
> process subsequent events, but the callback itself runs on that thread — this deadlocks.
> See the [Callback Reference](sdk_callback_en.md).

## Related Documents

- [SDKClient API Reference](sdk_client_api_en.md) — Parameters and return values of all control APIs
- [Callback Reference](sdk_callback_en.md) — ACK and report callback list
- [Data Types Reference](sdk_type_en.md) — `MotionStatus`, `MachineStatus`, and other state enums
- [API Capability Matrix](sdk_api_capability_en.md) — Per-model API support
