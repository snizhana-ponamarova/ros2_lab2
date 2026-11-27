#include <chrono>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <pcl/point_cloud.h>
#include <pcl/point_types.h>
#include <rclcpp/rclcpp.hpp>
#include <rclcpp/type_adapter.hpp>
#include <rclcpp_components/register_node_macro.hpp>
#include <sensor_msgs/msg/point_cloud2.hpp>
#include <sensor_msgs/point_cloud2_iterator.hpp>

using Cloud = pcl::PointCloud<pcl::PointXYZ>;
using CloudMsg = sensor_msgs::msg::PointCloud2;
using namespace std::chrono_literals;

// Адаптер для хмар точок XYZ (FLOAT32).
namespace rclcpp {
template<> struct TypeAdapter<Cloud, CloudMsg> {
    using is_specialized = std::true_type;
    using custom_type = Cloud;
    using ros_message_type = CloudMsg;

    static void convert_to_ros_message(const custom_type & source, ros_message_type & dest) {
        RCLCPP_INFO(rclcpp::get_logger("cloud_adapter"), "CONVERSION: PCL -> PointCloud2");
        dest.header.frame_id = source.header.frame_id;
        dest.header.stamp.sec = static_cast<int32_t>(source.header.stamp / 1000000);
        dest.header.stamp.nanosec = static_cast<uint32_t>(source.header.stamp % 1000000 * 1000);
        sensor_msgs::PointCloud2Modifier modifier(dest);
        modifier.setPointCloud2FieldsByString(1, "xyz");
        modifier.resize(source.points.size());
        dest.width = source.width;
        dest.height = source.height;
        dest.row_step = dest.point_step * dest.width;
        dest.is_dense = source.is_dense;
        if (source.empty()) return;
        sensor_msgs::PointCloud2Iterator<float> x(dest, "x"), y(dest, "y"), z(dest, "z");
        for (const auto & point : source.points) {
            *x = point.x; *y = point.y; *z = point.z;
            ++x; ++y; ++z;
        }
    }

    static void convert_to_custom(const ros_message_type & source, custom_type & dest) {
        RCLCPP_INFO(rclcpp::get_logger("cloud_adapter"), "CONVERSION: PointCloud2 -> PCL");
        dest.header.frame_id = source.header.frame_id;
        dest.header.stamp = static_cast<uint64_t>(source.header.stamp.sec) * 1000000ULL
            + source.header.stamp.nanosec / 1000;
        dest.width = source.width;
        dest.height = source.height;
        dest.is_dense = source.is_dense;
        dest.points.resize(static_cast<size_t>(source.width) * source.height);
        if (dest.empty()) return;
        // Демонстраційний формат: щільні рядки XYZ, native endian.
        if (source.row_step != source.point_step * source.width) {
            throw std::runtime_error("Padded rows are not supported by this XYZ demo");
        }
        sensor_msgs::PointCloud2ConstIterator<float> x(source, "x"), y(source, "y"), z(source, "z");
        for (auto & point : dest.points) {
            point.x = *x; point.y = *y; point.z = *z;
            ++x; ++y; ++z;
        }
    }
};
}  // namespace rclcpp

using AdaptedCloud = rclcpp::TypeAdapter<Cloud, CloudMsg>;

namespace lab2_cloud {
class CloudPublisher : public rclcpp::Node {
public:
    explicit CloudPublisher(const rclcpp::NodeOptions & options) : Node("cloud_publisher", options) {
        pub_ = create_publisher<AdaptedCloud>("point_cloud", rclcpp::QoS(1));
        timer_ = create_wall_timer(1s, [this]() {
            if (pub_->get_subscription_count() == 0) return;
            auto cloud = std::make_unique<Cloud>();
            cloud->header.frame_id = "map";
            cloud->header.stamp = static_cast<uint64_t>(now().nanoseconds() / 1000);
            cloud->width = 1000;
            cloud->height = 1;
            cloud->is_dense = true;
            cloud->points.resize(cloud->width);
            for (size_t i = 0; i < cloud->size(); ++i) {
                cloud->points[i].x = static_cast<float>(i);
                cloud->points[i].y = 2.0f;
                cloud->points[i].z = 3.0f;
            }
            RCLCPP_INFO(get_logger(), "TX: %zu points, address=%p, data=%p", cloud->size(),
                static_cast<void *>(cloud.get()), static_cast<void *>(cloud->points.data()));
            pub_->publish(std::move(cloud));
        });
    }
private:
    rclcpp::Publisher<AdaptedCloud>::SharedPtr pub_;
    rclcpp::TimerBase::SharedPtr timer_;
};

class CloudSubscriber : public rclcpp::Node {
public:
    explicit CloudSubscriber(const rclcpp::NodeOptions & options) : Node("cloud_subscriber", options) {
        sub_ = create_subscription<AdaptedCloud>("point_cloud", rclcpp::QoS(1),
            [this](std::unique_ptr<Cloud> cloud) {
                RCLCPP_INFO(get_logger(), "RX: %zu points, address=%p, data=%p", cloud->size(),
                    static_cast<void *>(cloud.get()), static_cast<void *>(cloud->points.data()));
            });
    }
private:
    rclcpp::Subscription<AdaptedCloud>::SharedPtr sub_;
};
}  // namespace lab2_cloud
RCLCPP_COMPONENTS_REGISTER_NODE(lab2_cloud::CloudPublisher)
RCLCPP_COMPONENTS_REGISTER_NODE(lab2_cloud::CloudSubscriber)
