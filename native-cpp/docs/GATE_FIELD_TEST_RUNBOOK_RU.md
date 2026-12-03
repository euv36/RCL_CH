# Полевой запуск новой версии определения ворот: field ROI + fragments

**Дата:** 2026-11-23  
**Статус:** кандидат для пользовательской проверки на Raspberry Pi 4. Полная Ray-LUT/geometric multi-hypothesis система ещё не реализована.  
**Безопасность:** запускать только с `--no-serial`; этот тест не управляет моторами.

## Что проверяет этот increment

- Адаптивно выделяет область зелёного покрытия поля, чтобы не искать цветовые фрагменты в комнате/на стенах за бортами.
- Расширяет область покрытия на 24 processing px при 640×360, чтобы не обрезать окрашенные части ворот у самого края покрытия.
- Сохраняет отдельные цветовые connected components (`fragments`) до legacy clusterer.
- Выводит `field_region`, `vision_timing_ms`, `performance`, `fragments` и `fragment_count` в Pi status JSON.
- В PC UI отображает границу search region голубым, фрагменты оранжевым и прежний aggregate detection зелёным.

Это **не** финальный gate detector: ray-LUT, физическая геометрическая модель ворот, восстановление центра/границ и multi-hypothesis tracking будут следующими отдельными функциями.

## Данные, на которых проверен первый срез

Пользователь уточнил три кадра: №1 — синие ворота сверху слева; №2 — синие ворота сверху справа; №3 — жёлтые ворота слева и синие справа. Камера одновременно видит пространство за бортами. G1/G2 не связаны с цветом или стороной кадра.

Офлайн-оценка маски на этих трёх кадрах (1920×1080 → 640×360): синие размеченные пиксели сохранены на 100% во всех кадрах, жёлтая область кадра 3 — на 97.225%; четыре угловые зоны вне покрытия — 0% маски. ROI приблизительные, поэтому это проверка сохранения пикселей на трёх примерах, а не полноценная precision/recall оценка.

## 1. Узнать адреса Windows PC и Raspberry Pi

В PowerShell на Windows:

```powershell
ipconfig
$PC_IP = "<IPv4-адрес Windows PC в сети с Raspberry Pi>"
$PI_USER = "<имя пользователя Raspberry Pi>"
$PI_IP = "<текущий IPv4 Raspberry Pi>"
```

`--laptop-ip` на Pi — это **IP Windows PC**, где запущен `camera_ui`, не IP самой Raspberry Pi. Не используй IP из старых документов.

Проверь SSH-доступ:

```powershell
ssh "${PI_USER}@${PI_IP}" "hostname -I"
```

На Windows Firewall входящие TCP 5557 и 5559 должны быть разрешены для `Private`/trusted network. Не открывай их для профиля `Public`.

## 2. Передать компактный архив активного C++-проекта на Pi

Для быстрого полевого теста предоставлен отдельный компактный файл `RoboFootball_native-cpp_gate_field_test_2026-11-23.tar.gz` (около 2.1 MB). Он содержит только `native-cpp/`, sample frames и исходники; build output, `.git` и пользовательские runtime calibration/config JSON исключены.

Скачай этот TAR.GZ из чата в текущую папку PowerShell и выполни:

```powershell
$PI_USER = "<имя пользователя Raspberry Pi>"
$PI_IP = "<текущий IPv4 Raspberry Pi>"
$PC_IP = "<IPv4 Windows PC из ipconfig>"

scp .\RoboFootball_native-cpp_gate_field_test_2026-11-23.tar.gz "${PI_USER}@${PI_IP}:/tmp/"
ssh "${PI_USER}@${PI_IP}" "mkdir -p /tmp/robotfootball_gate_test && tar -xzf /tmp/RoboFootball_native-cpp_gate_field_test_2026-11-23.tar.gz -C /tmp/robotfootball_gate_test --strip-components=1"
```

Если компактный TAR.GZ недоступен, альтернативно скачай и распакуй полный `RoboFootball_Camera_AgentReady` ZIP, открой PowerShell в его корне (там, где есть `projects\native-cpp\CMakeLists.txt`) и создай архив:

```powershell
Test-Path .\projects\native-cpp\CMakeLists.txt
$SRC_TAR = Join-Path $env:TEMP "robotfootball-native-cpp-gate-test.tar.gz"
tar.exe -czf $SRC_TAR `
  --exclude='build' --exclude='build-*' --exclude='local' --exclude='.git' `
  --exclude='saved_gates.json' --exclude='saved_gates.json.bak' --exclude='imgui.ini' `
  --exclude='camera_settings.json' --exclude='field_map.json' --exclude='distance_calib.json' `
  -C .\projects native-cpp
scp $SRC_TAR "${PI_USER}@${PI_IP}:/tmp/robotfootball-native-cpp-gate-test.tar.gz"
ssh "${PI_USER}@${PI_IP}" "mkdir -p /tmp/robotfootball_gate_test && tar -xzf /tmp/robotfootball-native-cpp-gate-test.tar.gz -C /tmp/robotfootball_gate_test --strip-components=1"
```

Создаётся отдельная временная копия в `/tmp/robotfootball_gate_test`; существующий рабочий каталог и пользовательские калибровки на Pi не перезаписываются.

## 3. Установить зависимости и собрать camera_service на Pi

```powershell
ssh "${PI_USER}@${PI_IP}"
```

Далее в SSH-терминале Raspberry Pi OS 64-bit:

```bash
sudo apt update
sudo apt install -y build-essential cmake pkg-config libopencv-dev libzmq3-dev
cd /tmp/robotfootball_gate_test
cmake --preset pi-release
cmake --build --preset pi-release --target camera_service --parallel 2
```

Если Pi уже имеет эти зависимости, установку можно пропустить. Дождись успешной сборки именно `camera_service` из переданного исходника. Если configure/build завершился ошибкой, сохрани полный вывод и **не запускай старый binary как новую версию**.

Проверь доступную камеру:

```bash
ls -l /dev/video*
v4l2-ctl --list-devices
```

Для текущей документации используется `/dev/video0`; если фактическое устройство другое, передай его в `--device`.

## 4. Собрать/запустить соответствующий Windows camera_ui

Для новых overlay-диагностик собери `camera_ui` из **того же обновлённого исходника**, используя MSYS2 UCRT64 и пакеты OpenCV/ZeroMQ, как описано в `docs/PC_UI_WORKFLOW.md`:

```bash
export CAMERA_CPP_TOOLCHAIN_PREFIX=C:/msys64/ucrt64
cmake --preset windows-release
cmake --build --preset windows-release --target camera_ui --parallel 2
```

Из PowerShell в корне проекта запусти (замени IP на текущий адрес Pi):

```powershell
.\build-windows-release\src\camera_ui.exe --source=<PI_IP>
```

Нажми `CONNECT`. Должны приходить реальные кадры Pi. Важно: `PI_IP` используется в UI для получения видеопотока, `PC_IP` будет отправлен Pi через `--laptop-ip`.

## 5. Запустить сервер на Pi в foreground

Перед запуском проверь занятость портов и не останавливай незнакомые процессы автоматически:

```bash
ss -ltnp | grep -E ':(5555|5557|5559)\b' || true
```

Если нужный порт уже занят, выясни, какой именно сервис его держит; не завершай чужой процесс. В отдельном SSH окне:

```bash
cd /tmp/robotfootball_gate_test
./build/src/camera_service \
  --device /dev/video0 \
  --no-serial \
  --bind-host '*' \
  --laptop-ip <WINDOWS_PC_IP> \
  --port-video 5555 \
  --port-colors 5557 \
  --cam-settings-port 5559
```

Замени `<WINDOWS_PC_IP>` адресом, который Windows показал через `ipconfig`. Оставь терминал открытым. Остановка — `Ctrl+C`.

`--no-serial` обязателен. Не запускай моторы, не подключай serial control и не проверяй движение робота в этом первом тесте.

При старте ожидается сообщение о включённой adaptive field boundary mask с полосой 24 px @640×360.

## 6. Калибровать цвета именно сегодняшних ворот

Архив содержит исторические `saved_gates.json` только как пример/наследие, а компактный перенос выше намеренно не копирует runtime calibration. Поэтому перед оценкой фрагментов калибруй G1 и G2 в обновлённом Windows UI:

1. Покажи ровную внутреннюю окрашенную поверхность первой физической цели без блика и без соседнего фона.
2. Выбери `TARGET G1` (начально обычно G1), выдели небольшой прямоугольник внутри цвета ворот.
3. Нажми `SAVE G1`.
4. Повтори для второй физической цели, выбрав `TARGET G2`, затем `SAVE G2`.
5. Не меняй G3: по проектному контракту G3 — мяч.

G1/G2 не назначаются по синему/жёлтому цвету или левой/правой стороне кадра. Это два пользовательских логических target slots.

