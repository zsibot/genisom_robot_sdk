/**
 * @file dog_lowlevel_control.cpp
 * @brief Robot SDK Dog Lowlevel Joint Control Example
 *
 * 演示四足机器人 lowlevel 关节控制完整流程（对齐 HIL 脚本的轮足正弦场景）：
 * - EnterLowlevel 切入 lowlevel 会话（request_id 由调用方填充，切入/切出保持同一个）
 * - 等待 8084 端口推送的 V2 复合状态首帧作为关节基线（hold 基准）
 * - JointControl 以 1kHz 持续发送：仅 fl4/fr4/bl4/br4_foot 四个轮足关节
 *   按 0.5Hz、幅值 1.0rad 正弦摆动，其余 12 个关节位置锁死在基线（qd=0），
 *   持续 30s
 * - ExitLowlevel 切出会话（自动携带切入时的 request_id 与 session_id）
 *
 * 注意：JointControl 有门禁，切入回包 status=granted 之前会被拒绝
 * （operation_not_permitted）。完整流程需连接真实设备验证。
 */

#include <chrono>
#include <cmath>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "robot_sdk/dog_handler.hpp"

using namespace robot_sdk;

/// @brief 监听 V2 复合上报帧，缓存最新关节状态作为 hold 基线
class LowLevelDataCallback : public IDogDataCallback {
 public:
  void OnLowlevelStateData(const LowlevelStateData& data) override {
    std::lock_guard<std::mutex> lock(mutex_);
    latest_ = data.joints;
  }

  std::vector<LowlevelJointState> Snapshot() {
    std::lock_guard<std::mutex> lock(mutex_);
    return latest_;
  }

 private:
  std::mutex mutex_;
  std::vector<LowlevelJointState> latest_;
};

int main(int argc, char* argv[]) {
  if (argc < 3) {
    std::cerr << "Usage: " << argv[0] << " <ip> <port>" << std::endl;
    std::cerr << "Example: " << argv[0] << " 192.168.234.1 8082" << std::endl;
    return EXIT_FAILURE;
  }

  const std::string ip = argv[1];
  const std::string port = argv[2];

  std::cout << "Target: " << ip << ":" << port
            << " (lowlevel joint channel -> port 8083)" << std::endl;

  // 正弦运动参数（对齐 hil/profiles/zs_m1_hil.json 的 sine_motion 配置）
  const std::vector<std::string> kSineJoints = {
      "fl4_foot", "fr4_foot", "bl4_foot", "br4_foot"};
  constexpr float kAmplitudeRad = 1.0f;   // 幅值 1.0 rad
  constexpr float kFrequencyHz = 0.5f;    // 频率 0.5 Hz
  constexpr float kKp = 5.0f;             // 对齐 HIL profile 的 kp
  constexpr float kKd = 1.0f;
  constexpr int kDurationSeconds = 30;

  SDKClient sdk_client;
  auto dog = sdk_client.GetDogHandler();

  auto lowlevel_data_callback = std::make_shared<LowLevelDataCallback>();
  dog->SetDataCallback(lowlevel_data_callback);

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
    ec = dog->EnterLowlevel("dog-lowlevel-demo", 500);
    if (ec) {
      std::cerr << "[ERROR] EnterLowlevel failed: " << ec.message()
                << std::endl;
      sdk_client.Disconnect(true);
      return EXIT_FAILURE;
    }
    // 等待切入回包（status=granted）驱动会话状态
    for (int i = 0; i < kBusyRetryIntervalMs / 10 && !dog->IsLowlevelActive();
         ++i) {
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    granted = dog->IsLowlevelActive();
  }
  if (!granted) {
    std::cerr << "[ERROR] Lowlevel session not granted within "
              << kEnterTotalWaitMs << "ms" << std::endl;
    sdk_client.Disconnect(true);
    return EXIT_FAILURE;
  }
  std::cout << "[INIT] Lowlevel session granted" << std::endl;

  // 等待 8084 推送的首帧关节数据作为基线（最长 3s）
  std::cout << "[INIT] Waiting for joint baseline (UDP 8084)..." << std::endl;
  std::vector<LowlevelJointState> baseline;
  for (int i = 0; i < 300; ++i) {
    baseline = lowlevel_data_callback->Snapshot();
    if (!baseline.empty()) {
      break;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  if (baseline.empty()) {
    std::cerr << "[ERROR] No joint data received on port 8084" << std::endl;
    dog->ExitLowlevel(500);
    sdk_client.Disconnect(true);
    return EXIT_FAILURE;
  }
  std::cout << "[INIT] Baseline ready, " << baseline.size() << " joints"
            << std::endl;

  // 定位四个正弦关节，其余关节位置锁死在基线
  std::vector<int> sine_idx(kSineJoints.size(), -1);
  for (size_t i = 0; i < baseline.size(); ++i) {
    for (size_t j = 0; j < kSineJoints.size(); ++j) {
      if (baseline[i].joint_name == kSineJoints[j]) {
        sine_idx[j] = static_cast<int>(i);
      }
    }
  }
  for (size_t j = 0; j < sine_idx.size(); ++j) {
    if (sine_idx[j] < 0) {
      std::cerr << "[ERROR] Sine joint not found in baseline: "
                << kSineJoints[j] << std::endl;
      dog->ExitLowlevel(500);
      sdk_client.Disconnect(true);
      return EXIT_FAILURE;
    }
  }

  // 全关节 hold 目标：q=基线, qd=0, effort=0；正弦关节每帧覆写
  std::vector<JointControlTarget> targets;
  targets.reserve(baseline.size());
  for (const auto& state : baseline) {
    targets.push_back(
        {state.joint_name, state.position, 0.0f, 0.0f, kKp, kKd});
  }

  const float omega = 2.0f * static_cast<float>(M_PI) * kFrequencyHz;
  const auto start = std::chrono::steady_clock::now();
  uint64_t send_count = 0;
  std::cout << "[SEND] Sine motion on 4 foot joints amp=" << kAmplitudeRad
            << "rad freq=" << kFrequencyHz << "Hz, " << kDurationSeconds
            << "s at 1kHz..." << std::endl;
  while (true) {
    const double elapsed =
        std::chrono::duration<double>(std::chrono::steady_clock::now() - start)
            .count();
    if (elapsed >= kDurationSeconds) {
      break;
    }
    // q = baseline + amp*sin(wt), qd = amp*w*cos(wt)，其余关节保持 hold
    const float angle = omega * static_cast<float>(elapsed);
    for (size_t j = 0; j < sine_idx.size(); ++j) {
      const int idx = sine_idx[j];
      auto& target = targets[idx];
      target.position = baseline[idx].position +
                        kAmplitudeRad * std::sin(angle);
      target.velocity = kAmplitudeRad * omega * std::cos(angle);
    }

    ec = dog->JointControl(targets);
    if (ec) {
      std::cerr << "[ERROR] JointControl failed: " << ec.message()
                << std::endl;
      break;
    }
    ++send_count;
    if (send_count % 1000 == 0) {
      std::cout << "[SEND] " << send_count << " packets ("
                << static_cast<int>(elapsed) << "s)" << std::endl;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }

  // 切出 lowlevel 会话
  dog->ExitLowlevel(500);
  sdk_client.Disconnect(true);
  std::cout << "[SHUTDOWN] Disconnected, total " << send_count << " packets"
            << std::endl;
  return EXIT_SUCCESS;
}
