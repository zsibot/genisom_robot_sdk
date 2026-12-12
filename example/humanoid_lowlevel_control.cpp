/**
 * @file humanoid_lowlevel_control.cpp
 * @brief Robot SDK Humanoid Lowlevel Joint Control Example
 *
 * 演示人形机器人 lowlevel 关节控制完整流程：
 * - EnterLowlevel 切入 lowlevel 会话（request_id 由调用方填充，切入/切出保持同一个）
 * - 根据切入回包中的 joint_names 建立控制列表，不依赖固定关节名称
 * - 等待 8084 端口推送的首帧关节数据作为基线（hold 基准）
 * - JointControl 以 1kHz 持续发送：优先选择返回列表中的
 *   arm_left_joint_5 做正弦激励；不存在时回退到列表中的第一个关节，
 *   其余关节位置锁死在基线（qd=0），持续 30s
 * - ExitLowlevel 切出会话（自动携带切入时的 request_id 与 session_id）
 *
 * 注意：JointControl 有门禁，切入回包 status=granted 之前会被拒绝
 * （operation_not_permitted）。完整流程需连接真实设备验证。
 */

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "robot_sdk/humanoid_handler.hpp"

using namespace robot_sdk;

/// @brief 监听 V2 复合上报帧（8084），缓存最新关节状态作为 hold 基线
class LowLevelDataCallback : public IHumanoidDataCallback {
 public:
  void OnLowlevelStateData(const LowlevelStateData& data) override {
    uint64_t count = 0;
    bool should_print = false;
    {
      std::lock_guard<std::mutex> lock(mutex_);
      latest_ = data;
      count = ++frame_count_;
      should_print = count == 1 || count % 500 == 0;
    }
    if (should_print) {
      // PrintState(data, count);
    }
  }

  LowlevelStateData Snapshot() {
    std::lock_guard<std::mutex> lock(mutex_);
    return latest_;
  }

 private:
  static void PrintState(const LowlevelStateData& data, uint64_t count) {
    std::cout << "[UP] frame=" << count << " seq=" << data.sequence
              << " joints=" << data.joints.size() << " imus=" << data.imus.size() << std::endl;
    for (const auto& joint : data.joints) {
      std::cout << "  joint " << joint.joint_name << " pos=" << joint.position
                << " vel=" << joint.velocity << " effort=" << joint.effort << " temp=" << joint.temp
                << " voltage=" << joint.voltage << " enable=" << joint.enable
                << " error=" << joint.error << std::endl;
    }
    for (const auto& imu : data.imus) {
      std::cout << "  imu " << imu.imu_name << " acc=(" << imu.data.acc_x << "," << imu.data.acc_y
                << "," << imu.data.acc_z << ") gyro=(" << imu.data.gyro_x << "," << imu.data.gyro_y
                << "," << imu.data.gyro_z << ") quat=(" << imu.data.quat_x << "," << imu.data.quat_y
                << "," << imu.data.quat_z << "," << imu.data.quat_w << ")" << std::endl;
    }
  }

  std::mutex mutex_;
  LowlevelStateData latest_;
  uint64_t frame_count_ = 0;
};

