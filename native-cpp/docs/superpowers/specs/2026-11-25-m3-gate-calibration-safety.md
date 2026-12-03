# Спецификация M3: `gate-calibration-safety` — безопасная калибровка G1/G2 и честная публикация

| Поле | Значение |
|---|---|
| Стабильный ID модуля | `gate-calibration-safety` |
| Пакет | M2–M6, 2026-11-25 |
| Версия | V1 |
| Дата | 2026-11-27 |
| Статус | **APPROVED — 2026-11-27. Одобрена командой пользователя «начинай м3»; реализация — только после отдельного одобрения плана.** |
| Ревизия | 2 (2026-11-27): административное изменение статуса; техническое содержание V1 не менялось. Ревизия 1 (2026-11-27): первая версия; по решению пользователя от 2026-11-27 recovery должен переживать перезапуск приложения |
| Родительская архитектура | `docs/superpowers/specs/2026-11-21-fisheye-gate-detection-design.md` |
| Связанные спецификации | M1 `vision-source-contract`; M2 `field-roi` (`docs/superpowers/specs/2026-11-25-m2-field-roi.md`) |
| Активное дерево | `RoboFootball_native-cpp_gate_field_test_2026-11-23/native-cpp/` |

## 1. Допущения

1. Активная UI-цель — OpenCV HighGUI `camera_ui` (`src/laptop/opencv_main.cpp` + `opencv_app.cpp`). SDL/ImGui `camera_laptop_ui` (`widgets.cpp`) — отдельная цель, в M3 не входит.
2. M1 остаётся границей источника истины: Pi-статус даёт только факт обнаружения и измерения; локально сохранённый `saved_gates.json` — авторитетный источник конфигурации `gate_enabled`, RGB/LAB и role. M3 не дублирует это состояние.
3. G1 и G2 — две физические цели, а не «синие/жёлтые» и не «левые/правые». G3 — мяч; его семантика, детектор и значения в M3 не меняются.
4. Формат `GateStore` версии 1 не меняется. Неизвестные ключи root, записи и `gates` сохраняются. Миграция версии — отдельная работа.
5. PUB — fire-and-forget: ACK/readback в протоколе нет. «Отправлено» не означает «Pi сохранил» или «Pi применил».
6. Recovery — persistent one-level backup в `saved_gates.json.bak`, переживает перезапуск приложения. Это решение пользователя от 2026-11-27; one-session undo отклонён.
7. В этой фазе запрещены Pi/SSH/сеть/камера/V4L2/service/serial/моторы/прошивка/runtime-калибровка. Проверенные факты ниже — статический анализ исходников и ранее подтверждённая host-сборка, а не новое runtime-измерение.
8. Текущий подтверждённый baseline: host CTest 38/38 до M3; Windows UI runtime и Pi build/runtime после M2 не проверялись. Число тестов после M3 фиксируется в отчёте, а не hardcode.
9. `saved_gates.json` и `saved_gates.json.bak` — пользовательские runtime-данные. Они не входят в исходники, архивы и публичные пакеты. Спецификация не перезаписывает и не читает реальный пользовательский файл.
10. Один экземпляр `camera_ui` — единственный writer конфигурации. Одновременная внешняя правка `saved_gates.json` не поддерживается; это ограничение V1, не гарантия блокировки.
11. Все новые проверки — host unit/integration на синтетических данных и временных путях. Реальный `saved_gates.json` в тестах не используется.

## 2. Цель

Сделать калибровку G1/G2 безопасной и проверяемой:

- пользователь всегда видит, какая цель редактируется;
- сохранение возможно только по явному валидному выделению внутри кадра;
- цвет берётся воспроизводимым робастным способом, а не средним по смешанному прямоугольнику;
- preview до сохранения показывает target, область, количество валидных пикселей, RGB и Lab;
- локальная запись атомарна: при отказе не меняются runtime, файл, backup и PUB;
- reset привязан к конкретной цели, требует подтверждения и не включает ворота скрыто;
- успешная мутация создаёт backup, а UNDO восстанавливает только выбранную G1/G2 и работает после перезапуска;
- статусы `local saved`, `sent to Pi`, `Pi confirmation unavailable` разделены;
- G1/G2 не влияют друг на друга и на G3;
- fail-closed: сомнительная область, битый конфиг или отказ записи не выдаются за успех.

## 3. Текущие факты источника

### 3.1 UI и target graph

- `src/CMakeLists.txt`: `camera_ui` = `laptop/opencv_main.cpp`, линкует `camera_laptop_app` + Threads. Это активное окно `Camera`.
- `camera_laptop_app` = `laptop/opencv_app.cpp`, линкует `camera_laptop_core/widgets/hsv/preview/video/status/publish`, `camera_vision_cv/vision/common`, OpenCV, ZMQ.
- `camera_laptop_ui` = SDL/ImGui `main.cpp/app.cpp/widgets.cpp/clipboard.cpp`, включается только при наличии `camera_imgui`. Это не активная цель M3.
- В `camera_ui` есть: `TARGET G1` → G2 → G3, отдельные `SAVE G1/G2/G3`, `RESET THR`, LAB-слайдеры, клавиши `R`, `+`, `-`. Выделение — drag в левом preview.
- `state_.gate_save_status` присваивается, но в `opencv_app` не рендерится; его показывает только SDL `widgets.cpp`.

### 3.2 Контракт `GateStore` и `atomic_file`

`src/common/gate_store.hpp/.cpp`:

- `GateColor{int r=255,g=255,b=255}`; `GateLab = std::array<int,6>` в порядке `[Lmin,Lmax,Amin,Amax,Bmin,Bmax]`.
- `GateRecord{bool enabled=false; std::array<int,3> rgb{{255,255,255}}; std::optional<GateLab> lab; std::string role="unset"; std::string ts;}`.
- `GateStore` хранит `path_` и `root_ = {"version":1,"gates":{}}`.
- `load(path)` строго требует root-объект и целочисленную версию 1; строка `"1"` и `1.0` отклоняются. Валидные записи сохраняют неизвестные ключи; неизвестные root-ключи сохраняются.
- Невалидные слоты при `load` **пропускаются и не попадают в `root_`**, поэтому следующий `save_atomic()` может молча удалить их из файла. Это подтверждённый риск потери данных.
- `parse_record` требует `rgb` ровно из 3 целых 0..255; `enabled` — bool; role — только `ours`/`opponent`; `lab` — только если проходит `valid_lab`; иначе LAB = nullopt, без фабрикации.
- `upsert(id,color,role,lab)` меняет `root_` до записи, **всегда ставит `enabled=true`**, обновляет `ts`, пишет LAB или сохраняет существующий, а при role не `ours`/`opponent` **удаляет role**.
- `save_atomic() const` сериализует текущий `root_`, пишет через `atomic_write_text`, возвращает bool. Backup и транзакции нет. Ошибка не откатывает уже изменённый `root_`.
- `atomic_write_text` пишет temp, делает fsync/_commit, затем `MoveFileExW(MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)` на Windows или `rename` на POSIX; temp удаляется при ошибке. Backup не создаёт.

### 3.3 Все текущие пути записи и публикации

