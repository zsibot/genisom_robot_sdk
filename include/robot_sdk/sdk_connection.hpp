
#pragma once
#include <cstdint>
#include <string>
#include <system_error>

namespace robot_sdk {
/// @brief Connection state enumeration.
enum class ConnectionState : uint8_t {
  DISCONNECTING = 0,  ///< Disconnecting.
  DISCONNECTED = 1,   ///< Disconnected.
  CONNECTING = 2,     ///< Connecting.
  HANDSHAKING = 3,    ///< Handshaking.
  CONNECTED = 4,      ///< Connected.
  RECONNECTING = 5,   ///< Reconnecting.
};

/// @brief Reason associated with a connection state transition.
enum class ConnectionTransitionReason : uint8_t {
  CONNECT = 0,
  SESSION_HEALTH_TIMEOUT,
  SESSION_RECOVERY_STARTED,
  SESSION_RECOVERY_ATTEMPT,
  SESSION_RECOVERY_SUCCEEDED,
  SESSION_RECOVERY_FAILED,
  TRANSPORT_RECOVERY_STARTED,
  TRANSPORT_RECOVERY_SUCCEEDED,
  TRANSPORT_RECOVERY_FAILED,
  USER_DISCONNECT,
};

/// @brief Snapshot delivered when the SDK connection state changes.
struct ConnectionStateEvent {
  ConnectionState old_state = ConnectionState::DISCONNECTED;
  ConnectionState new_state = ConnectionState::DISCONNECTED;
  ConnectionTransitionReason reason =
      ConnectionTransitionReason::USER_DISCONNECT;
  uint32_t recovery_attempt = 0;
  uint32_t recovery_max_attempts = 0;
  std::string detail;
  std::error_code error;
};

struct SessionRecoveryConfig {
  /// Recover a logically invalid session by re-handshaking on the current
  /// transport. This is independent from transport auto-reconnection.
  bool enabled = true;
  /// Maximum RobotState age before a connected session is considered unhealthy.
  /// Also bounds the wait for a fresh RobotState after transport reconnect ACK.
  /// Minimum: 500ms.
  int state_timeout_ms = 2800;
  /// Maximum re-handshake attempts in one recovery episode.
  /// Minimum: 1.
  int max_attempts = 4;
  /// Delay between re-handshake attempts.
  /// Minimum: 1ms.
  int retry_interval_ms = 500;
  /// Overall budget for indeterminate recovery. Explicit handshake rejection is
  /// bounded by max_attempts instead.
  /// Minimum: 1ms.
  int max_duration_ms = 5000;
};

struct ConnectionConfig {
  // Connection configuration.
  int connect_timeout_ms = 5000;  ///< Connection timeout in milliseconds.
                                  ///< Minimum: 500ms. Default: 5000ms.

  // Reconnection configuration.
  bool auto_reconnect =
      false;  ///< Whether to enable auto-reconnection. Default: false.
  int reconnect_interval_ms = 1000;  ///< Reconnection interval in milliseconds.
                                     ///< Minimum: 500ms. Default: 1000ms.

  /// Logical session recovery policy. auto_reconnect only controls transport
  /// reconstruction.
  SessionRecoveryConfig session_recovery;
};
}  // namespace robot_sdk
