#pragma once

#include <memory>

#include "robot_sdk/humanoid_callback.hpp"
#include "robot_sdk/robot_handler.hpp"
#include "robot_sdk/sdk_client.hpp"
#include "robot_sdk/sdk_export.hpp"

namespace robot_sdk {

class ROBOT_EXPORT_API HumanoidHandler : public RobotHandler {
 public:
  using WriteHandler = SDKClient::WriteHandler;

  explicit HumanoidHandler(std::shared_ptr<SDKClient::Impl> impl);
  ~HumanoidHandler() override;

  void OnFrame(uint32_t frame_type) override;

  void SetDataCallback(std::shared_ptr<IHumanoidDataCallback> data_callback);

  void SetControlCallback(
      std::shared_ptr<IHumanoidControlCallback> control_callback);

  std::error_code SoftEmergencyStop(
      int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code SoftEmergencyRecover(
      int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code StandUp(
      int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code Walk(
      int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code Passive(
      int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code SetSpeed(
      int speed_level, int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code MoveVelocity(
      float x, float y, float yaw, int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

  std::error_code SetImuConfig(
      int freq, int timeout_ms = 0,
      WriteHandler handler = [](const std::error_code&, std::size_t) {});

 protected:
  std::weak_ptr<SDKClient::Impl> impl_;

 private:
  std::shared_ptr<IHumanoidDataCallback> GetDataCallbackSnapshot() const;
  std::shared_ptr<IHumanoidControlCallback> GetControlCallbackSnapshot() const;

  std::shared_ptr<IHumanoidDataCallback> data_callback_;
  std::shared_ptr<IHumanoidControlCallback> control_callback_;
};

}  // namespace robot_sdk