| Путь | Код | Текущее поведение | Риск M3 |
|---|---|---|---|
| `save_gate(slot)` | `opencv_app.cpp:474` | Без выделения берёт центр 40×40; с выделением — `cv::mean` по всему clipped-прямоугольнику. `state_.gate_colors` и `gate_enabled=true` меняются до `save_atomic()`. Передаёт role `"unset"`, поэтому **стирает сохранённую role**. Всегда ставит `colors_dirty_=true`. Пишет `Gx saved`/`Gx save failed` только в log. | Главный путь: fallback, смешанное среднее, публикация несохранённого конфига, потеря role. |
| LAB slider | `opencv_app.cpp:867-885` | Берёт сохранённый LAB или default `{50,90,-20,20,-20,20}`, делает `upsert`, **игнорирует `save_atomic()`**, ставит dirty и статус `Gx thr i=value`. | Успех показывается при отказе записи; default LAB фабрикуется для некалиброванных ворот. |
| `R`, `+`, `-` | `opencv_app.cpp:942` (`calibrate_lab`) | `R` пересчитывает LAB из `state_.gate_colors`; `+/-` меняют все 6 компонент. `upsert`, **игнорирует save**, dirty=true, статус `Gx LAB tuned`. | То же; источник RGB может быть default, а не сохранённый. |
| `RESET THR` | `opencv_app.cpp:887-918` | Первое нажатие — глобальный `reset_pending_` + время; второе в течение 3 с сбрасывает **текущий `target_gate_`**, а не слот первого нажатия. Делает `upsert` с текущим цветом, role и default LAB; **игнорирует save**; dirty=true; статус `Gx thresholds reset`. | Сброс не той цели; включение ворот и запись default цвета; ложный успех. |
| `set_gate_role(slot,role)` | `opencv_app.cpp:996` | `upsert` с текущим цветом, role, LAB; **игнорирует save**; dirty=true; статус `Gx role ...`. | Ложный успех; возможна потеря/подмена полей. |
| `load_saved_gates()` | `opencv_app.cpp:322` | Путь `saved_gates.json`; при `load()==false` пишет `saved_gates.json not found; gates disabled`, не различая missing/corrupt. State-цвета остаются hardcoded default, ворота disabled. | Битый файл неотличим от отсутствующего; последующая запись может затереть его. |
| `publish_colors()` | `opencv_app.cpp:531` | Строит payload из `state_.gate_enabled/gate_colors`, `gate_store_.roles()` и LAB. При `!bound()` выходит. После `publish_gates()` **всегда очищает `colors_dirty_`**, даже если send не удался. | Несохранённый или неотправленный конфиг выглядит синхронизированным. |
| Pi `ColorListener` | `src/pi_camera/color_listener.cpp` | `update_store_from_root` делает `upsert` + возвращает `save_atomic()`. `loop` **игнорирует возврат**; печатает только parse error. Runtime store уже изменён до save. | Ошибка persistence на Pi молчаливая; runtime расходится с диском. |
| SDL `widgets.cpp` | `widgets.cpp:157-204` | Отдельный `GateStore`, локальный save проверяется, затем отдельный `send_json_pub`; статус рендерится. Использует `enabled` как role. | Не цель M3; при общих изменениях не должен стать источником другой семантики. |

### 3.4 Publisher и Pi-контракт

- `src/laptop/gate_publisher.cpp`: `send_text` возвращает void, вызывает `zmq_send(..., ZMQ_DONTWAIT)` и игнорирует результат. `publish_gates` собирает `{gates:[{id,rgb,lab?,role?}], rgb:first}` и вызывает void send. ACK/readback нет.
- `src/laptop/state.hpp`: `gate_enabled[3]`, `gate_colors[3]` с default yellow/blue/orange, `radar_gates`, `gate_save_status`. Комментарий фиксирует, что локальный saved config авторитетен для `gate_enabled`, Pi-статус даёт только found/measurements.
- `src/laptop/preview_support.cpp`: `fit_rect` делает letterbox; `preview_point_to_image` отвергает точку вне fitted rect, округляет и clamp-ит к кадру. Это существующий контракт, его нужно использовать, а не дублировать.

### 3.5 Тесты

- `tests/common/gate_store_test.cpp`: round-trip, unknown root/slot keys, строгая versión, malformed RGB, roles, nullable LAB, missing file. Нет отказа записи, backup/undo, сохранения malformed-слота.
- `tests/common/atomic_file_test.cpp`: write/replace/relative path/missing parent/stale temp. Нет fault injection и backup.
- `tests/laptop/preview_support_test.cpp`: `bgr_to_rgba`, `fit_rect` wide/tall, corners/outside. Нет нормализации выделения, min-size, привязки к target.
- `tests/laptop/opencv_app_test.cpp`: только чистые helpers/кадры; нет selection/save/reset/slider/role/publish-статусов.
- `tests/laptop/gate_publisher_test.cpp` существует; проверяется payload, но не результат send.
- Полный CTest до M3: 38/38 на host.
- Ошибка `gate_store_test` lines 139-140 сейчас ожидает, что malformed-слот исчезает после save (`gates.empty()`). Если M3 сохраняет raw malformed-слот, это ожидание должно быть изменено осознанно, с объяснением в тесте.

### 3.6 Документы и пользовательские данные

- `docs/PC_UI_WORKFLOW.md`: `saved_gates.json` — пользовательские данные, исключаются из исходников; SAVE G1/G2/G3 сохраняет локально и передаёт; в архиве может быть старый LAB/RGB; полевая процедура: TARGET G1 → прямоугольник по solid interior → release → SAVE G1; затем G2; **не назначать G1/G2 по синему/жёлтому или стороне кадра; не менять G3 (мяч)**.
- `docs/GATE_FIELD_TEST_RUNBOOK_RU.md:150-155`: исторический `saved_gates.json` — только пример; компактный перенос намеренно не копирует runtime-калибровку; G1/G2 калибруются в обновлённом Windows UI.
- `docs/VERIFICATION.md`: исторические SAVE G1..3/CAM SET; `saved_gates.json` нужно перекалибровать вживую.
- `docs/ARCHITECTURE.md`: runtime state files лежат в root по дизайну.
- `docs/PC_UI_MIGRATION_NOTES.md`: пользовательские калибровки исключаются из update archive.
- `docs/DEPLOY.md`: deploy копирует `saved_gates.json` и sha256.
- `saved_gates.json` и новый `.bak` не должны попадать в архивы; это нужно отразить в документации на фазе реализации.

## 4. Расследование и подтверждённая причина

### 4.1 Главный сценарий: «saved», которого нет на диске

1. Пользователь не сделал выделение (или сделал, но приложение считает, что его нет) и нажимает `SAVE G1`.
2. `save_gate` молча берёт центр 40×40, считает среднее по смешанной области и строит LAB.
3. `gate_store_.upsert` меняет `root_`, ставит `enabled=true` и стирает role.
4. `state_.gate_colors`, `state_.gate_enabled` и `colors_dirty_=true` меняются до записи.
5. `save_atomic()` падает. В log попадает `G1 save failed`, но в `camera_ui` нет видимого статуса; `gate_save_status` не рендерится.
6. `publish_colors()` на следующем цикле отправляет на Pi новый цвет/включение, которых нет в файле.
7. После перезапуска загружается старый файл. Пользователь видел «saved» и Pi-конфиг, но фактическое состояние другое.

Это не косметический дефект. Это нарушение целостности конфигурации: runtime и Pi опережают persistence.

