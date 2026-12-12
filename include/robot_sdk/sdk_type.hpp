#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>
namespace robot_sdk {

enum class TransportProtocol { WebSocket, Udp };

/// @brief Robot model reported by the handshake.
enum class DeviceType : uint8_t {
  UNKNOWN = 0,
  M1 = 1,
  M1F = 2,
  M1_PRO = 3,
  M1F_PRO = 4,
  M1_ULTRA = 5,
  M1F_ULTRA = 6,
  M1_AIR = 7,
  M1F_AIR = 8,
  L2 = 9,
  L2_ULTRA = 10,
  L2F = 11,
  L2F_ULTRA = 12,
  HUMANOID = 13,
};

/// @brief Returns a stable, human-readable name for a device type.
inline constexpr const char* DeviceTypeName(DeviceType type) noexcept {
  switch (type) {
    case DeviceType::M1:
      return "M1";
    case DeviceType::M1F:
      return "M1F";
    case DeviceType::M1_PRO:
      return "M1-Pro";
    case DeviceType::M1F_PRO:
      return "M1F-Pro";
    case DeviceType::M1_ULTRA:
      return "M1-Ultra";
    case DeviceType::M1F_ULTRA:
      return "M1F-Ultra";
    case DeviceType::M1_AIR:
      return "M1-Air";
    case DeviceType::M1F_AIR:
      return "M1F-Air";
    case DeviceType::L2:
      return "L2";
    case DeviceType::L2_ULTRA:
      return "L2-Ultra";
    case DeviceType::L2F:
      return "L2F";
    case DeviceType::L2F_ULTRA:
      return "L2F-Ultra";
    case DeviceType::HUMANOID:
      return "Humanoid";
    case DeviceType::UNKNOWN:
    default:
      return "UNKNOWN";
  }
}

/// @brief Device information returned by the handshake response.
struct DeviceInfo {
  /// @brief Device type used for device-specific capability adaptation.
  DeviceType device_type = DeviceType::UNKNOWN;
  /// @brief Robot serial number.
  std::string sn;
};

/// @brief Fault codes reported by the robot diagnostic system.
/// Encoding: 0x00CCLIII, where CC is the category, L is the severity
/// (0=WARN, 1=ERROR, 2=FATAL_ERROR), and III is the category-local index.
enum class FaultCode : int32_t {
  Unknown = 0,

  // RobotState (0x10).
  SystemOptNodeLifecycleError = 0x00100000,
  MotionStateFallError = 0x00100001,
  SystemKeyNodeLifecycleError = 0x00101000,
  SystemClockSanityError = 0x00102000,

  // Sensor (0x11).
  IMUDataNotUpdated = 0x00111000,
  IMUCrcError = 0x00111001,
  IMUConnectError = 0x00112000,

  // Actuator (0x12).
  ActuatorOverTempWarn = 0x00120000,
  ActuatorOffline = 0x00121000,
  ActuatorDisabled = 0x00121001,
  ActuatorTimeout = 0x00121002,
  ActuatorOverVoltage = 0x00121003,
  ActuatorUndervolt = 0x00121004,
  ActuatorOverCurrent = 0x00121005,
  ActuatorOverSpeed = 0x00121006,
  ActuatorOverheat = 0x00121007,
  ActuatorOverTempProtect = 0x00121008,
  ActuatorDCOverVoltage = 0x00121009,
  ActuatorEncoderError = 0x00122000,

  // PowerControl (0x13).
  PowerControlOffline = 0x00131000,
  PowerControlPowerEmpty = 0x00131001,

  // CAN (0x14).
  CANBroken = 0x00141000,

