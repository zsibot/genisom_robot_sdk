# M1 Ultra Stereo NV12 Camera Outputs

## Applicable Model

This document applies to:

```text
Product name: M1 Ultra
Protocol device type: ZSM-1-Ultra
Description: middle-dog wheeled-leg surround-view model
```

The M1 Ultra provides front and rear stereo camera outputs:

| Output | ROS 2 Topic | Purpose |
| --- | --- | --- |
| `front_stereo` | `/front_stereo_camera/nv12` | Front stereo camera NV12 image |
| `rear_stereo` | `/rear_stereo_camera/nv12` | Rear stereo camera NV12 image |

These outputs are published through ROS 2. They are not obtained through an
image API on `SDKClient`. Applications should subscribe to these topics directly
in the robot ROS 2 environment.

## Message Type

Both topics use the standard ROS 2 image message:

```text
sensor_msgs/msg/Image
```

Common fields:

| Field | Description |
| --- | --- |
| `header.stamp` | Capture or publication timestamp |
| `header.frame_id` | Camera coordinate frame; use the value published by the device |
| `height` | Image height in pixels |
| `width` | Image width in pixels |
| `encoding` | Image encoding; NV12 outputs should use `nv12` |
| `is_bigendian` | Byte-order flag |
| `step` | Byte stride of one Y row |
| `data` | Complete NV12 image buffer |

> Always inspect the actual published `encoding`, dimensions, rate, and
> `frame_id`. Subscribers should validate `encoding == "nv12"` rather than
> assuming the payload format from the topic name alone.

## Verify the Device Outputs

Run these commands in the robot ROS 2 environment:

```bash
ros2 topic list -t | grep -E 'front_stereo_camera/nv12|rear_stereo_camera/nv12'
```

Expected result:

```text
/front_stereo_camera/nv12 [sensor_msgs/msg/Image]
/rear_stereo_camera/nv12 [sensor_msgs/msg/Image]
```

Inspect message type, publishers, and QoS:

```bash
ros2 topic info -v /front_stereo_camera/nv12
ros2 topic info -v /rear_stereo_camera/nv12
```

Check publish rate:

```bash
ros2 topic hz /front_stereo_camera/nv12
ros2 topic hz /rear_stereo_camera/nv12
```

Inspect image metadata:

```bash
ros2 topic echo --once /front_stereo_camera/nv12 --field width
ros2 topic echo --once /front_stereo_camera/nv12 --field height
ros2 topic echo --once /front_stereo_camera/nv12 --field encoding
ros2 topic echo --once /front_stereo_camera/nv12 --field step
```

Check front and rear independently. Do not assume both outputs have identical
dimensions, rates, or frame IDs.

## NV12 Data Layout

The standard ROS 2 encoding name for NV12 is:

```text
nv12
```

NV12 is a 4:2:0 semi-planar format:

```text
┌──────────────────────────────┐
│ Y plane                      │
│ width × height bytes         │
├──────────────────────────────┤
│ UV plane                     │
│ interleaved U,V              │
│ (width / 2) × (height / 2)   │
│ each element is U then V     │
└──────────────────────────────┘
```

For a tightly packed image:

```text
Y plane size  = width * height
UV plane size = width * height / 2
total size    = width * height * 3 / 2
step          = width
```

Use the message's `step` value. Do not assume `step == width`; the device may
use row alignment or padding.

## Subscription Examples

### Minimal C++ Subscriber