### 4.2 Сценарий reset не той цели

1. Пользователь нажимает `RESET THR` при `TARGET G1`.
2. Между нажатиями меняет target на G2.
3. Второе нажатие сбрасывает `target_gate_ == 2`, то есть G2, хотя подтверждение начиналось для G1.
4. `upsert` пишет default LAB, текущий (возможно, default) цвет, `enabled=true`, игнорирует ошибку save и ставит dirty.

Даже если файл не записался, runtime уже изменён и будет опубликован.

### 4.3 Сценарий LAB/role

- Slider, `R`, `+`, `-`, role вызывают `upsert` и игнорируют `save_atomic()`.
- Для некалиброванных ворот slider стартует с default LAB `{50,90,-20,20,-20,20}`; это выглядит как сохранённые пороги, хотя записи нет.
- `save_gate` передаёт role `"unset"`, поэтому обычное сохранение цвета удаляет `ours`/`opponent`. Role и цвет конфликтуют.

### 4.4 Сценарий Pi listener

Pi принимает конфиг, `upsert` меняет runtime, затем `save_atomic()` может упасть. `loop` игнорирует возврат, поэтому Pi работает с конфигом, который не переживёт рестарт, а PC об этом не узнает. ACK в протоколе отсутствует, поэтому PC не должен заявлять «Pi applied».

### 4.5 Корневые причины

1. Публикация и state-изменения происходят до подтверждённой атомарной записи.
2. `GateStore::upsert` — мутирующая операция без транзакции; `save_atomic` не откатывает память.
3. Нет явной привязки selection/save/reset к target.
4. Нет обязательного валидного выделения; есть center-fallback.
5. Нет робастной оценки цвета; mean включает фон и края.
6. Нет видимого статуса; `gate_save_status` не рендерится в `camera_ui`.
7. Нет backup/undo; ошибка записи необратима для пользователя.
8. Результат PUB не проверяется, dirty очищается безусловно.
9. Pi listener не различает parse error и persistence error.
10. `GateStore` теряет malformed-слоты при load/save.

## 5. Границы (scope)

### Входит

- Явное прямоугольное выделение G1/G2, валидация, нормализация, clipping, min-size.
- Робастная статистика цвета, preview-метрики, целевой gate ID.
- Привязка `SAVE Gx`, LAB-слайдеров, `R`, `+`, `-`, `RESET`, role и UNDO к target G1/G2.
- Транзакционная запись `GateStore`: staging → backup → atomic write → commit памяти.
- Persistent one-level backup `saved_gates.json.bak`; UNDO после перезапуска.
- Явный reset с подтверждением, timeout, привязкой к слоту, backup и безопасным отказом.
- Раздельные статусы local saved / PUB sent / PUB failed / confirmation unavailable.
- Missing/corrupt/malformed config: отсутствие фабрикации, read-only для unreadable, сохранение raw malformed-слота.
- Минимальное hardening Pi listener: batch-транзакция, отказ от runtime-commit при ошибке persistence, лог; без ACK.
- Host-тесты, включая fault injection, и regression полного CTest.

### Не входит

- Семантика, детектор и значения G3 (мяч). `SAVE G3`, reset G3, role G3, LAB G3 не входят в приёмочную матрицу M3.
- Polygon/mask ROI (вариант B) и rectified fisheye/ray-LUT (вариант C).
- Изменение версии/схемы `GateStore` или миграция.
- Новый ACK/readback-протокол Pi, статус «Pi applied», подтверждение сохранения на Pi.
- Автоматическое обнаружение дрейфа цвета/калибровки.
- SDL/ImGui UI как приёмочная цель.
- Pi build/runtime, SSH, камера, V4L2, service, serial, моторы, прошивка, FPS/thermal, ASan/UBSan/clang-tidy.
- Многоуровневый undo journal, export/import, восстановление конфига из backup при corrupt live file.
- Назначение G1/G2 по цвету/стороне; изменение смысла G3.
- Правка `saved_gates.json`, `imgui.ini`, `FIX_LOG.md`, незавершённых планов в этой фазе.

## 6. Правила источника истины

1. `saved_gates.json` на диске — авторитетная persisted-конфигурация. Runtime-состояние не может быть «новее» успешной записи.
2. `GateStore::root_` может содержать staging-кандидат только внутри транзакции; UI-состояние и PUB используют только committed root.
3. `state_.gate_colors` и `state_.gate_enabled` обновляются **после** успешного atomic write. Нарушение этого порядка — баг.
4. `saved_gates.json.bak` — предыдущая известная конфигурация, а не второй live-источник. Его читает только UNDO/диагностика.
5. Missing file: записей нет, ворота disabled; первый SAVE разрешён, но не фабрикует записи.
6. Unreadable root/version: read-only; никакой overwrite, никакая фабрикация.
7. `local saved` требует успешной atomic write. Иначе статус только failure.
8. `sent to Pi` требует полного `zmq_send`; это не persistence и не применение на Pi. Без ACK статус «Pi applied» запрещён.
9. G1/G2 изолированы; G3 не меняется. Роль и цвет не выводятся из стороны кадра.
10. Любой новый путь записи G1/G2 обязан использовать общий транзакционный контракт, а не `upsert` + `save_atomic` напрямую.

## 7. Предлагаемый контракт V1

### 7.1 Target, selection и сохранение

- `target_gate_` — 1..3. Безопасный путь M3 — только 1 и 2.
- Selection начинается только в левом preview (`preview_areas()[0]`), обе точки проходят через существующий `preview_point_to_image`. Точка вне fitted rect — отказ, без clamp и без fallback.
- Прямоугольник нормализуется, включает конечную точку (+1), затем clipping к кадру. Требования: `width >= 8`, `height >= 8`, `area >= 64` исходных пикселей. Иначе `REFUSED: selection too small/degenerate`.
- Selection привязывается к target на момент начала drag и к generation источника/разрешения. Смена target, connect/disconnect, смена разрешения инвалидирует selection и очищает preview-метрики.
- `SAVE G1/G2` требует `target_gate_ == slot` и валидную selection. Иначе явный отказ; никаких изменений store/state/file/dirty/PUB. Center 40×40 запрещён.
- `SAVE G3` не входит в M3. Реализация обязана явно сохранить legacy-поведение G3 или не трогать его; улучшать/менять G3 в M3 запрещено.
- Успешный SAVE G1/G2:
  - сохраняет существующую role (не стирает её);
  - ставит `enabled=true` (текущая семантика SAVE), что явно отображается в статусе;
  - обновляет `ts` только успешной транзакцией;
  - после commit обновляет state, ставит dirty и публикует;
  - очищает pending selection; при отказе selection сохраняется для повторной попытки.
- При неудаче SAVE selection сохраняется, state/file/backup/dirty не меняются; статус failure.

### 7.2 Робастная статистика цвета

Вход — `portrait_frame_` в RGB, 8 бит, 3 канала. ROI уже clipped.

