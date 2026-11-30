# Общий протокол M2–M6

**Дата:** 2026-11-25  
**Область:** активное дерево `RoboFootball_native-cpp_gate_field_test_2026-11-23/native-cpp/`.  
**Статус:** обязательный процессный документ; не разрешение на реализацию.

## 1. Полномочия и ворота

- Пользователь утвердил карту возможностей M1–M6 и архитектурные направления 24.11.2026. Это разрешает проектирование и подготовку промптов, но не меняет production code, runtime-конфиги, калибровки, Pi, V4L2, serial, моторы, прошивку или службы.
- M1 `vision-source-contract` **реализован** 24.11.2026; независимый review — `APPROVED`, Important I-1 исправлен. Текст M1 spec остаётся `DRAFT`; не выдавать его за формально утверждённый.
- M2–M6: ни одна спецификация не создана и не утверждена. Каждый модуль проходит: `Specify → одобрение → Plan → одобрение → Tasks → одобрение → отдельная команда на implementation`.
- Не пакетировать несколько модулей в одно одобрение. Пользователь должен иметь возможность изменить M2, не инвалидируя M3–M6.

## 2. Приоритет источников

1. Прямое указание пользователя в текущей сессии.
2. Утверждённая спецификация соответствующего модуля.
3. Фактический код, CMake, тесты и runtime-контракты активного дерева.
4. `TASKS_LOG.md`, `FIX_LOG.md`, `docs/VERIFICATION.md`, отчёты review.
5. Исторические handoff-документы и внешние пакеты.
6. Внешние источники для меняющейся информации (правила лиги, погода, календарь).

Более новый источник имеет приоритет только после сверки. Не объединять активное дерево с `camera_bundle/` или старыми ZIP/TAR. В активном дереве **нет `.git`**; commit/push и «последний commit» неприменимы.

## 3. Текущая проверенная база (2026-11-25)

### M1 — реализован, runtime не проверен

- `src/laptop/status_panel_client.hpp/.cpp` содержит `PiFieldRegionStatus`, `PiVisionTimingStatus`, `PiPerformanceStatus`, `GateFragmentStatus`, `fragments_present`, `fragment_count`, `gate_fragments`.
- `src/laptop/opencv_app.hpp/.cpp` содержит `clear_operational_gates`, `apply_pi_status`, `pc_local_field_label`; Pi-режим не должен использовать PC fallback для операционного состояния.
- Targeted tests `status_panel_client` и `opencv_app` прошли. Полный прогон: 35 тестов, 34 прошли, 1 упал — `tracking` на `tests/vision/tracking_test.cpp:177` (`field_diag.valid`).
- `PI/WINDOWS RUNTIME: UNVERIFIED`; `clang-tidy/ASan/UBSan: NOT RUN`; 24+ FPS не доказаны.
- M1 review: `docs/reports/code-reviews/2026-11-24-m1-vision-source-contract-review.md`.

### M2 — код есть, причина отказа не доказана

- `FieldRegionParams`: `boundary_margin_px=24`, `min_coverage=0.12`, `max_coverage=0.92`, `a_search_min=96`, `a_search_max=127`, `a_tolerance=10`, `b_tolerance=16`.
- Цепочка: Lab → downscale ~1/4 → A-mode 96..127 → B-mode по A±4 → маска A/B/L → morphology 3×3 → coverage 12–92% → margin → fail-closed.
- `field_region` и `vision_timing_ms` публикуются в Pi JSON; Pi подаёт `PixelColorOrder::BGR`, Windows local tracker — `RGB`.
- `FIELD ROI INVALID: field_surface_not_found` в PC UI — локальная диагностика, не доказательство состояния Pi.
- `tracking` test падает на `field_diag.valid`; причина не локализована. Это первый факт для M2, а не разрешение «подобрать порог».

### M3 — небезопасные пути подтверждены по коду

- `save_gate()` без selection молча берёт центр 40×40; это запрещено будущей spec.
- `gate_store_.upsert()` мутирует in-memory state до `save_atomic()`; при неудаче `gate_enabled` и `colors_dirty_` могут остаться изменёнными.
- Slider/`R`/`+`/`-`/`RESET THR`/`set_gate_role` игнорируют результат `save_atomic()`.
- `GateStore` version 1, atomic write, unknown keys сохраняются; схему не менять без одобрения.

### M4 — метрики есть, терминальной строки нет

- `service_main.cpp` публикует `average_fps_run`, `minimum_inter_frame_fps_run`, `inter_frame_ms`, `previous_frame_cycle_ms`, `vision_processing_ms`, `estimated_missed_frame_periods`, `rss_mb`, `cpu_percent`.
- `fps` — EMA с alpha 0.18; `min_fps` — минимум instantaneous `1/dt`, не 1% low.
- `previous_frame_cycle_ms` присваивается после формирования/publish JSON; проверить, не является ли опубликованное значение запаздывающим.
- Периодической compact performance line в stdout нет.
- `1% low` вне scope, пока не определён percentile/window.

