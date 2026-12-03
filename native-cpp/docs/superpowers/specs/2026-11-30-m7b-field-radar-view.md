> **Historical status:** superseded by the reviewed 2026-12-01 final documents. Retained for traceability; do not use as the implementation baseline.

# Спецификация M7B: Robot Setup Console и Field Map в Windows `camera_ui`

**Статус:** DRAFT — требуется review и явное одобрение пользователя.  
**Дата:** 2026-11-30  
**Веха:** M7B, UI slice M7.  
**Основная зависимость:** M7A `robot-pose` и его versioned status contract.  
**Реализация:** не разрешена этой спецификацией. M7B implementation plan подготовлен отдельно; исполнение требует одобрения M7A/M7B contracts и плана, закрытия upstream gates и отдельной команды пользователя.

## 0. Основание

Документ составлен по исходным handoff и source ZIP от 30.11.2026, M7 section в `TASKS_LOG.md` / `02_REMAINING_WORK_RU.md`, актуальным M4/M5 specifications, исходникам `camera_ui`, `status_panel_client`, `OpenCVApp`, `AppState`, `radar_panel` и `FieldMap`.

M7B — предматчевая Setup Console с единой top-down Field Map; по последующему решению пользователя видимая legacy `RADAR` панель заменяется Field Map после аудита call sites/tests. Backend status fields сохраняются, пока не завершён consumer audit.

## 1. Цель

Добавить в Windows target **`camera_ui`** визуализацию игрового поля сверху, которая получает pose и world-object measurements из Pi status contract M7A и отображает:

- положение робота в field coordinate frame;
- направление его курса;
- позиции ворот G1 и G2;
- позицию мяча G3, когда она валидна;
- расстояния от робота до G1, G2 и G3;
- источник/тип каждого значения (`measured`, `est`, `configured`); `DR` зарезервирован только для будущего одометрического расширения и не эмитируется в текущем M7A camera+IMU scope; состояние и деградацию данных.

UI только визуализирует опубликованное состояние. Он не вычисляет robot pose, не запускает PC-local odometry и не выдаёт stale/unknown значения за текущие.

## 2. Не-цели

- Заменить legacy user-facing RADAR UI в `camera_ui` единой Field Map после аудита call sites/tests; не удалять backend producer fields, пока не доказано отсутствие других consumers.
- Не изменять `camera_laptop_ui` (SDL2/ImGui). Целевой продукт — `camera_ui` на OpenCV/HighGUI (`src/laptop/opencv_main.cpp`, `opencv_app.cpp`).
- Не вычислять позу на Windows и не объединять на ПК wheel/IMU/camera inputs.
- Не использовать `PC LOCAL` tracking как замену Pi pose или абсолютной field coordinate measurement.
- Не отправлять команды движения, не управлять моторами и не включать тактическую логику.
- Не редактировать `field_map.json`, `saved_gates.json`, `camera_settings.json`, `distance_calib.json`, `imgui.ini` или другие runtime calibration/user files.
- Не менять M1/M3/M4/M5 contracts/layouts без отдельного решения.
- Не считать synthetic layout test достаточным доказательством Windows UI Runtime или `ROBOT LOAD VERIFIED`.

## 3. Подтверждённые решения и текущие факты

### 3.1 Историческая идея M7 от 26.11.2026 (частично superseded)

- В `camera_ui` нужен top-down view поля.
- Показывать robot position, heading arrow, distances до G1/G2 и ball G3.
- Поза рассчитывается на Pi, UI получает готовую позу через status contract.
- В current camera+IMU-only slice translational `DR` не допускается без реального odometry input. При потере global camera XY и отсутствии validated visual prediction координаты становятся unavailable; UI не рисует текущую позу.
- `est` и `measured` должны различаться явно.
- Stale/missing source → `N/A`, не `0`.
- `field_map.json` нельзя перезаписывать.
- Историческое требование live Windows UI runtime не означает match-time dependency: Windows Setup Console используется до матча; Pi autonomy acceptance проверяется без Windows.
- Pose дополнительно требует `ROBOT LOAD VERIFIED`; PC-only verification его не заменяет.

### 3.2 Текущее приложение

