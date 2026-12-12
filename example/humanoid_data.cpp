/**
 * @file humanoid_data.cpp
 * @brief Robot SDK Humanoid IMU Data Subscription Example
 *
 * This example demonstrates how to enable, receive and disable IMU data
 * on a humanoid robot:
 * - SetImuConfig: enable/disable IMU report with configurable frequency
 * - OnImuData: receive acceleration / gyroscope / quaternion
 * - OnImuConfig: IMU config command acknowledgement
 *
 * Applicable scenarios:
 * - Humanoid IMU data collection and monitoring
 * - Sensor data recording and analysis
 */

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <csignal>
#include <iomanip>
#include <iostream>
#include <memory>
#include <mutex>
#include <thread>

#include "robot_sdk/humanoid_handler.hpp"

using namespace robot_sdk;

// Global control flags
static std::atomic<bool> g_running{true};
static std::mutex g_connect_mtx;
static std::condition_variable g_connect_cv;

// Signal handler function
void SignalHandler(int signal) {
  std::cout << "\n[INFO] Received signal " << signal << ", shutting down..."
            << std::endl;
  g_running = false;
}

/**
 * @brief Humanoid data callback - receive and display IMU data
 *
 * @note Callback functions must be lightweight and cannot perform
 * time-consuming operations
 */
class HumanoidDataCallback : public IHumanoidDataCallback {
 public:
  void OnImuData(const ImuData& data) override {
    std::cout << "\n[IMU] Inertial Measurement Unit Data:" << std::endl;
    std::cout << "  Acceleration: X=" << std::fixed << std::setprecision(3)
              << data.acc_x << " Y=" << data.acc_y << " Z=" << data.acc_z
              << " m/s²" << std::endl;
    std::cout << "  Gyroscope:    X=" << data.gyro_x << " Y=" << data.gyro_y
              << " Z=" << data.gyro_z << " rad/s" << std::endl;
    std::cout << "  Quaternion:   X=" << data.quat_x << " Y=" << data.quat_y
              << " Z=" << data.quat_z << " W=" << data.quat_w << std::endl;
  }

  void OnRobotStateData(const RobotState& data) override {
    std::cout << "\n[STATE] Robot State Data:" << std::endl;
    std::cout << "  Mode: " << static_cast<int>(data.machine_status)
              << ", Motion: " << static_cast<int>(data.motion_status)
              << ", Speed Level: " << static_cast<int>(data.speed_level)
              << std::endl;
    std::cout << "  E-Stop: SW="
              << static_cast<int>(data.software_emergency_status)
              << " HW=" << static_cast<int>(data.hardware_emergency_status)
              << std::endl;
    std::cout << "  Battery: 1=" << static_cast<int>(data.battery.power1) << "%"
              << " 2=" << static_cast<int>(data.battery.power2) << "%"
              << std::endl;
    std::cout << "  Head Angle: " << data.head_angle
              << "°, Direction: " << static_cast<int>(data.head_direction)
              << std::endl;
    std::cout << "  Odometer: " << data.mile_data << " m" << std::endl;
  }
};

/**
 * @brief Humanoid control callback - receives IMU config acknowledgement
 */
class HumanoidControlCallback : public IHumanoidControlCallback {
 public:
  void OnImuConfig(int freq) override {
    std::cout << "[CTRL] ✓ IMU sensor config: "
              << (freq > 0 ? std::to_string(freq) + " Hz" : "OFF") << std::endl;
  }
};

/**
 * @brief Demonstrate humanoid IMU data subscription process
 */
void DemoSensorData(HumanoidHandler& handler) {
  std::cout << "\n========== Humanoid IMU Demo ==========" << std::endl;
  std::cout << "[CMD] Enabling IMU @ 200Hz..." << std::endl;
  handler.SetImuConfig(200);
  std::this_thread::sleep_for(std::chrono::seconds(5));

  // 机器人状态（ROBOT_STATE）连接后自动 1Hz 上报，无需配置。
  // 阻塞等待期间回调持续触发；Ctrl+C 或按 q 可退出。
  std::cout << "\n[STATE] Receiving robot state (1Hz)..." << std::endl;
  while (g_running) {
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }
  std::cout << "\n[INFO] IMU demo completed" << std::endl;
}

