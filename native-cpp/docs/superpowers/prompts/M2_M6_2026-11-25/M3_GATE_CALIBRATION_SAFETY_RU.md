# PROMPT M3 — Gate Calibration Safety

**Stable module ID:** `gate-calibration-safety`  
**Alias:** M3  
**Зависимости:** M1 `vision-source-contract` (реализован), существующий `GateStore` contract  
**Статус:** архитектурное направление утверждено; spec M3 не создана; implementation запрещена.

> Читать вместе с `00_COMMON_PROTOCOL_RU.md`.

## 1. Цель

Спроектировать безопасный calibration workflow G1/G2, в котором пользователь всегда понимает, какие ворота редактирует, какой участок кадра выбран, какие RGB/Lab значения получены и сохранены ли они. Система не должна незаметно калибровать центр кадра, сообщать успех при отказе записи или оставлять runtime в неподтверждённом состоянии.

G1/G2 — две физические цели, не назначаемые по цвету или стороне изображения. G3 — мяч; его семантику/детектор/значения в M3 не менять.

## 2. Факты активного дерева (перепроверить)

`src/laptop/opencv_app.cpp`, `OpenCVApp::save_gate(int slot)`:

- При активном selection drag-координаты переводятся из preview в `portrait_frame_` через `preview_point_to_image`; прямоугольник clipped по frame; цвет — `cv::mean` по всему прямоугольнику.
- Без selection код **молча** выбирает центральный ROI 40×40. Это подтверждено по исходнику; `G1 saved` сам по себе не доказывает выбор ворот.
- Из RGB mean строится LAB: L±10, A±15, B±15.
- `gate_store_.upsert(...)` меняет in-memory store, slot включается, затем `save_atomic()`. `save_gate` проверяет bool для сообщения saved/failed, но `gate_enabled[index]=true` и `colors_dirty_=true` выставляются до/независимо от результата. Исследовать, остаётся ли failed mutation активной/публикуемой.
- `state_.gate_save_status` формируется, но нужно проверить, не маскируется ли ошибка записи последующим состоянием.

Другие пути записи:

- LAB slider handler: `upsert` + `save_atomic()` без проверки результата, затем status/log/`colors_dirty_`.
- `calibrate_lab(int delta)` (R, +, -): меняет/пересчитывает LAB, `save_atomic()` без проверки, пишет `LAB tuned`, помечает публикацию.
- `RESET THR`: двухшаговое подтверждение повторным нажатием в течение 3 с; timeout → `RESET cancelled`; подтверждённый reset пишет default `GateLab{50,90,-20,20,-20,20}`, результат `save_atomic()` игнорируется, затем `Gx thresholds reset`. Пользовательский скриншот показывает `G1 thresholds reset`; reset G2/G3 в видимом логе не подтверждён.
- `set_gate_role` тоже вызывает `save_atomic()` без проверки; определить, входит ли hardening в узкий scope M3.
- `colors_dirty_` управляет публикацией на Pi; разделить local persistence success и PUB send outcome. Отправка PUB — не подтверждённое сохранение на Pi.

`src/common/gate_store.hpp/.cpp`:

- `save_atomic()` возвращает bool; version 1 хранит per slot `rgb`, `enabled`, optional six-value `lab`, `role`, `ts`; неизвестные root/record keys сохраняются при load/upsert/save.
- LAB: `[Lmin,Lmax,Amin,Amax,Bmin,Bmax]`; L 0..100, A/B -128..127.
- `upsert` мутирует in-memory JSON до `save_atomic()`; `atomic_write_text`; оценить error reporting/backup transaction без слепого изменения versioned format.

Проверить `docs/PC_UI_WORKFLOW.md`, `docs/GATE_FIELD_TEST_RUNBOOK_RU.md`, исключение `saved_gates.json` из архивов, publisher и Pi color-listener contract. Не читать/печатать секреты и не перезаписывать runtime data.

## 3. Уже одобренные требования

- `SAVE Gx` требует явное валидное выделение; center 40×40 fallback запрещён.
- Выборка даёт воспроизводимые и объяснимые цветовые данные, не просто среднее смешанного ROI.
- Перед сохранением — preview/feedback: выбранная область, число валидных пикселей, RGB/Lab statistics, target gate ID.
- Reset явно называет target, защищён от случайного действия и recoverable.
- Неуспешная atomic persistence никогда не выглядит успехом и не публикует неподтверждённую конфигурацию.
- Разделять `local saved`, `sent to Pi`, `Pi applied`; если readback нет — честно указывать `confirmation unavailable`.
- Не менять schema version и не удалять unknown fields без отдельного обоснования/одобрения.
- Не переопределять G1/G2 по цвету/стороне; G3 semantics unchanged.