  // System warnings (0x15, L=0).
  SystemMcBoardMemoryUsageWarn = 0x00150000,
  SystemMcBoardCpuUsageWarn = 0x00150001,
  SystemMcBoardCpuUsageDataUnavailable = 0x00150002,
  SystemMcBoardCpuCoreUsageDataUnavailable = 0x00150003,
  SystemMcBoardCpuTemperatureWarn = 0x00150004,
  SystemMcBoardCpuTemperatureDataUnavailable = 0x00150005,
  SystemMcBoardCpuFrequencyLowWarn = 0x00150006,
  SystemMcBoardCpuFrequencyDataUnavailable = 0x00150007,
  SystemAlgBoardMemoryUsageWarn = 0x00150008,
  SystemAlgBoardMemoryDataUnavailable = 0x00150009,
  SystemAlgBoardCpuUsageWarn = 0x0015000A,
  SystemAlgBoardCpuUsageDataUnavailable = 0x0015000B,
  SystemAlgBoardCpuCoreUsageDataUnavailable = 0x0015000C,
  SystemAlgBoardCpuTemperatureWarn = 0x0015000D,
  SystemAlgBoardCpuTemperatureDataUnavailable = 0x0015000E,
  SystemAlgBoardCpuFrequencyLowWarn = 0x0015000F,
  SystemAlgBoardCpuFrequencyDataUnavailable = 0x00150010,
  SystemCalibrationFileMissing = 0x00150011,