- `camera_ui` создаётся из `src/laptop/opencv_main.cpp` и `src/laptop/opencv_app.cpp`; target и запуск через `camera_ui.cmd`.
- `camera_laptop_ui` — другой target (SDL2/ImGui), его нельзя случайно изменить вместо `camera_ui`.
- `OpenCVApp`/`AppState` имеют существующие radar state, panel toggle и `radar_gates`.
- `radar_panel` сейчас определяет видимость gate по `enabled && found`; этот RADAR не является field map.
- M5 задаёт логический canvas 1280×720 и letterbox scaling, UI sizes включают 1280×720, 1024×576 и 1600×900. Новая панель должна вписываться в принятую схему масштабирования.
- `ParsedStatus` после M1/M5 имеет typed PI data, общий `valid/stale` и разделение `PI`, `PC UI`, `PC LOCAL`. Секции `robot_pose` пока нет.
- Текущий `FieldMap` v1 не подтверждает полную метрическую geometry schema: `robot_pos` поддерживает строковые preset значения, `heading_offset_deg`, `gates`; неизвестный `boundary` сохраняется. Наличие `boundary` не доказывает, что UI может безопасно построить масштабированный field plan. Конструктор `FieldMap` принимает параметры размеров, но текущая реализация конструктора их игнорирует; использовать эти значения как geometry source запрещено.
- README приводит официальную reference geometry 2026 (158×219 cm field, 60×10×7.4 cm goal, 20 mm lines) и отдельно разрешает local adaptation. Это не default runtime profile и не substitute для фактической геометрии установленного поля.

## 4. UI и поведение панели

### 4.1 Единая FIELD MAP — замена legacy RADAR panel

FIELD MAP заменяет видимую legacy `RADAR` панель в `camera_ui`; второй параллельный radar/map mode не создаётся. Перед удалением проверить `AppState`, layout, `radar_panel` call sites, help text и tests. Существующие backend `radar_gates`/`dist_cm` keys сохранять до аудита независимых consumers, но никогда не использовать их как pose/distance fallback.

Панель отображает только валидированную field-frame geometry и Pi pose. Старый user-facing RADAR view/toggle после миграции удаляется; legacy backend fields остаются только для совместимости потребителей.

Точная позиция/размер единой FIELD MAP уточняются в approved `layout-decision.md` на M5 1280×720 canvas. Требование: отсутствие пересечения и сохранение читабельности в размерах M5; одновременная видимость двух разных RADAR/FIELD MAP панелей не требуется.

### 4.2 Обязательные визуальные элементы

При наличии валидного field geometry profile:

- внешний контур поля и те линии, положение которых определено профилем;
- G1 и G2 в соответствии с их явным field mapping; не определять сторону ворот только по цвету или slot;
- G3 как мяч;
- robot marker в XY;
- heading arrow, когда heading доступен;
- line/distance labels от робота до каждого доступного G1/G2/G3;
- legend/status для pose state, mode (`FUSED` / `CAMERA CORRECTED`; `DR` is future-only), source quality/age и доступной uncertainty.

Не рисовать элементы поля, координаты которых неизвестны/невалидны. Если field profile отсутствует, UI показывает `FIELD MAP UNAVAILABLE`; не рисует «типовое поле» с выдуманными размерами.

### 4.3 Робот и heading

- При `robot_pose.state=valid`: отобразить актуальный estimated pose с явной пометкой `EST`.
- При `robot_pose.state=degraded`: показывать позицию только если M7A сообщает её как текущую и допустимую по freshness/uncertainty policy, с явной подписью `DEGRADED` и age/uncertainty. Translational `DR` не отображается в текущем wheel-deferred slice; future DR is a separate extension.
- Если позиция X/Y отсутствует или pose `unavailable/invalid`: robot marker не ставится в центр, в (0,0) или в последнее значение; показывается `ROBOT POSE N/A`, а расстояния — `N/A`.
- Если позиция валидна, а heading недоступен: показать точку робота без стрелки и явно показать `HEADING N/A`.
- Fused pose всегда является estimate; не подписывать robot marker как `MEASURED`.

### 4.4 G1/G2/G3 и расстояния

