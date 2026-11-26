# Единый порядок разработки ворот и оптимизации камеры

**Версия:** 1.0  
**Дата фиксации пользовательского требования:** 23 ноября 2026 года  
**Статус:** обязательный рабочий регламент; не является разрешением на изменение production-кода или автоматическим одобрением архитектуры ворот.

## 1. Назначение и главная пользовательская инструкция

Распознавание ворот и производительность камеры нельзя вести как два независимых потока, в которых детектор сначала полностью разрабатывается, а FPS улучшается в самом конце.

**Обязательное правило пользователя:** после реализации каждой отдельной функции ворот/vision необходимо выполнить отдельный проход оптимизации всей камеры, затем провести ревью именно этой функции вместе с её оптимизациями, запустить проверки и собрать полный актуальный архив проекта.

Цикл повторяется для каждой функции. Нельзя накопить несколько новых функций, отложить оптимизацию, ревью или архивирование «на потом».

Оптимизация должна быть измеряемой, а не косметической. Если профилирование показывает, что новый код не создаёт существенного узкого места и ускорение ухудшит качество/надёжность, допустимый результат — **не менять код ради изменения**, а сохранить результаты измерений и обоснование.

## 2. Источники истины и найденные материалы

### 2.1. Актуальная архитектура распознавания ворот

Главный документ:

- `projects/native-cpp/docs/superpowers/specs/2026-11-21-fisheye-gate-detection-design.md`

Он предлагает калиброванную ray-LUT, сохранение отдельных цветовых фрагментов, несколько гипотез ворот, проверку по физической геометрии, отслеживание состояний и расширение status JSON. Архитектура была подтверждена пользователем 23.11.2026; отдельная команда начать реализацию также получена. План и текущий поэтапный статус находятся в §17 спецификации и плане `2026-11-23-field-region-and-fragment-preservation.md`.

### 2.2. Актуальный источник по FPS и оптимизации камеры

- `projects/native-cpp/docs/superpowers/plans/2026-11-20-camera-audit-refactor.md` — существующий план базового измерения, устранения CAM SET, профилирования и оптимизации FPS, санитайзеров и надёжности.
- `resources/agent/skills/default-project-opencode/rpi-camera-debug/SKILL.md` — практический Skill по диагностике V4L2/CAM SET и профилированию Raspberry Pi.
- `projects/native-cpp/docs/reports/audits/CAMERA_PROJECT_AUDIT_RU_2026-11-21.md` — ограничения текущего detector и текущего camera hot path.
- `projects/native-cpp/docs/VERIFICATION.md`, `projects/native-cpp/TASKS_LOG.md`, `projects/native-cpp/FIX_LOG.md` — доказательства того, что действительно было собрано/проверено.

### 2.3. Старые промпты — только историческая справка

- `projects/legacy-reference/PROMPT.md` и `projects/legacy-reference/PLAN.md` содержат старые Ideas 5–6: pixel-gap merge, правило «максимум один объект на цвет» и эмпирическую дистанцию по размеру объекта.
- Эти материалы полезны для истории пользовательских требований и примеров edge cases, но не являются текущей реализационной спецификацией. Не переносить их буквально: новая архитектура требует сохранять несколько одноцветных фрагментов/гипотез, не объединять объекты только по близости пикселей и честно отмечать неоднозначность.
- `resources/project-context/localization/MASTER_PROMPT.txt` — мастер-промпт по локализации и аппаратной интеграции; он не заменяет спецификацию gate detector.

**Отдельного оригинального исполняемого prompt реализации новой ray-LUT/multi-hypothesis системы в активной ветке не найдено.** Есть проектная спецификация, общие workflow-промпты и исторические prompts. Пользователь теперь подтвердил архитектуру и прямо разрешил инкрементальную реализацию; отсутствие оригинального prompt не блокирует согласованный scope.

### 2.4. Границы области

