# PROMPT M5 — Windows UI Observability

**Stable module ID:** `windows-ui-observability`  
**Alias:** M5  
**Зависимости:** M1 `vision-source-contract` (реализован), M3/M4 contracts (ещё не утверждены)  
**Статус:** архитектурное направление утверждено; spec M5 не создана; implementation запрещена.

> Читать вместе с `00_COMMON_PROTOCOL_RU.md`.

## 1. Цель

Сделать Windows UI читаемым и однозначным: увеличить/перекомпоновать текст, убрать смешение Pi и PC показателей, явно маркировать источник и stale/unavailable состояние, сохранить управление калибровкой и preview. UI не должен создавать впечатление, что PC-local результат является состоянием Pi.

## 2. Фактический target и текущее состояние

Target — OpenCV HighGUI `camera_ui`: `src/laptop/opencv_main.cpp`, `opencv_app.cpp`, `cv_widgets.cpp`. Альтернативный `camera_laptop_ui`/SDL/ImGui (`widgets.cpp`) не считать основным без отдельного решения.

Текущее состояние:

- фиксированный canvas 1280×720; preview ~468×520 в позициях {20,60} и {500,60};
- шрифты 0.32–0.6; `CvLog` шаг 16 px, последние 10 записей;
- `AppState` имеет один `fps_ui`;
- `apply_pi_status()` не пишет `fps_ui`; он только формирует `state_.pi_status_summary = "PI <src> fps <value>"`. Основной цикл (~1131) каждые ~0.5 с перезаписывает `fps_ui` PC-значением; отдельного Pi FPS поля в UI нет;
- верхний label `FPS %.1f` не указывает источник;
- M1 parser уже даёт `field_region`, `vision_timing`, `performance`, `gate_fragments`, `valid`, `stale`.

Проверить фактические размеры/координаты по коду перед spec: они могли измениться после M1.

## 3. Модель отображения

Разделить секции:

**PI**
- `PI NOW`, `PI EMA`, `PI AVG`, `PI MIN IF` — из M4; не переименовывать min в `1% low`;
- Field ROI: state (`VALID`/`INVALID`/`UNAVAILABLE`), coverage, margin, reason;
- fragments: count, presence, краткая сводка;
- timing: total и stages, если M4/M1 contract это позволяет;
- source label `PI`.

**PC UI**
- `PC UI NOW`, `PC UI AVG` — локальный UI/render loop;
- `PC LOCAL` для PC-local Field ROI/gate диагностики;
- явно не использовать PC fallback для Pi operational state.

Правила:

- missing/stale → `N/A`, `STALE`, `UNAVAILABLE`, не `0` и не PC-значение;
- Pi-поля показывать только при валидном/свежем status; иначе честный статус;
- legacy root `fps` не мапить в `PI NOW/EMA/AVG`, пока M4 не определит;
- Pi fragments приходят в Pi 640×360 processing coordinates; overlay — только после проверенного transform через receive/rotate/letterbox/canvas; при невалидном transform overlay не рисовать;
- Pi contours/masks не рисовать: producer их не публикует;
- PC-local overlay и Pi overlay визуально различимы по label, не только по цвету.

## 4. Типографика

Варианты:

A. **Hershey + перекомпоновка (рекомендуется):** без новой зависимости; увеличить масштаб, сократить плотность, разбить на панели, перенести длинные ошибки в лог/отдельную строку. Ограничение — нет нормальной кириллицы.

B. **OpenCV FreeType/system font:** нужен новый dependency и проверка лицензии/поставки; даёт кириллицу и лучшую читаемость. Требует отдельного одобрения.

C. **SDL/ImGui:** шире по объёму и риску; не default, только если пользователь явно меняет UI-стек.

Выбрать A, если русский текст в самом окне не обязателен. Если обязателен — B, с явным dependency approval. C не выбирать без отдельного решения.

## 5. Layout/readability requirements

- Reference 1280×720 плюс меньший и больший размеры; определить min width/height.
- Нет clipping/overlap текста и контролов; hit boxes совпадают с rendered geometry.
- Preview остаётся полезным; Pi/PC секции не отнимают всё место у видео.
- Критические ошибки видны полностью, не обрезаны.
- Disabled/active/stale различаются не только цветом (текст/иконка/рамка).
- Иерархия: сначала статус источника, затем метрики, затем детали.
- Сохранить взаимодействия: selection, target G1/G2/G3, SAVE, RESET, CAM SET, RADAR, HSV, INFO, help.
- Не менять `saved_gates.json` как побочный эффект UI-теста.

## 6. Тесты

Использовать/расширить `cv_widgets_test`, `layout_smoke_test`, `opencv_app_test`, `status_panel_client_test`, `pi_video_client_test`, `help_ru_test`.

Покрыть:

1. Label fit на reference и крайних размерах; нет выхода за panel.
2. Нет overlapping hit boxes; клик соответствует видимому контролу.
3. Resize не искажает ROI mapping/preview selection.
4. Длинные ошибки/логи не ломают layout.
5. Pi-only поля имеют source label и stale/unavailable state.
6. Legacy root fps не отображается как PI_NOW/EMA/AVG без M4 contract.
7. Pi fragment overlay: synthetic fiducials, правильный transform; invalid → overlay отсутствует.
8. PC-local labels не мутируют Pi state.
9. Accessibility: contrast/readability, не только цвет.
10. Регрессия selection/target/save/reset/CAM SET/RADAR/HSV/INFO.
11. M1 typed fields не дублируются и не парсятся вторым способом.
12. `camera_ui` — фактический target; `camera_laptop_ui` не сломан, если собирается.

Windows acceptance требует реального `camera_ui.exe` и скриншотов; build-only недостаточен. Synthetic UI tests не заменяют Windows run.

## 7. Зависимости и планы

- M5 не финализировать против неутверждённых M1/M3/M4 contracts; зафиксировать dependency.
- M1 parser уже есть; не создавать параллельную модель статуса.
- Незавершённый `docs/superpowers/plans/2026-11-19-opencv-ui-rewrite.md` не перезаписывать; addendum или отдельный plan после решения пользователя.
- Не менять `saved_gates.json`/runtime calibration.
- Pi/Windows runtime actions — только с отдельным разрешением.

## 8. Приёмка M5

Spec готова, когда определены: source model, exact fields, stale/unavailable semantics, layout sizes/min size, typography choice, overlay transform, test matrix и manual Windows acceptance. Implementation acceptance позже: сборка `camera_ui`, tests, реальный запуск на Windows, скриншоты до/после, отсутствие регрессий, independent review. Pi runtime не подменять PC-проверкой.

## 9. Результат текущего промпта

Создать только `docs/superpowers/specs/2026-11-25-m5-windows-ui-observability.md` после design discussion. Обосновать `camera_ui` vs ImGui, согласовать размеры/масштаб или оставить один вопрос. Сохранить, показать SHA-256, попросить approval и остановиться.

Главный вопрос: нужен ли русский текст внутри окна (тогда FreeType/system font и новая dependency), или достаточно английских label/сокращений на встроенном Hershey?