- G1/G2 — ворота, G3 — мяч; semantics и IDs сохраняются.
- Для G1/G2 field coordinates могут иметь статус `CONFIGURED` (позиция из validated field profile) и текущие camera observations могут отображаться как `MEASURED`/`EST` согласно данным M7A.
- Для G3 `MEASURED` означает актуальное прямое camera observation с корректным field projection; held/predicted объект — `EST`, а отсутствие данных — `N/A`.
- Численное расстояние показывается только из M7A `distance_cm` при валидных robot pose и target coordinates. Не использовать legacy gate `dist_cm` или pixel-angle/radius как fallback.
- Единицы на карте и подписи должны быть явными; M7A contract предлагает сантиметры (`cm`). Формат и precision не должны создавать ложное впечатление точности выше оценки.

## 5. M7A data contract consumption

### 5.1 Источник

- Источник — только PI status, полученный через действующий M1 status client.
- M7B использует additive top-level `robot_pose` v1 из M7A. Точная схема должна быть утверждена вместе с M7A; при расхождении spec M7B подчиняется утверждённому M7A contract.
- UI не принимает Pi monotonic timestamps за timestamps Windows; использует опубликованные `age_ms`, source states и общую M1/M5 freshness policy.
- `PC LOCAL` preview diagnostics остаются отдельно подписанными и не попадают в field pose.

### 5.2 Обязательные поля M7A

Потребитель ожидает:

- `schema_version`;
- overall `state`: `valid`, `degraded`, `unavailable`, `invalid`;
- `mode`: wire enum `fused`, `camera_corrected` и reserved future-only `dr`; nullable при `state=unavailable|invalid`. Current camera+IMU-only producer does not emit translational `dr`; UI may retain a future compatibility label, but no current M7 acceptance test requires or produces it;
- `frame` и `profile_id`; для валидной/деградированной позы оба обязательны и должны совпасть с загруженным Windows field geometry profile;
- `sequence` (монотонный в пределах producer instance) и `age_ms` (age последнего estimator update на Pi);
- `pose.x_cm`, `pose.y_cm`, `pose.heading_deg`, `pose.kind=est` (каждое поле может быть отсутствующим/null только при определённой деградации);
- `uncertainty.position_sigma_cm`, `uncertainty.heading_sigma_deg` когда доступны;
- `sources.camera` and `sources.imu` with state/age for the current M7A scope. Current v1 has no W0–W3 per-wheel source fields; a future wheel extension requires a separately approved schema update;
- `objects.G1/G2/G3` с `state`, field position, distance и age. Допустимые object-state wire values определены таблицей M7A §9.4; применимость этих значений к G1/G2/G3 описана в M7A §9.5. Это точный контракт для M7B.

### 5.2.1 Localization lifecycle v1 consumer mapping

M7A v1 contains `localization.phase` and nullable `localization.reason_code`. M7B must not infer lifecycle from overall `state` or from missing coordinates alone.

| `localization.phase` | Overall `state` expectation | Field Map label |
|---|---|---|
| `not_initialized` | `unavailable` | `POSE NOT INITIALIZED` |
| `localizing` | `unavailable` | `AUTO LOCALIZING` |
| `tracking` | `valid` or `degraded` | `LOCALIZED` or `DEGRADED` |
| `relocalization_required` | `unavailable` | `RELOCALIZATION REQUIRED` |
| `ambiguous` | `unavailable` | `LOCALIZATION AMBIGUOUS` |
| `unavailable` | `unavailable` | `UNAVAILABLE` |
| `invalid` | `invalid` | `INVALID` |

Unknown phase/reason tokens fail closed; they must not be mapped to `tracking`. `LAST KNOWN` is a local historical UI marker only, not a wire lifecycle phase. Exact reason-code registry is frozen with M7A Gate A0.

### 5.3 Object-state display semantics

M7B обязана использовать object-state enum M7A v1 без переименования:

| M7A wire state | Field Map отображение | Marker / distance |
|---|---|---|
| `configured` | `CONFIGURED` для статического G1/G2 landmark | Координатный marker допустим только при валидном совпадающем profile; distance — только если его передал M7A |
| `measured` | `MEASURED` для актуального metric camera observation | Marker и Pi distance допустимы пока объект и robot pose fresh |
| `estimated` | `ESTIMATED` с явным обозначением prediction/hold | Не стилизовать как measured; скрыть при превышении соответствующего age/uncertainty threshold |
| `unavailable` | `N/A` | Marker и distance скрыты |
| `invalid` | `INVALID` | Marker и distance скрыты |

Unknown object-state token не имеет fallback. Он отображается как invalid/unavailable для конкретного объекта; нельзя интерпретировать его как `measured` или `configured`.