1. `total = w * h`.
2. Для каждого канала независимо: отсортировать значения; медиана — среднее двух центральных для чётного N (с округлением) или центральный элемент для нечётного.
3. MAD — медиана `abs(value - median)` тем же правилом.
4. `tol_c = max(10, lround(3.0 * 1.4826 * MAD_c))`.
5. Если хотя бы один `tol_c > 48` — **отказ `non_uniform`**, допуск не расширяется и не clamp-ится: смешанная/градиентная область не должна усредняться.
6. Inlier — пиксель, у которого все три канала лежат в `median_c ± tol_c`.
7. `valid = count(inliers)`. Требования: `valid >= 32` и `valid * 100 >= total * 60` (не менее 60%). Иначе отказ `insufficient_valid_pixels`.
8. Сохраняемый RGB — среднее по inlier-пикселям по каждому каналу, `lround`, clamp 0..255.
9. LAB — существующий `rgb_to_lab_u8` от сохранённого RGB; диапазон как сейчас: L ±10, A ±15, B ±15, с clamp.
10. Preview показывает: target, ROI (`x,y,w,h`), `total`, `valid`, `rejected`, median RGB, saved mean RGB, Lab center и Lab range, reason отказа.
11. Константы V1: `kMinRoiSide=8`, `kMinRoiArea=64`, `kMinValidPixels=32`, `kMinValidFraction=0.60`, `kMinTolerance=10`, `kMadScale=3*1.4826`, `kMaxTolerance=48`. Их изменение после одобрения — отдельное решение.

Смысл: медиана и MAD устойчивы к краям/фону; inlier-mean даёт объяснимое среднее только по одной поверхности; при неоднородной области система отказывает, а не сохраняет смесь. Это не benchmark и не подбор под конкретный кадр.

### 7.3 Транзакционная запись `GateStore`

Предлагаемые имена; окончательные сигнатуры фиксируются в плане.

- `enum class GateLoadStatus { Ok, Missing, Invalid };`
- `struct GateLoadReport { GateLoadStatus status; std::string error; std::array<bool,3> invalid_slots; };`
- `struct GateCommitResult { bool ok; bool backup_created; std::string error; };`
- `GateLoadReport load_checked(path)` — различает missing и invalid.
- `GateCommitResult commit_records(span<const GateRecordUpdate>)` — одна транзакция для одного или нескольких слотов (нужна Pi listener для batch).
- `GateCommitResult commit_record(GateId, const GateRecord&)` — convenience для UI.
- `std::optional<GateRecord> gate(GateId) const;`
- `std::vector<int> differing_slots(const GateStore& other) const;` — для UNDO.
- `bool restore_slot_from_raw(GateId, const nlohmann::json& raw_slot)` — для UNDO с неизвестными полями.
- Тестовый writer seam: `GateStore` принимает optional atomic writer (production default — `atomic_write_text`), чтобы детерминированно инжектировать отказ backup/live без прав ОС. Это только тестовый шов, не публичная настройка UI.

Алгоритм `commit_records`:

1. Проверить все id и записи до записи. Невалидная запись — отказ без изменений.
2. `candidate = root_` (полная копия, включая неизвестные root/gates/record keys и raw malformed-слоты).
3. Для каждого обновления изменить только известные поля целевого слота, сохранив неизвестные ключи записи. Другие слоты не трогать.
4. Сериализовать candidate.
5. Если live-файл существует: прочитать его текущие байты и атомарно записать в `saved_gates.json.bak`. Ошибка backup — отказ, live/память не менять.
6. Атомарно записать candidate в live. Ошибка — отказ; live остаётся старым, backup остаётся старым, память не меняется.
7. Только после успеха: `root_ = std::move(candidate)`; вернуть `ok=true`, `backup_created` по факту.
8. Если live-файла нет (первый SAVE): backup не создаётся, писать сразу live; UNDO недоступен.

Свойства:

- `upsert` остаётся для совместимости, но новые UI-пути его не используют. `save_atomic` остаётся, но не является транзакционным API для M3.
- `ts` обновляется только при успешной записи; при отказе остаётся старым.
- Неизвестные ключи root, `gates` и записи сохраняются на load/commit/save/backup/undo.
- Malformed-слот сохраняется как raw JSON, не материализуется в `GateRecord`; другие слоты остаются рабочими.
- Ошибка `atomic_write_text` пробрасывается в `GateCommitResult.error` и в UI/log; не заменяется общим «saved».
- Версия остаётся 1. Никакой миграции.

### 7.4 Load: missing, corrupt, malformed

- Missing (`load_checked` = Missing): store пуст, gates disabled, `config_state=missing`, статус `no saved_gates.json; calibration required`. SAVE разрешён, первый SAVE создаёт файл без backup; UNDO недоступен.
- Invalid root/JSON/version/`gates`-тип: store пуст, gates disabled, `config_state=unreadable`, **read-only**. Любая мутация G1/G2 отказывает `saved_gates.json unreadable; writes disabled`; live-файл не перезаписывается. Восстановление — вручную переименовать/удалить файл; автоматический overwrite запрещён.
- Valid version 1, но слот malformed: raw-слот сохраняется, `gate(id)` = nullopt, `invalid_slots[id]=true`; остальные слоты доступны. Статус `Gx record unreadable; not calibrated`; запись в другие слоты разрешена и не удаляет raw malformed-слот.
- Unknown root/gates/record keys сохраняются.
- Default-цвета UI (`{255,255,0}`, `{0,128,255}`, `{255,128,0}`) не становятся записями GateStore и не считаются калибровкой. Они отображаются как `not calibrated`, если записи нет.

### 7.5 UI-статус и отображение

Добавить явный `GateUiStatus` (в `state.hpp` или отдельном заголовке), доступный через `state()`:

- `target_gate` (1..3);
- `config_state`: `ok` / `missing` / `unreadable`;
- `selection`: `none` / `valid` / `invalid` + reason;
- `sample`: ROI, total, valid, rejected, median RGB, mean RGB, Lab center/range;
- `last_operation`: save / lab / reset / role / undo;
- `local_state`: `idle` / `saved` / `failed` + detail;
- `pi_state`: `not_attempted` / `not_connected` / `sent` / `failed`;
- `pi_confirmation_available = false`;
- `publish_pending` (бывший `colors_dirty_`);
- `undo_state`: `none` / `available(slot)` / `ambiguous` / `backup_invalid`;
- `reset_pending_slot` (0 = нет);
- `text` для рендера.

Требования:

- `camera_ui` рендерит статус постоянно, не только в log: под кнопками или в отдельной строке. Log может дублировать, но не является единственным носителем.
- Статус всегда содержит target и операцию. Примеры стабильных токенов для тестов: `LOCAL SAVED`, `LOCAL SAVE FAILED`, `SENT TO PI`, `PI SEND FAILED`, `PI NOT CONNECTED`, `CONFIRMATION UNAVAILABLE`, `REFUSED`, `BACKUP SAVED`, `UNDO`, `READ-ONLY`.
- При отказе локальной записи статус не содержит `LOCAL SAVED`/`SENT`; при отказе PUB локальный успех остаётся видимым отдельно, PUB — `PI SEND FAILED; RETRY PENDING`.
- Preview слева: target, рамка, метрики; при invalid — причина.
- Слайдеры: `Gx LAB (saved)` при наличии LAB; `Gx LAB (not calibrated)` при отсутствии. Редактирование без сохранённого LAB запрещено.
- Reset: `RESET G1? press again within 3s` / `CONFIRM RESET G1?`; target в тексте обязателен.
- UNDO: видимая кнопка/строка, не только скрытая клавиша; при доступности `UNDO G1`, иначе `UNDO unavailable: ...`.
- `state_.gate_save_status` можно оставить для SDL-совместимости, но `camera_ui` не должен полагаться на него как на единственный статус.

