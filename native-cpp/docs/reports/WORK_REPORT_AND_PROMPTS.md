# Отчёт о выполненной работе и использованных промптах

Дата: 2026-11-19  
Проект: камера/ворота/радар/робот  
Основной репозиторий: `C:\Users\sweetener\Desktop\camera`  
Новый native-репозиторий: `C:\Users\sweetener\Desktop\camera_cpp`

> Это честный технический отчёт, а не заявление о полной готовности системы.
> Готовность разделена на: реализовано, покрыто тестами, проверено на Windows, проверено на Pi, проверено с живой камерой.

---

## 1. Краткое резюме

Работа шла в два этапа.

### Этап 1 — исправление существующего Python/pygame-приложения

Были разобраны и частично исправлены заявленные проблемы:

- вставка `Ctrl+V` в поле CONNECT;
- ложное распознавание красных лампы/изоленты как ворот;
- закрытие окна радара по системному крестику;
- применение настроек камеры к реальному изображению;
- отображение ворот на радаре при отсутствии выбранных ворот;
- HSV-окно с маской выбранных ворот без искажения плоскости;
- переработка интерфейса и добавление русского INFO-раздела.

Для существующего проекта был создан и запушен коммит:

- ветка: `gate-tracker-ui-fixes`
- HEAD: `c2225ed`
- сообщение: `feat(ui): add gate tools and tracking fixes`
- удалённая ветка: `origin/gate-tracker-ui-fixes`

Часть исправлений проверена локальными тестами и live smoke на локальной ELP-камере. Часть, особенно применение настроек на Pi и клики по INFO/HSV, не была подтверждена в реальном полевом сценарии.

### Этап 2 — новый native C++ проект

По согласованному решению создан отдельный репозиторий:

- путь: `C:\Users\sweetener\Desktop\camera_cpp`
- ветка: `native-optimization`
- язык: C++17
- сборка: CMake
- зрение: OpenCV
- передача: ZeroMQ
- будущий UI: SDL2 + Dear ImGui
- целевые платформы: Windows-ноутбук и Raspberry Pi

Реализованы и закоммичены задачи 1–11:

- атомарная конфигурация и JSON;
- LAB/HSV-преобразования;
- кластеризация ворот и защита от ложных срабатываний;
- self-mask и оценка дистанции;
- конвейер трекинга;
- сохранение ворот, настроек камеры и field map;
- V4L2-захват полного кадра 1920×1080 MJPG;
- сервис Pi, статус JSON, ZMQ-приём цветов и настроек камеры.

Не реализованы задачи 12–21: Pi smoke, новый UI, robot_core, прошивка Mega, финальная live-проверка, финальный отчёт и push нового репозитория.

---

## 2. Исходные требования

### 2.1. Первый запрос: исправить баги и добавить функции

По сохранённому смыслу запроса требовалось:

1. Сделать промпты и запустить несколько агентов, не мешающих друг другу.
2. Исправить вставку `Ctrl+V` в поле CONNECT.
3. Исправить ложное определение ворот:
   - красная папка должна быть воротами;
   - красная стойка лампы и красная изолента не должны считаться воротами.
4. Исправить закрытие окна радара по системному крестику.
5. Исправить неприменение настроек камеры — экспозиции и других — к выходному изображению.
6. Не показывать ворота на радаре, если они не выбраны.
7. Добавить окно HSV-формата с маской поверх выбранных ворот без искажения плоскости.
8. Сделать интерфейс понятным, плавным, стабильным и не тормозящим.
9. Добавить кнопку INFO с русским описанием каждого раздела, кнопки, ползунка и окна вывода.

### 2.2. Второй запрос: радикальная оптимизация

Пользователь поставил новую основную задачу:

> максимально оптимизировать код и сохранить его работоспособность.

Дополнительные решения пользователя:

- оптимизировать всё вместе, включая надёжность;
- охватить весь репозиторий;
- радикальный вариант: отдельная папка с новым проектом;
- язык C++;
- сохранить функциональность ноутбука, Pi, робота и документации;
- разрешены сборка и тесты на Pi;
- новый проект — отдельный локальный git-репозиторий;
- по завершении перевести ноутбук в обычный спящий режим;
- при блокере выбрать безопасное консервативное решение и задокументировать его, а не ждать пользователя.

---

## 3. Архитектура старого проекта

Основные компоненты:

- `C:\Users\sweetener\Desktop\camera\UniKostyl\cv_kostyl.py` — точка входа ноутбука.
- `UniKostyl\unikostyl.py` — pygame UI, обработка кадров, выбор цветов, трекинг.
- `UniKostyl\gate_cluster.py` — кластеризация компонентов и стабильность ворот.
- `UniKostyl\radar_panel.py` — радар.
- `UniKostyl\cam_settings.py` — окно и применение настроек камеры.
- `UniKostyl\self_mask.py` — исключение корпуса робота.
- `UniKostyl\distance.py` — оценка дистанции.
- `UniKostyl\field_map.py` — привязка ворот к полю.
- `UniKostyl\rpi_elp_cam.py` — Python-сервис камеры на Raspberry Pi.
- `UniKostyl\gate_store.py` — сохранение выбранных ворот.
- `UniKostyl\pi_core\` — C++-ядро обработки для Pi.
- `UniKostyl\robot_core\` — C++-логика робота.
- `UniKostyl\mega_fw\` — прошивка Arduino Mega.

Основной поток:

1. Камера Pi отдаёт JPEG и JSON-статус через ZeroMQ multipart.
2. Ноутбук принимает поток на `tcp://<pi>:5555`.
3. Ноутбук обрабатывает кадр, строит LAB-маски трёх ворот.
4. Компоненты масок кластеризуются, ложные выбросы отбрасываются.
5. Результаты отображаются в UI, на радаре и публикуются на Pi.
6. Ноутбук публикует цвета ворот на порт `5557`.
7. Ноутбук публикует настройки камеры на порт `5559`.
8. Pi применяет настройки к UVC-камере и не должен включать автоэкспозицию.

---

## 4. Работа по багам старого приложения

### 4.1. `Ctrl+V` в поле CONNECT

Что сделано:

- добавлена функция `paste_text_from_clipboard()`;
- используется `pygame.scrap`;
- поддержан UTF-8;
- поддержан UTF-16LE как fallback;
- удаляются NUL, управляющие и непечатаемые символы;
- длина вставки ограничена 256 символами;
- `Ctrl+V` и `Ctrl+Insert` обрабатываются отдельно от обычного ввода;
- прочие `Ctrl+<key>` не попадают в текстовое поле.

Проверка:

- `out/ui_integration_check.py` — fake clipboard, UTF-8, UTF-16LE, очистка управляющих символов, событие Ctrl+V;
- тест проходит.

Ограничение:

- полноценный live-клик с реальным буфером обмена Windows не был подтверждён из-за проблем автоматизации фокуса окна.

### 4.2. Ложные ворота: лампа и изолента

Корневая причина:

- старый трекер проверял только площадь и расстояние между компонентами;
- не было проверки формы слитого кластера;
- длинная тонкая красная стойка или полоса изоленты могли иметь достаточную площадь и принимались за ворота.

Что сделано:

- в `gate_cluster.py` добавлены параметры:
  - `MAX_CLUSTER_ASPECT = 6.5`;
  - `MIN_CLUSTER_SIDE_FRAC = 0.008`;
- после слияния компонентов и до выбора якоря кластер отбрасывается, если:
  - меньшая сторона меньше минимального порога;
  - отношение большей стороны к меньшей больше 6.5;
- фильтр применяется после слияния, чтобы две половинки настоящих ворот всё ещё могли объединиться;
- аналогичная логика повторена в `pi_core/src/gate_cluster.{hpp,cpp}`.

Добавлены и прогнаны тесты:

- красная папка проходит;
- папка + изолента → выбирается папка;
- папка + лампа → выбирается папка;
- папка + лампа + изолента → выбирается папка;
- только изолента → ворот нет;
- только лампа → ворот нет;
- половина ворот у края кадра проходит;
- две половинки ворот с зазором 13 px сливаются;
- ограничение кандидатов 256 сохраняется;
- stray-компоненты отбрасываются.

Проверка:

- `out/false_gate_check.py` — pass;
- `out/cluster_check.py` — pass;
- C++ `pi_core_tests_direct.exe` — 540 проверок, 0 ошибок;
- `out/parity_check5.py` — 61 кадр, Python/C++ bit-exact parity OK.

Ограничение:

- проверка выполнена на синтетических сценах и сохранённых кадрах, не на полном живом сценарии с лампой и изолентой одновременно.

### 4.3. Закрытие радара по системному крестику

Корневая причина:

- цикл окна OpenCV реагировал только на `ESC`;
- нажатие системного крестика закрывало окно, но внутренний флаг `_win_open` оставался `True`;
- код продолжал считать окно открытым.

Что сделано:

- после `waitKey(1)` проверяется `cv2.getWindowProperty(..., WND_PROP_VISIBLE)`;
- если видимость `< 0.5`, окно считается закрытым;
- состояние сбрасывается, окно уничтожается;
- обрабатывается `cv2.error`;
- pygame-радар больше не рисует дуги для незаконфигурированных ворот или `angle is None`.

Проверка:

- `out/radar_check.py` — pass;
- закрытие по крестику проверено через mock `getWindowProperty`, не реальным кликом мыши.

### 4.4. Настройки камеры не применяются к изображению

Корневая причина для Pi-ветки:

- CAM SET отправлял настройки на `tcp://<pi>:5559`;
- `rpi_cam_ctl.py` не был развёрнут/запущен;
- `rpi_elp_cam.py` применял `camera_settings.json` только один раз при старте;
- в интерфейсе статус выглядел как `[sent]`, хотя подтверждения применения не было.

Что сделано в Python-проекте:

- в `rpi_elp_cam.py` вынесена функция применения контролов;
- добавлен `SettingsListener` на порт `5559`;
- поддерживается команда `{"cmd":"set","controls":{...}}`;
- настройки применяются на лету;
- добавлен CLI-параметр порта;
- слушатель корректно останавливается при завершении;
- локальный backend продолжает применять настройки через OpenCV.

Проверка:

- `out/camset_check.py --json` — 10/10 pass;
- `py_compile` — OK.

Ограничение:

- применение на Pi не подтверждено live-проверкой;
- для этого Pi должен запускать обновлённый `rpi_elp_cam.py` либо отдельный `rpi_cam_ctl.py` с listener на 5559;
- автоэкспозиция не должна включаться.

### 4.5. Радар показывал ворота без выбранных ворот

Что сделано:

- нормализация в `radar_panel._gate_data()`;
- если `enabled` отсутствует или `false`, принудительно:
  - `found = False`;
  - `angle = None`;
  - `r_px = None`;
  - `dist = None`;
  - `held = False`;
  - `estimated = False`;
- `status_panel.parse_status_payload()` тоже считает отсутствующий `enabled` значением `false`;
- старый статус Pi или восстановленный `saved_gates.json` больше не «оживляет» незаконфигурированные ворота;
- и pygame-радар, и cv2-радар используют одинаковое условие видимости.

Проверка:

- `out/radar_check.py` — pass, включая случаи с отсутствующим `enabled`;
- `out/status_check.py` — pass.

### 4.6. HSV-окно с маской ворот

Создан модуль `UniKostyl\hsv_view.py`.

Возможности:

- исходный RGB-кадр переводится в HSV;
- обратно в BGR для отображения;
- выбранные маски накладываются цветом ворот;
- края масок обводятся;
- окно сохраняет пропорции кадра;
- letterbox вместо растягивания;
- подпись G1/G2/G3;
- закрытие по `ESC`;
- закрытие по системному крестику;
- повторное открытие не оставляет мусорных окон.

API:

- `build_hsv_view(frame_rgb, masks, gate_colors)`;
- `letterbox_to_aspect(...)`;
- `HsvMaskWindow`;
- `set_frame`;
- `set_gate_colors`;
- `toggle`;
- `close`;
- `pump`;
- `is_open`.

Интеграция:

- `compute_track()` экспортирует `_last_slot_masks`;
- UI передаёт кадр и маски в HSV-окно, пока оно открыто;
- кнопка `HSV MASK` добавлена в верхнюю панель.

Проверка:

- `out/hsv_view_check.py` — pass;
- `out/ui_integration_check.py` — pass;
- создан offscreen screenshot UI;
- live-клик по кнопке не подтверждён.

### 4.7. Русский INFO

Созданы:

- `UniKostyl\help_content.py`;
- `UniKostyl\help_overlay.py`.

Разделы:

- `main`;
- `gates`;
- `radar`;
- `camera`;
- `hsv`;
- `field`;
- `status`.

Возможности:

- вкладки разделов;
- прокрутка текста;
- закрытие по `ESC`;
- закрытие по крестику;
- закрытие кнопкой;
- обработка resize;
- блокировка событий под модальным окном;
- кнопка `INFO`;
- русский UTF-8 текст, описывающий кнопки, ползунки и окна.

Проверка:

- `out/help_check.py` — pass;
- `out/ui_integration_check.py` — pass;
- live-клик по INFO не подтверждён.

### 4.8. UI и стабильность старого приложения

Сделано:

- тёмная тема;
- скруглённые кнопки;
- hover/pressed-состояния;
- компактная верхняя панель;
- кнопки `CAM SET`, `RADAR`, `BIND FIELD`, `POS`, `HSV MASK`, `INFO`;
- тёмные LogPanel, поле CONNECT и панель GATES;
- устранено наложение `CAM SET` на `RADAR`;
- HSV/INFO получают актуальный цвет состояния каждый кадр.

Проверено:

- `py_compile`;
- камера-free suite;
- локальная ELP-камера: `SRC: local cam 1`, FPS около 18;
- live screenshot с корректной верхней панелью.

Не проверено:

- реальные клики INFO/HSV/крестика в live-сеансе;
- Pi-камера в новом UI после всех изменений.

### 4.9. Итоговые проверки Python-этапа

Прошли:

- `status_check.py`;
- `gate_store_check.py`;
- `cluster_check.py`;
- `role_check.py`;
- `selfmask_check.py`;
- `radar_check.py`;
- `dist_check.py`;
- `field_check.py`;
- `boundary_check.py`;
- `camset_check.py`;
- `parity_check5.py`;
- `mask_check.py`;
- `acceptance_check.py`;
- `false_gate_check.py`;
- `ui_integration_check.py`;
- `help_check.py`;
- `hsv_view_check.py`.

Коммит Python-этапа:

```text
c2225ed feat(ui): add gate tools and tracking fixes
```

---

## 5. Native C++ проект

### 5.1. Причина переписывания

Старый проект доказал функциональность, но имел ограничения:

- Python-цикл на ноутбуке и Pi;
- несколько независимых реализаций одной логики;
- риск расхождения Python и C++;
- сложность оптимизации UI и захвата одновременно;
- отсутствие единого контракта конфигурации;
- часть ошибок возникала на стыке Python-модулей.

Решение:

- новый C++-репозиторий;
- общий core для ноутбука и Pi;
- SDL2 + Dear ImGui для UI;
- OpenCV для зрения;
- ZeroMQ для обмена;
- строгие unit/parity-тесты;
- отдельные CMake-профили Windows/Pi;
- Pi можно проверять временно, не перезаписывая калибровки.

### 5.2. Утверждённые документы

Design:

`C:\Users\sweetener\Desktop\camera\docs\superpowers\specs\2026-11-18-native-optimization-design.md`

Plan:

`C:\Users\sweetener\Desktop\camera\docs\superpowers\plans\2026-11-19-native-optimization.md`

Копии в native-репозитории:

- `docs\spec.md`;
- `docs\implementation_plan.md`.

### 5.3. Выполненные задачи

#### Task 1 — каркас репозитория и CMake

Коммит: `617ab99 chore: scaffold native project`

Сделано:

- новый git-репозиторий;
- ветка `native-optimization`;
- CMake-каркас;
- C++17;
- модуль предупреждений;
- начальный smoke test;
- `.gitignore`;
- заготовки Windows/Pi-конфигураций.

Проверка: 1/1 test.

#### Task 2 — локальные runtime-данные и документы

Тот же корневой коммит `617ab99`.

Сделано:

- скопированы spec и plan;
- пути адаптированы под `camera_cpp`;
- создан gitignored `local/`;
- начальные `camera_settings.json` и `field_map.json`;
- отсутствующие `saved_gates.json` и `distance_calib.json` заменены безопасными заготовками.

Решение ledger:

- из-за unborn HEAD документы попали в первый коммит, а не во второй; содержимое не потеряно.

#### Task 3 — атомарная конфигурация и JSON

Коммит: `39ce1f8 feat(common): add atomic config foundation`

API:

- `atomic_write_text`;
- `read_json_file`;
- `contract_path`;
- `GateId`;
- порты `5555/5557/5559`.

Свойства:

- запись через временный файл в той же папке;
- `fsync`/rename;
- отсутствующая папка — ошибка;
- повреждённый JSON — `nullopt`;
- неизвестные ключи сохраняются.

Проверка: 3/3 tests.

#### Task 4 — dependency gate для ноутбучного UI

Коммит: `336e00e build: gate laptop UI dependencies`

Сделано:

- поиск SDL2/OpenGL/ImGui;
- флаг `CAMERA_CPP_HAS_LAPTOP_DEPS`;
- без зависимостей ноутбучная цель пропускается с понятным сообщением;
- описан vcpkg fallback.

Проверка: 4/4 tests.

#### Task 5 — цветовое ядро

Коммит: `c8ab8c8 feat(vision): port color conversion core`

Сделано:

- sRGB → Lab D65;
- Lab → RGB;
- `lab_in_range`;
- векторы паритета с Python/OpenCV.

Тестовые цвета:

- black;
- white;
- green;
- red;
- yellow;
- blue;
- orange.

