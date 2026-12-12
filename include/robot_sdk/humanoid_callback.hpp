#pragma once

#include "robot_sdk/sdk_export.hpp"
#include "robot_sdk/sdk_type.hpp"
namespace robot_sdk {

class ROBOT_EXPORT_API IHumanoidDataCallback {
 public:
  /// @brief Robot state data callback (reported at fixed 1Hz frequency).
  /// @param data Robot state data.
  virtual void OnRobotStateData(const RobotState& data) {}

  /// @brief IMU data callback (reported at fixed frequency after
  /// configuration).
  /// @param data IMU data.
  virtual void OnImuData(const ImuData& data) {}

  /// @brief V2 compound lowlevel state callback (UDP port 8084).
  /// Called on the receive thread after entering the lowlevel session.
  /// @param data Joint and IMU states from the same UDP datagram.
  virtual void OnLowlevelStateData(const LowlevelStateData& data) {}

  virtual ~IHumanoidDataCallback() = default;
};

class ROBOT_EXPORT_API IHumanoidControlCallback {
 public:
  /// @brief Soft emergency stop command ack.
  virtual void OnSoftEmergencyStop() {}

  /// @brief Soft emergency stop recover command ack.
  virtual void OnSoftEmergencyRecover() {}

  /// @brief Stand up command ack.
  virtual void OnStandUp() {}

  /// @brief Walk command ack.
  virtual void OnWalk() {}

  /// @brief Passive mode command ack.
  virtual void OnPassive() {}

  /// @brief Speed level switch command ack.
  /// @param speed_level Speed level set by user (1/2/3).
  virtual void OnSpeed(int speed_level) {}

  /// @brief IMU data report config command ack.
  /// @param freq Configured IMU report frequency (Hz), 0 means report closed.
  virtual void OnImuConfig(int freq) {}

  virtual ~IHumanoidControlCallback() = default;
};

}  // namespace robot_sdk
