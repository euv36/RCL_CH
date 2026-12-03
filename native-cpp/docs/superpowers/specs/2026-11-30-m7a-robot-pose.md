> **Historical status:** superseded by the reviewed 2026-12-01 final documents. Retained for traceability; do not use as the implementation baseline.

# Спецификация M7A: `robot-pose` — оценка позы робота на Raspberry Pi

**Статус:** DRAFT — требуется review и явное одобрение пользователя.  
**Дата:** 2026-11-30  
**Веха:** M7A, отдельный headless slice M7.  
**Зависимый slice:** M7B `field-radar-view`.  
**Реализация:** не разрешена этой спецификацией. M7A implementation plan подготовлен отдельно; исполнение требует одобрения спецификации и плана, закрытия соответствующих decision gates и отдельной команды пользователя.

> **Controlling scope correction — 2026-12-01:** current M7A is camera+IMU, autonomous global localization/re-localization and EKF. W0–W3 physical encoders/ADS7828/PCF8574/SIN-COS/INDEX/wheel kinematics are future-only. Current `robot_pose` v1 has an explicit `localization.phase` and `localization.reason_code`; no wheel-channel samples are part of its current serializer. User-confirmed coordinate/operating decisions supersede contradictory historical text in this draft; see §§4, 5, 6, 8, 9 and 11–14.

## 0. Основание и правила чтения документа

Документ составлен по `RCL_CH_HANDOFF_2026-11-30.zip`, `RCL_CH-for-recording.zip`, разделу M7 в `TASKS_LOG.md` и `02_REMAINING_WORK_RU.md`, архитектурной спецификации fisheye gate detection, спецификациям M3/M4/M5 и текущему коду `native-cpp`.

В тексте разделены три вида утверждений:

- **Подтверждённое решение** — явно записано в материалах проекта или принято пользователем ранее.
- **Требование этой спецификации** — условие, которое реализация должна выполнять после утверждения документа.
- **Предложение / открытое решение** — исходные материалы не дают достаточного основания выбрать вариант. Оно не считается утверждённым до отдельного ответа пользователя.

Спецификация M7A создаётся по прямому указанию пользователя до наличия оборудования. Это разрешает подготовить и обсудить дизайн, но не подтверждает сенсорную схему, не заменяет hardware verification и не разрешает реализацию.

## 1. Цель

Создать на Raspberry Pi 4 Model B headless-подсистему **camera-first global localization + EKF**, которая выдаёт field-frame pose, lifecycle, uncertainty и provenance. При каждом холодном запуске и после неизвестного перемещения/возвращения робота на поле Pi должен самостоятельно определить свежую глобальную позу по текущим калиброванным метрическим наблюдениям камеры и валидированному профилю поля.

Текущий источник абсолютной XY-позиции — camera global observations (G1/G2, белые линии/границы и иные проверенные метрические landmarks). MPU6050 может поддерживать heading/угловую непрерывность после проверки его монтажа и конфигурации, но не даёт трансляционную XY-одометрию.

**Физическая интеграция W0–W3 отложена.** В текущую M7A-итерацию входит только future-facing typed `WheelOdometrySource` seam; не входят ADS7828/PCF8574 readers, SIN/COS/INDEX acquisition, wheel calibration или wheel kinematics. До будущего подключения энкодеров потеря camera-based XY localization означает `unavailable`, если нет отдельно реализованного и валидированного short-term visual prediction. Нельзя изображать IMU-only translation как `DR`.

M7A предоставляет M7B и будущему Pi autonomy typed pose/lifecycle/uncertainty/status contract. Он не управляет моторами и не открывает Mega/UART.

## 2. Границы и не-цели

### 2.1 Входит в M7A

- Headless C++20 pose types, camera metric observation types и IMU heading observation types.
- Immutable versioned field-geometry profile model и exact profile/frame/calibration identity.
- Автономный `GlobalFieldLocalizer`: построение field-pose hypotheses, обработка G1/G2 identity/симметрии и fail-closed ambiguity handling.
- Startup/re-localization lifecycle manager для cold boot, out-of-bounds, field-context loss и неизвестного re-entry.
- EKF для текущего camera+IMU source set; без wheel-derived prediction.
- Валидация timestamp/sequence/age, source health, outlier gating, covariance/uncertainty и explicit reason codes.
- Additive `robot_pose` v1 status payload, включая отдельный localization lifecycle phase и reason code.
- Optional typed `WheelOdometrySource` extension seam only; без физических wheel samples/drivers/kinematics.
- Headless deterministic tests и synthetic/recorded camera+IMU replay fixtures; hardware acceptance — отдельный gated этап.

### 2.2 Не входит

- Выбор тактики, управление скоростью/направлением колёс, motor commands, манёвры, watchdog движения и управление Arduino Mega.
- Изменение `T_DRIVE`, `T_STOP` или бинарного Pi↔Mega протокола.
- Возрождение/добавление `T_HDG` для передачи IMU-heading между Pi и Arduino: при подключении MPU6050 к Pi поза должна использовать локальный Pi input.
- Разработка полной новой архитектуры gate detector. M7A потребляет camera observations, но зависит от отдельной калиброванной геометрии.
- Изменение G3: в текущей семантике проекта G3 — мяч.
- Изменение M1/M3/M4/M5 legacy status fields или текущего `RADAR`.
- Запись live pose в `field_map.json`.
- Аппаратная приёмка без Pi, камеры, сенсоров и безопасного robot load.

## 3. Подтверждённые решения и факты

### 3.1 Решения пользователя и аппаратные записи из M7 task ledger

**Подтверждённые пользовательские решения:**

