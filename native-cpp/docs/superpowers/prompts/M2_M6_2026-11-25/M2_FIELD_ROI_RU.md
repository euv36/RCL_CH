# PROMPT M2 — Field ROI

**Stable module ID:** `field-roi`  
**Alias:** M2  
**Зависимость:** M1 `vision-source-contract` (реализован 24.11.2026; spec DRAFT; Pi runtime не проверен)  
**Статус:** архитектурное направление утверждено; spec M2 не создана; implementation запрещена.

> Читать вместе с `00_COMMON_PROTOCOL_RU.md`. Этот документ — промпт для диагностики и подготовки spec, не разрешение на код.

## 1. Задача

Разобраться, почему сегментация игрового покрытия/Field ROI сообщает `field_surface_not_found`, и спроектировать исправление так, чтобы алгоритм:

- надёжно выделял покрытие в реальном fisheye-кадре;
- сохранял connected components ворот у борта/границы;
- отбрасывал стены, помещение и предметы за бортом;
- сохранял fail-closed при отсутствии надёжной сегментации;
- не подменял отсутствие валидной области фиктивной маской;
- не использовал PC-local результат как Pi operational truth;
- корректно работал с фактическими RGB/BGR и transform contracts Pi и Windows.

Не включать в M2 ray-LUT, полный физический fit ворот, multi-hypothesis tracking или occlusion reconstruction — это отдельные slice родительской spec `2026-11-21-fisheye-gate-detection-design.md`.

## 2. Факты активного дерева (перепроверить)

`src/vision/tracking.hpp`:

- `FieldRegionParams`: `boundary_margin_px=24`, `min_coverage=0.12`, `max_coverage=0.92`, `a_search_min=96`, `a_search_max=127`, `a_tolerance=10`, `b_tolerance=16`.
- `FieldRegionDiagnostics`: `enabled`, `valid`, `coverage`, `lab_a_mode`, `lab_b_mode`, `boundary_margin_px`, `reason`.
- `GateTrackResult.fragments` — все field-filtered components до legacy clustering.

`src/vision/tracking.cpp`:

1. Вход → 8-bit Lab через `COLOR_BGR2Lab` или `COLOR_RGB2Lab` по `PixelColorOrder`.
2. Lab уменьшается примерно до 1/4 через `INTER_AREA`; A/B извлекаются отдельно.
3. `a_mode` ищется только в A 96..127.
4. `b_mode` ищется по B у пикселей с A около `a_mode ±4`.
5. Нет mode → `field_surface_not_found`.
6. Маска: A=`a_mode ± tolerance`, B=`b_mode ±16`, L 20..245; morphology open/close 3×3.
7. Coverage 12–92%; затем margin, scale-aware от 24 px при 640×360.
8. Невалидная ROI обнуляет gate masks, сбрасывает stability/distance state; fail-closed.

`src/pi_camera/service_main.cpp` включает `field_region` и `vision_timing_ms` в JSON; Pi подаёт `BGR`. `src/laptop/opencv_app.cpp` запускает локальный `TrackingEngine` на повёрнутом/преобразованном portrait frame с `RGB`; надпись `FIELD ROI INVALID` в PC UI — **PC-local**, не Pi.

Тесты/данные:

- `tests/data/gate_field_samples/` — три пользовательских кадра и manifest.
- `tools/evaluate_field_region_samples.py` — приблизительный evaluator по пользовательским ROI; не precision/recall benchmark.
- Текущий полный CTest: 35 тестов, 34 прошли, 1 упал — `tracking` на `tests/vision/tracking_test.cpp:177` (`field_diag.valid`, `0xc0000409`). Причина не локализована. Это первый диагностический факт M2.

Существующий план `docs/superpowers/plans/2026-11-23-field-region-and-fragment-preservation.md` фиксирует первый increment; OpenCV/Pi build, live validation, sustained metrics и independent review остаются открытыми. Не перезаписывать.

## 3. Гипотезы

Не считать ни одну причиной до проверки. Проследить весь путь: capture → decode → BGR/RGB → resize → rotate/crop → exposure/WB → tracking.

- H1: поле не даёт A в 96..127 из-за оттенка/освещения/камеры.
- H2: ошибочный channel order/цветовой transform на одной из веток.
- H3: режим/разрешение/resize/rotate в tracking отличаются от предположений алгоритма/evaluator.
- H4: downscale/interpolation/маски исключают кандидатов.
- H5: B-mode или пространственная неоднородность покрытия не дают надёжного mode.
- H6: PC-local надпись показывает не то состояние, что Pi; границу подтверждает M1.
- H7: exposure/WB/свет смещают Lab.

