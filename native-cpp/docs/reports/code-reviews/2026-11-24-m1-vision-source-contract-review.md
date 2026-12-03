# M1 `vision-source-contract` — независимое code review — 2026-11-24

**Статус:** `APPROVED` после одного Important-исправления и его scoped re-review.

**Ревьюер:** независимый `code-reviewer` subagent (read-only), session `ses_df1bd77b4ffe6FrnENvG7CMSVO`; scoped re-review I-1 — session `ses_df1b44879ffe0XPGPMeSSfTZ03`.

**Объект:** M1 spec v1.0 (`RoboFootball_SPEC_M1_SOURCE_DIAGNOSTICS_2026-11-24.md`, DRAFT; принят как основание с §13 defaults), plan `docs/superpowers/plans/2026-11-24-m1-vision-source-contract.md`, whole-branch diff от pre-M1 baseline.

**Изменённые файлы:**

- `src/laptop/status_panel_client.hpp/.cpp`
- `src/laptop/opencv_app.hpp/.cpp`
- `tests/laptop/status_panel_client_test.cpp`
- `tests/laptop/opencv_app_test.cpp`
- `TASKS_LOG.md`, `docs/VERIFICATION.md`

Pi producer, wire keys, порты, G3, CMake, `saved_gates.json`, `imgui.ini`, `FIX_LOG.md` не менялись.

## Итог

- Critical: **нет**.
- Important: **I-1** — отсутствовал положительный тест Local-режима; исправлен test-only изменением, mutation RED воспроизведён, scoped re-review — **ADDRESSED**.
- Minor: 7 пунктов, отложены (M-1…M-7).
- 15 behavior/ограничений рассмотрены и оставлены как out-of-scope/pre-existing/plan-mandated; полный список — в ledger и review package.

**Ready to merge:** да, в границах M1; остаточные риски перечислены ниже.

## I-1 — Local-режим не имел положительного теста

**Проблема:** после M1 `refresh_tracking()` пишет `radar_gates` только при `source_kind == Local`, но единственное присваивание source kind в тесте было `Pi`, а ранний `process_frame()` работал при `None`. Удаление Local-ветки или замена условия на `None` оставляли suite зелёным; spec §9 (source selection/app, item 4) требует Local PC tracker.

**Исправление:** test-only, `tests/laptop/opencv_app_test.cpp:134-143`. Перед Pi-блоком тест выставляет `source_kind=Local`, `gate_enabled[0]=true`, sentinel-значения `radar_gates[0].enabled=false`, `id=99`, `gate_colors[0]={7,8,9}`, вызывает `process_frame(rgb)` и проверяет `enabled`, `id==1`, `rgb==gate_colors[0]`.

**Доказательство невакуумности:** mutation `Local→None` в `opencv_app.cpp:356` дал RED `check failed: app.state().radar_gates[0].enabled at line 141`, exit `0xc0000409`. После восстановления исходник побайтово совпал: SHA-256 `EC3F9B0CE27F107076AEA099BB47CCECED4FA7339EF3F9A499F44999A91E1819`. Targeted `status_panel_client` + `opencv_app` — 2/2 GREEN; full CTest — 35 tests, 34 passed, 1 pre-existing failure `tracking`.

**Re-review:** I-1 ADDRESSED; новых Critical/Important нет; production-код не изменён.

## Сильные стороны

- Числовая защита парсера реальная: finite/range проверки на `double` до narrowing, unsigned до `int`, безопасный `frame_wh`, gate `id` без float round-trip.
- Fragments: различаются missing/empty/invalid; прямоугольники проверяются с `int64`-границами; невалидный элемент отбрасывается отдельно; malformed nested-секции не инвалидируют legacy gates.
- Source selection: сначала очистка, затем `invalid`/`stale`/fresh; нет PC fallback; `fps_ui` не перезаписывается Pi status; Pi-режим не мутирует операционный радар.
- PC-local диагностика явно маркируется `PC LOCAL`, включая null-safe `INVALID` reason.
- Тесты проверяют поведение, включая mutation-proof для очистки и Local-ветки; docs честно разделяют host evidence и непроверенные runtime-категории.

## Minors (deferred)

- **M-1:** `read_optional_int` в unsigned-ветке игнорирует `min_value`; текущие вызовы безопасны.
- **M-2:** двойной lookup ключа в `read_fragment_metric`.
- **M-3:** `connect_source()` clear не покрыт unit-тестом (private + реальный I/O).
- **M-4:** в `clear_operational_gates` проверка `id` частично вакуумна из-за constructor defaults; Local-тест I-1 теперь проверяет `id=1` после sentinel `99`.
- **M-5:** per-gate PC overlay в Pi-режиме не имеет индивидуальной `PC`-метки; ROI caption маркирован.
- **M-6:** status JSON теперь парсится каждый tick и содержит vectors; профилирование не выполнялось.
- **M-7:** нет cap на fragment count/JSON size.

## Рассмотрено и оставлено (кратко)

`fps_ui` больше не получает root Pi fps (plan-mandated; UI FPS имеет приоритет, Pi fps в summary); unsigned-min quirk; double-find micro-opt; fragments парсятся и для локально disabled gates (диагностика; operational gating — Task 3); private `apply_status`/`connect_source` покрыты косвенно (free functions протестированы, реальный I/O — нет); `1e309`/NaN token инвалидирует весь документ (pre-existing malformed JSON); float gate id падает на slot id (producer int, раскрыто); fractional `frame_wh` усекается (plan; Pi ints); `bind_field()` смешивает PC-local `track_results_` с radar fallback (pre-existing, M3); панели radar/FPS не называют source/age (M5; summary маркирует); `PI` vs `Pi` строки (pre-existing); `held` не потребляется (pre-existing); нет отдельного disconnect/None-перехода (pre-existing; connect clears); Pi producer/порты/G3/CMake не менялись (package/grep; runtime payload не исполнялся); `saved_gates.json`/`imgui.ini`/`FIX_LOG.md` не менялись (mtimes/hashes не проверялись; reports/package утверждают).

## Проверенное и непроверенное

**Проверено:** host UCRT64 GCC 16.2.0 / CMake 4.5.1 / OpenCV 5.0.0, all-target build exit 0 (инкрементальный, раскрыто), оба M1 target проходят, full CTest 35/34/1 с единственным pre-existing `tracking` (`tests/vision/tracking_test.cpp:177`, `0xc0000409`), baseline совпадает; RED Tasks 1/1b/3, compile-time RED Task 2, mutation RED invalid-clear и Local-ветки.

**Не проверено:** Pi build/runtime, реальный multipart status, Windows `camera_ui` runtime, hardware camera/V4L2/serial/robot, sanitizers/clang-tidy, cold-cache warning-free build, sustained 24+ FPS, `connect_source` call site, producer compatibility. Это остаётся `UNVERIFIED` и не заявляется как выполненное.

**Ограничение независимости:** ревьюер не запускал suite повторно и не смог проверить timestamps/SHA через shell; evidence основано на diff, отчётах, логах и повторном scoped review фикса.
