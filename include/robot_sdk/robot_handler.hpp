#pragma once

#include <cstdint>

namespace robot_sdk {

class RobotHandler {
 public:
  RobotHandler() = default;
  virtual ~RobotHandler() = default;

  virtual void OnFrame(uint32_t frame_type) {}
};

}  // namespace robot_sdk
