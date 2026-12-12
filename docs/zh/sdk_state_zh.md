# SDK 运动状态与命令下发

## 运动状态（MotionStatus）是什么

可以把机器人的"姿态"理解为它身体当前的状态：站立、卧倒、匍匐、位控……
同一时刻机器人只处于一种姿态，姿态决定了它**能响应哪些运动命令**。

- **切换姿态**：调用姿态控制接口，如 `StandUp()`、`LieDown()`、`PosControl()`
- **观察姿态**：读取 `RobotState::motion_status`（连接后机器人以 1 Hz 主动上报，无需配置）

> **关键认知：命令应答（ACK）≠ 姿态切换完成。**
> 收到 `OnStandUp()` 只表示机器人"收到了站立命令"；姿态是否真的切换成功，
> 以 `RobotState::motion_status` 的上报为准。例如站立完成后上报的是 `MOTION_STATUS_WALK`
> （表示"已站好、可以走"），而不是停留在 `MOTION_STATUS_STAND_UP`。

> **用户注意：起立过程中不要发送机动命令。**
> `MOTION_STATUS_STAND_UP` 表示起立动作仍在进行，此时机器人尚未进入可移动状态。
> `StandUp()`、`SetSpeed()` 的返回值或 ACK 成功都只说明命令被发送/接收，不能据此判断
> 机器人已经可以执行 `Move()`。从卧倒开始业务流程时，应先等待新的
> `RobotState::motion_status == MOTION_STATUS_WALK` 上报，再开始切档和移动；
> 不要用固定睡眠时间代替状态判断。若业务对首条运动命令的可靠性要求较高，
> 建议连续确认两次 `WALK` 上报，并在状态稳定后再发送首条运动命令。

![SDK 运动姿态总览](images/SDK-Motion-States_zh.svg)

## 姿态能力矩阵

| 姿态 | 切换接口 | 上报状态 MotionStatus | 移动能力 | 专属能力 / 备注 |
|:--|:--|:--|:--|:--|
| 站立 | `StandUp()` | `STAND_UP` → `WALK` | `WALK` 后可 `Move()` | `STAND_UP` 表示起立中，尚不可移动 |
| 行走姿态 | `Walk()` | `WALK` | `Move()` | 底层协议命令为 `action/walk` |
| 平衡站立 | `BalanceStandUp()` | `BALANCE_STAND` | — | `ControlHead()` 头部 / `Turn()` 翻滚 / `HighLowStance()` 站姿 |
| 卧倒 | `LieDown()` | `LIE_DOWN` | — | — |
| 登阶 | `Stair()` | `STAIR` | `Move()` | — |
| 匍匐 | `Crawl()` | `CRAWL` | — | — |
| 匍匐行走 | `CrawlWalk()` | `CRAWL_WALK` | `Move()` | — |
| 爬高台 | `Climb()` | `CLIMB` | `Move()` | — |
| 步态 | `Gait()` | `GAIT` | `Move()` | — |
| 瘦身（过窄道） | `Slim()` | `SLIM` | `Move()` | — |
| 位控 | `PosControl()` | `POS_CONTROL` | `PosMove()` | 不支持从位控切入到锁定姿态 |
| 同膝 | `SkWalk()` | `SK_WALK` | `Move()` | **只能切回 `Walk`** |
| 沙地 | `Sand()` | `SAND` | `Move()` | — |
| 锁定 | `Locked()` | `LOCKED` | — | 切到任意其他姿态即自动解锁 |

> 各机型接口支持情况见 [API 机型能力表](sdk_api_capability_zh.md)。

## 姿态切换规则

1. **任意姿态可直接互切**，无需先切回行走姿态——唯一例外是 `SkWalk`，它只能切回 `Walk`。
2. **锁定（Locked）后切换到任意其他姿态即自动解锁**，无需单独的解锁命令。
3. **站立完成上报 `WALK`**：`STAND_UP` 只出现在站立过程中，不能作为"已可移动"的判据。
   起立后若需要立即移动，应等待 `WALK` 状态后再发送 `SetSpeed()` / `Move()`。

## 起立后开始移动的推荐顺序

从卧倒状态开始业务时，推荐按以下顺序执行：

```text
StandUp()
  → 等待新的 RobotState 上报，motion_status == WALK
  → （高可靠场景）连续确认两次 WALK
  → SetSpeed(目标档位)
  → Move(...)
```

- `OnStandUp()` 只表示机器人收到起立命令，起立动作可能仍在进行。
- `SetSpeed()` 成功只表示档位命令已发送，不能替代运动姿态的就绪判断。
- `RobotState` 以 1 Hz 上报；应基于新收到的状态帧判断，而不是只看连接初期的旧值。
- 如果等待稳定 `WALK` 后首条运动命令仍无效果，再按
  [故障排查指南](sdk_troubleshooting_zh.md#起立后首条运动命令未生效)继续检查控制权、
  故障和网关之后的运动控制链路。

## 命令下发与结果确认

所有命令接口通过 `timeout_ms` 一个参数区分两种工作模式：

![命令下发流程](images/SDK-SendCmd_zh.svg)

| | 异步模式 | 同步模式 |
|:--|:--|:--|
| 参数 | `timeout_ms = 0`（默认） | `timeout_ms > 0` |
| 行为 | 立即返回，不阻塞 | 阻塞直到发送完成或超时 |
| 返回值含义 | 命令是否通过前置检查并受理 | 命令的发送结果 |
| 发送结果通知 | `WriteHandler` 回调 | 返回值本身 |
| 典型场景 | 高频命令（如 `Move` 周期发送）、回调函数内 | 低频关键命令（如姿态切换） |

结果确认分为四层，**越往下越接近"真正完成"**：

1. **返回值 `error_code`**：命令是否通过 SDK 前置检查（连接状态、参数合法性、机型能力）并发出。
2. **`WriteHandler` 回调**：异步模式下发送完成的通知，仍只表示"发出去了"。
3. **`IControlCallback` 应答（ACK）**：机器人确认"已收到命令"——不代表动作执行完毕。
4. **`RobotState` / `OnTaskStateData()`**：姿态、任务状态的实际变化，代表动作真正完成。

> **禁止在回调函数中使用同步模式**：同步等待需要 I/O 线程推进后续事件，
> 而回调本身就运行在 I/O 线程上，会造成死锁。详见 [回调接口文档](sdk_callback_zh.md)。

## 相关文档

- [SDKClient API 文档](sdk_client_api_zh.md) — 全部控制接口的参数与返回值
- [Callback 回调接口](sdk_callback_zh.md) — 应答与上报回调清单
- [数据类型文档](sdk_type_zh.md) — `MotionStatus`、`MachineStatus` 等状态枚举定义
- [API 机型能力表](sdk_api_capability_zh.md) — 各机型接口支持情况