- G1 и G2 — две физические воротные конструкции.
- G3 — мяч; его detector/tracker и связанные данные не изменять в рамках задачи ворот.
- `projects/native-cpp/` — единственная активная область C++ camera-stack разработки.
- `projects/legacy-reference/` — строго read-only.
- Camera vision публикует наблюдения и не принимает тактическое решение о колёсах; интеграция с `robot_core`/Arduino требует отдельного согласования своего scope.

### 2.5. Найденные исходники и тесты, которые нужно открыть до планирования

**Активная C++-ветка — читать как текущую реализацию, не считать её пустой:**

- `projects/native-cpp/src/vision/gate_cluster.hpp` и `.cpp` — текущая кластеризация/детекция ворот;
- `projects/native-cpp/src/vision/tracking.hpp` и `.cpp` — текущий tracking;
- `projects/native-cpp/src/vision/distance.hpp` и `.cpp` — текущая оценка расстояния;
- `projects/native-cpp/src/common/gate_store.hpp` и `.cpp` — хранение/загрузка профилей ворот;
- `projects/native-cpp/src/laptop/gate_publisher.hpp` и `.cpp` — публикация/представление данных ворот на PC;
- `projects/native-cpp/src/pi_camera/status_builder.hpp` и `.cpp` — формирование status JSON на Pi;
- основные тесты: `tests/vision/gate_cluster_test.cpp`, `tests/vision/tracking_test.cpp`, `tests/vision/distance_test.cpp`, `tests/common/gate_store_test.cpp`, `tests/laptop/gate_publisher_test.cpp`, `tests/pi_camera/status_builder_test.cpp`, `tests/parity/cluster_parity.cpp`.

Перед изменением соответствующего слоя открыть также его consumers, контракты и соседние tests. Не дублировать уже существующие `gate_cluster`, `tracking`, `distance`, `gate_store` или status-builder функции без доказательства, что новый модуль действительно требуется.

**Ключевые активные документы камеры/ворот:**

- `projects/native-cpp/docs/superpowers/specs/2026-11-21-fisheye-gate-detection-design.md` — алгоритм и архитектурное предложение ворот;
- `projects/native-cpp/docs/superpowers/plans/2026-11-20-camera-audit-refactor.md` — план camera audit, baseline, CAM SET, профилирование и FPS;
- `projects/native-cpp/docs/reports/audits/CAMERA_PROJECT_AUDIT_RU_2026-11-21.md` и `PROJECT_AUDIT_RU_INITIAL_2026-11-21.md` — состояние и найденные ограничения;
- `projects/native-cpp/docs/implementation_plan.md`, `TASKS_LOG.md`, `FIX_LOG.md`, `WORK_REPORT_AND_PROMPTS.md`, `docs/VERIFICATION.md` — общий план, история задач и фактические evidence;
- `resources/agent/skills/default-project-opencode/rpi-camera-debug/SKILL.md` — Pi camera diagnostics/performance acceptance;
- `resources/project-context/localization/MASTER_PROMPT.txt` — локализация и аппаратный контекст, но не gate-specific implementation spec.

**Историческая read-only реализация/документация:**

- `projects/legacy-reference/PROMPT.md`, `PROMPT_EN.md`, `PROMPT_ROBOT.md`, `PLAN.md`, `COORDINATION.md`;
- `projects/legacy-reference/docs/superpowers/plans/2026-11-18-gate-tracker-ui-fixes.md`;
- `projects/legacy-reference/docs/superpowers/specs/2026-11-18-native-optimization-design.md` и `plans/2026-11-19-native-optimization.md`;
- `projects/legacy-reference/UniKostyl/gate_cluster.py`, `gate_store.py`, `fisheye.py`, `fisheye_test.py`;
- `projects/legacy-reference/UniKostyl/pi_core/src/gate_cluster.*`, `gate_tracker.*`, `gate_logic.*`, `gate_store.*` и `robot_core/src/gate_status.*`.