### 5.4 Версии и ошибки схемы

- Отсутствующий объект `robot_pose`, неизвестная `schema_version`, неверный type или non-finite coordinate не должны приводить к использованию старых значений.
- Внутренний C++ parser API (не wire JSON) использует `enum class RobotPosePayloadStatus { missing, valid, invalid, unsupported_schema }` в namespace `camera_cpp::laptop` и поле `ParsedStatus::robot_pose_payload_status`.
- `ParsedStatus::robot_pose` имеет тип `std::optional<camera_cpp::robot_pose::RobotPoseStatus>`: отсутствующая секция → `missing` + `std::nullopt`; валидный v1 → `valid` + значение; malformed/type/range/unknown object enum → `invalid` + `std::nullopt`; неизвестный `schema_version` → `unsupported_schema` + `std::nullopt`.
- `ParsedStatus::valid` остаётся валидностью общего M1 status envelope и не подменяется валидностью вложенной `robot_pose`. Wire payload остаётся ровно M7A v1 и не получает новых JSON полей из-за внутренней диагностики Windows parser.
- Неподдерживаемая версия → `POSE CONTRACT UNSUPPORTED` и никакого robot/target marker, полученного из этой версии.
- Отсутствующая секция → `ROBOT POSE UNAVAILABLE`.
- Missing optional field → `N/A`; measured zero сохраняется как `0`, но он допустим только при явно присутствующем валидном поле.
- Status parser не должен использовать `status.fps`, `fps_ui`, `radar_gates` или legacy `dist_cm` для восстановления robot pose.

## 6. Freshness и fail-safe отображение

M5 общая политика для Pi status сохраняется:

| Состояние | Отображение |
|---|---|
| Нет status / нет pose section | `PI: UNAVAILABLE` / `ROBOT POSE N/A`; численных значений и marker нет |
| Невалидный JSON/pose schema | `INVALID` или `POSE CONTRACT UNSUPPORTED`; marker и расстояния скрыты |
| Общий status stale по M1 (>2.0 s) | `PI: STALE`; все Pi pose/object numbers скрыты; не показывать последнее известное как текущее |
| Fresh + pose `valid` | `EST` robot marker, heading и доступные objects/distances |
| Fresh + pose `degraded` | Marker только если current XY remains valid by M7A contract; label `DEGRADED`, show age/uncertainty; otherwise `N/A`. Translational `DR` is future-only until wheel odometry exists |
| Fresh + pose `unavailable` | `ROBOT POSE N/A`; карта поля может остаться видимой только при валидном совпадающем field profile; robot marker и distances отсутствуют |
| Transport fresh, но `robot_pose.age_ms` превышает отдельный pose-freshness threshold M7A | Robot marker и все производные distances скрыты/`STALE`, даже если общий M1 status ещё моложе 2.0 s; поле можно оставить только при валидном profile |
| Отдельный source stale/missing | UI показывает source state/age, не подставляет ноль; итоговый pose state берётся от M7A |

Детальный предел допустимого pose/source age определяется M7A по измеренной частоте и latency. M5 transport stale threshold 2.0 s не следует автоматически считать безопасным порогом для motion-localization — это отдельный показатель freshness, не разрешение продолжать отображение устаревшей позиции.

## 7. Геометрия поля и пользовательские файлы

- Pi producer и Windows consumer используют один логически идентичный, versioned и immutable field geometry profile. Profile должен иметь `profile_id` и content identity/checksum; M7A публикует `profile_id` в `robot_pose`, M7B загружает read-only локальную копию того же profile.
- Источник доставки/обновления profile на оба устройства (manual deployment, packaged resource или отдельный controlled sync) остаётся design decision. Его нужно закрыть до implementation и проверить на mismatch/revision skew.
- Перед отрисовкой M7B проверяет exact `profile_id`, schema version и `frame`. Missing profile → `FIELD MAP UNAVAILABLE`; mismatch → `FIELD MAP PROFILE MISMATCH`; в обоих случаях не рисовать масштабированное поле, robot marker и distances на приблизительной геометрии.
- `field_map.json` запрещено перезаписывать или автоматически мигрировать. Текущий `FieldMap` schema v1 не даёт достаточного подтверждения для полного метрического field drawing; параметры конструктора `FieldMap` в текущей реализации игнорируются и не являются fallback dimensions.
- README reference geometry 158×219 cm (field), 60×10×7.4 cm (goal), 20 mm (lines) относится к official 2026 reference и не должен автоматически применяться как local runtime profile.
- Если `field_map.json` не содержит подходящей geometry, интерфейс показывает `FIELD MAP UNAVAILABLE`; отдельный `field_geometry` schema/profile требует согласованного решения M7A/M7B. Не записывать туда live pose.
- Пресеты `CENTER`, `OWN GOAL`, `MANUAL` нельзя считать координатами без утверждённого field profile и mapping.