### 7.6 SAVE G1/G2: точный порядок

1. Проверить `slot in {1,2}`, `target_gate_ == slot`, непустой кадр, валидную selection.
2. Пересчитать sample по текущему кадру; при invalid — `REFUSED: <reason>`, выход без изменений.
3. Построить кандидат: `rgb=sample.mean`, `lab` по текущему правилу, `enabled=true`, `role` = существующая role (если была), `ts` = сейчас.
4. Вызвать `commit_record`. При ошибке: статус `Gx LOCAL SAVE FAILED: <error>; previous config kept`; state/file/backup/dirty не менять; PUB не вызывать.
5. При успехе: обновить `state_.gate_colors[index]`, `gate_enabled[index]=true`, `publish_pending=true`, `last_operation=save`, `local_state=saved`, `backup_created`; очистить selection; статус `Gx LOCAL SAVED` + backup.
6. Вызвать publish; обновить только `pi_state`/`publish_pending`, не затирая local saved.
7. При первом SAVE без файла backup_created=false; статус `Gx LOCAL SAVED; no previous config to back up`.
8. Повторный SAVE с существующим файлом создаёт `.bak` с предыдущей конфигурацией.

### 7.7 LAB-слайдеры, `R`, `+`, `-`

- Применимы только к G1/G2. Требуется committed-запись с RGB и LAB; иначе `REFUSED: Gx has no calibrated thresholds; save color first`. Default LAB не подставляется в store.
- Slider: новый LAB = сохранённый LAB с изменённой компонентой; RGB/enabled/role сохраняются; `ts` обновляется успешной транзакцией.
- `R`: пересчитать LAB из **committed saved RGB**, не из `state_.gate_colors` default. Если RGB нет — отказ.
- `+`/`-`: изменить все 6 компонент на ±2 с clamp; сохранить остальные поля.
- При ошибке записи: state/file/backup/dirty не меняются; статус `Gx LOCAL SAVE FAILED`; PUB не вызывать.
- При успехе: state LAB обновляется, `publish_pending=true`, статус `Gx LAB SAVED`, затем PUB.
- Один keypress `+`/`-` — одна транзакция и один backup. One-level UNDO откатывает только последний keypress; это ограничение документируется.
- Слайдеры не показывают default LAB как сохранённые; при отсутствии LAB — `not calibrated`.

### 7.8 RESET THR

- Применим только к G1/G2. Требуется committed-запись с LAB; иначе `RESET Gx refused: no saved thresholds`.
- Первое нажатие: сохранить `reset_pending_slot = target`, `reset_pending_time`, `config_generation`; статус `RESET Gx? press again within 3s`; никаких изменений файла/state/PUB.
- Второе нажатие в течение 3 с и при том же target/generation: кандидат LAB = default `{50,90,-20,20,-20,20}`; RGB, enabled и role сохраняются; `commit_record` создаёт backup pre-reset.
- При успехе: state LAB обновляется, `publish_pending=true`, статус `Gx THRESHOLDS RESET; BACKUP SAVED`, затем PUB. Reset **не включает** ворота, если они были disabled, и **не пишет default цвет**.
- При ошибке: `RESET FAILED; PREVIOUS CONFIG KEPT`; state/file/backup/dirty не меняются; PUB не вызывать.
- Timeout, смена target, любая успешная мутация или смена generation: `RESET Gx cancelled`; pending сбрасывается.
- Тест времени не должен спать 3 секунды; нужен pure helper или инжектируемый clock.

### 7.9 Role

- `set_gate_role(slot,role)` применим к G1/G2; role `ours`/`opponent`/`unset` (unset явно удаляет role, как сейчас).
- Сохраняет RGB, LAB, enabled; `ts` обновляется успешной транзакцией.
- При ошибке: state/file/backup/dirty не меняются; статус `Gx ROLE FAILED`; PUB не вызывать.
- При успехе: `publish_pending=true`, статус `Gx ROLE SAVED`, затем PUB.
- SAVE цвета обязан сохранять role; role-изменение обязано сохранять цвет.
- G3 role в M3 не меняется; попытка — явный отказ `role not applicable to G3` (или G3-путь остаётся legacy и не входит в приёмку; окончательно фиксируется планом).

### 7.10 UNDO и persistent backup

Файл: `saved_gates.json.bak` рядом с live. Один уровень, полный JSON предыдущей конфигурации. Создаётся перед каждой успешной мутацией (save/lab/reset/role), если live уже существует. Если backup записать нельзя — мутация отменяется.

- Backup переживает перезапуск. После рестарта UNDO доступен, если backup валиден.
- UNDO:
  1. Загрузить backup в отдельный `GateStore` (read-only), проверить версию/записи.
  2. Сравнить semantic-записи backup и live для слотов 1..3. Ровно один слот должен отличаться; иначе `UNDO unavailable: nothing/ambiguous`.
  3. Отличающийся слот обязан быть G1/G2 и совпадать с текущим `target_gate_`; иначе `UNDO Gx available; TARGET is Gy` / `UNDO G3 out of scope`.
  4. Восстановить **только этот слот** из raw backup-записи, включая неизвестные поля; другие слоты, root и unknown keys не трогать.
  5. Записать через ту же атомарную транзакцию (backup не ротировать, чтобы UNDO не превращался в toggle).
  6. При успехе обновить state, `publish_pending=true`, статус `UNDO Gx LOCAL SAVED`; при ошибке — `UNDO FAILED; CONFIG UNCHANGED`.
- После успешного UNDO backup и live совпадают по этому слоту; повторный UNDO недоступен, пока не будет новой мутации.
- Backup corrupt/missing/ambiguous → UNDO недоступен, live не меняется; статус явный.
- Reset backup — тот же механизм: backup pre-reset позволяет вернуть LAB, цвет и enabled.
- UNDO не восстанавливает несколько слотов и не является multi-level history.
- `.bak` — пользовательские данные; исключается из архивов; не перезаписывается вручную.

### 7.11 PUB и Pi listener

- `GatePublisher::send_text` возвращает bool: успех только если `zmq_send` вернул полный размер сообщения; `EAGAIN`/частичная отправка — false.
- `publish_gates` возвращает bool; `publish_colors` возвращает `PublishResult` и обновляет `GateUiStatus.pi_state`.
- Публикуется только committed config. Local save failure → PUB не вызывается, `publish_pending=false`.
- PUB not bound: `PI NOT CONNECTED`; если local save успешен, `publish_pending=true` для будущей синхронизации.
- PUB send failure: `publish_pending` остаётся true, статус `PI SEND FAILED; RETRY PENDING`; periodic retry в существующем 10-секундном окне сохраняется.
- PUB send success: `publish_pending=false`, статус `SENT TO PI; CONFIRMATION UNAVAILABLE`. Никогда не `Pi applied`/`Pi saved`.
- Pi listener: разобрать и валидировать весь batch до изменений; невалидный batch — отказ целиком, runtime/store не менять. Валидный — `commit_records` одной транзакцией; при ошибке persistence runtime остаётся старым, ошибка логируется, возврат false. `loop` обязан проверять возврат и логировать, а не игнорировать.
- ACK/readback не добавляется. PC не может утверждать, что Pi сохранил или применил конфиг.
- Legacy top-level `rgb`/`lab` → gate 1 сохраняется.

