FROM ros:lyrical-ros-base
RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential cmake python3-colcon-common-extensions \
    ros-lyrical-rclcpp ros-lyrical-rclcpp-action ros-lyrical-rclcpp-components \
    ros-lyrical-std-msgs ros-lyrical-sensor-msgs ros-lyrical-action-msgs ros-lyrical-service-msgs \
    ros-lyrical-rosidl-default-generators ros-lyrical-rosidl-default-runtime \
    ros-lyrical-ros2cli ros-lyrical-ros2topic ros-lyrical-ros2service \
    ros-lyrical-ros2action ros-lyrical-ros2component ros-lyrical-ros2param \
    ros-lyrical-ros2run ros-lyrical-ros2node ros-lyrical-ros2interface ros-lyrical-rmw-fastrtps-cpp \
    libpcl-dev libicu-dev \
    && rm -rf /var/lib/apt/lists/*
ENV RMW_IMPLEMENTATION=rmw_fastrtps_cpp
WORKDIR /ros2_ws
COPY ros2_ws/src ./src
RUN /bin/bash -c 'source /opt/ros/$ROS_DISTRO/setup.bash && colcon build --executor sequential --event-handlers console_direct+'
COPY entrypoint.sh /entrypoint.sh
RUN sed -i 's/\r$//' /entrypoint.sh && chmod +x /entrypoint.sh
ENTRYPOINT ["/entrypoint.sh"]
CMD ["bash"]
