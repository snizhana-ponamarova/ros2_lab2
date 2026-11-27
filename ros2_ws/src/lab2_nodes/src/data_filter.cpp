#include <unicode/unistr.h>
#include <unicode/locid.h>
#include <chrono>
#include <cstdint>
#include <memory>
#include <thread>
#include <rclcpp/rclcpp.hpp>
#include <rclcpp/qos_overriding_options.hpp>
#include <std_msgs/msg/string.hpp>
#include "lab2_nodes/srv/reset_filter.hpp"

using String = std_msgs::msg::String;
using ResetFilter = lab2_nodes::srv::ResetFilter;

class DataFilter : public rclcpp::Node {
public:
    DataFilter() : Node("data_filter") {
        reset_delay_ms_ = declare_parameter<int>("reset_delay_ms", 0);
        rclcpp::PublisherOptions options;
        options.qos_overriding_options = rclcpp::QosOverridingOptions({
            rclcpp::QosPolicyKind::Depth,
            rclcpp::QosPolicyKind::Reliability,
            rclcpp::QosPolicyKind::Durability
        });
        // Підписка існує лише за наявності сумісного слухача.
        options.event_callbacks.matched_callback = [this](rclcpp::MatchedInfo & info) {
            RCLCPP_INFO(get_logger(), "Matched subscribers: %d", info.current_count);
            if (info.current_count > 0 && !input_) {
                input_ = create_subscription<String>("input_topic", rclcpp::QoS(10).best_effort(),
                    [this](String::ConstSharedPtr msg) { filter(*msg); });
                RCLCPP_INFO(get_logger(), "Lazy subscription enabled");
            } else if (info.current_count == 0 && input_) {
                input_.reset();
                RCLCPP_INFO(get_logger(), "Lazy subscription disabled");
            }
        };
        output_ = create_publisher<String>("uppercase_topic",
            rclcpp::QoS(1).reliable().transient_local(), options);
        reset_ = create_service<ResetFilter>("reset_filter",
            [this](const std::shared_ptr<ResetFilter::Request>,
                   std::shared_ptr<ResetFilter::Response> response) {
                // Необов'язкова штучна затримка для демонстрації таймауту.
                if (reset_delay_ms_ > 0) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(reset_delay_ms_));
                }
                response->previous_count = count_;
                count_ = 0;
                // Замінюємо кешоване повідомлення порожнім станом.
                output_->publish(String{});
                response->success = true;
                response->message = "Filter reset";
                RCLCPP_INFO(get_logger(), "Filter reset");
            });
        reset_->configure_introspection(get_clock(), rclcpp::QoS(10),
            RCL_SERVICE_INTROSPECTION_CONTENTS);
        RCLCPP_INFO(get_logger(), "Data filter ready; waiting for output subscribers");
    }
private:
    void filter(const String & msg) {
        String result;
        // Unicode: підтримка латиниці та української кирилиці (UTF-8).
        auto text = icu::UnicodeString::fromUTF8(msg.data);
        text.toUpper(icu::Locale::getRoot());
        text.toUTF8String(result.data);
        ++count_;
        output_->publish(result);
        RCLCPP_INFO(get_logger(), "Filtered #%llu: %s",
            static_cast<unsigned long long>(count_), result.data.c_str());
    }
    rclcpp::Publisher<String>::SharedPtr output_;
    rclcpp::Subscription<String>::SharedPtr input_;
    rclcpp::Service<ResetFilter>::SharedPtr reset_;
    uint64_t count_ = 0;
    int reset_delay_ms_ = 0;
};

int main(int argc, char ** argv) {
    rclcpp::init(argc, argv);
    rclcpp::spin(std::make_shared<DataFilter>());
    rclcpp::shutdown();
    return 0;
}