  // System errors (0x15, L=1).
  SystemMcBoardMemoryUsageError = 0x00151000,
  SystemMcBoardMemoryDataUnavailable = 0x00151001,
  SystemMcBoardCpuUsageError = 0x00151002,
  SystemMcBoardCpuTemperatureError = 0x00151003,
  SystemMcBoardCpuFrequencyLowError = 0x00151004,
  SystemAlgBoardMemoryUsageError = 0x00151005,
  SystemAlgBoardCpuUsageError = 0x00151006,
  SystemAlgBoardCpuTemperatureError = 0x00151007,
  SystemAlgBoardCpuFrequencyLowError = 0x00151008,
};

enum class FaultLevel {
  Unknown = 0,
  FatalError,
  Error,
  Warn,
};

/// @brief Fault data structure.
struct FaultData {
  /// @brief Fault code reported by the robot.
  FaultCode code;
  /// @brief Fault level.
  FaultLevel level;
  /// @brief Fault message.
  std::string message;
};
using FaultDatas = std::vector<FaultData>;

/// @brief IMU data structure.
struct ImuData {
  /// @brief Accelerometer: x, y, z axes.
  float acc_x, acc_y, acc_z;
  /// @brief Gyroscope: x, y, z axes.
  float gyro_x, gyro_y, gyro_z;
  /// @brief Quaternion: x, y, z, w components.
  float quat_x, quat_y, quat_z, quat_w;
};

enum class PowerSupplyStatus {
  /// @brief Power supply status unknown.
  UNKNOWN = 0,
  /// @brief Charging.
  CHARGING = 1,
  /// @brief Discharging.
  DISCHARGING = 2,
  /// @brief Fully charged.
  FULL = 4,
};

struct BatteryData {
  /// @brief Battery 1 charge capacity.
  float power1;
  /// @brief Battery 2 charge capacity.
  float power2;
  /// @brief Battery 1 present.
  bool present1;
  /// @brief Battery 2 present.
  bool present2;
  /// @brief Battery 1 voltage (V).
  float voltage1;
  /// @brief Battery 2 voltage (V).
  float voltage2;
  /// @brief Battery 1 temperature.
  float temperature1;
  /// @brief Battery 2 temperature.
  float temperature2;
  /// @brief Battery 1 current (A).
  float current1;
  /// @brief Battery 2 current (A).
  float current2;
  /// @brief Battery 1 power supply status.
  PowerSupplyStatus power_supply_status1;
  /// @brief Battery 2 power supply status.
  PowerSupplyStatus power_supply_status2;
};

/// @brief Light intensity (illuminance) data.
struct LuxData {
  /// @brief Light intensity value (lux).
  float lux;
};

/// @brief Fill light status.
enum class FillLightStatus {
  /// @brief Unknown status.
  FILL_LIGHT_STATUS_UNKNOWN = 0,
  /// @brief Fill light on.
  FILL_LIGHT_STATUS_ON,
  /// @brief Fill light off.
  FILL_LIGHT_STATUS_OFF,
};

/// @brief Speed level.
enum class SpeedLevel {
  /// @brief Unknown speed level.
  SPEED_LEVEL_UNKNOWN = 0,
  /// @brief Low speed.
  SPEED_LEVEL_SLOW,
  /// @brief Medium speed.
  SPEED_LEVEL_MEDIUM,
  /// @brief High speed.
  SPEED_LEVEL_HIGH,
};

/// @brief Emergency stop status.
enum class EmergencyStatus {
  /// @brief Unknown status.
  EMERGENCY_STATUS_UNKNOWN = 0,
  /// @brief Emergency stop released.
  EMERGENCY_STATUS_RECOVER,
  /// @brief Emergency stop activated.
  EMERGENCY_STATUS_STOP,
};

/// @brief Robot head direction.
enum class HeadDirection {
  /// @brief Unknown direction.
  HEAD_DIRECTION_UNKNOWN = 0,
  /// @brief Head is at the head position.
  HEAD_DIRECTION_HEAD,
  /// @brief Tail is at the head position.
  HEAD_DIRECTION_TAIL,
};

/// @brief Motion state.
enum class MotionStatus {
  /// @brief Unknown state.
  MOTION_STATUS_UNKNOWN = 0,
  /// @brief Standing.
  MOTION_STATUS_STAND_UP,
  /// @brief Walk
  MOTION_STATUS_WALK,
  /// @brief Balance stand.
  MOTION_STATUS_BALANCE_STAND,
  /// @brief Lying down.
  MOTION_STATUS_LIE_DOWN,
  /// @brief Crawling.
  MOTION_STATUS_CRAWL,
  /// @brief Crawling walk.
  MOTION_STATUS_CRAWL_WALK,
  /// @brief Locked.
  MOTION_STATUS_LOCKED,
  /// @brief Climbing high platform state.
  MOTION_STATUS_CLIMB,
  /// @brief Stair-climbing state.
  MOTION_STATUS_STAIR,
  /// @brief Slim (body compress) state.
  MOTION_STATUS_SLIM,
  /// @brief Gait state.
  MOTION_STATUS_GAIT,
  /// @brief PosControl state.
  MOTION_STATUS_POS_CONTROL = 13,
  /// @brief SameKnee Walk state.
  MOTION_STATUS_SK_WALK,
  /// @brief Sand posture state.
  MOTION_STATUS_SAND,
};

enum class MachineStatus {
  UNKNOWN = 0,
  IDLE = 1,
  REMOTE = 2,
  OTA = 3,
  RECHARGE = 4,
  MAPPING = 5,
  NAVIGATION = 6,
  SAFETY = 7,
  SELFTEST = 8,
  SOFT_SHUTDOWN = 9,
  SILENCE = 10,
  FOLLOW = 11,
  TRACK = 12,
  UNDOCK = 13,
  DOCK_CALIBRATION = 14,
  ESTOP = 15,
  FALL = 16,
  LOCAL_REMOTE = 17,
  LOW_LEVEL = 18,
};

enum class CtrlSource {
  CTRL_SOURCE_UNKNOWN = 0,
  CTRL_SOURCE_APP = 1,
  CTRL_SOURCE_SDK = 2,
  CTRL_SOURCE_OTHER = 3,
};

enum class TaskType {
  UNKNOWN = 0,
  SCAN_QR = 1,
  MAPPING = 2,
  NAV = 3,
  RECHARGING = 4,
  UNDOCK = 5,
  UWB_FOLLOW = 6,
  VISUAL_TRACK = 7,
};

enum class TaskStatus {
  UNKNOWN = 0,
  STARTING = 1,
  RUNNING = 2,
  SUCCESS = 3,  // Final state
  FAILURE = 4,  // Final state
  STOPPED = 5,  // Final state
};

enum class PeripheralPower {
  UNKNOWN = 0,
  M1_48V = 1,
  M1_24V = 2,
  M1_12V = 3,
  L2_24V = 4,
  L2_AVIA = 5,
};

enum class LedId {
  UNKNOWN = 0,
  ALL,
  FRONT,
  BACK,
};

enum class LedEffect {
  UNKNOWN = 0,
  OFF,
  ON,
  BREATH,
  BLINK,
  BLINK_TRANSIENT,
};

struct LedColor {
  uint8_t r = 0;
  uint8_t g = 0;
  uint8_t b = 0;
  uint8_t a = 0;
};

struct LedCommand {
  LedId id = LedId::UNKNOWN;
  LedEffect effect = LedEffect::UNKNOWN;
  LedColor color;
  uint32_t duration_ms = 0;
};

struct LedCommandAck {
  LedId id;
  LedEffect effect;
  LedColor color;
  uint32_t duration_ms;
};

struct LedAutoModeAck {
  /// @brief true = auto mode, false = manual mode.
  bool auto_mode;
};

/// @brief Velocity information.
struct Speed {
  /// @brief Forward/backward velocity.
  double line;
  /// @brief Left/right lateral velocity.
  double translation;
  /// @brief Rotation velocity (angular velocity).
  double angle;
};

/// @brief Robot state information.
struct RobotState {
  /// @brief Head angle.
  double head_angle;

