#include <chrono>
#include <future>
#include <memory>
#include <thread>
#include <rclcpp/rclcpp.hpp>
#include "lab2_nodes/srv/reset_filter.hpp"

using namespace std::chrono_literals;
using ResetFilter = lab2_nodes::srv::ResetFilter;

int main(int argc, char ** argv) {
    rclcpp::init(argc, argv);
    auto node = std::make_shared<rclcpp::Node>("reset_client");
    const int timeout_ms = node->declare_parameter<int>("timeout_ms", 2000);
    auto client = node->create_client<ResetFilter>("reset_filter");
    client->configure_introspection(node->get_clock(), rclcpp::QoS(10),
        RCL_SERVICE_INTROSPECTION_CONTENTS);
    if (timeout_ms <= 0 || !client->wait_for_service(5s)) {
        RCLCPP_ERROR(node->get_logger(), "Invalid timeout or service unavailable");
        rclcpp::shutdown();
        return 1;
    }
    // Окремий executor обробляє відповідь, поки main очікує future.
    rclcpp::executors::SingleThreadedExecutor executor;
    executor.add_node(node);
    // spin() запускаємо після надсилання запиту; відповідь може чекати в DDS.
    auto future = client->async_send_request(std::make_shared<ResetFilter::Request>());
    std::thread worker([&executor]() { executor.spin(); });
    int status = 0;
    if (future.wait_for(std::chrono::milliseconds(timeout_ms)) == std::future_status::ready) {
        auto response = future.get();
        RCLCPP_INFO(node->get_logger(), "success=%s, previous_count=%llu, message=%s",
            response->success ? "true" : "false",
            static_cast<unsigned long long>(response->previous_count), response->message.c_str());
        status = response->success ? 0 : 1;
    } else {
        client->remove_pending_request(future);
        RCLCPP_ERROR(node->get_logger(), "Request timed out after %d ms", timeout_ms);
        status = 2;
    }
    // shutdown гарантує вихід з spin навіть за дуже короткого таймауту.
    rclcpp::shutdown();
    worker.join();
    return status;
}