### 7.12 G1/G2 изоляция и G3

- Любая мутация G1/G2 затрагивает ровно один слот. Staging-копия гарантирует, что остальные слоты и unknown keys не меняются.
- SAVE цвета сохраняет role; reset сохраняет RGB/enabled/role; LAB-правки сохраняют RGB/enabled/role; role сохраняет RGB/LAB/enabled; UNDO восстанавливает весь target-слот.
- G3: детектор, семантика, значения, default-цвет и payload не меняются. `SAVE G3`/reset G3/role G3 не входят в приёмку M3; реализация не должна улучшать G3 «заодно».
- Тесты G1/G2 обязаны сравнивать все поля G2/G3 до и после, включая `enabled`, RGB, LAB, role, ts и unknown keys.
- G1/G2 не назначаются по цвету или стороне изображения.

## 8. Варианты

### Вариант A — validated rect + robust stats + transaction + persistent backup (рекомендуется)

Минимальный путь без новых зависимостей: явный прямоугольник, median/MAD/inlier-mean, staging→backup→atomic→commit, `.bak` + UNDO, честные статусы, Pi listener fail-closed. Закрывает все 12 обязательных требований и не блокируется ray-LUT.

### Вариант B — polygon/mask ROI

Лучше повторяет форму ворот в fisheye, но требует нового UI выделения, больше тестов и сложнее объяснимость. Не блокирует safety-фиксы; отложен до доказанной недостаточности A.

### Вариант C — rectified fisheye + ray-LUT

Требует per-camera intrinsics/ray-LUT и отдельной калибровки. Не является заменой проверке центрального fallback; отложен.

### Recovery

- **R2 — persistent one-level backup (выбран 2026-11-27):** `.bak`, UNDO после рестарта, reset recoverable.
- R1 — one-session undo: отклонён; не переживает рестарт.
- R3 — export/import или multi-level journal: отложен; больше кода и пользовательских файлов.

## 9. Отказные режимы

| Режим | Ожидаемое поведение |
|---|---|
| SAVE без selection | `REFUSED: no selection`; file/store/state/dirty/PUB не меняются |
| Selection вне preview | `REFUSED: selection outside`; без clamp/fallback |
| Selection < 8×8 или area < 64 | `REFUSED: selection too small`; без center-fallback |
| Пустой кадр | `REFUSED: no frame`; без записи |
| Смешанная/градиентная область, tol > 48 | `REFUSED: non_uniform`; без сохранения смеси |
| Valid < 32 или < 60% | `REFUSED: insufficient valid pixels`; без сохранения |
| Target не совпадает с SAVE Gx | `REFUSED: TARGET is Gy`; без изменений |
| Смена target после selection | selection очищена; SAVE отказывает |
| Backup write fail | Мутация отменена; live/state/dirty не меняются; `BACKUP FAILED` |
| Live write fail | Live/state/dirty не меняются; backup сохраняет прежнюю конфигурацию; `LOCAL SAVE FAILED` |
| Первый SAVE write fail | Файла нет; store/state не меняются; UNDO недоступен |
| Corrupt/неверная version | Read-only; live не перезаписывается; `READ-ONLY` |
| Missing file | Пустой store, gates disabled; первый SAVE разрешён; без фабрикации |
| Malformed слот | Raw сохранён, не материализован; другие слоты работают; `Gx record unreadable` |
| Slider/R/± без LAB | `REFUSED: no calibrated thresholds`; default не сохраняется |
| Slider/R/± write fail | State/file/dirty не меняются; `LOCAL SAVE FAILED`; PUB не вызывается |
| Reset без LAB | `REFUSED: no saved thresholds`; без pending |
| Reset: timeout/target change | `RESET Gx cancelled`; без записи |
| Reset: write fail | Enabled/цвет/LAB прежние; `RESET FAILED; PREVIOUS CONFIG KEPT`; PUB не вызывается |
| Reset disabled gate | Enabled остаётся false; reset только LAB |
| UNDO: backup missing/corrupt | `UNDO unavailable`; live не меняется |
| UNDO: 0 или >1 отличающихся слота | `UNDO unavailable: nothing/ambiguous`; live не меняется |
| UNDO: target mismatch | `UNDO Gx available; TARGET is Gy`; live не меняется |
| UNDO write fail | `UNDO FAILED; CONFIG UNCHANGED`; live не меняется |
| PUB not bound | `LOCAL SAVED; PI NOT CONNECTED`; publish_pending=true |
| PUB send fail | `LOCAL SAVED; PI SEND FAILED; RETRY PENDING`; publish_pending=true |
| PUB send success | `LOCAL SAVED; SENT TO PI; CONFIRMATION UNAVAILABLE`; никогда «applied» |
| Pi listener save fail | Runtime/store не меняются; ошибка в логе; без ACK; PC всё равно «confirmation unavailable» |
| G1/G2 mutation | G2/G3 и G3 payload не меняются |
| G3 mutation в M3 | Вне приёмки; legacy-путь не улучшается и не ломается |
| Failed save + restart | Загружается прежний файл; никаких фантомных ворот |
| Successful save + restart | Загружается новый файл; backup доступен для UNDO |

## 10. Матрица тестов

Все тесты — host, на временных путях; реальный `saved_gates.json` не трогать. RED-тест должен падать по ожидаемой причине до реализации, затем GREEN, затем refactor.