- Позу оценивает Raspberry Pi; Windows не является частью match-time localization/runtime.
- Выбран EKF как основной estimator family.
- Текущий M7A input scope — calibrated metric camera observations + auxiliary MPU6050 heading, subject to physical verification.
- W0–W3 wheel encoder integration explicitly postponed; only an optional typed future interface may be prepared. No physical wheel acquisition or kinematics in current M7A.
- Pi является непосредственным I²C master/controller для M7A I²C sensor path; Nano не ретранслирует эти samples через USB `T_ENC`. Фактическая проводка/уровни/адреса/rate ещё требуют Gate B verification.
- Основная initial/relocalization procedure — автономная Pi camera global localization при произвольной X/Y/Heading; saved pose не восстанавливается после boot или unknown relocation.
- Windows manual X/Y and full X/Y/Heading actions are pre-match Setup Console only; not an in-match recovery path.

**Аппаратные записи ledger, которые больше не входят в текущий wheel scope:**

- Более поздняя заметка описывает W0–W3 analog SIN/COS/INDEX через ADS7828 `0x48` и PCF8574 `0x20`, а более ранняя — GPIO ticks. Эти варианты не являются подтверждённой текущей проводкой; они сохраняются как входные материалы для будущего encoder milestone.
- Реальные ADS7828/PCF8574 wiring, level shifting, channel map, INDEX pulse capture, wheel geometry и kinematic signs не блокируют текущий camera+IMU host core и не входят в его software DoD.
- MPU6050 планировалось читать непосредственно на Pi по I²C. Mounting, DMP configuration, electrical path и sampling rate не подтверждены физически и остаются Gate B.

### 3.2 Подтверждённые факты текущего кода

- В предоставленном `native-cpp` существует `camera_service` (`src/pi_camera/service_main.cpp`) и status pipeline M1/M4.
- `StatusBuilder` сейчас публикует legacy root поля `fps`, `src`, `frame_wh`, `gates`; M4 добавляет `performance`, а M5 разбирает и отображает отдельные PI/PC UI поля. Pose-секции в исходном status contract нет.
- `ParsedStatus` уже отделяет PI status от PC-local tracking и имеет общую stale policy; M5 требует `N/A`/`STALE`, а не нулей или PC fallback.
- `src/vision/distance.cpp` использует `width_cm * (frame_width / pi) / pixel_radius`. Проектные материалы прямо предупреждают: эта текущая формула не откалибрована и не метрическая для внеосевого fisheye. M7A запрещено считать её ground-truth расстоянием или использовать как абсолютную camera pose correction.
- `src/common/field_map.cpp` читает legacy `field_map.json` версии 1 с `robot_pos`, `heading_offset_deg`, `gates`; неизвестные ключи, в том числе `boundary`, сохраняются. Полная метрическая схема field geometry в исходниках не определена. В `field_map.hpp` конструктор принимает параметры размеров поля/ворот, но `FieldMap::FieldMap(float, float, float)` в текущей реализации их игнорирует; значения параметров конструктора нельзя считать применёнными размерами поля или подтверждённым default profile.
- README приводит reference geometry официальной спецификации 2026: поле 158×219 cm, goal 60×10×7.4 cm, линии 20 mm. Тот же README предупреждает, что локальные организаторы могут менять размеры. Это reference для профиля, а не автоматически активный runtime profile; перед применением нужен профиль конкретного поля/события.
- В `AppState` уже есть position presets `CENTER`, `OWN GOAL`, `MANUAL`, но эти enum/строка сами по себе не задают полную метрическую стартовую позу.
- `fisheye-gate-detection-design` утверждает направление calibrated ray-LUT + fragment-preserving multi-hypothesis gate model, но ray-LUT, gate fitting и multi-hypothesis tracking в предоставленном срезе ещё не реализованы.
- В текущем Field ROI реализована маска игрового поля и исключение стен/фона; детекции белых граничных линий поля нет.
- Fisheye design отдельно предупреждает, что преобразования detector-frame должны точно соответствовать реальной последовательности resize/rotate. В проверенном source ZIP `downscale_and_rotate()` в `src/pi_camera/v4l2_capture.cpp` вызывает `cv::resize(..., {640, 360}, ...)`; поворот в этой функции не выполняется, несмотря на имя. Координатную математику M7A нельзя утверждать до source audit всей фактической Pi transform chain и привязки camera frame к robot frame.

### 3.3 Отсутствующие компоненты в исходном срезе

В предоставленном `native-cpp` нет готовых reader/driver для MPU6050, ADS7828, PCF8574, W0–W3; нет planar pose estimator, field-line detector, ray-LUT и pose status contract. W0–W3 readers are future-only and not part of this milestone. В архиве отсутствует отдельное дерево `robot_core`, поэтому его актуальную реализацию и интерфейсы этим срезом проверить нельзя.

## 4. Система координат и единицы

### 4.1 Требование

Все источники должны быть приведены к одной согласованной planar field frame. Не допускается смешивать camera-frame, robot-frame и field-frame значения без явного transform и ID calibration/profile.

### 4.2 Подтверждённая пользователем система координат

Пользователь подтвердил следующую систему координат; физическая маркировка стороны `+Y` и конкретное соответствие физических ворот G1/G2 задаются явно в профиле поля:

