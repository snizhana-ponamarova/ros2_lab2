# Лабораторна робота №2 — ROS 2: інтерфейси та QoS

Середовище: ROS 2 Lyrical Luth, C++20, Docker Desktop, VS Code. Лабораторна №1 не змінюється.

## 1. Запуск (Windows PowerShell)

Розпакуйте архів. Відкрийте папку `ros2_lab2` (у ній має бути Dockerfile) у VS Code. Запустіть Docker Desktop. У терміналі VS Code виконайте:

```powershell
docker build --load -t ros2-lab2 .
docker run -dit --name ros2-lab2 ros2-lab2 bash
docker exec -it ros2-lab2 /entrypoint.sh bash
```

Dockerfile автоматично виконує `colcon build`; вручну створювати пакети не потрібно. Якщо контейнер уже існує, виконайте `docker start ros2-lab2` замість повторного `docker run`. Для перебудови після змін: `docker rm -f ros2-lab2`, потім повторіть три команди вище.

Для кожного нового термінала VS Code (кнопка +) виконайте `docker exec -it ros2-lab2 /entrypoint.sh bash`. Усі наступні команди ROS виконуються **всередині одного контейнера**, у різних терміналах. `Ctrl+C` зупиняє поточний вузол/команду, але не контейнер.

Перевірка:

```bash
echo $ROS_DISTRO
ros2 pkg executables lab2_nodes
ros2 interface show lab2_nodes/srv/ResetFilter
ros2 interface show lab2_nodes/action/ProcessArray
```

## 2. Пункти 1–3: data_filter, Lazy Publisher, QoS

Термінал 1 (сервер):

```bash
ros2 run lab2_nodes data_filter
```

Термінал 2 (перевірка до появи слухача):

```bash
ros2 node info /data_filter
```

У списку підписок не має бути `/input_topic`. Далі в терміналі 2 запустіть слухача:

```bash
ros2 topic echo /uppercase_topic --qos-reliability reliable --qos-durability transient_local
```

Термінал 1 має показати `Matched subscribers: 1` і `Lazy subscription enabled`.

Термінал 3:

```bash
ros2 topic pub --once /input_topic std_msgs/msg/String "{data: 'hello ros2'}"
ros2 topic pub --once /input_topic std_msgs/msg/String "{data: 'привіт рос2'}"
ros2 topic info /uppercase_topic --verbose
```

Очікуваний результат у терміналі 2: `HELLO ROS2`, `ПРИВІТ РОС2`. У QoS видавця: RELIABLE, TRANSIENT_LOCAL, KEEP_LAST, Depth 1 (якщо CLI показує depth). Для перевірки кешування відкрийте ще один термінал і запустіть `ros2 topic echo /uppercase_topic --qos-durability transient_local --qos-reliability reliable --once`: має надійти лише останній рядок.

Зупиніть усіх слухачів через Ctrl+C. Термінал 1 має показати `Matched subscribers: 0` та `Lazy subscription disabled`. Повторний `ros2 node info /data_filter` покаже відсутність `/input_topic`.

## 3. Пункт 4: перевизначення QoS і несумісність

Зупиніть попередній data_filter у терміналі 1, а потім запустіть:

```bash
ros2 run lab2_nodes data_filter --ros-args --params-file /ros2_ws/src/lab2_nodes/config/qos.yaml
```

У терміналі 2:

```bash
ros2 topic info /uppercase_topic --verbose
ros2 param list /data_filter
ros2 param get /data_filter qos_overrides./uppercase_topic.publisher.depth
ros2 topic echo /uppercase_topic --qos-reliability reliable --qos-durability volatile
```

Очікується несумісність (publisher BEST_EFFORT, subscriber RELIABLE); lazy-підписка не активується. Зупиніть echo і запустіть сумісний слухач:

```bash
ros2 topic echo /uppercase_topic --qos-reliability best_effort --qos-durability volatile
```

У терміналі 3:

```bash
ros2 topic pub --once /input_topic std_msgs/msg/String "{data: 'qos test'}"
```

Очікується `QOS TEST`. QoS-параметри задаються при запуску видавця, не змінюються наживо через `ros2 param set`.

## 4. Пункт 5: ResetFilter, асинхронність, інтроспекція

Зупиніть попередній data_filter та слухача. Запустіть data_filter з початковим QoS (термінал 1):

```bash
ros2 run lab2_nodes data_filter
```

За бажанням спочатку надішліть рядки при активному слухачі (як у п. 2), щоб лічильник був ненульовим. У терміналі 2 запустіть моніторинг прихованої теми:

```bash
ros2 topic list --include-hidden-topics
ros2 topic echo /reset_filter/_service_event
```