| ID | Сценарий | Ожидание | Статус |
|---|---|---|---|
| T1 | SAVE G1 без drag; SAVE G1 при TARGET G2; SAVE G2 при TARGET G1 | Отказ, нет файла/записи/enabled/dirty/PUB; статус `REFUSED`; center 40×40 не используется | новый |
| T2 | Точки вне preview; 1×1; 7×8; 8×7; area < 64; пустой кадр | Отказ без clamp/fallback; store/state не меняются | новый |
| T3 | Preview 468×520, кадр 720×1280: углы, края, +1, clipping | Точный source rect; нет выхода за кадр; размеры совпадают с ожидаемыми | расширить `preview_support_test` |
| T4 | Синтетика RGB: uniform + шум; 70% gate + 30% фон; 50/50; градиент; известные median/MAD/tol | Uniform/70% сохраняют gate-цвет в допуске; 50/50/градиент → `non_uniform`/`insufficient`; точные ожидаемые RGB/Lab | новый `gate_sampling_test` |
| T5 | Preview-метрики для valid/invalid ROI | Target, ROI, total/valid/rejected, median/mean RGB, Lab range и reason совпадают с sampler | новый |
| T6 | Валидный файл + инжектированный отказ live-write | `commit` false; память/файл/backup прежние; UI `LOCAL SAVE FAILED`; publish_pending=false; PUB не вызван | новый, fault injection |
| T7 | Инжектированный отказ backup-write | Мутация отменена; live/память прежние; `BACKUP FAILED` | новый |
| T8 | Slider/R/± без записи; с валидной записью; с отказом записи | Без записи — отказ, default не сохранён; успех — точный LAB, RGB/enabled/role сохранены; отказ — state/dirty прежние, статус failure | новый |
| T9 | Reset: нет LAB; первое нажатие; timeout; смена target; второе нажатие; disabled gate; отказ записи | Pending привязан к слоту; timeout/target cancel; успех сбрасывает только LAB target, сохраняет RGB/enabled/role и создаёт backup; отказ не включает ворота и не меняет live | новый, clock seam |
| T10 | SAVE G1, затем UNDO при TARGET G2; TARGET G1; restart; corrupt/missing/ambiguous backup; отказ записи | UNDO только target G1; G2/G3 не меняются; после restart backup доступен; corrupt/ambiguous — отказ без записи; write fail — live прежний | новый |
| T11 | Missing; corrupt root/version; malformed слот; последующий SAVE другого слота | Missing — пусто, gates disabled, SAVE разрешён; corrupt — read-only, файл цел; malformed — raw сохранён, не материализован; никакой фабрикации | новый; изменить ожидание старого malformed-теста |
| T12 | SAVE/reset/slider/role для G1, затем сравнить G2/G3; то же для G2 | Все поля G2/G3 (enabled, RGB, LAB, role, ts, unknown) не изменились; G3 payload/detector не затронут | новый |
| T13 | Role G1 + SAVE цвета; reset; write fail; G3 role | Role сохраняется при SAVE/reset; write fail не меняет; G3 role вне M3/отказ | новый |
| T14 | PUB not bound; send fail; send success; local save fail | Not bound/fail — local saved отдельно, publish_pending=true, нет `applied`; success — `SENT TO PI; CONFIRMATION UNAVAILABLE`; local fail — PUB не вызван | новый, publisher seam |
| T15 | Pi listener: валидный batch + отказ store; невалидный batch; успешный batch | Отказ persistence не меняет runtime/store и логируется; невалидный batch не применяется частично; успешный commit атомарен | новый host test |
| T16 | Unknown root/gates/record keys + backup + UNDO | Все unknown keys сохраняются после commit/backup/undo | расширить `gate_store_test` |
| T17 | Статусы: failure не содержит success; target всегда виден; `gate_save_status` не единственный носитель | Стабильные токены; target и local/Pi разделены; failure не маскируется | новый |
| T18 | Полный CTest на host | 0 failures; число тестов зафиксировано в отчёте; старые проверки не ослаблены | регрессия |
| T19 | Host build `camera_ui` и `camera_laptop_app` | Сборка успешна; предупреждения не скрыты | регрессия |
| T20 | Windows UI manual: no selection; drag; save; reset; undo; restart; PUB offline | Видимые target/метрики/статусы; отказ без записи; local saved; reset confirm; UNDO после restart; `PI NOT CONNECTED`/`CONFIRMATION UNAVAILABLE` | manual, после отдельного разрешения на запуск UI |
| T21 | Pi build/runtime | Не входит в M3; отдельное разрешение и отдельные измерения | отложено |

Требования к тестам:

- T4 не подбирает пороги под один кадр; проверяет математику и отказные границы на синтетике.
- T6/T7 используют инжектируемый writer, а не реальные права файловой системы; тест обязан различать backup и live path.
- T9 не использует `sleep(3s)`; время инжектируется.
- T10 обязан проверять данные на диске после нового запуска `GateStore`/`OpenCVApp`, а не только память.
- T11 обязан проверить, что corrupt live не перезаписан; malformed raw сохранился байт-в-байт по смыслу.
- T12 сравнивает G3 до/после каждой G1/G2 мутации, включая unknown keys.
- T14 проверяет, что local save failure не вызывает PUB; T15 — что Pi не коммитит runtime при ошибке persistence.
- T20 — ручная проверка; она не заменяет автоматические тесты и не выполняется в этой фазе.

## 11. Команды

Host (Windows, MSYS2 UCRT64, GCC 16.2.0, CMake 4.x, OpenCV 5.0.0); те же пути, что в M2:

```powershell
$env:PATH = "C:\msys64\ucrt64\bin;C:\msys64\usr\bin;" + $env:PATH
$env:CAMERA_CPP_TOOLCHAIN_PREFIX = "C:/msys64/ucrt64"
cmake --build C:\Users\sweetener\AppData\Local\Temp\opencode\robofootball-host-build-ucrt-m1 --target camera_ui camera_laptop_app
ctest --test-dir C:\Users\sweetener\AppData\Local\Temp\opencode\robofootball-host-build-ucrt-m1 -R '^(gate_store|atomic_file|preview_support|opencv_app|gate_publisher)$' --output-on-failure
ctest --test-dir C:\Users\sweetener\AppData\Local\Temp\opencode\robofootball-host-build-ucrt-m1 --output-on-failure
```

Pi-сборка и runtime в M3 **не выполняются**. После отдельного разрешения — будущая проверка:

```bash
cmake --preset pi-release
cmake --build --preset pi-release
./build/camera_service --no-serial
```

Windows UI manual — только после отдельного разрешения на запуск; реальный `saved_gates.json` не трогать, использовать одноразовую рабочую директорию/копию.

## 12. Структура и вероятные файлы

- `src/common/gate_store.hpp/.cpp` — load status, транзакционный batch/commit, backup, undo, сохранение raw malformed/unknown keys, `differing_slots`.
- `src/common/atomic_file.hpp/.cpp` — переиспользовать `atomic_write_text`; отдельный backup helper допустим, если не дублирует логику.
- `src/laptop/gate_sampling.hpp/.cpp` — новый чистый sampler (`GateSample`, median/MAD/inlier-mean), без UI и без OpenCV HighGUI.
- `src/laptop/preview_support.hpp/.cpp` — нормализация/clipping selection, проверка min-size; координатное отображение не дублировать.
- `src/laptop/opencv_app.hpp/.cpp` — target binding, selection state, save/lab/reset/role/undo, preview/status render, path/test seam.
- `src/laptop/state.hpp` — `GateUiStatus`/enums; сохранить `gate_save_status` для SDL-совместимости.
- `src/laptop/gate_publisher.hpp/.cpp` — bool-результат send/publish.
- `src/pi_camera/color_listener.cpp` — batch parse → `commit_records`; ошибка persistence не коммитит runtime; лог возврата.
- `src/CMakeLists.txt` — регистрация `gate_sampling` test/source; без новых зависимостей.
- `tests/common/gate_store_test.cpp` — T6/T7/T10/T11/T16.
- `tests/common/atomic_file_test.cpp` — при необходимости backup/temp regression; fault injection — через writer seam.
- `tests/laptop/gate_sampling_test.cpp` — T4.
- `tests/laptop/preview_support_test.cpp` — T3.
- `tests/laptop/opencv_app_test.cpp` — T1/T2/T5/T8/T9/T12/T13/T14/T17 (временный путь, без реального файла).
- `tests/laptop/gate_publisher_test.cpp` — T14 send result.
- `tests/pi_camera/color_listener_test.cpp` — T15 (новый host test, если нет подходящего).
- `docs/PC_UI_WORKFLOW.md`, `docs/GATE_FIELD_TEST_RUNBOOK_RU.md`, `docs/VERIFICATION.md`, `docs/ARCHITECTURE.md`, `docs/PC_UI_MIGRATION_NOTES.md`, `docs/DEPLOY.md`, `TASKS_LOG.md` — только на фазе реализации, после одобрения плана; не переписывать историю.
- `saved_gates.json`, `saved_gates.json.bak` — пользовательские runtime-данные; не создавать/не перезаписывать в этой фазе.