## 7. Что смотреть

### В PC preview

- Голубая граница `FIELD ROI` — область, где разрешён поиск цветовых фрагментов, включая полосу у борта.
- Оранжевые прямоугольники `G1:F1`, `G2:F1` и т. п. — отдельные фрагменты до старого clusterer.
- Зелёный прямоугольник — текущий legacy aggregate detection, **не** новый геометрический fit ворот.
- Пространство комнаты за бортами не должно создавать устойчивые оранжевые fragments. Оцени всю окружность/периметр, а не только углы изображения.

### В Pi status JSON / UI status

- `field_region.valid` должно быть `true`.
- `field_region.state` должно быть `active`.
- `field_region.coverage` при похожей сцене и освещении может быть около 0.48–0.52; это ориентир по трём кадрам, не универсальный допустимый диапазон поля.
- `field_region.boundary_margin_px` должно быть `24` для Pi processing frame 640×360.
- `gates.1.fragments` и `gates.2.fragments` содержат компоненты для откалиброванных slots.
- `vision_timing_ms` показывает длительности vision stages.
- `performance` показывает average/min inter-frame FPS, frame interval/cycle time, vision time, estimated missed frame periods, RSS и CPU.

Ожидаемая логика первой проверки: видимые части ворот у борта остаются в candidate region, а стены/обстановка за бортом не создают ложные цветовые fragments за пределами расширенной области поля. Полоса 24 px может захватить небольшой участок сразу за бортом — если в нём появляется похожий по цвету предмет, зафиксируй это, не меняя параметры наугад.

## 8. Продолжительность и что записать

Сначала сделай неподвижный прогон 30 секунд; если всё стабильно, продолжи 2–3 минуты. Затем перемести/перекрой ворота, не меняя настройки камеры.

Зафиксируй:

- `field_region.valid/state/coverage/boundary_margin_px`;
- сколько fragments видно для G1/G2 и их положение;
- появляются ли fragments на стенах/предметах за бортом;
- остаются ли фрагменты ворот при касании края покрытия;
- average FPS, minimum inter-frame FPS;
- `vision_timing_ms.total` и `field_region`;
- CPU%, RSS MB и estimated missed frame periods.

24+ FPS нельзя заявлять по короткому smoke. Нельзя принимать ускорение, если пропадают фрагменты ворот или растёт количество ложных обнаружений.

## 9. Ограничения и безопасность

- В этом increment нет calibrated fisheye ray-LUT, геометрии левой/правой границы/центра ворот и multi-hypothesis tracking.
- Три загруженных кадра проверяют boundary mask на статических примерах, а не непрерывное обнаружение ворот.
- Изменения освещения/экспозиции/другого покрытия могут сдвинуть Lab prior; если `field_region.valid=false`, не обходи fail-closed и передай значения status/log.
- Не запускай `camera_service` без `--no-serial`.
- Не меняй постоянный systemd service и runtime camera settings; сборка и запуск идут из `/tmp/robotfootball_gate_test`.
- Не меняй CAM SET/exposure/gain в этом первом тесте.
- Если Pi сборка не прошла, не запускай старый binary как будто он содержит этот код.

## M3: безопасная калибровка G1/G2 — 2026-11-27

1. Перед калибровкой проверьте, что `TARGET Gx` совпадает с физическими воротами. G1/G2 не назначаются по цвету или стороне кадра; G3 — мяч, его не трогаем.
2. Выделите прямоугольник внутри левого preview по однородной внутренней области ворот. Минимум 8x8 px и 64 px. В статусе смотрите `valid/total`, RGB и Lab; при `REFUSED` увеличьте или уточните область.
3. Нажмите `SAVE Gx` при том же TARGET. Успех — `LOCAL SAVED`; ошибка — `LOCAL SAVE FAILED`, старый конфиг сохранён, на Pi ничего не ушло.
4. Перед записью создаётся `saved_gates.json.bak`. `UNDO` или `U` восстанавливает только целевые G1/G2 и работает после перезапуска. `.bak` — пользовательские данные: исключайте его из архивов, при deploy копируйте вместе с `saved_gates.json`.
5. `SENT TO PI; CONFIRMATION UNAVAILABLE` означает только отправку PUB, не подтверждение сохранения на Pi. ACK нет.
6. Битый `saved_gates.json` — READ-ONLY; исправьте или переименуйте файл вручную. Отсутствующий файл — пустой конфиг, первая запись разрешена.