Для каждой: минимальный тест, ожидаемый результат при подтверждении/опровержении, стоимость. Предпочитать диагностические гистограммы/счётчики кандидатов и воспроизводимый кадр слепому изменению диапазона.

## 4. Варианты

A. **Fix-first:** найти конкретный дефект цветового/координатного пути или неадекватный prior; оставить простую модель, если fixtures + field sequence доказывают устойчивость.

B. **Adaptive/calibratable segmentation (рекомендуемая ветка карты):** статистика нескольких областей/гистограмм, пространственная/геометрическая связность, confidence/coverage, явная калибровочная процедура при необходимости; fail-closed. Объяснить, как не принять стены/комнату.

C. **Contour/geometric model first:** искать границу/контур покрытия, проверять компонент/геометрию, цвет как prior. Сравнить CPU и риск переобучения на одну площадку.

Рекомендация: сначала диагностировать H1–H7; исправить простой доказанный дефект; иначе — минимальный адаптивный метод с геометрическими/пространственными safeguard. Не расширять Lab A/B «пока не заработает».

## 5. Требования к spec

- diagnostic observability: counts/histogram summaries/selected modes/confidence/reason/source/colour order/resolution/transform identity; без огромных pixel dumps;
- Pi/PC различие и dependency на M1 typed diagnostics;
- ROI states/reasons (`valid`/`invalid`/`unavailable`/`ambiguous`, если оправдано), coverage semantics, fail-closed;
- mapping processing frame и scale-aware margin;
- сохранение фрагментов у границы, отбрасывание room/wall clutter;
- устойчивость к освещению/экспозиции без hardcode цветов ворот;
- bounded compute/memory, reuse buffers, где измерено полезно;
- нужен ли локальный wizard/sample collector; не требовать загрузки сырого видео в чат;
- non-goals: physical gate model, ray-LUT, G1/G2 по цвету/стороне, G3 semantics.

## 6. Тесты и приёмка

Использовать/расширить `tests/vision/tracking_test.cpp`, field sample manifest/evaluator, Pi/PC parity/status tests. Спроектировать RED тесты:

- три архивных кадра;
- нет field candidate pixels / нет A mode / нет B mode;
- зелёное покрытие при изменении exposure/WB;
- стена/комната за бортом отклонены;
- ворота у края борта сохранены с margin;
- coverage ниже/выше границ;
- BGR и RGB эквивалентные кадры дают parity;
- downscale/transform consistency;
- invalid ROI очищает temporal gate state, не держит stale gate как valid;
- bounded runtime, нет неограниченных allocations в hot path.

Три кадра — не статистически валидный benchmark. В spec определить дополнительные реальные последовательности/аннотации и метрики (field precision/recall, fragment recall, false-positive components, coverage stability) с порогами по evidence и одобрению пользователя.

## 7. Файлы/consumers

`src/vision/tracking.hpp/.cpp`, `src/pi_camera/service_main.cpp`, `src/laptop/opencv_app.cpp`, `src/laptop/status_panel_client.hpp/.cpp` (M1 boundary), `tests/vision/tracking_test.cpp`, `tests/data/gate_field_samples/*`, `tools/evaluate_field_region_samples.py`, `src/CMakeLists.txt`, `CMakePresets.json`, `docs/VERIFICATION.md`, field plan, camera audit plan, gate design spec.

## 8. Координация планов

M2 пересекается с `2026-11-23-field-region-and-fragment-preservation.md`. До implementation plan показать точные незакрытые acceptance items и предложить: (1) датированный addendum с сохранением истории или (2) отдельный stable-ID plan со ссылкой. Не выбирать молча и не переписывать прошлые evidence.

## 9. Граница приёмки M2

M2 acceptance требует воспроизводимого объяснения прежнего `field_surface_not_found`; валидной области на одобренных условиях; отклонения стен/комнаты; сохранения аннотированных фрагментов у края; надёжного invalid/unavailable; parity colour-order/transform; targeted + broader tests. Pi runtime acceptance — только после отдельного разрешения. M2 сам по себе не доказывает 24+ FPS.

## 10. Результат текущего промпта

Создать только `docs/superpowers/specs/2026-11-25-m2-field-roi.md` после design discussion/одобрения. В spec — точные source facts, варианты, failure modes, test matrix, команды, acceptance criteria. Сохранить, показать SHA-256, задать один главный open question, попросить approval. **Остановиться; plan, code, runtime и Pi actions запрещены.**

Главный вопрос для spec: какой набор реальных кадров/последовательностей и аннотаций считается приёмочным, чтобы пороги не подбирались под три текущих сэмпла?