## 13. Стиль и ограничения реализации

- C++20; стиль окружающего кода; без новых зависимостей.
- Минимальный diff; не добавлять опции «на будущее».
- Не менять схему/версию; не добавлять миграцию.
- Не использовать `upsert` + `save_atomic` в новых UI-путях.
- Ошибки записи/парсинга не глотать; `error` доводить до статуса/лога.
- Не подбирать пороги под один кадр; константы V1 фиксированы в §7.2.
- Не выводить попиксельные дампы и не логировать пользовательские секреты; только агрегаты.
- Не спать в тестах; время reset инжектировать.
- Не трогать реальный `saved_gates.json`/`.bak` в тестах; использовать temp directory и удалять после теста.
- Не менять G3-детектор/значения; G3-путь либо legacy, либо явно отделён.
- Не выдавать PUB send за Pi apply; не добавлять ACK в этой работе.
- Любая новая нетривиальная ветка/цикл — с маленьким тестом.
- Windows atomic rename behavior учитывать в тестах через seam, а не через предположения о правах ОС.

## 14. Границы работ

**Always:** fail-closed; local save до PUB; backup до live; сохранять unknown keys; сохранять G1/G2 изоляцию и G3; использовать temp-пути в тестах; запускать host-тесты; документировать фактические результаты.

**Ask first:** менять версию/схему `GateStore`; менять константы §7.2; менять default LAB `{50,90,-20,20,-20,20}`; менять семантику `enabled` при SAVE; трогать G3; добавлять зависимости; менять формат PUB/добавлять ACK; трогать `saved_gates.json`, `imgui.ini`, `FIX_LOG.md`, исторические планы; выполнять Pi/SSH/камеру/runtime; менять архивы/deploy.

**Never:** без отдельного разрешения — Pi/SSH/сеть/камера/V4L2/service/serial/моторы/прошивка/runtime-калибровка; перезаписывать пользовательские калибровки в этой фазе; включать `saved_gates.json`/`.bak` в архивы; выдавать оценку за измерение; заявлять 24+ FPS/Pi applied; назначать G1/G2 по цвету/стороне; менять G3.

## 15. Критерии успеха

1. SAVE G1/G2 без валидного выделения или при несовпадении target отказывает; center-fallback отсутствует; file/store/state/dirty/PUB не меняются.
2. Выделение проходит через существующий preview mapping, корректно clip-ится; min-size/degenerate/outside отвергаются.
3. Sampler даёт воспроизводимые RGB/Lab на известных синтетических samples; смешанная/неоднородная область отвергается; preview показывает target, ROI, valid/total, RGB/Lab.
4. При отказе backup/live atomic write не меняются live-файл, память, backup, state и dirty; UI показывает failure, а не saved.
5. Успешная мутация создаёт `saved_gates.json.bak`; UNDO восстанавливает только target G1/G2 и работает после перезапуска; reset recoverable.
6. RESET привязан к слоту, подтверждается только для него, отменяется по timeout/смене target; не включает disabled gate и не пишет default цвет; при отказе оставляет прежний конфиг.
7. Slider/R/±/role не фабрикуют default LAB, проверяют результат записи и не публикуют при отказе; SAVE цвета сохраняет role.
8. Missing config не фабрикует записи; corrupt config read-only; malformed raw сохраняется; unknown keys сохраняются.
9. G1/G2 не меняют G2/G3; G3-поля и payload не затронуты.
10. PUB failure отделён от local failure; `publish_pending` не очищается при неудаче; «Pi applied» нигде не утверждается; Pi listener не коммитит runtime при ошибке persistence.
11. T1–T19 проходят на host; полный CTest 0 failures; сборка `camera_ui`/`camera_laptop_app` успешна; RED→GREEN→REFACTOR подтверждён.
12. Windows UI manual T20 выполнен после отдельного разрешения; Pi build/runtime/FPS/thermal не считаются доказанными этой спецификацией.

## 16. Приёмочная проверка калибровки

M3 не требует нового датасета изображений: это UI/конфигурационная безопасность. Минимальная приёмка:

- Синтетические RGB-патчи для T4: uniform, шум, 70/30 фон, 50/50, градиент; точные ожидаемые median/MAD/inlier mean.
- Синтетический кадр 720×1280 для T3/T5 с известным preview-fit.
- Одноразовая рабочая директория с копией конфигурации для manual T20; не реальный `saved_gates.json`.
- Manual-сценарии: no selection; drag over solid interior; save; reset first/second/timeout; target change; undo; restart; PUB offline; forced write failure (если безопасно воспроизводимо) — с проверкой видимого статуса и файла.
- Pi-подключение, реальная камера и полевая калибровка — отдельное разрешение; в M3 не выполняются.

## 17. Вне области / отложено

- Polygon/mask ROI (B), rectified fisheye/ray-LUT (C).
- Multi-level undo journal, export/import, restore corrupt live из backup.
- G3 calibration safety и любые изменения G3.
- ACK/readback и статус «Pi applied».
- Schema version 2/миграция.
- SDL UI как приёмочная цель.
- Pi build/runtime, Pi service, SSH, камера, V4L2, serial, моторы, прошивка, FPS/thermal, ASan/UBSan/clang-tidy.
- Автоматическое обнаружение дрейфа/старения цвета.
- Назначение ролей G1/G2 по цвету/стороне.
- Блокировка файла от второго экземпляра `camera_ui`; V1 предполагает одного writer.

## 18. Согласование с существующими планами

- `docs/superpowers/plans/2026-11-23-field-region-and-fragment-preservation.md` — последний M2-план; не переписывать, не затирать его открытые пункты.
- M1 `vision-source-contract` реализован; M3 использует его границу PC/Pi, не дублирует source state.
- M2 `field-roi` одобрен и реализован; M3 не меняет ROI/трекинг, но может делить `opencv_app.cpp` и preview. При реализации сохранить M2-диагностику и PC/Pi-разделение.
- Пересечение с UI-write путями и `saved_gates.json` требует на фазе планирования одного из двух:
  1. датированное дополнение к существующему плану с сохранением истории; или
  2. отдельный план со стабильным ID `gate-calibration-safety`.
- Выбор не делается в этой спецификации; незавершённые планы не трогать.

## 19. Открытые вопросы

1. **Recovery решён:** persistent one-level backup `.bak`, UNDO переживает перезапуск (2026-11-27). One-session отклонён.
2. **На одобрение:** принимаются ли константы V1 §7.2 (`8×8`, `64`, `32`, `60%`, `tol <= 48`) как фиксированные для первой реализации?
3. **На одобрение:** read-only при corrupt `saved_gates.json` без автоматического overwrite/restore — принимать ли как V1, с ручным переименованием/удалением файла пользователем?
4. **На одобрение:** SAVE G1/G2 сохраняет текущую семантику `enabled=true` (с явным отображением), reset — сохраняет прежний `enabled`; G3 не трогаем.
5. **Фаза планирования:** дополнение к старому плану или отдельный план `gate-calibration-safety`?
6. **Фаза реализации:** какие именно docs/архивные скрипты обновить для исключения `.bak`; это не меняется в текущей фазе.

Одобрение этой спецификации не разрешает реализацию. Следующий шаг — отдельный план и его одобрение; код/тесты/Pi/runtime — только после отдельной команды.