Проверка: HSV/LAB и parity tests pass.

#### Task 6 — кластеризация и защита от ложных ворот

Коммит: `7f60e39 feat(vision): add native gate clustering with shape guard`

Сделано:

- `GateComponent`;
- `GateClusterParams`;
- `GateObject`;
- `GateStability`;
- candidate cap;
- union-find слияние;
- shape guard;
- выбор якоря;
- отбрасывание stray-компонентов.

Проверка:

- red folder survives;
- lamp rejected;
- tape rejected;
- half-gate survives;
- split posts merge;
- 256 candidate cap;
- stability confirm/lost;
- Python parity vectors.

Важный технический фикс:

- Release-сборка отключала стандартный `assert`;
- все тесты переведены на всегда активный `CAMERA_TEST_CHECK`;
- иначе тесты могли «проходить» без выполнения проверок.

#### Task 7 — self-mask и дистанция

Коммит: `d3f32e2 feat(vision): add native distance estimation and self mask`

Сделано:

- `SelfMask`;
- `build_keep_mask` через OpenCV;
- центральная область корпуса исключается;
- поддержан внешний annulus;
- disabled-маска оставляет весь кадр;
- `DistModel`;
- `DistanceEstimator`;
- аналитическая оценка по радиусу;
- hold при окклюзии;
- ограничения дистанции.

Проверка:

- центр исключён;
- внешняя область сохранена;
- disabled → all ones;
- malformed params безопасны;
- ближе/дальше монотонно;
- radius drop удерживает последнее значение;
- истёкший hold не возвращает ложную дистанцию;
- NaN/ноль не ломают estimator.

#### Task 8 — конвейер трекинга

Коммит: `b8d11a9 feat(vision): add native gate tracking pipeline`

Сделано:

- `GateThreshold`;
- `TrackInput`;
- `GateTrackResult`;
- `TrackingEngine`;
- переиспользование `cv::Mat`;
- RGB → Lab;
- `inRange`;
- self-mask;
- connected components;
- кластеризация;
- угол;
- радиус;
- bbox;
- маска;
- дистанция;
- stage timings;
- `cache_footprint_bytes`.

Найден и исправлен баг:

- центроиды `connectedComponentsWithStats` читались как `Vec2f`;
- OpenCV 5 отдаёт Nx2 `CV_64F`;
- добавлено чтение обоих вариантов.

Проверка:

- zero configured gates безопасны;
- синтетические ворота найдены;
- маска совпадает по размеру;
- угол около 0°;
- timings неотрицательны;
- 100 кадров без роста буферов.

#### Task 9 — сохранение конфигураций

Коммит: `a91fad5 feat(common): port persistent configuration stores`

Сделано:

- `GateStore`;
- `FieldMap`;
- `CamSettingsConfig`.

Свойства:

- роли `ours/opponent/unset`;
- отсутствующий `enabled` = false;
- неизвестные root/control/slot-ключи сохраняются;
- атомарная запись;
- повреждённый файл → безопасные defaults;
- диапазоны камеры:
  - exposure 1..5000;
  - gain 0..100;
  - brightness -64..64;
  - gamma 72..500;
  - saturation 0..128;
  - contrast 0..64;
  - power line 0..2;
  - dynamic framerate 0..1.

Проверка: persistence tests pass.

#### Task 10 — V4L2-захват

Коммит: `a2c4690 feat(pi): add native V4L2 camera core`

Сделано:

- `CaptureConfig`;
- 1920×1080;
- MJPG;
- 30 FPS;
- default `/dev/video0`;
- `V4l2Capture`;
- `CameraEngine`;
- OpenCV V4L2 backend;
- downscale до 640×360;
- сохранение полного FOV, без crop;
- fake backend для unit-тестов.

Проверка: capture config test pass.

#### Task 11 — Pi-сервис и ZMQ

Коммит: `ce71c3f feat(pi): wire camera service and ZMQ listeners`

Сделано:

- `status_builder`;
- `cam_settings`;
- `color_listener`;
- `CamSettingsListener`;
- `service_main`;
- JPEG-кодирование;
- multipart `[JPEG, JSON]`;
- порт видео/статуса 5555;
- цвета 5557;
- настройки 5559;
- `--help`;
- `--once`;
- `--device`;
- `--no-serial`;
- self-mask CLI;
- честный статус применения контролов;
- AE принудительно manual (`auto_exposure=1`);
- неизвестный контрол → `n/a`;
- mismatch readback не маскируется.

Проверка:

