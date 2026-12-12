#pragma once

#include <memory>
#include <string>
#include <vector>

#include "robot_sdk/dog_callback.hpp"
#include "robot_sdk/robot_handler.hpp"
#include "robot_sdk/sdk_client.hpp"
#include "robot_sdk/sdk_export.hpp"

namespace robot_sdk {

namespace internal {
class LowlevelSessionController;
}

class ROBOT_EXPORT_API DogHandler : public RobotHandler {
 public:
  using WriteHandler = SDKClient::WriteHandler;

  explicit DogHandler(std::shared_ptr<SDKClient::Impl> impl);
  ~DogHandler() override;

  void OnFrame(uint32_t frame_type) override;

  void SetDataCallback(std::shared_ptr<IDogDataCallback> data_callback);

  void SetControlCallback(std::shared_ptr<IDogControlCallback> control_callback);

  std::error_code SoftEmergencyStop(
      bool on, int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code StandUp(
      int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code BalanceStandUp(
      int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code LieDown(
      int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code Stair(
      int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code Crawl(
      int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code CrawlWalk(
      int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code Climb(
      int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code Gait(
      int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code Slim(
      int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code PosControl(
      int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code ReverseHeadTail(
      int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code SetSpeed(
      int speed_level, int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code Locked(
      int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code Walk(
      int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code SkWalk(
      int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code Sand(
      int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code FrontLight(
      bool on, int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code BackLight(
      bool on, int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code AutoModeLight(
      bool on, int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code ObstacleAvoidance(
      bool on, int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code PosMove(
      PosControlCmd cmd, int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code Move(
      float left_right, float forward_back, float yaw, int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code MoveVelocity(
      float x, float y, float yaw, int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code Turn(
      int direction, int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code ControlHead(
      float left_right, float up_down, int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code HighLowStance(
      int stance, int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code SetImuConfig(
      int freq, int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code SetLuxConfig(
      bool on, int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code SetMcConfig(
      bool on, int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code SetSpeedReportConfig(
      bool on, uint32_t frequency, int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code SetJointStateConfig(
      bool on, int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code SetDockScanConfig(
      bool on, int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code ConnectDock(
      const DockConnectConfig& config, int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code DisconnectDock(
      int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code GetDockInfo(
      int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code TakeControl(
      int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code ReleaseControl(
      int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code UpdateCameraBitrate(
      CameraBitrateCmd cmd, int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code StartRechargeTask(
      int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code StopRechargeTask(
      int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code StartUnDockTask(
      int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code StopUnDockTask(
      int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code SwitchIdleState(
      int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code SwitchRemoteState(
      int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code SetPeriphPower(
      const PowerCtrlCfg& cfg, int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code GetPeriphPower(
      const PowerCtrlCfg& cfg, int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code SetLedAutoMode(
      bool auto_mode, int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code GetLedAutoMode(
      int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code SetLedCommand(
      const LedCommand& cmd, int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code JointControl(
      const std::vector<JointControlTarget>& targets, int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  /// @brief 切入 lowlevel 会话(request_id 由调用方填充,切入/切出期间保持同一个)
  std::error_code EnterLowlevel(
      const std::string& request_id, int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  /// @brief 查询 lowlevel 会话状态(自动复用切入时缓存的 request_id)
  std::error_code QueryLowlevelState(
      int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  /// @brief 切出 lowlevel 会话(自动复用切入时缓存的 request_id)
  std::error_code ExitLowlevel(
      int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  /// @brief 查询 lowlevel 会话是否处于切入状态
  bool IsLowlevelActive() const;

  /// @brief 获取当前会话协商的关节和 IMU 名称列表。
  LowlevelMetadata GetLowlevelMetadata() const;

 protected:
  std::weak_ptr<SDKClient::Impl> impl_;

 private:
  friend class SDKClient::Impl;

  std::shared_ptr<IDogDataCallback> GetDataCallbackSnapshot() const;
  std::shared_ptr<IDogControlCallback> GetControlCallbackSnapshot() const;

  std::shared_ptr<IDogDataCallback> data_callback_;
  std::shared_ptr<IDogControlCallback> control_callback_;
  std::unique_ptr<internal::LowlevelSessionController> lowlevel_;
};

}  // namespace robot_sdk