  /// @brief Front fill light status.
  FillLightStatus front_fill_light;

  /// @brief Back fill light status.
  FillLightStatus back_fill_light;

  /// @brief Auto mode light enabled.
  bool auto_mode_light;

  /// @brief Obstacle avoidance enabled.
  bool obstacle_avoidance;

  /// @brief Charging pile connected.
  bool charging_pile_connected;

  /// @brief Current speed level.
  SpeedLevel speed_level;

  /// @brief Software emergency stop status.
  EmergencyStatus software_emergency_status;

  /// @brief Hardware emergency stop status.
  EmergencyStatus hardware_emergency_status;

  /// @brief Current head direction.
  HeadDirection head_direction;

  /// @brief Motion state.
  MotionStatus motion_status;

  /// @bried Machine status.
  MachineStatus machine_status;

  /// @brief Battery data.
  BatteryData battery;

  /// @brief Current velocity.
  Speed speed;

  /// @brief Cumulative mileage data.
  float mile_data;

  /// @brief Joint temperature map (joint name to temperature).
  std::unordered_map<std::string, double> joint_temps;

  /// @brief Control source.
  CtrlSource control_source;
};

/// @brief Motion control data information.
struct MotionData {
  /// ---Motion state information---

  /// @brief Quaternion [w, x, y, z].
  float quat[4];

  /// @brief Velocity in world coordinate system [x, y, z] (m/s).
  float v_world[3];

  /// @brief Position in world coordinate system [x, y, z] (m).
  float position[3];

  /// @brief Angular velocity in world coordinate system [x, y, z] (rad/s).
  float omega_world[3];

  /// @brief Velocity in body coordinate system [x, y, z] (m/s).
  float v_body[3];

  /// @brief Angular velocity in body coordinate system [x, y, z] (rad/s).
  float omega_body[3];

  /// @brief Timestamp of the motion data. Unit: nanoseconds (ns).
  uint64_t time_stamp;
};

/// @brief Speed report data information.
struct SpeedData {
  /// @brief Forward/backward velocity (m/s)
  float x;

  /// @brief Left/right lateral velocity (m/s)
  float y;

