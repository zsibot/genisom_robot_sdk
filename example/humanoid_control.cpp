/**
 * @file humanoid_control.cpp
 * @brief Robot SDK Interactive Humanoid Control Example
 *
 * This example demonstrates the humanoid robot control functionality:
 * - Stand up / Walk / Passive pose control
 * - Speed level adjustment
 * - Soft emergency stop / recover
 * - Asynchronous connection management
 *
 * Applicable scenarios:
 * - Remote humanoid robot teleoperation
 * - Feature testing and debugging
 * - SDK API feature demonstration
 */

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <csignal>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>

#include "robot_sdk/humanoid_handler.hpp"

using namespace robot_sdk;

// Global control flags
static std::atomic<bool> g_running{true};

// Synchronization primitives
static std::mutex g_connect_mtx;
static std::condition_variable g_connect_cv;

// Signal handler function
void SignalHandler(int signal) {
  std::cout << "\n[INFO] Received signal " << signal << ", shutting down..."
            << std::endl;
  g_running = false;
}

/**
 * @brief Humanoid Handler Data Callback - inherits from IHumanoidDataCallback
 */
class HumanoidDataCallback : public IHumanoidDataCallback {
 public:
  void OnRobotStateData(const RobotState& data) override {
    std::cout << "[DATA] Robot state: status="
              << static_cast<int>(data.machine_status)
              << ", motion=" << static_cast<int>(data.motion_status)
              << ", speed level=" << static_cast<int>(data.speed_level)
              << std::endl;
  }
};

/**
 * @brief Humanoid Handler Control Callback - inherits from
 * IHumanoidControlCallback
 */
class HumanoidControlCallback : public IHumanoidControlCallback {
 public:
  void OnSoftEmergencyStop() override {
    std::cout << "[HANDLER_CTRL] ✓ Soft Emergency Stop" << std::endl;
  }

  void OnSoftEmergencyRecover() override {
    std::cout << "[HANDLER_CTRL] ✓ Soft Emergency Recover" << std::endl;
  }

  void OnStandUp() override {
    std::cout << "[HANDLER_CTRL] ✓ Stand Up" << std::endl;
  }

  void OnWalk() override {
    std::cout << "[HANDLER_CTRL] ✓ Walk" << std::endl;
  }

  void OnPassive() override {
    std::cout << "[HANDLER_CTRL] ✓ Passive" << std::endl;
  }

  void OnSpeed(int speed_level) override {
    std::cout << "[HANDLER_CTRL] ✓ Speed Level: " << speed_level << std::endl;
  }
};

/**
 * @brief Print control help information
 */
void PrintHelp() {
  std::cout << "\n========== Humanoid Control Commands ==========" << std::endl;
  std::cout << "[Pose]     s:StandUp  w:Walk  p:Passive" << std::endl;
  std::cout << "[Speed]    1:Low  2:Medium  3:High" << std::endl;
  std::cout << "[Velocity] W:Forward  S:Backward  A:Left  D:Right (m/s)"
            << std::endl;
  std::cout << "           [:Yaw Left  ]:Yaw Right (rad/s)" << std::endl;
  std::cout << "[System]   e:EmergencyStop  r:EmergencyRecover" << std::endl;
  std::cout << "[General]  o:Status(Callback)  h:Help  q:Quit" << std::endl;
  std::cout << "===============================================\n" << std::endl;
}

// HumanoidHandler command handler function type
using CommandHandler = std::function<void(HumanoidHandler&)>;

/**
 * @brief Create keyboard command handler mapping table for HumanoidHandler
 * @param handler HumanoidHandler reference
 * @return Command mapping table
 */
