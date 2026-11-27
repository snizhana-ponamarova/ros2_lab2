#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <thread>
#include <rclcpp/rclcpp.hpp>
#include <rclcpp_action/rclcpp_action.hpp>
#include "lab2_nodes/action/process_array.hpp"

using namespace std::chrono_literals;
using ProcessArray = lab2_nodes::action::ProcessArray;
using GoalHandle = rclcpp_action::ServerGoalHandle<ProcessArray>;

class ArrayActionServer : public rclcpp::Node {
public:
    ArrayActionServer() : Node("array_action_server") {
        server_ = rclcpp_action::create_server<ProcessArray>(this, "process_array",
            [this](const rclcpp_action::GoalUUID &,
                   std::shared_ptr<const ProcessArray::Goal> goal) {
                if (goal->data.empty() || goal->data.size() > 10000 || busy_.exchange(true)) {
                    return rclcpp_action::GoalResponse::REJECT;
                }
                return rclcpp_action::GoalResponse::ACCEPT_AND_EXECUTE;
            },
            [](const std::shared_ptr<GoalHandle>) {
                return rclcpp_action::CancelResponse::ACCEPT;
            },
            [this](const std::shared_ptr<GoalHandle> handle) {
                if (worker_.joinable()) worker_.join();
                worker_ = std::thread([this, handle]() { execute(handle); });
            });
        RCLCPP_INFO(get_logger(), "Action server ready");
    }
    ~ArrayActionServer() override {
        stopping_ = true;
        if (worker_.joinable()) worker_.join();
    }
private:
    void execute(const std::shared_ptr<GoalHandle> & handle) {
        auto feedback = std::make_shared<ProcessArray::Feedback>();
        auto result = std::make_shared<ProcessArray::Result>();
        feedback->total = static_cast<uint32_t>(handle->get_goal()->data.size());
        for (int32_t value : handle->get_goal()->data) {
            std::this_thread::sleep_for(300ms);
            if (stopping_ || !rclcpp::ok()) { busy_ = false; return; }
            if (handle->is_canceling()) {
                handle->canceled(result);
                RCLCPP_INFO(get_logger(), "Goal canceled");
                busy_ = false;
                return;
            }
            result->sum += value;
            ++result->processed;
            feedback->processed = result->processed;
            feedback->progress = 100.0f * feedback->processed / feedback->total;
            handle->publish_feedback(feedback);
        }
        if (handle->is_canceling()) {
            handle->canceled(result);
        } else {
            handle->succeed(result);
            RCLCPP_INFO(get_logger(), "Goal SUCCEEDED: sum=%lld",
                static_cast<long long>(result->sum));
        }
        busy_ = false;
    }
    rclcpp_action::Server<ProcessArray>::SharedPtr server_;
    std::thread worker_;
    std::atomic<bool> busy_{false};
    std::atomic<bool> stopping_{false};
};

int main(int argc, char ** argv) {
    rclcpp::init(argc, argv);
    auto node = std::make_shared<ArrayActionServer>();
    rclcpp::spin(node);
    node.reset();
    rclcpp::shutdown();
    return 0;
}