- начало `(0,0)` — геометрический центр playable field;
- длинная ось — X; направление G1 → G2 соответствует `+X`;
- Y — поперечная ось поля; физическая сторона, обозначаемая `+Y`, должна быть закреплена в local field profile до метрического использования;
- `heading=0°` указывает вдоль `+Y`;
- `+90°` указывает G1 → G2 (`+X`); `−90°` — G2 → G1 (`−X`); `±180°` — `−Y`;
- положительное вращение — clockwise в принятом top-down отображении;
- wire/UI heading нормализуется в `[-180°, +180°)`; внутреннее циклическое представление допустимо, но не меняет эти внешние semantics;
- координаты/расстояния — cm, heading — degrees.

Открытыми остаются физическая сторона `+Y`, точное физическое/цветовое соответствие G1/G2 и фактическая геометрия локального поля.

### 4.3 Стартовая привязка

Робот может быть установлен в произвольной точке/курсе. На cold boot current pose начинается как `unavailable/not_initialized`; Pi выполняет global localization по свежим camera observations и exact field profile. Никакая физическая pose из прошлой сессии, центра поля или preset не восстанавливается автоматически.

Тот же global-localization path запускается после confirmed out-of-bounds, потери field context/track, невозможного innovation либо неизвестного перемещения/возвращения на поле. Предыдущая координата может оставаться только как `LAST KNOWN` diagnostic; она не является prior для разрешения симметрии и не может использоваться для current distance/clearance/control.

Операторская point correction X/Y (с сохранением валидного heading) и full pose X/Y/Heading доступны только в Windows Setup Console при Pi runtime phase `SETUP`; после перехода в `MATCH_ARMED` они уже отклоняются. Во время матча повторная локализация выполняется автономно на Pi. Если observations неоднозначны или недостаточны, pose остаётся `unavailable/ambiguous`; система не угадывает координату или курс.

## 5. Входные источники

### 5.1 W0–W3 wheel encoders — future milestone, deferred

Физическая интеграция W0–W3 отложена пользователем и не является текущей задачей M7A. В текущем M7A:

- не создавать ADS7828/PCF8574/GPIO/INDEX readers, polling loops, SIN/COS normalization, wheel calibration или wheel kinematics;
- не добавлять W0–W3 samples в текущий `robot_pose` v1 payload и не создавать encoder-only/DR production path;
- разрешено зарезервировать optional typed `WheelOdometrySource` interface для будущего additive input; интерфейс не требует физических per-wheel records/драйверов и должен оставаться отсутствующим/disabled в текущем production configuration;
- отсутствие wheel source не трактуется как нулевое движение и не заменяется synthetic samples.

Вся историческая информация ledger о вариантах GPIO ticks или ADS7828 SIN/COS + PCF8574 INDEX остаётся приложением к будущему encoder milestone. Перед его началом потребуются схема/BOM, реальный channel map, level shifting, INDEX pulse capture evidence, timestamps/scan offsets, wheel placement/sign/radius и отдельное разрешение.

### 5.2 MPU6050

- Источник — MPU6050 на I²C Raspberry Pi, DMP heading согласно M7 task ledger.
- В sample должны присутствовать heading, monotonic timestamp, validity и возраст; при доступности — диагностические признаки DMP/IMU reset, overflow и калибровочного состояния.
- Yaw drift обязателен к учёту, поскольку магнитометра нет.
- Heading IMU не считается абсолютным полевым курсом без camera/field reference.
- Требуются startup calibration и проверка знака/оси; конкретная длительность и sample rate не зафиксированы в исходниках и должны быть установлены после проверки реального датчика.

### 5.3 Камерные измерения

Внешние/абсолютные camera corrections для M7A должны опираться на:

1. G1/G2 geometry и физическую ширину ворот 60 cm;
2. наблюдения полевых границ/белых линий;
3. per-device fisheye calibration и ray-LUT;
4. camera-to-robot extrinsics и проверенную точную chain detector-frame transforms.

Камерные observations должны иметь timestamp, source/frame ID, visibility/validity, measurement type и доступную uncertainty. Нельзя выдавать pixel-angle или legacy `dist_cm` за метрическую координату.

G3 остаётся мячом. Если его положение в field frame не удалось получить надёжной калиброванной геометрией, объект/расстояние G3 должны быть `unavailable`, а не рассчитаны из старой эвристики.

### 5.4 Время и синхронизация

- Все timestamp внутри Pi fusion используют monotonic clock.
- Источники могут приходить с разными частотами; estimator обязан поддерживать асинхронные measurements и проверять возраст каждого источника.
- Отвергаются future timestamps, дублирующиеся/out-of-order samples, non-finite значения и физически невозможные скачки по согласованным, тестируемым gate criteria.
- Нельзя сравнивать Pi monotonic timestamp напрямую с Windows clock; наружу передавать age/delta, а не полагаться на синхронизацию часов двух устройств.
- Максимальные допустимые sample ages и latency — открытые численные параметры; значения нельзя выбирать произвольно до реального sample-rate/latency measurement.

## 6. Fusion и поведение при отказах

### 6.1 Функциональные требования

- Cold boot и unknown relocation всегда начинают с pose unavailable и автономной camera global localization.
- Global localizer строит field-pose hypotheses из калиброванных metric camera observations; учитывает G1/G2 identity, field symmetry, white lines/boundaries и approved landmarks.
- Принимается только уникальная candidate pose, прошедшая profile/calibration/frame, geometric consistency, uncertainty и temporal gates.
- EKF объединяет текущие camera metric observations и доступный IMU heading; W0–W3 отсутствуют в текущем estimator source set.
- IMU-only не даёт XY translation и не может выдать translational `DR`.
- При потере камеры current XY становится unavailable, если отдельно не существует проверенной short-term visual prediction с явными freshness/uncertainty limits.
- После out-of-bounds/unknown re-entry previous pose инвалидируется и не используется как current/prior для global solution.
- Missing/ambiguous/outlier/profile mismatch приводят к явному lifecycle/reason code, не к guessed pose.
- M7A предоставляет nearest-boundary reference-point distance; body-edge clearance требует фактический footprint/reference origin и uncertainty model.
- Текущая core/library остаётся headless и не зависит от Windows, Mega, UART или motor control.