- `status_builder` tests pass;
- `cam_settings` tests pass;
- MSYS2 build green;
- `camera_service.exe --help` работает.

Технические проблемы, найденные при сборке:

- ZMQ не находился через `find_package`;
- добавлен fallback `find_library/find_path` с MSYS2-путями;
- `GateColor` использует поля `r/g/b`, а не `.rgb`;
- listener исправлен;
- CMake-блок ZMQ перенесён после создания `camera_pi_logic`.

---

## 6. Текущее состояние native-репозитория

Путь: `C:\Users\sweetener\Desktop\camera_cpp`  
Ветка: `native-optimization`  
HEAD: `ce71c3f485bf70ead3ea1122fc233c6ffdb346d6`

Коммиты:

```text
ce71c3f feat(pi): wire camera service and ZMQ listeners
a2c4690 feat(pi): add native V4L2 camera core
a91fad5 feat(common): port persistent configuration stores
b8d11a9 feat(vision): add native gate tracking pipeline
d3f32e2 feat(vision): add native distance estimation and self mask
7f60e39 feat(vision): add native gate clustering with shape guard
c8ab8c8 feat(vision): port color conversion core
336e00e build: gate laptop UI dependencies
39ce1f8 feat(common): add atomic config foundation
617ab99 chore: scaffold native project
```

Файлы:

- `HANDOFF.md` — untracked handoff;
- `.superpowers\sdd\2026-11-19-native-optimization\progress.md` — ledger;
- `local/` — ignored runtime-данные;
- `build-msys2/`, `build-win/` — ignored build outputs.

Удалённый репозиторий в `camera_cpp` не настроен. Push не выполнялся.

### 6.1. Свежая проверка

MSYS2, полный набор:

```powershell
$env:Path = 'C:\msys64\mingw64\bin;C:\msys64\usr\bin;' + $env:Path
& 'C:\msys64\mingw64\bin\ctest.exe' --test-dir build-msys2 --output-on-failure
```

Результат: **17/17 passed**.

Чистый Windows/no-OpenCV build:

```powershell
$env:Path = 'C:\Users\sweetener\AppData\Local\Microsoft\WinGet\Packages\BrechtSanders.WinLibs.POSIX.UCRT_Microsoft.Winget.Source_8wekyb3d8bbwe\mingw64\bin;' + $env:Path
& 'C:\Program Files\CMake\bin\ctest.exe' --test-dir build-win --output-on-failure
```

Результат: **12/12 passed**.

Важно:

- запуск `ctest` без нужного PATH даёт `0xc0000135`;
- это ошибка окружения, не регрессия кода;
- всегда добавлять MinGW runtime path.

---

## 7. Что осталось

- Task 12 — сборка и временный smoke Pi-сервиса на Linux;
- Task 13 — SDL2/Dear ImGui shell, CONNECT, Ctrl+V;
- Task 14 — панели UI, HSV и русский INFO;
- Task 15 — native robot_core;
- Task 16 — прошивка Mega и protocol parity;
- Task 17 — Windows release build;
- Task 18 — Pi build/verification;
- Task 19 — локальная ELP live smoke;
- Task 20 — временный Pi native live smoke;
- Task 21 — финальные метрики, отчёт, push, завершение.

### Блокеры

1. Pi на финальной проверке недоступен:
   - SSH `10.132.122.51:22` — недоступен;
   - TCP `10.132.122.51:5555` — недоступен.
2. Dear ImGui отсутствует в MSYS2 как `mingw-w64-x86_64-imgui`; нужен vendor или отдельная установка.
3. Pi native smoke не выполнялся.
4. Новый репозиторий не имеет remote и не запушен.
5. Реальные клики по INFO/HSV и Pi-настройки не проверены live.

---

## 8. Промпты

Ниже — не внутренний системный промпт среды, а рабочие промпты задачи: исходные формулировки, операционная декомпозиция и готовый промпт продолжения.

### 8.1. Исходный промпт: исправление багов

Сохранённый смысл:

```text
Сделай промпт и запусти несколько агентов, чтобы они исправляли баги и добавляли функции, но следи, чтобы они не мешали друг другу. Камеру я уже подключил.

Я нашёл следующие баги:

1. Нельзя использовать Ctrl+V во вставке поля CONNECT.
2. При проверке отслеживания ворот красной папкой красный цвет стойки лампы и изолента тоже определяются как ворота. Нужно поведение, описанное в PLAN.md / AGENTS.md.
3. Радар не закрывается по системному крестику.
4. Настройки камеры — экспозиция и другие — не применяются к выходному изображению.
5. Радар включён без выбранных ворот, но всё равно показывает ворота.
6. Добавить кнопку/окно HSV-формата, где поверх выбранных ворот отображается маска без искажения плоскости.
7. Сделать интерфейс приятнее, понятнее, проще, без лагов, плавным и стабильным.
8. Добавить INFO с русским описанием каждого раздела, кнопки, ползунка, окна вывода и остальных функций.

Разбей промпт на маленькие задачи.
```