  /// @brief Rotation velocity (angular velocity) (rad/s)
  float yaw;
};

/// @brief Joint state data information.
struct JointStateData {
  /// @brief Joint names.
  std::vector<std::string> names;
  /// @brief Joint positions.
  std::vector<double> positions;
  /// @brief Joint velocities.
  std::vector<double> velocities;
  /// @brief Joint efforts.
  std::vector<double> efforts;
};

struct ControlLostInfo {};

struct ControlAvailableInfo {};

/// @brief Take control command acknowledgment information.
struct TakeControlAck {
  /// @brief Success status: 0 = success, non-zero = failure.
  uint32_t error_code;
  /// @brief Failure reason description.
  std::string reason;
};

/// @brief Release control command acknowledgment information.
struct ReleaseControlAck {
  /// @brief Success status: 0 = success, non-zero = failure.
  uint32_t error_code;
  /// @brief Failure reason description.
  std::string reason;
};

/// @brief Camera bitrate configuration command.
/// Protocol: type=1019, data.target=805.
struct CameraBitrateCmd {
  /// @brief Camera name: "camera_front" for front camera, "camera_back" for
  /// back camera.
  std::string camera_name;
  /// @brief Camera bitrate in bps (bit/s). Range: 50000-100000000.
  uint32_t camera_bps = 0;
};

/// @brief Camera bitrate configuration acknowledgment information.
/// Protocol: type=1019, data.target=805; camera_bps is device-returned value.
struct CameraBitrateAck {
  /// @brief Camera name: "camera_front" for front camera, "camera_back" for
  /// back camera.
  std::string camera_name;
  /// @brief Camera bitrate in bps (bit/s). Range: 50000-100000000.
  uint32_t camera_bps = 0;
};

/// @brief A BLE charging dock discovered by protocol type 1018.
struct DockScanDevice {
  std::string name;
  std::string address;
  int16_t rssi = 0;
  bool connectable = false;
  std::vector<std::string> service_uuids;
};

/// @brief Charging dock scan result pushed by protocol type 1018.
struct DockScanResult {
  int32_t code = 0;
  bool accepted = true;
  bool scan_active = false;
  std::vector<DockScanDevice> devices;
  uint64_t updated_at_ms = 0;
};

/// @brief Parameters for connecting to a charging dock.
/// Additional protocol options can be added here without changing the
/// SDKClient::ConnectDock call shape.
struct DockConnectConfig {
  /// @brief Target charging dock BLE MAC address.
  std::string address;
};

/// @brief Acknowledgment for charging dock connect/disconnect (type 1022).
/// accepted only means that the asynchronous operation was dispatched. The
/// final outcome is delivered by the later DockConnectionResult callback.
struct DockConnectionAck {
  int32_t code = 0;
  bool accepted = false;
  uint32_t error_code = 0;
  std::string error_message;
};

/// @brief Current charging dock state returned by protocol type 1023.
struct DockInfo {
  int32_t code = 0;
  std::string ble_address;
  std::string name;
  bool dock_connected = false;
  bool has_contact = false;
  bool charging_active = false;
  bool light_switch_status = false;
  uint8_t fill_light_brightness = 0;
  std::string dock_sn;
  std::string dock_version;
  uint32_t error_code = 0;
  std::string error_message;
  bool auto_fill_light_enabled = false;
};

/// @brief Final charging dock connection result pushed by type 1024.
struct DockConnectionResult {
  int32_t code = 0;
  bool success = false;
  uint32_t error_code = 0;
};

struct TaskStateInfo {
  /// @brief task type
  TaskType task_type;
  /// @brief task status
  TaskStatus task_status;
  /// @brief reserve
  std::string phase;
  /// @brief error code
  uint32_t error_code;  // 0 = success, non-zero = failure
};

struct PowerCtrlCfg {
  /// @brief Peripheral power type.
  PeripheralPower power = PeripheralPower::UNKNOWN;
  /// @brief Enable or disable the power.
  bool enable = false;
};

struct PowerCtrlAck {
  /// @brief Peripheral power type.
  PeripheralPower power;
  /// @brief Enable or disable the power.
  bool enable;
};

struct PosControlCmd {
  float x = 0.0f;      // x position in meters
  float y = 0.0f;      // y position in meters
  float z = 0.0f;      // z position in meters
  float roll = 0.0f;   // roll angle in radians
  float pitch = 0.0f;  // pitch angle in radians
  float yaw = 0.0f;    // yaw angle in radians
};

/// @brief 关节控制目标(lowlevel 关节通道)
struct JointControlTarget {
  std::string joint_name;  // 关节名 ASCII 编码,最长 30 字节,超长视为非法
  float position;          // 目标位置 rad
  float velocity;          // 目标速度 rad/s
  float effort;            // 前馈力矩 N·m
  float kp;                // 位置刚度
  float kd;                // 速度阻尼
};

/// @brief V2 lowlevel 关节状态
struct LowlevelJointState {
  std::string joint_name;  // 关节名
  float position;          // 位置
  float velocity;          // 速度
  float effort;            // 力矩
  float temp;              // 电机温度
  float voltage;           // 电机电压
  int32_t enable;          // 1=使能 / 0=失能
  int32_t error;           // 错误码
};

/// @brief V2 lowlevel IMU 状态
struct LowlevelImuState {
  std::string imu_name;
  ImuData data;
};

/// @brief V2 单端口复合状态帧
struct LowlevelStateData {
  uint16_t sequence = 0;
  std::vector<LowlevelJointState> joints;
  std::vector<LowlevelImuState> imus;
};

/// @brief Static joint and IMU layout negotiated for a lowlevel session.
struct LowlevelMetadata {
  std::vector<std::string> joint_names;
  std::vector<std::string> imu_names;
};

}  // namespace robot_sdk