### 6.2 Выбранный алгоритм и незакрытые параметры

Пользователь выбрал EKF как основной production fusion algorithm. Complementary filter не является альтернативной production веткой M7A.

До кодирования должны быть зафиксированы:
- state vector/parameterization для camera+IMU-only текущего этапа;
- process and measurement models для camera global/local observations и IMU heading;
- covariance initialization/propagation, angle residual/wrap, innovation/outlier gating;
- multi-hypothesis global-localization uniqueness policy и условия EKF initialization/reinitialization;
- finite/stale/future/out-of-order sample handling и source age semantics;
- отдельный future extension point для WheelOdometrySource; wheel state/kinematics не моделируются до будущей encoder milestone.

Численные noise/freshness/uncertainty/accuracy thresholds нельзя придумывать; параметры и методы их измерения задаются Gate A0 и последующими field tests.

### 6.3 Overall state, mode и localization lifecycle

Overall `state` остаётся одним из `valid`, `degraded`, `unavailable`, `invalid`. Он описывает пригодность текущего pose payload, а не фазу локализации.

Отдельный `localization.phase` в M7A v1 различает `not_initialized`, `localizing`, `tracking`, `relocalization_required`, `ambiguous`, `unavailable`, `invalid`. `localization.reason_code` сообщает причину текущего неготового/деградированного состояния; nullable только если отдельная причина отсутствует.

`mode` — `fused`, `camera_corrected` или future-only `dr`. В текущем camera+IMU-only M7A mode `dr` не используется для translational XY. `tracking` может сочетаться с overall `valid` или `degraded`; phase и state не следует сливать.

### 6.4 Потеря источников и relocalization

- Camera valid + IMU valid: camera global/local observations дают absolute field reference, IMU помогает heading continuity; EKF публикует state по quality gates.
- Camera stale/lost до wheel milestone: без отдельно подтверждённой visual prediction текущие X/Y и boundary-derived pose values становятся unavailable. IMU heading может оставаться отдельной диагностикой; он не поддерживает XY.
- IMU stale/lost + camera valid: принимать свежие metric camera observations; state по camera observability/uncertainty.
- Out-of-bounds/unknown relocation: current pose invalidated for control; localization phase `relocalization_required`; global localizer строит новые hypotheses без старой pose как seed.
- Ambiguous/occluded/profile mismatch: `ambiguous`/`unavailable`, current coordinates null; ordinary motion gating будет в M7C.
- Reacquisition: только новая уникальная candidate с согласованным profile/calibration/frame и temporal evidence может повторно initialize estimator.
- W0–W3 dropout/INDEX rules относятся только к будущему отдельному encoder milestone.

## 7. Архитектурная граница и место исполнения

### 7.1 Общее требование

Алгоритм должен быть headless, детерминированно тестируемым и не зависеть от Windows UI. Hardware readers, estimator core и status publisher должны иметь разделённые интерфейсы, чтобы unit tests не требовали I²C/GPIO/камеру.

### 7.2 Открытое решение: `camera_service` или `robot_core`

В исходном handoff прямо оставлено решение, в каком Pi-компоненте разместить pose runtime. В предоставленном source ZIP есть `camera_service`, но нет исходного дерева `robot_core`.

| Вариант | Преимущества | Риски/зависимости |
|---|---|---|
| Встроить adapter/runtime в `camera_service` | Уже владеет camera frames и M4/M5 status publisher; доступен в текущем репозитории | Camera service станет владельцем IMU reader и pose lifecycle; риск смешать vision и robot-state responsibilities |
| Интегрировать в `robot_core` | Pose — robot-state estimation, близко к robot sensors/tactics; `camera_service` остаётся perception source | `robot_core` отсутствует в данном archive; нужен отдельный стабильный camera-observation input и путь status relay для `camera_ui` |
| Headless estimator library + выбранный adapter | Отделяет математику от процесса и облегчает тестирование | Само по себе не решает владельца I/O и публикации |

**Рекомендация:** реализовать core как независимый headless module/library и выбрать одного Pi runtime owner для readers, scheduling и publication. Окончательный owner должен быть выбран до реализации runtime adapter, sensor readers и status publisher integration. Нельзя допустить параллельного владения I²C bus или двойной публикации pose.

## 8. I²C ownership и deferred wheel hardware

Пользователь подтвердил прямой Pi I²C ownership для M7A sensor path: Pi — непосредственный I²C master/controller; Nano/USB `T_ENC` не является relay для Pi-owned I²C samples.

**В текущем M7A slice:** MPU6050 heading reader may be integrated only after Gate B verifies wiring/levels/address/mounting/DMP/sampling and a single polling owner. Wheel-related ADS7828 `0x48`, PCF8574 `0x20`, W0–W3, SIN/COS and INDEX devices remain deferred and are not opened or polled.

Физические сведения из старого ledger о level shifter, 4.7 kΩ pullups, channel map, INDEX and ADC scan are retained solely for the future encoder milestone; they are not current implementation instructions or verified hardware facts. When that milestone is resumed, it must prove sequential scan offsets/per-channel timestamps and real INDEX edge capture; polled level alone is not guaranteed edge capture.