```cpp
#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/image.hpp>

class StereoImageSubscriber : public rclcpp::Node {
 public:
  StereoImageSubscriber()
      : Node("m1_ultra_stereo_subscriber") {
    front_sub_ = create_subscription<sensor_msgs::msg::Image>(
        "/front_stereo_camera/nv12", rclcpp::SensorDataQoS(),
        [this](const sensor_msgs::msg::Image::SharedPtr msg) {
          HandleImage("front", *msg);
        });

    rear_sub_ = create_subscription<sensor_msgs::msg::Image>(
        "/rear_stereo_camera/nv12", rclcpp::SensorDataQoS(),
        [this](const sensor_msgs::msg::Image::SharedPtr msg) {
          HandleImage("rear", *msg);
        });
  }

 private:
  void HandleImage(const char* name, const sensor_msgs::msg::Image& msg) {
    if (msg.encoding != "nv12") {
      RCLCPP_WARN(get_logger(), "%s image encoding is %s, expected nv12",
                  name, msg.encoding.c_str());
      return;
    }

    const std::size_t y_size =
        static_cast<std::size_t>(msg.width) * msg.height;
    const std::size_t expected_size = y_size * 3 / 2;
    if (msg.data.size() < expected_size) {
      RCLCPP_WARN(get_logger(), "%s NV12 image is truncated", name);
      return;
    }

    // For padded rows, use msg.step instead of assuming each Y row is
    // exactly msg.width bytes.
  }

  rclcpp::Subscription<sensor_msgs::msg::Image>::SharedPtr front_sub_;
  rclcpp::Subscription<sensor_msgs::msg::Image>::SharedPtr rear_sub_;
};
```

If the publisher uses a different QoS profile, use `ros2 topic info -v` and
make the subscriber QoS compatible. `SensorDataQoS` is a common choice for
camera streams.

### Python NV12 to RGB

The following example requires tightly packed data where `step == width`:

```python
import cv2
import numpy as np
from sensor_msgs.msg import Image


def nv12_to_rgb(msg: Image) -> np.ndarray:
    if msg.encoding != "nv12":
        raise ValueError(f"expected nv12, got {msg.encoding}")
    if msg.step != msg.width:
        raise ValueError("this example requires tightly packed rows")
    if msg.width % 2 != 0 or msg.height % 2 != 0:
        raise ValueError("NV12 width and height must be even")

    width = msg.width
    height = msg.height
    y_size = width * height
    expected_size = y_size * 3 // 2
    if len(msg.data) < expected_size:
        raise ValueError("truncated NV12 message")

    buffer = np.frombuffer(msg.data, dtype=np.uint8)
    y_plane = buffer[:y_size].reshape(height, width)
    uv_plane = buffer[y_size:expected_size].reshape(height // 2, width // 2, 2)

    return cv2.cvtColorTwoPlane(y_plane, uv_plane, cv2.COLOR_YUV2RGB_NV12)
```

For padded rows, calculate the Y and UV plane offsets using `msg.step`; do not
use the tightly packed example directly.

## Usage Guidance

- Subscribe to the front and rear topics independently.
- The two topics are not guaranteed to reach the application in a synchronized
  callback order.
- Use `header.stamp` for front/rear frame pairing.
- Stereo matching, depth, or obstacle avoidance requires calibrated camera
  intrinsics and extrinsics; this document covers only image topics and payload
  format.
- Keep native NV12 data when recording or processing, and convert to RGB/BGR
  only for display.
- Bound callback queues for high-resolution or high-rate streams to prevent
  increasing latency.

## Troubleshooting

### NV12 topics are absent

Check:

1. The robot model is `ZSM-1-Ultra`.
2. The camera node is running.
3. The installed software version enables NV12 outputs.
4. `ROS_DOMAIN_ID`, RMW implementation, and network discovery match the robot.

### Topic exists but no data arrives

Check:

1. `ros2 topic info -v` shows a publisher.
2. Subscriber QoS is compatible with publisher QoS.
3. Camera devices opened successfully.
4. Camera-node logs do not report frame timeout or device errors.

### Colors are incorrect

Check:

1. `encoding` is `nv12`.
2. Y and UV plane offsets are correct.
3. `step` was not incorrectly treated as `width`.
4. The payload was not decoded as I420, YUYV, or RGB.

### Front and rear dimensions differ

The outputs are independent and do not need identical resolution, rate, or
`frame_id`. Read `width`, `height`, `step`, and `encoding` from every message.