Эти материалы можно читать для извлечения исторических edge cases и регрессий, но нельзя копировать их решения в активную C++-ветку без проверки против gate spec. В частности, старый лимит «одна гипотеза на цвет» и объединение только по pixel gap не являются актуальным правилом.

### 2.6. Статус последнего пользовательского prompt

- Последний прямой фрагмент пользовательского промпта сохранён в `resources/project-context/localization/PROMPT_LAST_IMPLEMENTATION_SUPPLEMENT_RU.md`. Он содержит разделы 11–14: измерения/качество, документация, последовательность из 12 этапов, взаимодействие и конечная цель.
- В архиве не найден полный оригинальный prompt с разделами 1–10. Не реконструировать их по догадкам. Для общей цели и контекста читать `resources/project-context/localization/MASTER_PROMPT.txt`; для алгоритма ворот — gate design spec; для per-feature execution — `GATE_FEATURE_EXECUTION_PROMPT_RU.md`.
- Новый сводный `GATE_FEATURE_EXECUTION_PROMPT_RU.md` — операционный шаблон, подготовленный из подтверждённых источников. Он не является найденным оригиналом полного prompt.
- Пользовательский порядок из 12 этапов задаёт плановую последовательность. Архитектура ворот и начало gate-разработки подтверждены пользователем 23.11.2026. Новая функция реализуется только вертикальными срезами; для новых scope вне gate/camera нужно отдельное разрешение.

## 3. Обязательный цикл для КАЖДОЙ функции

Каждая функция является отдельным вертикальным срезом. Не начинать следующую функцию, пока текущая не прошла все применимые ворота качества или пока не записан явный блокер.

### Шаг 0 — зафиксировать baseline до изменения

- Указать конкретный сценарий, кадры/sequence и конфигурацию камеры.
- Запустить существующие релевантные тесты и сохранить baseline результата.
- Измерить этапы: `capture/read`, decode, crop/resize/rotation/transform, color conversion, masks, connected components/fragments, gate candidate/model fitting, tracking, status/JSON, JPEG encode, ZMQ/network publish.
- Собирать mean/median/p95/p99/max длительности, FPS, 1% low или эквивалентный скользящий минимум, dropped frames, CPU/RSS, температуру и throttling Pi.
- Записать разрешение, FourCC, частоту камеры, image-transform и условия освещения. Не сравнивать замеры с разными режимами как прямое «до/после».

Если по текущей ревизии нет полноценного baseline, сначала сделать только instrumentation/baseline task; не оптимизировать вслепую.

### Шаг 1 — определить одну функцию и её критерии

В плане должны быть: проблема, цель, нецели, точные контракты входа/выхода, отказные сценарии, затрагиваемые файлы, unit/sequence/integration tests и критерии качества детекции. Для изменения поведения применять strict TDD: RED → GREEN → REFACTOR.

### Шаг 2 — реализовать только согласованную функцию

- Работать только в `projects/native-cpp/`.
- Не переписывать соседние функции «заодно».
- Сохранять legacy JSON fields и RGB/BGR/coordinate-transform contracts, если изменение контракта отдельно не согласовано.
- Не вводить default gate colours или hard-coded RGB/HSV/LAB thresholds. G1/G2 калибруются по реальному полю; G1/G2 не назначаются автоматически по синему/жёлтому или левой/правой стороне кадра.
- Не выдавать reconstructed/predicted значение за `observed`.

### Шаг 3 — ОБЯЗАТЕЛЬНЫЙ проход оптимизации камеры после этой функции

Сразу после того как функция прошла свои функциональные тесты:

1. Повторить те же stage measurements на том же наборе кадров/sequence и, если доступно, на том же Raspberry Pi/камере.
2. Определить, какой этап стал дороже из-за функции и как изменился полный pipeline.
3. Оптимизировать только подтверждённые bottlenecks: allocations/copies, buffer reuse, unnecessary color conversions, LUT access/layout, candidate count, bounded queues, serialization, preview/network backpressure и т. п. Не использовать эти варианты без измерений.
4. Повторить функциональные и sequence tests, сравнить результаты детекции с baseline, проверить false merges, missed gates, identity switches, state/confidence correctness и latency.
5. Зафиксировать таблицу «до/после»: FPS, p95/p99 по этапам, dropped frames, CPU/RSS/temperature и показатели качества.
6. Если Raspberry Pi недоступен, выполнить только допустимый host-side profiling, явно записать `PI PERFORMANCE: UNVERIFIED` и не утверждать, что камера оптимизирована до целевых 24+ FPS.

**Оптимизация не может достигаться за счёт незаметного снижения точности, потери фрагментов, схлопывания гипотез, отключения проверок, изменения цвета по умолчанию или отбрасывания важных кадров управления.** Preview может пропускать устаревшие кадры через ограниченную очередь; vision/status path не должен получать из-за этого stale data или блокировку.

### Шаг 4 — обязательное ревью после оптимизации

После реализации и optimization pass подготовить review package и выполнить независимое code review текущего diff. Ревью должно проверять:

- правильность алгоритма и соответствие gate spec;
- regression/edge cases и отсутствие изменения G3;
- корректность координат/единиц/timestamps/confidence/source states;
- память, RAII, потоки, очереди, backpressure и shutdown;
- производительность до/после и сохранение качества;
- обратную совместимость status JSON и transport;
- тестовое покрытие, читаемость и документацию.

Все Critical/Important замечания устранить и повторно проверить. Review должен быть записан как отдельный отчёт: `feature`, reviewer, reviewed diff/commit, findings, fixes, остаточные риски и итог `APPROVED`/`BLOCKED`. Саморевью без отдельного reviewer не объявлять независимым code review; если субагент/reviewer недоступен, честно пометить `INDEPENDENT REVIEW: NOT AVAILABLE`.

### Шаг 5 — сборка и полная проверка этой функции

- Запустить именованные targeted tests, соседние vision/integration/parity suites и соответствующий полный применимый CTest набор.
- Выполнить доступные build presets, `-Wall -Wextra -Wpedantic`, clang-tidy и ASan/UBSan по применимости.
- Для аппаратно-зависимой функции — отдельная Pi/live-camera verification. Не подменять её host tests.
- Проверить, что предыдущие camera features не регрессировали.
- Обновить spec/plan (если нужно), `TASKS_LOG.md`, `WORK_REPORT_AND_PROMPTS.md`, `docs/VERIFICATION.md` и release notes. Исторический `FIX_LOG.md` не переписывать; добавлять только новые датированные записи, если он выбран для такого типа исправлений.

### Шаг 6 — после КАЖДОЙ функции собрать полный архив

Собирать не отдельный patch, а самодостаточный полный архив текущего проекта со всеми источниками, тестами, инструкциями, Skills, state, review и verification records.

Минимальное имя checkpoint:

`RoboFootball_Camera_AgentReady_YYYY-MM-DD_after_<feature-slug>.zip`

Перед выдачей:

1. Обновить `MANIFEST.md`, release notes и `CHECKSUMS.sha256`.
2. Проверить ZIP CRC (`zip -T` или эквивалент), наличие обязательных файлов и SHA-256 всех записей.
3. Убедиться, что в архив не попали секреты, приватные ключи, runtime calibration/config или build directories, которые должны оставаться локальными.
4. В отчёте обозначить среду проверки: host / Windows / Linux / Pi / live camera. Незавершённый hardware check помечать как `UNVERIFIED`, даже если архив собран успешно.
5. Передать пользователю ссылку на checkpoint и обновить текущую версию в Library `/RoboFootball/`. Не удалять прежние архивы/пользовательские материалы без разрешения; при лимите хранилища заменять только заранее установленный latest-файл, сохраняя release note/checksums и не создавать дубликаты без необходимости.