Один Pi process/runtime должен владеть любым текущим I²C polling. Concrete runtime owner remains open until actual `robot_core` source/deployment topology is supplied. Nano/USB `T_ENC` is not used as a substitute for direct Pi I²C.

## 9. Предлагаемый аддитивный status contract v1

### 9.1 Общие правила

- Добавить отдельную top-level секцию `robot_pose`; не менять существующие root `fps`, `src`, `frame_wh`, `gates`, `field_region`, `vision_timing_ms`, `performance`.
- Внутри `robot_pose` обязателен `schema_version: 1`.
- Поля с неизвестным/недоступным значением — `null` или отсутствуют согласно таблице; ноль не является заменой неизвестного.
- Все numeric values finite и проверяются на допустимый диапазон.
- Контракт аддитивен; старые M1/M4 consumers, не знающие `robot_pose`, должны продолжать работать.

### 9.2 Предлагаемая структура

```json
{
  "robot_pose": {
    "schema_version": 1,
    "state": "unavailable",
    "mode": null,
    "frame": "field",
    "profile_id": null,
    "profile_revision": null,
    "profile_content_sha256": null,
    "sequence": null,
    "age_ms": null,
    "localization": {
      "phase": "not_initialized",
      "reason_code": "cold_boot"
    },
    "pose": {
      "x_cm": null,
      "y_cm": null,
      "heading_deg": null,
      "kind": "est"
    },
    "uncertainty": {
      "position_sigma_cm": null,
      "heading_sigma_deg": null
    },
    "sources": {
      "imu": {"state": "missing", "age_ms": null},
      "camera": {"state": "missing", "age_ms": null}
    },
    "objects": {
      "G1": {"state": "unavailable", "x_cm": null, "y_cm": null, "distance_cm": null, "age_ms": null},
      "G2": {"state": "unavailable", "x_cm": null, "y_cm": null, "distance_cm": null, "age_ms": null},
      "G3": {"state": "unavailable", "x_cm": null, "y_cm": null, "distance_cm": null, "age_ms": null}
    }
  }
}
```

Это безопасный пример cold-boot состояния, а не рабочая позиция. Current v1 не содержит per-wheel encoder channels: W0–W3 находятся вне текущего sensor/wire scope. Возможное будущее optional wheel-source поле требует отдельного versioned contract change.

### 9.3 Семантика

- `robot_pose.state`: `valid`, `degraded`, `unavailable`, `invalid`. Это пригодность текущей оценки.
- `robot_pose.localization.phase`: `not_initialized`, `localizing`, `tracking`, `relocalization_required`, `ambiguous`, `unavailable`, `invalid`. Это lifecycle global/local localization.
- `robot_pose.localization.reason_code`: nullable stable machine-readable reason, например `cold_boot`, `awaiting_observations`, `out_of_bounds`, `field_context_lost`, `ambiguous_field_solution`, `insufficient_landmarks`, `profile_mismatch`, `calibration_mismatch`, `camera_stale`, `innovation_rejected`, `source_unavailable`. Exact registry frozen by Gate A0; unknown token must not be interpreted as a known state.
- `mode`: `fused`, `camera_corrected`, future-only `dr`. Current camera+IMU-only implementation must not publish translational `dr`.
- `pose.kind` remains `est`: fused robot pose is an estimate, never a raw measurement.
- `localization.phase=tracking` may accompany overall `state=valid` or `degraded`; `DEGRADED` is derived from overall state, not a phase.

M7B display mapping:

| `localization.phase` / `state` | Required UI label |
|---|---|
| `not_initialized` | `POSE NOT INITIALIZED` |
| `localizing` | `AUTO LOCALIZING` |
| `ambiguous` | `LOCALIZATION AMBIGUOUS` |
| `relocalization_required` | `RELOCALIZATION REQUIRED` |
| `tracking` + `state=valid` | `LOCALIZED` |
| `tracking` + `state=degraded` | `DEGRADED` |
| `unavailable` | `UNAVAILABLE` |
| `invalid` | `INVALID` |

`LAST KNOWN` is a Windows-session historical display artifact, not an M7A lifecycle phase and never current pose.

### 9.4 Object-state wire enum

- `pose.kind` всегда `est`: fused robot pose является оценкой, не непосредственным измерением.
`objects.*.state` — отдельный wire enum v1 (строчные JSON-значения), не совпадающий с overall `robot_pose.state`:

| Wire value | Семантика | Координаты `x_cm/y_cm` | `age_ms` | Применимость |
|---|---|---|---|---|
| `configured` | Фиксированный landmark из валидированного immutable field profile; это не live camera measurement | Обязательны | `null`, пока нет live observation | Только G1/G2; для G3 запрещено |
| `measured` | Непосредственное принятое camera observation с валидной metric projection, calibration и profile identity | Обязательны | Возраст последнего принятого прямого observation | G1/G2/G3 |
| `estimated` | Временная prediction/track propagation после последнего прямого observation; не выдавать как measured | Обязательны только пока estimate остаётся валидным по M7A policy | Возраст последнего прямого observation; должен быть конечным и неотрицательным | G1/G2/G3 |
| `unavailable` | Нет доступной валидной координаты или estimate | `null` | `null` | G1/G2/G3 |
| `invalid` | Для объекта получен/рассчитан payload, нарушающий schema, finite/range или profile/calibration invariant; значение отвергнуто | `null` | `null` | G1/G2/G3 |