int main(int argc, char* argv[]) {
  // Install signal handlers
  std::signal(SIGINT, SignalHandler);
  std::signal(SIGTERM, SignalHandler);

  // Parse command line arguments
  if (argc < 3) {
    std::cerr << "Usage: " << argv[0] << " <ip> <port>" << std::endl;
    std::cerr << "Example: " << argv[0] << " 192.168.234.1 8082" << std::endl;
    return EXIT_FAILURE;
  }

  const std::string ip = argv[1];
  const std::string port = argv[2];

  std::cout << "========================================" << std::endl;
  std::cout << "  Robot SDK Humanoid IMU Data Demo" << std::endl;
  std::cout << "========================================" << std::endl;
  std::cout << "Target: " << ip << ":" << port << std::endl;
  std::cout << "========================================\n" << std::endl;

  // Initialize SDK client
  SDKClient sdk_client;
  auto humanoid = sdk_client.GetHumanoidHandler();

  auto data_cb = std::make_shared<HumanoidDataCallback>();
  auto ctrl_cb = std::make_shared<HumanoidControlCallback>();
  humanoid->SetDataCallback(data_cb);
  humanoid->SetControlCallback(ctrl_cb);

  std::cout << "[INFO] SDK Version: " << sdk_client.Version() << std::endl;
  std::cout << "[INFO] Protocol Version: " << sdk_client.ProtocolVersion()
            << "\n"
            << std::endl;

  // Asynchronous connection to robot
  std::cout << "[INIT] Connecting to robot..." << std::endl;
  {
    std::unique_lock<std::mutex> lock(g_connect_mtx);
    sdk_client.Connect(ip, port, false, [](const std::error_code& ec) {
      std::unique_lock<std::mutex> lock(g_connect_mtx);
      if (ec) {
        std::cerr << "[ERROR] Connect failed: " << ec.message() << std::endl;
      } else {
        std::cout << "[INIT] ✓ Connected successfully" << std::endl;
      }
      g_connect_cv.notify_one();
    });

    // Wait for connection to complete
    auto status = g_connect_cv.wait_for(lock, std::chrono::seconds(10));
    if (status == std::cv_status::timeout) {
      std::cerr << "[ERROR] Connection timeout" << std::endl;
      return EXIT_FAILURE;
    }
  }

  // Check connection status
  if (sdk_client.GetConnectionState() != ConnectionState::CONNECTED) {
    std::cerr << "[ERROR] Not connected. State: "
              << static_cast<int>(sdk_client.GetConnectionState()) << std::endl;
    return EXIT_FAILURE;
  }

  // Execute IMU data subscription demonstration
  DemoSensorData(*humanoid);

  // Clean up and exit
  std::cout << "\n[SHUTDOWN] Disconnecting..." << std::endl;
  {
    std::unique_lock<std::mutex> lock(g_connect_mtx);
    sdk_client.Disconnect(false, [](const std::error_code& ec) {
      std::unique_lock<std::mutex> lock(g_connect_mtx);
      if (ec) {
        std::cerr << "[ERROR] Disconnect failed: " << ec.message() << std::endl;
      } else {
        std::cout << "[SHUTDOWN] ✓ Disconnected" << std::endl;
      }
      g_connect_cv.notify_one();
    });

    auto status = g_connect_cv.wait_for(lock, std::chrono::seconds(3));
    if (status == std::cv_status::timeout) {
      std::cerr << "[WARN] Disconnect timeout" << std::endl;
    }
  }

  std::cout << "[SHUTDOWN] ✓ Exited cleanly" << std::endl;
  return EXIT_SUCCESS;
}