### 8.2. Промпт оркестрации агентов

Практическая структура, использованная для параллельной работы:

```text
Ты — исполнитель одной ограниченной задачи в существующем проекте.

ЗАДАЧА:
<конкретный баг или функция>

ФАЙЛЫ, КОТОРЫЕ МОЖНО МЕНЯТЬ:
<точный список>

ФАЙЛЫ, КОТОРЫЕ МОЖНО ТОЛЬКО ЧИТАТЬ:
<точный список>

ЗАПРЕЩЕНО:
- менять файлы вне своего списка;
- запускать камеру, если аппаратный lock занят другим агентом;
- делать commit/reset/clean без указания;
- менять пользовательские незакоммиченные файлы;
- добавлять зависимости без согласования.

СНАЧАЛА:
1. Прочитай релевантные файлы и документацию.
2. Найди корневую причину, не лечи симптом.
3. Напиши failing test.
4. Покажи, что тест падает по ожидаемой причине.
5. Внеси минимальный фикс.
6. Прогони целевые и общие тесты.

ОБЯЗАТЕЛЬНЫЙ РЕЗУЛЬТАТ:
- список изменённых файлов;
- причина бага;
- что именно изменено;
- команды тестов и результат;
- что осталось непроверенным;
- известные риски.
```

Почему так:

- у агентов не было общих файлов;
- камера — один аппаратный ресурс, поэтому lock;
- каждый агент получал только свой контекст;
- интеграция общих файлов оставалась за главным исполнителем;
- параллельность не должна была создавать конфликты.

### 8.3. Промпт радикальной оптимизации

Дословно:

```text
теперь твоя новая и основная задача это максимально, повторюсь, максимально оптимизировать код и сохранить его работоспосбность. я пойду спать, а ты как закончишь переведи ноут в спящий режим. сейчас у тебя есть время чтобы задать вопросы. поищи способы оптимизации в интернете, попробуй найти скилы которые помогут тебе с этим.
```

Продолжение:

```text
с pi сегодня получится, он и ты подключены к одной сети. дипсик уже сделал способ быстрого подключения к камере, ip тот же что и был. камера останется, можешь запускать тесты на нёй и на pi. финализация коммита/PR. теперь твоя новая и основная задача это максимально, повторюсь, максимально оптимизировать код и сохранить его работоспосбность. я пойду спать, а ты как закончишь переведи ноут в спящий режим. сейчас у тебя есть время чтобы задать вопросы. поищи способы оптимизации в интернете, попробуй найти скилы которые помогут тебе с этим.
```

### 8.4. Промпт, по которому проектировался native-вариант

```text
Спроектируй и реализуй новый native C++ проект вместо постепенной правки Python.

Цели:
- максимальная производительность;
- сохранение функциональности;
- надёжность;
- единая логика ноутбука и Raspberry Pi;
- возможность проверки на реальной камере и Pi;
- отсутствие регрессий.

Ограничения:
- исходный репозиторий не ломать и не чистить;
- новый проект — отдельная папка и отдельный git-репозиторий;
- полный FOV 1920x1080, без crop;
- Pi обрабатывает 640x360;
- автоэкспозицию не включать;
- настройки камеры применять честно, без фиктивного ack;
- конфиги писать атомарно и сохранять неизвестные ключи;
- не использовать per-pixel Python/C++ циклы в горячем пути;
- переиспользовать cv::Mat;
- ограничить потоки на Pi;
- UI отделить от захвата и трекинга;
- сначала тесты, затем реализация.

Проверка:
- Windows build;
- Pi build;
- unit tests;
- Python/C++ parity;
- local ELP live smoke;
- temporary Pi native smoke;
- stage timings и FPS.

Если что-то заблокировано:
- выбрать безопасный консервативный вариант;
- записать blocker;
- не выдумывать успешную проверку.
```

### 8.5. Готовый промпт продолжения

Этот текст можно передать следующему исполнителю:

```text
Продолжи native C++ rewrite проекта камеры/ворот.

Рабочая папка:
C:\Users\sweetener\Desktop\camera_cpp

Ветка:
native-optimization

HEAD:
ce71c3f485bf70ead3ea1122fc233c6ffdb346d6

Сначала прочитай:
1. HANDOFF.md
2. .superpowers\sdd\2026-11-19-native-optimization\progress.md
3. docs\implementation_plan.md
4. docs\spec.md

Текущее состояние:
- Tasks 1–11 реализованы и закоммичены.
- MSYS2: 17/17 tests pass.
- Windows/no-OpenCV: 12/12 tests pass.
- Pi native smoke не выполнялся.
- Новый UI, robot_core, Mega firmware и финальная live-проверка не реализованы.
- Новый репозиторий не имеет remote и не запушен.

Правила:
- не трогай и не очищай C:\Users\sweetener\Desktop\camera;
- не коммить local/ и build*/;
- не записывай пароли, ключи и токены в документы/коммиты;
- не включай автоэкспозицию;
- не делай force push;
- для Pi сначала проверь доступность;
- если Pi недоступен, зафиксируй blocker и продолжай независимые задачи;
- каждый продукт-код пиши через failing test → implementation → passing test;
- после каждой задачи обновляй ledger и делай отдельный commit;
- не заявляй live-проверку без реального запуска.

Следующий шаг:
Task 12 — Pi native build/test, затем Tasks 13–16, 17–18, 19–20, 21.

Перед запуском тестов используй точные PATH-команды из HANDOFF.md.
```

### 8.6. Промпт для подготовки отчёта

```text
Сделай документ со всей выполненной работой и промптом, который использовался для решения проблемы.

Требования:
- отделить реализованное от проверенного;
- указать коммиты, ветки, тесты и результаты;
- перечислить blocker'ы;
- не приписывать успех непроверенным Pi/live-сценариям;
- включить исходные пользовательские промпты;
- включить операционный промпт агентов;
- включить готовый промпт продолжения;
- не включать секреты.
```

---

## 9. Критерии готовности на будущее

Проект можно считать завершённым только когда одновременно выполнено:

- Windows native build собирается;
- Pi native build собирается;
- все unit tests зелёные;
- parity tests зелёные;
- локальная ELP-камера работает;
- Pi-камера работает;
- CAM SET реально меняет изображение;
- Ctrl+V работает в native UI;
- HSV-окно показывает маску без искажения;
- INFO открывается и содержит русский текст;
- радар не показывает незаконфигурированные ворота;
- радар закрывается крестиком;
- robot_core проходит тесты;
- прошивка Mega проверена только после отдельного разрешения и safety gates;
- финальный отчёт содержит честный список unverified;
- ветка запушена без force push;
- ноутбук переведён в сон только после завершения.

---

## 10. Безопасность и сохранность данных

- Исходный репозиторий содержит незакоммиченные пользовательские файлы.
- Его нельзя очищать, сбрасывать или перезаписывать.
- Runtime-конфиги камеры и калибровки не должны попадать в Git.
- Pi-калибровки нельзя перезаписывать без необходимости.
- Пароли, SSH-ключи и токены не должны попадать в отчёты.
- `camera.rar` и крупные локальные архивы не должны коммититься.
- Перед любым push проверить remote и отсутствие секретов.


## 2026-11-23 — gate field-region / fragment-preservation increment

User approved the ray-LUT + fragment-preserving multi-hypothesis architecture and authorised incremental gate development. Implemented adaptive Lab field/carpet ROI with a 24 px band at 640×360; this uses the three user images annotated as blue upper-left, blue upper-right and yellow-left/blue-right, and excludes outside-wall regions where they do not match the surface mask. All filtered connected components are preserved before legacy clustering. Status gains field-region, stage/performance and fragment diagnostics. PC preview gains a cyan candidate boundary, orange raw fragments, and green legacy aggregate. Optimization: cached kernels/CC buffers; half-resolution PC diagnostic edges with buffer reuse.

Verification: 3-frame Python evaluator PASS (blue retention 100% ×3; yellow 97.225%; outer-corner occupancy 0%); Python syntax PASS; host subset 75/75, CTest 23 PASS/1 expected SKIP/0 FAIL with `-Wall -Wextra -Wpedantic`. The current container lacks OpenCV/libzmq dev packages: modified OpenCV code, new tracking tests, `camera_service`, and Pi target are uncompiled/unrun. Pi FPS/performance, Windows UI, sanitizers, clang-tidy and independent review remain open. Full calibrated ray-LUT/geometric/multi-hypothesis gate detection is not complete. Field runbook: `docs/GATE_FIELD_TEST_RUNBOOK_RU.md`; run Pi service with `--no-serial` only.