## 8. Coordinate conventions и расчёты

- UI не меняет систему координат M7A. Значения X/Y/heading берутся в field frame напрямую; при визуальном Y-axis inversion это только renderer transform и оно проверяется тестами.
- `heading_deg` использует agreed field convention из M7A; стрелка должна указывать фактическое направление корпуса, не направление к ближайшим воротам.
- `distance_cm` отображается из M7A. Допускается проверить его для диагностики по евклидову расстоянию между robot/target coordinates, но production fallback/recompute на ПК запрещён.
- Для неизвестного scale/profile никаких эвристических нормализаций или масштабирования «по размеру окна» в метры не делать.

## 9. Визуальный стиль и совместимость M5

- Сохранить M5 logical canvas 1280×720 и действующий letterbox/mouse mapping.
- Обязательная проверка размеров: 1280×720, 1024×576 и 1600×900.
- Внутри field map текстовые статусы обязательны; цвет не может быть единственным кодом состояния.
- Сохранять принятую ASCII-типографику для новых UI строк; новые label/status token — ASCII.
- Не перекрывать source controls, PI panel, camera preview, gate status или log. До layout implementation должен быть создан и отдельно одобрен `docs/reports/m7b/layout-decision.md` с точными целочисленными rectangles на logical canvas 1280×720 для FIELD MAP и всех соседних зон; tests используют только эти утверждённые rectangles. Пересчёт для 1024×576 и 1600×900 выполняется через M5 letterbox transform.
- The old visible `RADAR` panel is retired after migrating its UI call sites/tests; retain only backend fields still used by separate consumers. One `FIELD MAP` replaces it.

## 10. Тестирование

### 10.1 Parser / model tests

- status отсутствует, malformed, invalid, stale, unsupported schema version;
- field/profile mismatch;
- valid full pose, position without heading, heading without position, current-scope degraded camera/IMU pose, unavailable; translational DR is future-only until wheel odometry exists;
- source age fresh/stale/missing/invalid;
- all five M7A object-state values (`configured`, `measured`, `estimated`, `unavailable`, `invalid`), including legal G1/G2/G3 combinations and marker/distance behavior;
- null vs numeric zero; NaN/Inf; negative/huge/out-of-range; unknown state string;
- отсутствующие distance и uncertainty → `N/A`, не ноль;
- PI data never replaced with PC-local or legacy `fps`/gate distance.

### 10.2 Geometry / render tests

- handedness and axis mapping agree with M7A coordinate convention;
- correct renderer transform under letterboxing and three M5 reference sizes;
- robot icon, heading arrow, G1/G2/G3 placement and distances for known synthetic profiles;
- pose not drawn at center or origin on invalid/missing data;
- current camera/IMU states never synthesize translational DR; future DR compatibility is a separate future-only fixture and cannot look like a measured pose;
- no overlapping panels or clipped labels; all status labels readable;
- the old visible RADAR UI/toggle is absent after migration; backend legacy status fields remain compatible only for independently verified consumers.

### 10.3 Windows UI runtime (два раздельных уровня evidence)

**UI fixture runtime (можно выполнить без Pi, если доступна Windows UI сборка):**

- передать заранее записанные/fixture M7A JSON payloads в реальный `camera_ui.exe` через явный replay/test seam;
- проверить `POSE NOT INITIALIZED`, `AUTO LOCALIZING`, `LOCALIZATION AMBIGUOUS`, `RELOCALIZATION REQUIRED`, `LOCALIZED`, `DEGRADED`, `UNAVAILABLE`, `INVALID`, `LAST KNOWN` ghost, G1/G2/G3 states и profile mismatch; current slice must not synthesize translational DR; any future DR compatibility fixture is explicitly marked future-only;
- проверить 1280×720, 1024×576 и 1600×900, сохранить screenshots и manual checklist;
- пометить результат строго `WINDOWS UI FIXTURE RUNTIME`. Это доказывает только то, что Windows приложение правильно отображает fixture payload.