Неизвестный `objects.*.state` token не преобразуется в default: consumer помечает этот объект invalid/unavailable и не рисует marker/distance. `configured` никогда не означает camera observation; `estimated` никогда не маскируется как `measured`. `G3` не может быть `configured`, поскольку положение мяча не является фиксированным landmark поля.
- `robot_pose.profile_revision` and `robot_pose.profile_content_sha256` identify the exact immutable field profile consumed by the estimator. They are nullable until the runtime has accepted a committed profile; a consumer requiring exact map identity must reject missing/null values rather than fall back to `profile_id` alone.
- `robot_pose.age_ms` — время с момента последнего успешного estimator update до момента сборки status, измеренное на monotonic clock Pi. Это не Unix timestamp и не Windows-clock timestamp. Если estimator ещё не инициализирован, значение `null`.
- `sources.camera.age_ms` and `sources.imu.age_ms` are the ages of the last valid current-scope observations on the Pi. No per-wheel source age fields are present in current v1; future wheel source telemetry requires a separately approved extension.
- `objects.*.age_ms` — возраст последнего прямого camera observation для `measured` и `estimated`. Для `configured` geometry без live observation, `unavailable` и `invalid` поле должно быть `null`, а не `0`.
- Для `configured` G1/G2 координаты берутся только из принятого field profile; для `measured` координаты берутся из принятого metric camera observation; для `estimated` координаты — из явной track prediction, ограниченной утверждёнными freshness/uncertainty thresholds. Неизвестный источник координат запрещён.
- `sequence` монотонно увеличивается в рамках одного producer instance. Он не является глобальным временем; перезапуск процесса начинает новую последовательность. В потребителе нельзя трактовать меньший sequence после перезапуска как физический rollback позы.
- `uncertainty.position_sigma_cm` — предлагаемая семантика: консервативная 1σ оценка позиционной ошибки, равная максимальной стандартной девиации по главной оси 2D covariance. `heading_sigma_deg` — 1σ стандартная девиация heading. Эти поля `null`, если estimator не может честно вычислить/оценить соответствующую неопределённость; произвольные константы запрещены. Точная модель uncertainty фиксируется вместе с выбранным fusion filter.
- `distance_cm` вычисляется Pi только если текущая robot pose и target coordinates валидны; UI не должен подменять отсутствие расстояния собственным pixel-distance.
- Для `state=unavailable|invalid` или отсутствующей pose координаты и расстояния не заполняются фальшивыми нулями.
- `mode=dr` is reserved for a future build with a real validated odometry input; it is not emitted by current camera+IMU-only translational pose.
- Неизвестная версия schema не должна интерпретироваться как версия 1.

### 9.5 Object identity and applicability

- G1/G2 — goal landmarks с именами/ID проекта; не переопределять их идентичность или цветовые калибровки.
- G3 — мяч. G3 camera measurement может быть `measured` только при валидном текущем наблюдении и проверенной metric projection; прогноз/hold не маскируется как measured.
- Для goal positions должна существовать явная mapping `G1/G2 → field coordinates`; назначение левой/правой стороны нельзя выводить из цвета или slot ID без утверждённого field profile.

## 10. Field geometry и persistence

- `field_map.json` — пользовательский runtime/config файл; M7A не должен перезаписывать его при каждом pose update и не должен менять его автоматически.
- Текущий `FieldMap` v1 не предоставляет подтверждённую полную схему метрического поля; неизвестный `boundary` только сохраняется. Параметры размеров в конструкторе `FieldMap` также не являются надёжными defaults: текущая реализация конструктора их игнорирует. Нельзя трактовать наличие ключа `boundary` или значения параметров конструктора как доказательство валидной геометрии.
- README проекта приводит reference geometry официальной спецификации 2026 (158×219 cm field, 60×10×7.4 cm goal, 20 mm lines) и отдельно предупреждает, что организаторы могут адаптировать размеры. Эти значения не активируются автоматически и не являются измерением установленного поля.
- Для M7A требуется один валидированный, versioned field geometry profile, содержащий размеры/границы фактического поля, goal landmark mapping G1/G2, coordinate convention, start anchors, `profile_id` и идентификатор/контрольную сумму содержимого.
- **Предложение:** если существующего `field_map.json` недостаточно, хранить метрическую геометрию в отдельном versioned config (например, `field_geometry.json`) и читать её read-only в runtime. Имя, schema, owner, deployment/distribution path и процедура редактирования требуют отдельного одобрения.
- Тот же логически идентичный immutable profile должен быть доступен producer на Pi и consumer на Windows. Pi публикует точную identity: `profile_id`, `profile_revision`, `profile_content_sha256`. Windows не рисует активную метрическую карту и не принимает координаты, если локальный profile отсутствует или любой identity/frame/schema member не совпадает. Nullable/missing revision/hash означает `FIELD MAP PROFILE MISMATCH`, без fallback на один `profile_id` и без резервной геометрии.
- Camera intrinsics/distortion, ray-LUT ID и camera-to-robot extrinsics должны быть привязаны к той же установке/камере; mismatch calibration/profile должен выключать абсолютные corrections.
- Нельзя использовать неподтверждённые размеры поля или профили соревнований как фактический профиль установленного ковра.

## 11. Тестирование

### 11.1 Unit / deterministic

Текущий M7A software DoD включает:

1. Field profile validation: origin/axes/G1/G2 mapping/line-edge convention, invalid/partial profile, revision/hash mismatch.
2. Camera metric observation validation: calibrated transforms, ray-LUT/extrinsic identity, finite/range checks, profile mismatch and stale samples.
3. GlobalFieldLocalizer hypotheses: random X/Y/Heading throughout playable polygon, four cardinal headings, corners/near-boundary, G1/G2 identity swap, mirrored/symmetric scenes, partial occlusion, insufficient landmarks, no landmarks, transform sign errors.
4. Localization lifecycle: cold boot, localizing, unique global match, ambiguous scene, out-of-bounds, unknown re-entry at unrelated position/course, profile/calibration mismatch and no stale pose resurrection.
5. IMU heading: wrap, offset/sign/mount mapping using synthetic input, stale/order/invalid samples; physical DMP reader remains Gate B.
6. EKF camera+IMU: accepted/rejected camera update, IMU heading aid, angle wrap, covariance/innovation, camera loss → XY unavailable unless validated visual prediction.
7. Status v1: overall state, localization phase/reason_code, valid/nullability rules, null vs zero, wrong type, NaN/Inf, unknown versions and all five object-state values.
8. Headless independence: no I²C/GPIO/MPU/camera/display needed for deterministic core tests.

**Not in current M7A unit test DoD:** SIN/COS normalization, INDEX edge/phase, wheel kinematics, encoder-only DR, ADS7828/PCF8574 reader or per-wheel acquisition tests. These are future encoder milestone tests only.

### 11.2 Recorded-data tests

Recorded-data tests for the current slice use timestamped camera metric observations and, when available, IMU heading plus independent reference pose. Cover arbitrary start/restart, out-of-bounds removal/re-entry, unique and ambiguous field views, occlusion/lighting variation, camera source loss, IMU dropout, source-age/sequence faults and recovery. Synthetic inputs validate math but do not replace actual field hardware tests.

A future encoder milestone may add W0–W3 recordings and wheel/IMU/camera motion trajectories; that dataset is not a prerequisite for current M7A camera+IMU DoD.

### 11.3 Hardware verification

Current M7A hardware verification, after separate permission, requires:

- Pi ARM64 build and one selected autonomous runtime owner;
- camera intrinsics/distortion, full resize/rotation transform chain, ray-LUT, camera-to-robot extrinsics and field observation provider;
- actual global localization from random start positions/headings and fresh re-localization after unknown out-of-bounds return;
- MPU6050 physical mount/axis/DMP/rate/calibration only if used in current scope;
- independent position/heading ground truth, uncertainty calibration, pose freshness and ambiguity/failure behavior;
- no Windows connection during autonomous startup/re-entry tests.

**Explicitly excluded from current M7A hardware DoD:** W0–W3, ADS7828, PCF8574, SIN/COS/INDEX acquisition, wheel geometry/kinematics and wheel-derived DR. Those require a later separately approved encoder milestone. Numeric position/heading/latency thresholds are agreed before hardware acceptance, not after results are seen.

## 12. Приёмка

### 12.1 Spec acceptance

- User decisions are reflected: center origin, G1→G2=`+X`, selected heading convention, configurable field profile, EKF, camera-first Pi global localization, Windows pre-match only, W0–W3 deferred.
- M7A v1 fields include overall pose state, separate localization phase/reason and five-value G1/G2/G3 object enum.
- Current/future scope boundaries are explicit; no W0–W3 hardware, tests or acceptance required for current M7A.
- Runtime owner, calibration, physical +Y/G1/G2 mapping and numerical thresholds remain open until evidence is supplied.

### 12.2 Software acceptance

- All current-scope deterministic camera/IMU/profile/global-localizer/lifecycle/EKF/status tests pass.
- Camera loss without validated visual prediction makes current XY unavailable; no IMU-only translation DR.
- Ambiguous/no-observation cases fail closed; cold boot and re-entry do not resurrect saved pose.
- No hardware I/O from headless unit tests; M1/M4 status remains backward-compatible.
- Wheel-specific tests are not part of this acceptance and remain future-only.

### 12.3 Hardware acceptance

- Separate current M7A camera/IMU hardware evidence exists: PI BUILD VERIFIED, CAMERA OBSERVATION VERIFIED, GLOBAL LOCALIZATION/RELOCALIZATION VERIFIED, IMU INPUT VERIFIED if used, and robot-load/field evidence if required by the approved test scope.
- Independent random-placement/re-entry ground-truth results meet thresholds agreed before testing.
- W0–W3/wheel evidence is not required for current M7A and cannot be claimed as complete; it is a separate future milestone.

## 13. Безопасность и сохранность

- M7A — perception/localization, не motion control. Ни один код этого slice не должен отправлять команды движения.
- Все Pi I²C/GPIO/камера/USB/serial/runtime действия выполняются только по отдельному разрешению пользователя и безопасному runbook.
- Не менять `saved_gates.json`, `camera_settings.json`, `field_map.json`, `distance_calib.json`, `imgui.ini`, калибровки и пользовательские данные автоматически.
- Не открывать `/dev/serial0` из `camera_service`, если UART принадлежит отдельному `robot_core`; существующие `--no-serial` ограничения сохраняются до отдельного решения интеграции.
- Не изменять M1–M6 specs/plans/contracts в рамках M7A.

## 14. Зависимости и открытые решения

### 14.1 Блокирующие решения

1. Pi runtime owner: `camera_service`, `robot_core` or another audited process; exact source/deployment required.
2. Physical `+Y` side and exact G1/G2 physical-end/color identity; actual local field profile and boundary-line edge convention.
3. Camera intrinsics/distortion, ray-LUT, complete transform chain, camera-to-robot extrinsics and metric observation provider.
4. Global hypothesis generation, field-symmetry disambiguation, multi-frame uniqueness and relocalization criteria.
5. EKF camera+IMU state vector, process/measurement/noise/covariance and innovation/rejection rules (EKF family already selected by user).
6. M7A v1 lifecycle/reason wire values, source freshness/sequence/restart semantics and exact status schema.
7. MPU6050 I²C physical topology, voltage/level shifting, mount axes, DMP configuration, sample rate and calibration.
8. Pi-owned field profile schema/content hash/storage and identical delivery to pre-match Windows Setup Console.
9. Robot reference point/footprint and uncertainty semantics for boundary clearance; numeric warning thresholds after measurements.
10. G3 metric observation availability and applicable projection quality.