Архив без пройденных build/tests/review нельзя называть готовым feature release: его допустимо обозначить только как `blocked checkpoint` с явным списком блокеров. Сборка ZIP сама по себе не означает, что код собирается.

## 4. Связанный порядок работ по воротам и camera optimization

Ниже — capability sequence, извлечённая из §14 основной gate spec и связанная с обязательным optimization pass из §11 spec и camera optimization plan. Это roadmap для согласования, а не разрешённый к исполнению task plan.

| Срез функции ворот | Основа в спецификации | Функциональный результат | Обязательная оптимизация камеры после среза |
|---|---|---|---|
| 0. Baseline/contract fixtures | §2, §9, §11–12 | Зафиксированы текущие поля статуса, transform и regression fixtures | Stage timings всех текущих этапов; выявить bottleneck без speculative changes |
| 1. Геометрия кадра и calibration format | §5–6 | Версионируемый calibration profile, точный crop/resize/rotation и coordinate convention | Измерить загрузку/валидацию профиля; исключить повторную работу в каждом кадре |
| 2. Calibrated ray-LUT | §6.1–6.3 | Per-pixel 3D unit ray + valid mask + calibration/transform ID | Измерить LUT build time, memory footprint, lookup latency/cache; compact/sparse LUT только после эквивалентности и измерений |
| 3. Fragment-preserving extraction | §5, §7.3 | Сохранены все жизнеспособные компоненты цвета без преждевременного слияния | Измерить threshold/mask/CC этапы; переиспользовать Mat/vector buffers; сохранить мелкие/краевые фрагменты |
| 4. Gate candidate generation/model fitting | §4, §7 | Несколько гипотез проверяются по модели ворот, угловому порядку и occlusion evidence | Профилировать число гипотез и стоимость fitting; ограничивать кандидаты без пропуска валидного решения |
| 5. Multi-hypothesis association/tracking | §8 | Независимые идентичности G1/G2, delta-time, re-association, prediction/lost/ambiguous | Ограничить память и время track update; проверять identity switches и prediction cost |
| 6. Boundary/center source, confidence and uncertainty | §8 | Для left/right/center независимо публикуются source, confidence/uncertainty, age | Проверить стоимость вычисления uncertainty и state update; не снижать честность/качество ради FPS |
| 7. Additive status contract v2 | §9 | Новый версионируемый объект при сохранении legacy-полей | Профилировать JSON allocation/serialization/network publish; не блокировать vision preview |
| 8. G1/G2 appearance calibration | §6.4, §13 | Сбор нескольких реальных образцов, persistence/provenance, degraded/recalibration state | Измерить стоимость sampling/model update; тяжёлую calibration обработку не помещать в горячий per-frame loop без необходимости |
| 9. PC/robot-core consumer integration | §2.3–2.4, §14.I | Совместимость потребителей status после отдельного согласования | Изолировать JPEG preview/backpressure; status/control данные не блокировать сетевым превью |
| 10. Field/long-run acceptance | §11–13, §14.J | Размеченные реальные sequence tests, калиброванная confidence, длительный Pi run | Итоговый 60 s+ Pi benchmark под полной нагрузкой; mean FPS ≥24 и 1% low ≥22 FPS согласно camera Skill, плюс p95/p99/drop/thermal evidence |

Порядок 0–10 нужно уточнить в полноценном implementation plan после одобрения спецификации. Внутри каждого feature slice применяется полный цикл из §3, включая собственный optimization pass, review и архив.

## 5. Предварительные блокеры, которые нельзя заполнять догадками

Из текущей спецификации и аудита открыты как минимум следующие пункты:

- пользовательское одобрение архитектуры gate spec; рекомендуемый вариант ray-LUT + fragment-preserving multi-hypothesis пока является предложением, не автоматически принятым архитектурным решением;
- реальные calibration images checkerboard/ChArUco по всему FOV установленной камеры;
- подтверждённый image transform в Pi detector path: аудит отметил, что `downscale_and_rotate()` в проверенной ревизии фактически не поворачивала кадр;
- camera-to-robot extrinsics: optical-center position, pitch/roll/yaw; пользователь сообщил высоту камеры 220 мм и высоту объектов 180 мм, но точки/базы измерения и orientation не установлены;
- конкретный competition/event goal profile и локальные размеры ворот; международный профиль 2026 в spec — 600×100×74 мм, но не считать его универсальным для любого события;
- размеченные реальные sequences: полностью видимые ворота, перекрытия, одноцветный clutter, край FOV, смена света и ground truth;
- решение camera-relative или robot/world-relative для tracking; мировая поза требует достоверного heading/odometry;
- подтверждение текущего Pi/camera availability и безопасного доступа; исторические IP не использовать автоматически.

## 6. Требования к отчёту после каждой функции

Каждый checkpoint report должен включать:

1. Название функции и критерии приёмки.
2. Файлы и модули, изменённые в этом срезе.
3. RED → GREEN → REFACTOR: какие тесты добавлены и как подтверждено падение/успех.
4. Камерные metrics до/после по этапам и условия замера.
5. Что было оптимизировано и почему; либо почему code optimization не потребовалась.
6. Результат independent code review и все исправления.
7. Команды сборки, тесты, sanitizer/static-analysis и точные результаты.
8. Pi/live hardware status отдельно: `VERIFIED` или `UNVERIFIED` с причиной.
9. Изменения документации/TASKS_LOG.
10. Имя полного ZIP checkpoint, ZIP CRC и SHA-256 manifest.

## 7. Запрет на ложное завершение

- Нельзя объявить функцию завершённой только потому, что код написан или unit tests зелёные.
- Нельзя объявить camera optimization завершённой без сравнительных измерений.
- Нельзя объявить code review завершённым без зафиксированных findings/result.
- Нельзя назвать archive release готовым, если релевантная сборка/тесты не прошли.
- Нельзя заявить 24+ FPS без длительного измерения на фактическом Pi с камерой и реалистичной нагрузкой.
- Архитектурное/дизайн-одобрение не равно разрешению на implementation; реализация требует отдельной прямой команды пользователя.


## 8. Последний пользовательский prompt: метрики, документация и последовательность

Последний пользовательский фрагмент сохранён дословно в `resources/project-context/localization/PROMPT_LAST_IMPLEMENTATION_SUPPLEMENT_RU.md`. Применять вместе с полным `MASTER_PROMPT.txt` и gate spec. Для каждого feature slice в дополнение к метрикам, уже указанным выше, отчёт обязан явно содержать:

- средний FPS и минимальный FPS (указать метод вычисления/окно);
- задержку обработки и время каждого значимого этапа pipeline;
- RAM/RSS и загрузку CPU;
- количество пропущенных/dropped frames и, если доступно, sequence/capture gaps;
- длительность испытания, конфигурацию камеры, разрешение/FourCC, условия освещения, активные функции и состояние temperature/throttling.

Короткий smoke — только проверка запуска/базовой работоспособности, не доказательство долгосрочной стабильности. Оптимизация не принимается, если есть скрытое ухудшение detection quality: сравнивать labelled fixtures/sequence tests и полевые результаты до/после. Выполнять ASan, UBSan, `-Wall -Wextra -Wpedantic`; clang-tidy — при доступности. Недоступные проверки отмечать явно, не имитировать результат.

Существенные решения фиксировать в `docs/superpowers/specs/`, `docs/superpowers/plans/`, `TASKS_LOG.md` и документации затронутых модулей: назначение и математическая модель, ограничения, входы/выходы, confidence, config format, тесты и измеренная производительность на реальном устройстве. Команды, среда, версия исходников и данные испытаний должны делать каждый этап воспроизводимым.