**Live pre-match Pi→Windows setup session (hardware-dependent; Windows is disconnected before the match):**

- получить свежий payload от реально работающего M7A producer на Pi через действующий M1 transport;
- проверить все перечисленные transitions на живых источниках и подтвердить соответствие semantic values без подмены;
- проверить config/manual-pose/rate ACK only in SETUP, lock `MATCH_ARMED` before match start, verify mutations are rejected in both `MATCH_ARMED` and `MATCH_ACTIVE`, disconnect Windows and confirm Pi continues autonomous localization/relocalization;
- сохранить transport/runtime logs и screenshots. In-match Pi autonomy is accepted separately without a Windows connection.

Synthetic screenshots/layout tests и fixture runtime не доказывают live Pi→Windows integration и не заменяют `ROBOT LOAD VERIFIED`.

### 10.4 ROBOT LOAD VERIFIED (обязательно для полной приёмки)

Отдельно требуется реальная предматчевая Pi↔Windows setup с ACK/commit. После блокировки match snapshot Windows отключается; автономная локализация/работа Pi проверяется отдельно без Windows. Robot-load pose evidence remains a separate hardware acceptance gate. PC test, fixture replay, fake-camera или synthetic status не могут дать `ROBOT LOAD VERIFIED`. Конкретный безопасный порядок robot load/run устанавливается отдельным hardware runbook и отдельным разрешением пользователя. UI-only разработка может пройти host tests и `WINDOWS UI FIXTURE RUNTIME`, но полное M7B acceptance остаётся hardware-unverified без live Pi→Windows и robot-load evidence.

## 11. Приёмка

### 11.1 Spec acceptance

- M7A contract и coordinate frame утверждены и синхронизированы.
- Разрешены только подтверждённые field geometry profiles.
- Согласован новый panel layout и поведение invalid/stale/degraded.

### 11.2 Software/UI acceptance

- Parser, model, geometry и layout tests проходят.
- Field Map replaces the old RADAR UI; unrelated M5 UI behavior and independently consumed legacy status remain compatible.
- В любой invalid/missing/stale ситуации нет ложного нуля, fallback на PC или последнего stale marker.
- `EST`, `MEASURED`, `CONFIGURED`, `DEGRADED`, `N/A` различимы текстом/геометрией, а не только цветом; translational `DR` remains future-only until a real validated odometry input exists.
- 1280×720, 1024×576, 1600×900 layout screenshots проверены.
- Fixture-based `camera_ui.exe` runtime checklist подписан и отдельно помечен `WINDOWS UI FIXTURE RUNTIME`; он не заявляется как Pi→Windows E2E.

### 11.3 End-to-end acceptance

- M7A pose contract проходит Pi→Windows path без изменения semantic values.
- `ROBOT LOAD VERIFIED` подтверждён на реальной системе.
- Нет использования PC-local tracker как pose source.
- Все расстояния приходят из валидного M7A field model; неподтверждённые — `N/A`.
- При отсутствии hardware evidence M7B нельзя маркировать fully accepted.

## 12. Зависимости и открытые решения

1. Одобрение M7A schema version 1 и его поля/semantics.
2. Согласование field coordinate convention, axis inversion and mapping G1/G2.
3. Валидированный field geometry profile и его owner/storage; `field_map.json` остаётся защищённым от записи.
4. Exact location/size of the single FIELD MAP replacement panel; a simultaneous second RADAR pane is not part of the design.
5. Согласование допустимых pose/source age, uncertainty display и precision.
6. G3 measurement availability и правило `measured` vs `estimated`.
7. Доступность Pi, камеры и robot load; в текущей ситуации оборудование отсутствует, поэтому end-to-end/robot-load evidence отложен.
8. M6 dependency: актуальный предоставленный M6 Native Software Readiness report (30.11.2026) помечает `SOFTWARE READINESS: BLOCKED`; Windows MSYS2 UCRT64 `windows-release` build/CTest и независимый M6 readiness review в этом пакете не подтверждены. Исторический M4/M5 42/42 не является текущим M6 результатом. Host-side fixture parser/model/render work M7B может быть отделена как software-only slice после заморозки M7A contract и profile schema; live Pi→Windows integration, camera-backed pose display и full acceptance требуют применимых M6 gates либо отдельного прямого решения пользователя. Это не отменяет M7A hardware gates.