W0–W3 wiring/channel map, ADS7828/PCF8574/INDEX, wheel geometry and kinematics are deferred to a future encoder milestone and are not blockers for current camera+IMU M7A. Direct Pi I²C ownership is already user-approved; physical IMU bus evidence remains Gate B.

### 14.2 Зависимости от других вех

- M3: существующие безопасные калибровочные правила G1/G2 сохраняются; G3 не затрагивается.
- Fisheye gate detection design: ray-LUT, gate geometry, boundary/center observations — зависимость, пока не реализованная полностью в исходном срезе.
- M4: stage/performance telemetry не переопределяется M7A; pose timing может добавляться только аддитивно после измерения.
- M5: общие PI stale/missing semantics и source separation сохраняются.
- M6: актуальный предоставленный M6 Native Software Readiness report (30.11.2026) указывает `SOFTWARE READINESS: BLOCKED`; Windows MSYS2 UCRT64 `windows-release` build/CTest и независимый M6 readiness review в этом пакете не подтверждены. Исторический M4/M5 результат 42/42 не является текущим M6 результатом. M7 design/specification и чистые host-side unit/model tasks можно планировать отдельно; live camera correction, Pi runtime, интеграция с hardware readers и M7 hardware acceptance требуют закрытия применимых M6 software gates либо отдельного явного решения пользователя об исключении/переносе зависимости. Это условие не снимает отдельные M7 hardware permissions.

## 15. Источники проекта

- `RCL_CH_HANDOFF_2026-11-30.zip`: `02_REMAINING_WORK_RU.md` §9; `01_PROJECT_CONTEXT_RU.md` §4–6; `REFERENCE/ROBOFOOTBALL_CONTEXT_RU_2026-11-25.md` §5–7; `REFERENCE/snapshot/TASKS_LOG.md` → Future work / M7.
- `native-cpp/TASKS_LOG.md`: M7 `field-radar-view`, W0–W3, ADS7828/PCF8574, MPU6050, open decisions.
- `native-cpp/docs/superpowers/specs/2026-11-21-fisheye-gate-detection-design.md`.
- `native-cpp/docs/superpowers/specs/2026-11-25-m3-gate-calibration-safety.md`.
- `native-cpp/docs/superpowers/specs/2026-11-25-m4-pi-performance-telemetry.md`.
- `native-cpp/docs/superpowers/specs/2026-11-25-m5-windows-ui-observability.md`.
- `native-cpp/src/pi_camera/status_builder.*`, `src/pi_camera/service_main.cpp`, `src/laptop/status_panel_client.*`, `src/common/field_map.*`, `src/vision/distance.*`, `src/laptop/state.hpp`, `src/laptop/radar_panel.*`.
- M6 Native Software Readiness report (30.11.2026): M6 software readiness BLOCKED; M7 is not covered by its implementation.

## 16. Результат фазы specification

Этот документ описывает M7A и не даёт разрешения на код, I²C/GPIO, camera runtime, Pi deployment, serial/USB, robot movement или field test. Implementation plan может декомпозировать работу и decision gates, но сам по себе не утверждает оставшиеся архитектурные решения и не разрешает реализацию. Для начала реализации и аппаратных действий требуется отдельное явное решение пользователя.


---

## Controlling user clarification — 2026-12-01 (Revision 2)

This amendment supersedes any conflicting earlier statement in this draft specification:

1. **Windows is pre-match only.** `camera_ui` configures and diagnoses the robot before the match. After Pi acknowledges configuration and the match snapshot is locked, Windows can be disconnected. The Pi owns match-time localization and autonomy.
2. **Autonomous global localization is primary.** At every cold boot, and after the robot leaves the playable field and is returned to an unknown position/course, Pi must determine a fresh field pose from current calibrated camera observations. The physical pose from the previous run is never restored as current.
3. **Manual pose setup is pre-match only.** Point X/Y correction preserving heading and full X/Y/Heading setup are optional Windows setup operations. They are not the recovery mechanism during play. Pi accepts them only in `SETUP`; they are rejected in `MATCH_ARMED` and `MATCH_ACTIVE`.
4. **Wheel integration is postponed.** W0–W3/ADS7828/PCF8574, SIN/COS/INDEX readers and wheel kinematics are not part of the current M7A implementation. A typed optional future wheel-odometry input may be reserved. Do not create physical encoder acquisition or claim wheel-based DR now.
5. **Current source observability.** MPU6050 alone cannot provide translational X/Y. If camera global localization is unavailable and no separately validated short-term visual prediction exists, current X/Y is `unavailable`; do not publish translational DR.
6. **Out-of-bounds recovery.** Invalidate current pose for control when the robot is outside or its placement is unknown. Re-localize on Pi using current global field observations. A `LAST KNOWN` pose is historical diagnostic only and never seeds current pose or safety calculations.
7. **Future drive boundary.** PoseEstimator is headless and has no UART/motor API. Future motion is produced by Pi autonomy and passed through a separate BoundarySafetySupervisor/DriveCommandSink to one Mega transport owner.

The controlling implementation plan is `docs/superpowers/plans/2026-12-01-m7a-robot-pose-final-plan.md`; the master sequence is `docs/superpowers/plans/2026-12-01-m7-master-implementation-plan.md`.
