#pragma once

#include <functional>
#include <memory>
#include <string>
#include <system_error>

#include "robot_sdk/sdk_connection.hpp"
#include "robot_sdk/sdk_error.hpp"
#include "robot_sdk/sdk_export.hpp"
#include "robot_sdk/sdk_type.hpp"

namespace robot_sdk {

class DogHandler;
class HumanoidHandler;

/**
 * @brief SDKClient provides connection, disconnection, and command transmission
 * interfaces.
 */
class ROBOT_EXPORT_API SDKClient {
 public:
  using ConnectHandler = std::function<void(const std::error_code&)>;
  using DisConnectHandler = std::function<void(const std::error_code&)>;
  using ErrorHandler = std::function<void(const std::error_code&)>;
  using ConnectionStateHandler =
      std::function<void(const ConnectionStateEvent&)>;
  using WriteHandler = std::function<void(const std::error_code&, std::size_t)>;

  SDKClient(
      ErrorHandler error_callback = [](const std::error_code&) {},
      ConnectionConfig connection_config = ConnectionConfig(),
      TransportProtocol type = TransportProtocol::Udp);
  ~SDKClient();

  std::error_code Connect(
      std::string ip, std::string port, bool block = false,
      ConnectHandler handler = [](const std::error_code&) {});

  std::error_code Disconnect(
      bool block = false,
      DisConnectHandler handler = [](const std::error_code&) {});

  bool IsConnected() const;

  ConnectionState GetConnectionState() const;

  /// @brief Register a lightweight state transition callback.
  ///
  /// The callback runs serially on an existing SDK control thread. It must not
  /// block, call synchronous SDK APIs, or perform time-consuming work.
  void SetConnectionStateHandler(ConnectionStateHandler handler);

  const std::string& Version() const;

  const std::string& ProtocolVersion() const;

  const std::string& SystemVersion() const;

  DeviceInfo GetDeviceInfo() const;

  std::shared_ptr<DogHandler> GetDogHandler();

  std::shared_ptr<HumanoidHandler> GetHumanoidHandler();

 private:
  SDKClient(const SDKClient&) = delete;
  SDKClient& operator=(const SDKClient&) = delete;

 public:
  class Impl;

 private:
  std::shared_ptr<Impl> pImpl_;
};

}  // namespace robot_sdk