### M5 — фактический target — OpenCV HighGUI

- `camera_ui` = `src/laptop/opencv_main.cpp` + `opencv_app.cpp` + `cv_widgets.cpp`; альтернативный `camera_laptop_ui`/SDL/ImGui не путать.
- Canvas фиксирован 1280×720; preview ~468×520; шрифты 0.32–0.6; `CvLog` шаг 16 px, 10 записей.
- `AppState` имеет один `fps_ui`, который основной цикл (~1131) каждые ~0.5 с перезаписывает PC FPS. `apply_pi_status()` не трогает `fps_ui`: он пишет только `pi_status_summary` (`PI <src> fps <value>`). Отдельного Pi FPS поля в UI пока нет; нужны раздельные PI/PC поля и labels.
- M1 parser уже даёт typed Pi diagnostics; M5 не должен заводить дубли полей.

### M6 — baseline

- 35 тестов, 34 прошли, 1 упал (`tracking`); OpenCV 5.0.0.
- Windows UI runtime не проверен; Pi build/runtime не проверены; sustained 24+ FPS не измерен.
- Независимый review был только у M1; для нового slice нужен reviewer, не автор.
- Три полевых кадра и Python-оценщик — приблизительная диагностика, не precision/recall benchmark.

## 4. Регламент лиги

Целевая лига — RoboCupJunior Soccer **Infrared** 2026 (ранее Soccer Lightweight), сезоны 2026–2027, регионы Беларусь/Россия/Asia-Pacific. Официальная база: правила и field specification 2026-06-03. Поле 158×219 см, ворота 60×10×7.4 см, линии 20 мм, IR-мяч 42 мм, ИК-излучатели запрещены. Локальные организаторы могут менять формат и размеры; проверять профиль события. С 2026-11-26 ширина ворот в коде — 60 см (`kOfficialGateWidthCm`); для другого размера ворот нужен профиль, а не новая слепая замена.

## 5. Обязательные Skills

Перед работой открыть через штатный `skill` tool, а не по памяти:

- `brainstorming` — перед проектированием;
- `spec-driven-development` — для spec;
- `systematic-debugging` — для диагностики;
- `writing-plans` — для плана;
- `planning-and-task-breakdown` — для tasks;
- `test-driven-development` — для реализации;
- `verification-before-completion` — перед выводами;
- `requesting-code-review` и `receiving-code-review` — для review;
- `rpi-camera-debug` и `raspberry-pi` — только если модуль касается Pi/камеры/performance и есть отдельное разрешение.

Не утверждать, что Skill прочитан, если файл не открыт.

## 6. Обязательный порядок текущего этапа

1. Установить фактическое состояние по исходникам, тестам и журналам.
2. Разделить факты, измерения, пользовательские сообщения, гипотезы и неизвестное.
3. Провести recon: источник данных → все consumers → тесты → CMake targets.
4. Для бага сформулировать одну проверяемую гипотезу и минимальный диагностический эксперимент. Не менять пороги наугад.
5. Показать 2–3 реальных варианта, trade-offs и рекомендацию. Уже одобренные решения не переоткрывать без нового технического основания.
6. Задать не более одного существенного уточняющего вопроса за раз.
7. Подготовить спецификацию только своего модуля по формату проекта.
8. Сохранить spec в `docs/superpowers/specs/` с датированным именем.
9. Остановиться сразу после сохранения spec. Не создавать plan/tasks/code в том же ходе.

## 7. Запреты и качество

- Не заявлять успех сборки/теста/железа, если команда не запускалась на текущей версии и вывод не проверен.
- Не называть host build проверкой Pi; synthetic frames — реальной камерой; короткий smoke — устойчивостью.
- Любое изменение поведения — strict TDD: RED → GREEN → REFACTOR.
- После каждого slice — camera optimization pass, независимый review, сборка/тесты, обновление документов, полный ZIP checkpoint с manifest/SHA-256.
- Не ухудшать gate/fragment recall, false-positive rejection, source-of-truth, G1/G2 identity, G3 semantics или reliability ради FPS.
- Не выполнять SSH, Pi/network, firewall, V4L2, persistent service, runtime config/calibration, serial/UART, motor, firmware или Git push без отдельного текущего разрешения.
- Не перезаписывать `saved_gates.json`, `camera_settings.json`, `field_map.json`, `distance_calib.json`, `imgui.ini`, `FIX_LOG.md` и незавершённые планы.

## 8. Формат отчёта этапа

1. Что исследовано: пути, функции, targets, tests.
2. Подтверждённые факты / гипотезы / неизвестное.
3. Пересекающиеся планы и способ не перезаписать их.
4. Варианты дизайна и рекомендация.
5. Путь и SHA-256 созданной spec.
6. Один главный открытый вопрос.
7. Явная фраза: production code и runtime/hardware не изменялись.
8. Запрос одобрения spec; после запроса остановиться.