## 4. Варианты

A. **Validated explicit rectangular ROI + robust statistics (минимальный путь):** минимум ширины/высоты/площади/valid pixel count; reject empty/tiny/out-of-frame; trim mixed edge pixels или median/percentile per channel; preview до Save. Без новой зависимости.

B. **Mask/polygon ROI:** polygon/brush или исключение краевых пикселей; лучше контролирует форму ворот при fisheye, сложнее UI/тесты.

C. **Rectified fisheye view:** выбор прямоугольника в rectified local view с обратным отображением в distorted frame; зависит от per-camera intrinsics/ray-LUT. Не подменять отсутствие калибровки эвристикой по центру.

Рекомендация: не блокировать safety fixes ожиданием ray-LUT; начать с A или минимального подтверждённого A+B; rectified view — отдельный зависимый slice.

Recovery: сравнить one-session undo, persistent one-level backup/undo journal с atomic update, backup/export/restore через явную UI-команду. Пользовательская карта требует recoverability, но durability undo (до выхода или после перезапуска) не подтверждена.

## 5. UI и build target

Фактическое окно `Camera` — OpenCV HighGUI, target `camera_ui` из `src/laptop/opencv_main.cpp` и `opencv_app.cpp`. Не путать с `camera_laptop_ui`/SDL/ImGui (`widgets.cpp`); проверить CMake target graph.

Текущие controls:

- target selector: `TARGET G1` → G2 → G3;
- `SAVE G1/G2/G3` — фиксированные кнопки;
- selection — drag в левом/raw preview;
- нижние LAB sliders сохраняются по click;
- R / +/- меняют текущие LAB thresholds;
- RESET THR подтверждается повторным нажатием за 3 с.

UI text/source-state всегда явно показывает target и status операции.

## 6. Тесты (strict RED → GREEN → REFACTOR)

Покрыть:

1. Save без active selection — отказ; никаких изменений RGB/LAB/enable/file/publish.
2. Selection outside/empty/tiny/degenerate — отказ без silent fallback.
3. Coordinates через preview fit → правильные source pixels; border clipping корректен.
4. Robust stats игнорируют смешанные background/edge pixels по определению spec; known samples с точными expected stats/tolerance.
5. Preview metrics: правильный valid pixel count и target gate ID.
6. Atomic save failure: UI says failed; previous persisted record valid; failed candidate не активен и не отправлен на Pi.
7. Slider edit / R / +/- persistence failure обрабатывается правдиво; нет ложного `saved/tuned`.
8. Reset first press pending; timeout cancels; second press within window identifies exact target; successful reset creates backup; failed persistence rolls back/keeps last good state.
9. Undo восстанавливает только выбранный G1/G2 snapshot; persistence failure safe/explicit.
10. Load corrupt/missing config не фабрикует calibrated gate.
11. G1 changes never mutate G2/G3; G2 never mutates G1/G3; G3 retains all semantic fields.
12. PUB delivery failure отделён от local save failure; не заявлять remote acknowledgement.

Тестировать `GateStore`, `atomic_file`, `opencv_app`, mouse/preview coordinate helpers, publisher/status. Учесть platform-specific atomic file behavior.

## 7. Границы и планы

- M3 зависит от M1 source-of-truth boundary; не дублировать source state.
- Не менять GateStore schema/version без одобрения.
- Не включать `saved_gates.json`/калибровки в архивы.
- Незавершённые UI rewrite и field plans не перезаписывать; пересечение — addendum или отдельный plan после решения пользователя.
- G3 семантически неизменен; reset/calibration G3 в M3 acceptance не выполнять без отдельного разрешения.

## 8. Приёмка M3

Spec готова, когда определены безопасный/testable contract для sampling, validation, persistence, failure rollback, reset confirmation, recovery, UI feedback, Pi publication и G1/G2 isolation. Будущая implementation acceptance: RED evidence, GREEN tests, C++20 builds, atomic persistence fault injection, Windows UI manual validation, independent review. Pi hardware calibration/runtime — отдельное разрешение.

## 9. Результат текущего промпта

Подготовить только `docs/superpowers/specs/2026-11-25-m3-gate-calibration-safety.md` после design discussion и ответа пользователя. Не создавать plan/code/tests в production tree. В финале перечислить все пути записи и один главный вопрос про восстановление. Сохранить spec, показать SHA-256, попросить approval и остановиться.

Главный вопрос: undo/recovery должен переживать перезапуск приложения или достаточно one-session undo?