std::map<char, CommandHandler> CreateCommandTable(HumanoidHandler& handler) {
  return {
      // ============ Pose Control ============
      {'s', [](HumanoidHandler& h) { h.StandUp(); }},
      {'w', [](HumanoidHandler& h) { h.Walk(); }},
      {'p', [](HumanoidHandler& h) { h.Passive(); }},

      // ============ Speed Control ============
      {'1', [](HumanoidHandler& h) { h.SetSpeed(1); }},  // Low
      {'2', [](HumanoidHandler& h) { h.SetSpeed(2); }},  // Medium
      {'3', [](HumanoidHandler& h) { h.SetSpeed(3); }},  // High

      // ============ System Control ============
      {'e',
       [](HumanoidHandler& h) {  // Soft emergency stop
         h.SoftEmergencyStop();
       }},
      {'r',
       [](HumanoidHandler& h) {  // Soft emergency recover
         h.SoftEmergencyRecover();
       }},

      // ============ Velocity Control ============
      // 大写区分于小写姿态键；fire-and-forget 无应答回调。
      {'W',
       [](HumanoidHandler& h) {  // Forward +0.5 m/s
         h.MoveVelocity(0.5f, 0.0f, 0.0f);
       }},
      {'S',
       [](HumanoidHandler& h) {  // Backward -0.5 m/s
         h.MoveVelocity(-0.5f, 0.0f, 0.0f);
       }},
      {'A',
       [](HumanoidHandler& h) {  // Left +0.25 m/s
         h.MoveVelocity(0.0f, 0.25f, 0.0f);
       }},
      {'D',
       [](HumanoidHandler& h) {  // Right -0.25 m/s
         h.MoveVelocity(0.0f, -0.25f, 0.0f);
       }},
      {'[',
       [](HumanoidHandler& h) {  // Yaw left +0.5 rad/s
         h.MoveVelocity(0.0f, 0.0f, 0.5f);
       }},
      {']',
       [](HumanoidHandler& h) {  // Yaw right -0.5 rad/s
         h.MoveVelocity(0.0f, 0.0f, -0.5f);
       }},

      // ============ Others ============
      {'o', [](HumanoidHandler&) {}},  // Status placeholder
      {'h', [](HumanoidHandler&) { PrintHelp(); }},  // Help

      // ============ Others ============
      {'\n', [](HumanoidHandler&) {}},  // Enter (no-op)
  };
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
  std::cout << "  Robot SDK Interactive Humanoid Demo" << std::endl;
  std::cout << "========================================" << std::endl;
  std::cout << "Target: " << ip << ":" << port << std::endl;
  std::cout << "========================================\n" << std::endl;

  // Initialize SDK client
  SDKClient sdk_client;
  auto humanoid = sdk_client.GetHumanoidHandler();

  // Set callbacks
  auto humanoid_data_cb = std::make_shared<HumanoidDataCallback>();
  auto humanoid_ctrl_cb = std::make_shared<HumanoidControlCallback>();
  humanoid->SetDataCallback(humanoid_data_cb);
  humanoid->SetControlCallback(humanoid_ctrl_cb);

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

  // Print device information cached from the handshake
  const auto device_info = sdk_client.GetDeviceInfo();
  std::cout << "[INFO] Device Type: "
            << robot_sdk::DeviceTypeName(device_info.device_type) << std::endl;
  std::cout << "[INFO] Device SN: " << device_info.sn << "\n" << std::endl;

  // Print control help
  PrintHelp();

  // Create command mapping table
  auto command_table = CreateCommandTable(*humanoid);

  // Main control loop
  std::cout << "[READY] Waiting for commands...\n" << std::endl;
  while (g_running) {
    char c = std::getchar();

    // Quit command
    if (c == 'q' || c == 'Q') {
      std::cout << "[INFO] Quit command received" << std::endl;
      break;
    }

    // Find and execute command
    auto it = command_table.find(c);
    if (it != command_table.end()) {
      try {
        it->second(*humanoid);
      } catch (const std::exception& e) {
        std::cerr << "[ERROR] Command execution failed: " << e.what()
                  << std::endl;
      }
    } else if (c != '\n') {
      // Unrecognized command (ignore newline)
      std::cout << "[WARN] Unknown command: '" << c << "' (Press H for help)"
                << std::endl;
    }
  }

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
