# Лабораторна робота №2. Комунікаційні інтерфейси та якість обслуговування (QoS)

Проєкт демонструє використання комунікаційних інтерфейсів ROS 2: Topics, Services та Actions, налаштування політик QoS, механізм Lazy Publisher і адаптацію типів даних (Type Adaptation).

## Технології

- ROS 2 Lyrical Luth
- C++20, rclcpp, rclcpp_action, rclcpp_components
- PCL (Point Cloud Library)
- CMake, colcon
- Docker

## Структура проєкту

```text
ros2_lab2/
├── Dockerfile
├── entrypoint.sh
├── README.md
└── ros2_ws/
    └── src/
        ├── lab2_nodes/
        │   ├── action/ProcessArray.action
        │   ├── srv/ResetFilter.srv
        │   ├── config/qos.yaml
        │   ├── src/
        │   │   ├── data_filter.cpp
        │   │   ├── reset_client.cpp
        │   │   └── array_action_server.cpp
        │   ├── CMakeLists.txt
        │   └── package.xml
        └── lab2_cloud/
            ├── src/cloud_components.cpp
            ├── CMakeLists.txt
            └── package.xml
```

## Збирання та запуск

```bash
docker build --load -t ros2-lab2 .
docker run -dit --name ros2-lab2 ros2-lab2 bash
docker exec -it ros2-lab2 /entrypoint.sh bash
```

Збирання пакетів через `colcon build` виконується автоматично під час створення Docker-образу. Команди ROS 2 виконуються в контейнері.

## Фільтрація даних та Lazy Publisher

Вузол `data_filter` отримує повідомлення типу `std_msgs/msg/String` з теми `/input_topic`, переводить текст у верхній регістр та публікує результат у `/uppercase_topic`. Підтримується латиниця та кирилиця (зокрема український текст).

За допомогою `matched_callback` вхідна підписка створюється лише за наявності сумісних підписників вихідної теми та видаляється після їх відключення.

```bash
ros2 run lab2_nodes data_filter
```

Приклад обміну повідомленнями (в окремих сесіях контейнера):

```bash
ros2 topic echo /uppercase_topic --qos-reliability reliable --qos-durability transient_local
ros2 topic pub --once /input_topic std_msgs/msg/String "{data: 'hello ros2'}"
```

Результат: `HELLO ROS2`.

## Політики QoS

Для вихідного видавця реалізовано початковий профіль QoS та його перевизначення через `rclcpp::QosOverridingOptions` і файл `config/qos.yaml`.

| Політика | Початковий профіль | Профіль з qos.yaml |
| --- | --- | --- |
| History | KEEP_LAST | KEEP_LAST |
| Depth | 1 | 2 |
| Reliability | RELIABLE | BEST_EFFORT |
| Durability | TRANSIENT_LOCAL | VOLATILE |

Запуск з альтернативним профілем замість початкового:

```bash
ros2 run lab2_nodes data_filter --ros-args --params-file /ros2_ws/src/lab2_nodes/config/qos.yaml
```

Політика `TRANSIENT_LOCAL` з глибиною 1 забезпечує отримання останнього збереженого повідомлення новим сумісним підписником. Несумісність `BEST_EFFORT` видавця та `RELIABLE` підписника перешкоджає обміну даними.

## Асинхронний сервіс ResetFilter

Сервіс `/reset_filter` скидає лічильник оброблених повідомлень і публікує порожній рядок. Клієнт `reset_client` використовує `async_send_request` та `future.wait_for` для асинхронного запиту й контролю таймауту. Інтроспекція запитів та відповідей реалізована через `configure_introspection` у режимі `RCL_SERVICE_INTROSPECTION_CONTENTS`.

```bash
ros2 run lab2_nodes reset_client
ros2 topic echo /reset_filter/_service_event
```

## Action-сервер ProcessArray

Вузол `array_action_server` обробляє масив цілих чисел в окремому потоці, обчислює суму та публікує проміжний прогрес. Реалізовано підтримку скасування цілі та відхилення порожнього масиву.

```bash
ros2 run lab2_nodes array_action_server
```

Приклад запиту в окремій сесії:

```bash
ros2 action send_goal /process_array lab2_nodes/action/ProcessArray "{data: [1, 2, 3, 4, 5]}" --feedback
```

Результат: `sum: 15`, `processed: 5`, статус `SUCCEEDED`.

## Type Adaptation

Пакет `lab2_cloud` містить компоненти `CloudPublisher` та `CloudSubscriber` і адаптер між `pcl::PointCloud<pcl::PointXYZ>` та `sensor_msgs/msg/PointCloud2` на основі `rclcpp::TypeAdapter`. Компоненти обмінюються хмарами з 1000 точок через тему `/point_cloud`.

```bash
ros2 run rclcpp_components component_container
```

Завантаження компонентів в окремій сесії:

```bash
ros2 component load /ComponentManager lab2_cloud lab2_cloud::CloudPublisher -e use_intra_process_comms:=true
ros2 component load /ComponentManager lab2_cloud lab2_cloud::CloudSubscriber -e use_intra_process_comms:=true
```

За вимкненої внутрішньопроцесної взаємодії виконуються перетворення `PCL → PointCloud2 → PCL`. За ввімкненої взаємодії між цими двома компонентами без зовнішніх підписників типи не перетворюються, а адреси об'єктів і буферів збігаються (zero-copy).

Адаптер призначений для демонстраційних хмар точок XYZ.

## Результати тестування

- Успішне збирання пакетів у Docker.
- Перетворення тексту у верхній регістр та автоматичне керування підпискою.
- Перевірка сумісності QoS, перевизначення політик та збереження останнього повідомлення.
- Успішний виклик сервісу, інтроспекція та обробка таймауту.
- Обробка масиву з feedback від 20% до 100% та статусом `SUCCEEDED`; відхилення порожньої цілі.
- Передача хмари точок без перетворення типів у перевіреному intra-process режимі.