Плановая последовательность пользователя: (1) полный аудит проекта и Skills; (2) исследование официальных регламентов Беларуси, России, международного RoboCup и Asia-Pacific для сезонов 2026/2027; (3) исследование физической камеры и геометрической модели; (4) архитектурная спецификация; (5) подробный план реализации/тестов; (6) геометрическая коррекция и angular LUT; (7) обнаружение/объединение цветовых фрагментов; (8) восстановление центра и границ ворот; (9) tracking и occlusion; (10) интеграция в сервис; (11) реальные испытания камеры Raspberry Pi 4; (12) финальный аудит, документация и результаты измерений. Для каждого отдельного реализованного feature slice всё равно обязателен цикл §3 — оптимизацию камеры, ревью и полный ZIP нельзя откладывать до конца всех этапов.

Целевая система — надёжная C++20-система RoboCup Soccer Infrared на Raspberry Pi 4 с fisheye-коррекцией, обнаружением ворот, объединением фрагментов, восстановлением границ/центра, сохранением идентичности при перекрытиях, различением observed/predicted, адаптацией к региональным профилям, Windows UI и устойчивой скоростью не ниже 24 FPS. 24 FPS — критерий приёмки, не подтверждённое текущее достижение. Главный критерий — работа на реальном игровом поле.

Пользователь 23.11.2026 подтвердил gate-архитектуру и отдельно разрешил начать реализацию. Продолжать согласованный gate/camera scope. Новые идеи сначала оценивать на совместимость, альтернативы, влияние на FPS и надёжность; при необходимости обновлять спецификацию. Для новых несвязанных scope запрашивать отдельное разрешение. Не задавать повторные вопросы и не выдумывать данные/результаты.


## 10. Текущий implementation checkpoint — 2026-11-23

**Архитектура и начало gate-разработки подтверждены пользователем.** Текущий feature slice: адаптивная область покрытия игрового поля с 24 px border band (в координатах 640×360), отсечение wall/background за бортами, сохранение каждого цветового connected component до legacy clustering, аддитивная публикация fragments/field diagnostics/performance metrics.

Полевые изображения и annotations: `tests/data/gate_field_samples/`. Пользователь уточнил: frame 1 — blue gate upper-left; frame 2 — blue gate upper-right; frame 3 — left yellow + right blue. Внешнее пространство за бортом находится в поле зрения. G1/G2 не связывать с цветом или стороной.

Sample evaluator (`python tools/evaluate_field_region_samples.py --json`) — PASS: blue ROI pixel retention 100% на каждом из 3 frames, yellow diagnostic ROI retention 97.23% на frame 3, outer-corner occupancy 0%; field coverage 48.29%, 52.39%, 50.34%. ROIs приблизительные, evaluator не является полноценным gate detector accuracy ground truth или fisheye calibration.

Camera optimization pass: кэшированы 3×3 и dilation morphology kernels, CC labels/stats/centroids и component vectors; PC preview computes diagnostic edges at half size with reusable mats. Pi runtime публикует average/min interframe FPS, processing timings, missed-period estimate, RSS and CPU. Pi timings/FPS remain unverified until live run.

Host build with GCC 14.2/CMake 3.31.6, C++20 and `-Wall -Wextra -Wpedantic`: 75/75 build steps; CTest 23 passed, 1 skipped, 0 failed. OpenCV and libzmq dev packages are unavailable in this work container; therefore `tracking.cpp`, the new OpenCV regression test, `camera_service`, V4L2 and the Pi messaging integration were not compiled here. `clang-tidy` is not installed. The Python field sample evaluator passed.

Do not call the entire gate detector complete. Calibrated fisheye intrinsics/Ray-LUT, physical gate model/left-right-centre fitting, multi-hypothesis data association/tracking, occlusion reconstruction and confidence contract remain for subsequent slices.