## 13. Сохранность и запреты

- Retire the visible legacy `RADAR` UI after call-site/test migration; preserve M5 PI/PC metrics, `PC LOCAL` diagnostics and legacy status keys until consumer audit authorizes removal.
- Не менять и не перезаписывать `field_map.json`, `saved_gates.json`, calibration/config files или `imgui.ini`.
- Не писать robot pose/targets в файлы при каждом кадре.
- Не включать motion/drive controls.
- UI fixture mode должен быть read-only: не открывать Pi/network/serial/hardware, не создавать и не изменять `field_map.json`, `saved_gates.json`, `camera_settings.json`, `distance_calib.json`, `imgui.ini` или другие runtime/config/calibration files. Fixture tests должны подтвердить отсутствие таких side effects.
- Не обращаться к Pi, камере, I²C, GPIO, USB или serial без отдельного разрешения.
- Implementation plan описывает последовательность и gates, но сам по себе не разрешает исполнение. Реализация требует одобрения спецификации/плана и отдельной команды пользователя.

## 14. Источники проекта

- `RCL_CH_HANDOFF_2026-11-30.zip`: `02_REMAINING_WORK_RU.md` §9; `01_PROJECT_CONTEXT_RU.md` §4–6; `REFERENCE/snapshot/TASKS_LOG.md` → Future work / M7.
- `RCL_CH-for-recording.zip/native-cpp/src/laptop/opencv_app.*`, `state.hpp`, `radar_panel.*`, `status_panel_client.*`, `src/common/field_map.*`, `src/pi_camera/status_builder.*`.
- `native-cpp/docs/superpowers/specs/2026-11-25-m5-windows-ui-observability.md`.
- `native-cpp/docs/superpowers/specs/2026-11-25-m4-pi-performance-telemetry.md`.
- `native-cpp/docs/superpowers/specs/2026-11-25-m3-gate-calibration-safety.md`.
- `native-cpp/docs/superpowers/specs/2026-11-21-fisheye-gate-detection-design.md`.
- M6 Native Software Readiness report (30.11.2026).

## 15. Результат фазы specification

M7B — UI consumer M7A, а не самостоятельный источник локализации. Этот документ не разрешает изменение кода, сборку, запуск `camera_ui.exe`, подключение к Pi/роботу, аппаратные испытания или работу с пользовательскими config files. Implementation plan создаётся по прямому запросу пользователя, но остаётся планировочным документом и не разрешает реализацию; для начала исполнения требуется отдельное одобрение и команда пользователя.


---

## Controlling user clarification — 2026-12-01 (Revision 2)

This amendment supersedes conflicting statements in the earlier draft:

1. Windows `camera_ui` is a pre-match Robot Setup Console only. It can be shut down after Pi confirms configuration and the match snapshot is locked. It is not a match-time dependency.
2. Pi owns persisted field/camera/estimator configuration and match lifecycle. Configuration writes must be versioned, validated, atomic and acknowledged by Pi. Do not display `SAVED` before ACK.
3. Physical X/Y/Heading is session state and is not restored on reboot. Cold boot and unknown out-of-bounds return are resolved by autonomous Pi camera global localization.
4. Manual X/Y point correction and full X/Y/Heading set are setup-only. They are available only in `SETUP`, rejected in `MATCH_ARMED` and `MATCH_ACTIVE`, and are not the in-match recovery path.
5. The new Field Map replaces the old visible RADAR panel in `camera_ui`; do not add a second parallel radar/map mode. Audit and migrate call sites/tests first; preserve backend legacy status fields until consumer audit permits removal.
6. The setup-control channel is distinct from video/status and distinct from movement commands. No drive commands are exposed by Windows. Existing ports 5557/5559 are not assumed to be transactional config endpoints.
7. The UI displays localization lifecycle and stale/ambiguous states but does not estimate pose. A dashed `LAST KNOWN` marker is historical only and does not provide current distance, boundary clearance or control authority.

The controlling implementation plan is `docs/superpowers/plans/2026-12-01-m7b-robot-setup-field-map-final-plan.md`; see also the M7 master plan.
