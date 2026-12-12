#pragma once

#include <memory>
#include <string>
#include <vector>

#include "robot_sdk/humanoid_callback.hpp"
#include "robot_sdk/robot_handler.hpp"
#include "robot_sdk/sdk_client.hpp"
#include "robot_sdk/sdk_export.hpp"

namespace robot_sdk {

namespace internal {
class LowlevelSessionController;
}

class ROBOT_EXPORT_API HumanoidHandler : public RobotHandler {
 public:
  using WriteHandler = SDKClient::WriteHandler;

  explicit HumanoidHandler(std::shared_ptr<SDKClient::Impl> impl);
  ~HumanoidHandler() override;

  void OnFrame(uint32_t frame_type) override;

  void SetDataCallback(std::shared_ptr<IHumanoidDataCallback> data_callback);

  void SetControlCallback(std::shared_ptr<IHumanoidControlCallback> control_callback);

  std::error_code SoftEmergencyStop(
      int timeout_ms = 0, WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code SoftEmergencyRecover(
      int timeout_ms = 0, WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code StandUp(
      int timeout_ms = 0, WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code Walk(
      int timeout_ms = 0, WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code Passive(
      int timeout_ms = 0, WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code SetSpeed(
      int speed_level, int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code MoveVelocity(
      float x, float y, float yaw, int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code SetImuConfig(
      int freq, int timeout_ms = 0,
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

  std::shared_ptr<IHumanoidDataCallback> GetDataCallbackSnapshot() const;
  std::shared_ptr<IHumanoidControlCallback> GetControlCallbackSnapshot() const;

  std::shared_ptr<IHumanoidDataCallback> data_callback_;
  std::shared_ptr<IHumanoidControlCallback> control_callback_;
  std::unique_ptr<internal::LowlevelSessionController> lowlevel_;
};

}  // namespace robot_sdk