У терміналі 3:

```bash
ros2 run lab2_nodes reset_client
```

Очікується `success=true, previous_count=..., message=Filter reset`; у терміналі 2 — події запиту/відповіді та їхній вміст. Сервер і клієнт використовують `configure_introspection(..., RCL_SERVICE_INTROSPECTION_CONTENTS)`. Сервіс скидає лічильник і публікує порожній рядок замість старого кешованого значення.

Альтернатива моніторингу: `ros2 service echo /reset_filter` (після появи відповідних подій).

Перевірка таймауту: зупиніть data_filter та запустіть із тестовою затримкою:

```bash
ros2 run lab2_nodes data_filter --ros-args -p reset_delay_ms:=1500
```

В іншому терміналі:

```bash
ros2 run lab2_nodes reset_client --ros-args -p timeout_ms:=200
```

Очікується `Request timed out after 200 ms`. Клієнт видаляє незавершений запит; таймаут клієнта не скасовує виконання сервісу на сервері. Затримка сервера призначена тільки для цього тесту (типово 0).

## 5. Пункт 6: Action

Термінал 1 (можна зупинити data_filter):

```bash
ros2 run lab2_nodes array_action_server
```

Термінал 2:

```bash
ros2 action send_goal /process_array lab2_nodes/action/ProcessArray "{data: [1, 2, 3, 4, 5]}" --feedback
```

Очікується feedback 20, 40, 60, 80, 100%, результат `sum: 15`, `processed: 5` та статус SUCCEEDED. Обробка відбувається в окремому потоці з інтервалом 300 мс; executor не блокується. Сервер підтримує запити на скасування та одну активну ціль одночасно. Перевірка невалідної цілі: `ros2 action send_goal /process_array lab2_nodes/action/ProcessArray "{data: []}"` — REJECTED.

## 6. Пункт 7*: Type Adaptation (PCL)

Термінал 1:

```bash
ros2 run rclcpp_components component_container
```

Термінал 2 (два компоненти в одному процесі, без intra-process):

```bash
ros2 component load /ComponentManager lab2_cloud lab2_cloud::CloudPublisher -e use_intra_process_comms:=false
ros2 component load /ComponentManager lab2_cloud lab2_cloud::CloudSubscriber -e use_intra_process_comms:=false
```

Очікується `TX`, `CONVERSION: PCL -> PointCloud2`, `CONVERSION: PointCloud2 -> PCL`, `RX` у терміналі 1. Зробіть скриншот.

Зупиніть контейнер компонентів через Ctrl+C у терміналі 1 і повторно запустіть `ros2 run rclcpp_components component_container`. У терміналі 2:

```bash
ros2 component load /ComponentManager lab2_cloud lab2_cloud::CloudPublisher -e use_intra_process_comms:=true
ros2 component load /ComponentManager lab2_cloud lab2_cloud::CloudSubscriber -e use_intra_process_comms:=true
```

Очікується тільки TX/RX без CONVERSION; адреси об'єкта і буфера точок мають збігатися в парі TX/RX. Не запускайте `ros2 topic echo`, `hz` чи інших зовнішніх слухачів `/point_cloud` під час цієї перевірки: зовнішні підписки потребують ROS-перетворення. Адаптер розрахований на демонстраційні хмари XYZ (float32, без padding між рядками, native endian); він не є універсальним конвертером будь-якого PointCloud2.

## 7. Що додати до звіту

- Збірка Docker / список пакетів та інтерфейсів.
- Lazy subscription enabled/disabled, вихідні рядки, отримання останнього повідомлення, QoS.
- Перевизначення QoS та демонстрація несумісності.
- Сервісний клієнт: успіх, події _service_event, таймаут.
- Action: feedback, результат і SUCCEEDED.
- PCL: порівняння журналів із false та true.
- Відповіді на контрольні запитання (файл `CONTROL_QUESTIONS.md`).

Зазначені результати — очікувані; скриншоти і фактичні результати отримуються після запуску. Проєкт не компілювався в середовищі автора архіву, оскільки ROS/Docker там недоступні. CMake налаштовано на сучасні імпортовані targets ROS 2 Lyrical. Імена/пошти в package.xml — нейтральні шаблонні дані.

## 8. Завершення роботи

У PowerShell Windows: `docker stop ros2-lab2`. Для повторного запуску: `docker start ros2-lab2`.

## Документація

- https://docs.ros.org/en/lyrical/
- https://api.nav2.org/lyrical/html/structrclcpp_1_1PublisherEventCallbacks.html
- https://github.com/ros2/rclcpp
- https://www.ros.org/reps/rep-2007.html
- https://pointclouds.org/documentation/singletonpcl_1_1_point_cloud.html
