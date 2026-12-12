# 中狗 M1 Ultra 双目 NV12 相机输出

## 适用范围

本文适用于以下机型：

```text
产品名称：中狗 M1 Ultra
协议设备类型：ZSM-1-Ultra
中文描述：中狗轮足环视版
```

M1 Ultra 提供前、后两路双目相机输出：

| 输出名称 | ROS 2 Topic | 用途 |
| --- | --- | --- |
| `front_stereo` | `/front_stereo_camera/nv12` | 前方双目相机 NV12 图像 |
| `rear_stereo` | `/rear_stereo_camera/nv12` | 后方双目相机 NV12 图像 |

这两路输出通过 ROS 2 发布，不通过 `SDKClient` 的图像 API 获取。应用应在机器人
ROS 2 环境中直接订阅对应 Topic。

## 数据类型

两路 Topic 使用标准 ROS 2 图像消息：

```text
sensor_msgs/msg/Image
```

常用消息字段：

| 字段 | 说明 |
| --- | --- |
| `header.stamp` | 图像采集或发布时间戳 |
| `header.frame_id` | 当前图像所属相机坐标系，以设备实际发布为准 |
| `height` | 图像高度，单位：像素 |
| `width` | 图像宽度，单位：像素 |
| `encoding` | 图像编码，NV12 输出应为 `nv12` |
| `is_bigendian` | 字节序标记 |
| `step` | 每一行 Y 分量的字节跨度 |
| `data` | 完整 NV12 图像数据 |

> `encoding`、宽高、频率和 `frame_id` 应以设备实际发布内容为准。订阅端应先检查
> `encoding == "nv12"`，不要只根据 Topic 名称假设数据格式。

## 确认设备输出

在机器人 ROS 2 环境中执行：

```bash
ros2 topic list -t | grep -E 'front_stereo_camera/nv12|rear_stereo_camera/nv12'
```

预期可以看到：

```text
/front_stereo_camera/nv12 [sensor_msgs/msg/Image]
/rear_stereo_camera/nv12 [sensor_msgs/msg/Image]
```

查看单个 Topic 的消息类型、发布者和 QoS：

```bash
ros2 topic info -v /front_stereo_camera/nv12
ros2 topic info -v /rear_stereo_camera/nv12
```

检查帧率：

```bash
ros2 topic hz /front_stereo_camera/nv12
ros2 topic hz /rear_stereo_camera/nv12
```

检查图像元数据：

```bash
ros2 topic echo --once /front_stereo_camera/nv12 --field width
ros2 topic echo --once /front_stereo_camera/nv12 --field height
ros2 topic echo --once /front_stereo_camera/nv12 --field encoding
ros2 topic echo --once /front_stereo_camera/nv12 --field step
```

前后相机分别检查，不要假设两路使用完全相同的尺寸或发布频率。

## NV12 数据布局

ROS 2 的标准 NV12 名称是：

```text
nv12
```

NV12 是 4:2:0 semi-planar 格式：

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

紧凑排列时：

```text
Y plane size  = width * height
UV plane size = width * height / 2
total size    = width * height * 3 / 2
step          = width
```

实际使用时必须读取消息中的 `step`，不能始终假定 `step == width`。如果设备存在
行对齐或 padding，每一行 Y 数据之间可能存在额外字节。

## 订阅示例

### C++ 最小订阅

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

    // msg.data stores packed NV12. For padded rows, use msg.step instead of
    // assuming each Y row is exactly msg.width bytes.
  }

  rclcpp::Subscription<sensor_msgs::msg::Image>::SharedPtr front_sub_;
  rclcpp::Subscription<sensor_msgs::msg::Image>::SharedPtr rear_sub_;
};
```

如果发布端使用不同 QoS，应以 `ros2 topic info -v` 的结果为准，并保证订阅端 QoS
与发布端兼容。对于相机图像，常见选择是 `SensorDataQoS`。

### Python NV12 转 RGB

以下示例适用于 `step == width` 的紧凑 NV12 数据：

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

存在行 padding 时，应根据 `msg.step` 分别计算 Y 和 UV 平面，不要直接调用上面的
紧凑布局示例。

## 前后相机使用建议

- 前、后 Topic 独立订阅，不保证两个 Topic 到达应用时完全同步。
- 如果业务需要前后帧配对，应使用 `header.stamp` 进行时间同步，不能只按回调到达顺序配对。
- 如需双目匹配、深度或避障，应进一步使用相机内外参；本文只说明图像 Topic 和数据格式。
- 记录或处理 NV12 时优先保留原始数据，显示前再转换为 RGB/BGR，避免重复转换。
- 高帧率、高分辨率场景应控制回调队列长度，避免图像消息积压导致延迟持续增长。

## 常见问题

### `ros2 topic list` 看不到 NV12 Topic

检查：

1. 机器人是否为 `ZSM-1-Ultra`；
2. 相机节点是否启动；
3. 当前软件版本是否启用 NV12 输出；
4. `ROS_DOMAIN_ID`、RMW 实现和网络发现是否与机器人一致。

### Topic 存在但没有数据

检查：

1. `ros2 topic info -v` 是否存在发布者；
2. 订阅端 QoS 是否与发布端兼容；
3. 相机设备是否正常打开；
4. 机器人相机节点日志是否报告帧超时或设备错误。

### 图像颜色异常

检查：

1. `encoding` 是否为 `nv12`；
2. Y 平面和 UV 平面偏移是否正确；
3. 是否错误地把 `step` 当成 `width`；
4. 是否把 NV12 当成 I420、YUYV 或 RGB 解码。

### 前后相机尺寸不同

前、后相机是独立输出，不要求分辨率、帧率或 `frame_id` 相同。应用不能共用一套
固定尺寸假设，应从每条消息的 `width`、`height`、`step` 和 `encoding` 动态判断。