int main(int argc, char* argv[]) {
  if (argc < 2 || argc > 3) {
    std::cerr << "Usage: " << argv[0] << " <ip> [port]" << std::endl;
    std::cerr << "Example: " << argv[0] << " 192.168.234.1" << std::endl;
    return EXIT_FAILURE;
  }

  const std::string ip = argv[1];
  const std::string port = argc == 3 ? argv[2] : "8082";

  std::cout << "Target: " << ip << ":" << port << " (lowlevel joint channel -> port 8083)"
            << std::endl;

  constexpr float kAmplitudeRad = 0.5f;  // 幅值 0.5 rad
  constexpr float kFrequencyHz = 0.2f;   // 频率 0.2 Hz
  constexpr float kKp = 50.0f;
  constexpr float kKd = 1.0f;
  constexpr int kDurationSeconds = 30;

  SDKClient sdk_client;
  auto humanoid = sdk_client.GetHumanoidHandler();

  auto lowlevel_data_callback = std::make_shared<LowLevelDataCallback>();
  humanoid->SetDataCallback(lowlevel_data_callback);

  auto ec = sdk_client.Connect(ip, port, true);
  if (ec) {
    std::cerr << "[ERROR] Connect failed: " << ec.message() << std::endl;
    return EXIT_FAILURE;
  }
  std::cout << "[INIT] Connected" << std::endl;

  // 切入 lowlevel 会话（对齐 HIL gateway.py 行为：总超时 15s，
  // 未 granted 时每 500ms 重发 1060——兼容设备侧残留会话回 busy、
  // 需等待 lease 释放的场景）
  constexpr int kEnterTotalWaitMs = 15000;   // 对齐 HIL max_wait
  constexpr int kBusyRetryIntervalMs = 500;  // 对齐 HIL BUSY_RETRY_INTERVAL
  bool granted = false;
  for (int waited_ms = 0; !granted && waited_ms < kEnterTotalWaitMs;
       waited_ms += kBusyRetryIntervalMs) {
    ec = humanoid->EnterLowlevel("humanoid-lowlevel-demo", 500);
    if (ec) {
      std::cerr << "[ERROR] EnterLowlevel failed: " << ec.message() << std::endl;
      sdk_client.Disconnect(true);
      return EXIT_FAILURE;
    }
    // 等待切入回包（status=granted）驱动会话状态
    for (int i = 0; i < kBusyRetryIntervalMs / 10 && !humanoid->IsLowlevelActive(); ++i) {
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    granted = humanoid->IsLowlevelActive();
  }
  if (!granted) {
    std::cerr << "[ERROR] Lowlevel session not granted within " << kEnterTotalWaitMs << "ms"
              << std::endl;
    sdk_client.Disconnect(true);
    return EXIT_FAILURE;
  }
  std::cout << "[INIT] Lowlevel session granted" << std::endl;
  const auto metadata = humanoid->GetLowlevelMetadata();
  std::cout << "[INIT] Lowlevel metadata: joints=" << metadata.joint_names.size()
            << ", imus=" << metadata.imu_names.size() << std::endl
            << "  joint_names:";
  for (const auto& name : metadata.joint_names) {
    std::cout << ' ' << name;
  }
  std::cout << std::endl << "  imu_names:";
  for (const auto& name : metadata.imu_names) {
    std::cout << ' ' << name;
  }
  std::cout << std::endl;

  // 等待 8084 推送的首帧关节数据作为基线（最长 3s）
  std::cout << "[INIT] Waiting for joint baseline (UDP 8084)..." << std::endl;
  std::vector<LowlevelJointState> baseline;
  for (int i = 0; i < 300; ++i) {
    baseline = lowlevel_data_callback->Snapshot().joints;
    if (!baseline.empty()) {
      break;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  if (baseline.empty()) {
    std::cerr << "[ERROR] No joint data received on port 8084" << std::endl;
    humanoid->ExitLowlevel(500);
    sdk_client.Disconnect(true);
    return EXIT_FAILURE;
  }
  std::cout << "[INIT] Baseline ready, " << baseline.size() << " joints" << std::endl;

  // 以切入回包返回的 joint_names 为准建立控制列表。
  // 基线数据也按名称匹配，避免依赖上、下行列表的固定顺序或固定关节名称。
  if (metadata.joint_names.empty()) {
    std::cerr << "[ERROR] Lowlevel metadata contains no controllable joints" << std::endl;
    humanoid->ExitLowlevel(500);
    sdk_client.Disconnect(true);
    return EXIT_FAILURE;
  }
  const std::string preferred_test_joint = "arm_left_joint_5";
  const bool preferred_joint_available =
      std::find(metadata.joint_names.begin(), metadata.joint_names.end(),
                preferred_test_joint) != metadata.joint_names.end();
  const std::string test_joint_name =
      preferred_joint_available ? preferred_test_joint : metadata.joint_names.front();
  if (!preferred_joint_available) {
    std::cout << "[WARN] " << preferred_test_joint << " is not available; falling back to "
              << test_joint_name << std::endl;
  }

  std::vector<JointControlTarget> targets;
  targets.reserve(metadata.joint_names.size());
  std::size_t test_joint_index = 0;
  float test_joint_baseline = 0.0f;
  bool test_joint_found = false;
  for (const auto& joint_name : metadata.joint_names) {
    const auto state = std::find_if(
        baseline.begin(), baseline.end(),
        [&joint_name](const LowlevelJointState& item) { return item.joint_name == joint_name; });
    if (state == baseline.end()) {
      std::cerr << "[ERROR] Joint " << joint_name
                << " from lowlevel metadata is missing in baseline" << std::endl;
      humanoid->ExitLowlevel(500);
      sdk_client.Disconnect(true);
      return EXIT_FAILURE;
    }
    if (joint_name == test_joint_name) {
      test_joint_index = targets.size();
      test_joint_baseline = state->position;
      test_joint_found = true;
    }
    targets.push_back({joint_name, state->position, 0.0f, 0.0f, kKp, kKd});
  }
  if (!test_joint_found) {
    std::cerr << "[ERROR] Test joint " << test_joint_name
              << " was not found while building control targets" << std::endl;
    humanoid->ExitLowlevel(500);
    sdk_client.Disconnect(true);
    return EXIT_FAILURE;
  }

  const float omega = 2.0f * static_cast<float>(M_PI) * kFrequencyHz;
  const auto start = std::chrono::steady_clock::now();
  uint64_t send_count = 0;
  std::cout << "[SEND] Dynamic sine motion on " << test_joint_name << " (index=" << test_joint_index
            << ", joints_in_command=" << targets.size() << ") amp=" << kAmplitudeRad
            << "rad freq=" << kFrequencyHz << "Hz, " << kDurationSeconds << "s at 1kHz..."
            << std::endl;
  while (true) {
    const double elapsed =
        std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    if (elapsed >= kDurationSeconds) {
      break;
    }
    // q = baseline + amp*sin(wt), qd = amp*w*cos(wt)，其余关节保持 hold
    const float angle = omega * static_cast<float>(elapsed);
    auto& test_joint = targets[test_joint_index];
    test_joint.position = test_joint_baseline + kAmplitudeRad * std::sin(angle);
    test_joint.velocity = kAmplitudeRad * omega * std::cos(angle);

    ec = humanoid->JointControl(targets);
    if (ec) {
      std::cerr << "[ERROR] JointControl failed: " << ec.message() << std::endl;
      break;
    }
    ++send_count;
    if (send_count % 1000 == 0) {
      std::cout << "[SEND] " << send_count << " packets (" << static_cast<int>(elapsed) << "s)"
                << std::endl;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }

  // 切出 lowlevel 会话
  humanoid->ExitLowlevel(500);
  sdk_client.Disconnect(true);
  std::cout << "[SHUTDOWN] Disconnected, total " << send_count << " packets" << std::endl;
  return EXIT_SUCCESS;
}
