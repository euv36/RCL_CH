# M1 `vision-source-contract` Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Windows `camera_ui` разбирает Pi-диагностику как типизированные optional-данные и использует только fresh+valid Pi status как операционный источник ворот; PC-local трекер остаётся диагностикой с явной меткой `PC LOCAL`.

**Architecture:** `ParsedStatus` расширяется структурами `PiFieldRegionStatus`, `PiVisionTimingStatus`, `PiPerformanceStatus`, `GateFragmentStatus`. Чистые функции `apply_pi_status()`/`clear_operational_gates()` отделяют операционный радар от PC-local вывода; `refresh_tracking()` обновляет радар только в режиме `Local`. Pi producer, порты и legacy JSON keys не меняются.

**Tech Stack:** C++20, nlohmann/json, CMake/CTest; OpenCV 5 + libzmq — только для существующей цели `kCameraCppOpenCVAppTest`.

**Spec:** `RoboFootball_Conversation_Package_2026-11-24/06_M1_SPECIFICATION_PACKAGE/RoboFootball_SPEC_M1_SOURCE_DIAGNOSTICS_2026-11-24.md` (v1.0, status DRAFT).

## Preconditions and assumptions

- Команда пользователя 2026-11-24 «приступай к выполнению m1» трактуется как одобрение spec v1.0 as-is, включая предложенные ответы §13: PC-local в Pi-режиме остаётся видимым, но не операционным; Pi-фрагменты только парсятся, без overlay; `gate_estimates_v2` не вводится.
- Spec-пакет read-only: статус DRAFT в нём не редактируется.
- Активное дерево без `.git`; шаги commit/push не выполняются.
- Pi/SSH/сеть/камера/V4L2/калибровки/serial не затрагиваются.
- G3 (мяч) не меняется; Pi producer и wire keys не меняются.

## Global Constraints

- C++20, без расширений компилятора; новых зависимостей нет.
- Legacy keys (`fps`, `src`, `frame_wh`, `gates.*.found/angle/area/dist_cm/...`) сохраняются байт-совместимо по смыслу.
- Отсутствующая nested-секция = `unavailable`, не `false/0/active`.
- Малformed nested-секция не инвалидирует legacy gates и другие валидные секции.
- Операционный радар в Pi-режиме питается только `valid && !stale` Pi status; stale/invalid/missing очищает Pi-значения и не подставляет PC tracker.
- PC-local overlay содержит literal `PC LOCAL`; Pi summary начинается с `PI`.
- Проверки: strict TDD RED→GREEN, затем targeted tests и полный применимый CTest.
- Не перезаписывать `saved_gates.json`, `imgui.ini`, `FIX_LOG.md`, незакрытые планы.

## Review Focus

- **Legacy Pi JSON без nested-полей** → gates остаются валидными, секции `present=false`; тест в Task 1/2.
- **Stale/missing Pi status** → радар очищен, PC-local значения не подставляются; тест в Task 3.
- **Малformed nested values (NaN/wrong type/out of range)** → не бросают, не портят legacy status; тест в Task 1/2.
- **Фрагменты: отсутствует vs пустой массив; выход за `frame_wh`** → различаются, невалидные фрагменты отбрасываются по одному; тест в Task 2.
- **Disable gate contract** → отключённые Pi-слоты не могут показывать `found`; тест в Task 3.
- **PC-local трекинг в Pi-режиме** → не мутирует операционный радар, overlay помечен `PC LOCAL`; тест в Task 3.

---

### Task 1: Типизированные Pi field/timing/performance diagnostics

**Files:**
- Modify: `src/laptop/status_panel_client.hpp`
- Modify: `src/laptop/status_panel_client.cpp`
- Test: `tests/laptop/status_panel_client_test.cpp`

**Interfaces:**
- Consumes: существующий `json` parser и receive-time stale logic.
- Produces:

```cpp
struct PiFieldRegionStatus {
    bool present = false;
    bool enabled = false;
    bool valid = false;
    std::string state;
    std::optional<float> coverage;
    std::optional<int> lab_a_mode;
    std::optional<int> lab_b_mode;
    std::optional<int> boundary_margin_px;
};
struct PiVisionTimingStatus {
    bool present = false;
    std::optional<float> color_conversion_ms;
    std::optional<float> field_region_ms;
    std::optional<float> mask_ms;
    std::optional<float> connected_components_ms;
    std::optional<float> cluster_ms;
    std::optional<float> total_ms;
};
struct PiPerformanceStatus {
    bool present = false;
    std::optional<float> average_fps_run;
    std::optional<float> minimum_inter_frame_fps_run;
    std::optional<float> inter_frame_ms;
    std::optional<float> previous_frame_cycle_ms;
    std::optional<float> vision_processing_ms;
    std::optional<std::uint64_t> estimated_missed_frame_periods;
    std::optional<float> rss_mb;
    std::optional<float> cpu_percent;
};
```

`ParsedStatus` получает поля `field_region`, `vision_timing`, `performance`.

- [ ] **Step 1: Write the failing tests**

В `tests/laptop/status_panel_client_test.cpp` после существующих assert добавить: полный payload с тремя секциями, проверку точных значений; legacy payload без секций; out-of-range и wrong-type payload.

```cpp
const std::string diagnostics = R"({
    "fps": 11.5, "src": "pi", "frame_wh": [640, 360],
    "field_region": {"enabled": true, "valid": true, "state": "ok",
        "coverage": 0.51, "lab_a_mode": 120, "lab_b_mode": 140,
        "boundary_margin_px": 24},
    "vision_timing_ms": {"color_conversion": 1.2, "field_region": 2.3,
        "mask": 3.4, "connected_components": 4.5, "cluster": 5.6, "total": 17.0},
    "performance": {"average_fps_run": 11.5, "minimum_inter_frame_fps_run": 9.0,
        "inter_frame_ms": 87.0, "previous_frame_cycle_ms": 90.0,
        "vision_processing_ms": 17.0, "estimated_missed_frame_periods": 2,
        "rss_mb": 81.5, "cpu_percent": 42.0},
    "gates": {"1": {"id": 1, "enabled": true, "found": true}}
})";
const auto diag = camera_cpp::laptop::parse_status_payload(diagnostics, now, now);
CAMERA_TEST_CHECK(diag.valid);
CAMERA_TEST_CHECK(diag.field_region.present);
CAMERA_TEST_CHECK(diag.field_region.valid);
CAMERA_TEST_CHECK(diag.field_region.state == "ok");
CAMERA_TEST_CHECK(diag.field_region.coverage.has_value());
CAMERA_TEST_CHECK(std::abs(*diag.field_region.coverage - 0.51F) < 0.001F);
CAMERA_TEST_CHECK(diag.field_region.boundary_margin_px == 24);
CAMERA_TEST_CHECK(diag.vision_timing.present);
CAMERA_TEST_CHECK(diag.vision_timing.total_ms.has_value());
CAMERA_TEST_CHECK(diag.performance.present);
CAMERA_TEST_CHECK(diag.performance.estimated_missed_frame_periods == 2);
CAMERA_TEST_CHECK(diag.gates[0].found);

const std::string out_of_range = R"({
    "fps": 1, "frame_wh": [640, 360],
    "field_region": {"enabled": true, "valid": false, "coverage": 1.5,
        "lab_a_mode": -2, "lab_b_mode": 256, "boundary_margin_px": -1},
    "vision_timing_ms": {"total": -0.1},
    "performance": {"average_fps_run": -1, "rss_mb": -2, "cpu_percent": -3}
})";
const auto bad = camera_cpp::laptop::parse_status_payload(out_of_range, now, now);
CAMERA_TEST_CHECK(bad.valid);
CAMERA_TEST_CHECK(bad.field_region.present);
CAMERA_TEST_CHECK(!bad.field_region.coverage.has_value());
CAMERA_TEST_CHECK(!bad.field_region.lab_a_mode.has_value());
CAMERA_TEST_CHECK(!bad.field_region.lab_b_mode.has_value());
CAMERA_TEST_CHECK(!bad.field_region.boundary_margin_px.has_value());
CAMERA_TEST_CHECK(!bad.vision_timing.total_ms.has_value());
CAMERA_TEST_CHECK(!bad.performance.average_fps_run.has_value());
CAMERA_TEST_CHECK(!bad.performance.rss_mb.has_value());
CAMERA_TEST_CHECK(!bad.performance.cpu_percent.has_value());

const std::string wrong_types = R"({
    "fps": 1,
    "field_region": {"enabled": "yes", "valid": 1, "coverage": "0.5",
        "state": 7}
})";
const auto wrong = camera_cpp::laptop::parse_status_payload(wrong_types, now, now);
CAMERA_TEST_CHECK(wrong.valid);
CAMERA_TEST_CHECK(wrong.field_region.present);
CAMERA_TEST_CHECK(!wrong.field_region.enabled);
CAMERA_TEST_CHECK(!wrong.field_region.valid);
CAMERA_TEST_CHECK(wrong.field_region.state.empty());
CAMERA_TEST_CHECK(!wrong.field_region.coverage.has_value());
```

В `valid` payload из начала теста добавить проверки `!diag.field_region.present`, `!diag.vision_timing.present`, `!diag.performance.present`.

- [ ] **Step 2: Run test to verify it fails**

```powershell
$env:PATH = 'C:\msys64\ucrt64\bin;C:\msys64\usr\bin;' + $env:PATH
cmake --build 'C:\Users\sweetener\AppData\Local\Temp\opencode\robofootball-host-build-ucrt' --target kCameraCppStatusPanelClientTest --parallel 8
```

Expected: compile FAIL — `ParsedStatus` не имеет `field_region`/`vision_timing`/`performance`.

- [ ] **Step 3: Implement the typed parser**

В `status_panel_client.hpp` добавить `<cstdint>`, `<optional>`, структуры и поля. В `.cpp` добавить non-throwing helpers:

```cpp
std::optional<float> read_optional_float(const json& object, const char* key, float min_value);
std::optional<int> read_optional_int(const json& object, const char* key, int min_value, int max_value);
std::optional<std::uint64_t> read_optional_uint64(const json& object, const char* key);
```

`read_optional_float` принимает только `is_number()` + `std::isfinite` + `>= min_value`; `read_optional_int` — только `is_number_integer()` в диапазоне; `read_optional_uint64` — non-negative integer. Секция `present=true` только если ключ существует и является object. `field_region.state` — string или пустая строка. `coverage` — `[0,1]`, lab modes — `[-1,255]`, margin — `>=0`, timings/FPS/RSS/CPU — `>=0`.

- [ ] **Step 4: Run test to verify it passes**

Повторить команду Step 2, затем:

```powershell
ctest --test-dir 'C:\Users\sweetener\AppData\Local\Temp\opencode\robofootball-host-build-ucrt' -R '^status_panel_client$' --output-on-failure
```

Expected: PASS.

---

### Task 2: Pi gate fragments — typed, validated, missing vs empty

**Files:**
- Modify: `src/laptop/status_panel_client.hpp`
- Modify: `src/laptop/status_panel_client.cpp`
- Test: `tests/laptop/status_panel_client_test.cpp`

**Interfaces:**
- Consumes: `ParsedStatus.frame_wh` и `gates` object из Task 1.
- Produces:

```cpp
struct GateFragmentStatus {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
    std::optional<float> area_px;
    std::optional<float> cx;
    std::optional<float> cy;
};
```

`ParsedStatus` получает:

```cpp
std::array<bool, 3> fragments_present{};
std::array<std::optional<int>, 3> fragment_count;
std::array<std::vector<GateFragmentStatus>, 3> gate_fragments;
```

- [ ] **Step 1: Write the failing tests**

Добавить payload: gate 1 — валидный фрагмент + отрицательный x + выход за правую границу + нулевая ширина; gate 2 — пустой массив; gate 3 — массив отсутствует.

```cpp
const std::string fragments = R"({
    "fps": 10, "frame_wh": [640, 360],
    "gates": {
        "1": {"id": 1, "enabled": true, "found": true, "fragment_count": 4,
            "fragments": [
                {"x": 10, "y": 20, "w": 30, "h": 40, "area_px": 1200, "cx": 25, "cy": 40},
                {"x": -1, "y": 20, "w": 30, "h": 40},
                {"x": 630, "y": 20, "w": 30, "h": 40},
                {"x": 10, "y": 20, "w": 0, "h": 40}
            ]},
        "2": {"id": 2, "enabled": true, "found": false,
            "fragment_count": 0, "fragments": []},
        "3": {"id": 3, "enabled": true, "found": false}
    }
})";
const auto parsed_fragments = camera_cpp::laptop::parse_status_payload(fragments, now, now);
CAMERA_TEST_CHECK(parsed_fragments.valid);
CAMERA_TEST_CHECK(parsed_fragments.fragments_present[0]);
CAMERA_TEST_CHECK(parsed_fragments.fragment_count[0] == 4);
CAMERA_TEST_CHECK(parsed_fragments.gate_fragments[0].size() == 1);
CAMERA_TEST_CHECK(parsed_fragments.gate_fragments[0][0].x == 10);
CAMERA_TEST_CHECK(parsed_fragments.gate_fragments[0][0].w == 30);
CAMERA_TEST_CHECK(parsed_fragments.gate_fragments[0][0].area_px == 1200);
CAMERA_TEST_CHECK(parsed_fragments.fragments_present[1]);
CAMERA_TEST_CHECK(parsed_fragments.gate_fragments[1].empty());
CAMERA_TEST_CHECK(!parsed_fragments.fragments_present[2]);
CAMERA_TEST_CHECK(!parsed_fragments.fragment_count[2].has_value());
```

Дополнительно: `frame_wh` отсутствует/`[0,0]` — валидный прямоугольник не отбрасывается по границам; `fragments` неправильного типа (object) — `fragments_present=false`; невалидные `area_px`/`cx` (отрицательные/строки) отбрасывают только этот фрагмент.

- [ ] **Step 2: Run test to verify it fails**

```powershell
cmake --build 'C:\Users\sweetener\AppData\Local\Temp\opencode\robofootball-host-build-ucrt' --target kCameraCppStatusPanelClientTest --parallel 8
```

Expected: compile FAIL — нет полей фрагментов.

- [ ] **Step 3: Implement fragment parsing**

В `read_gate()` или отдельной `read_gate_fragments()`: `fragments` считается present только для array; `fragment_count` — non-negative integer. Для каждого элемента array: object, целые `x,y >= 0`, `w,h > 0`, при валидном `frame_wh > 0` — `x+w <= frame_wh[0]`, `y+h <= frame_wh[1]` (в `std::int64_t`), `area_px/cx/cy` finite и `>=0`. Любое нарушение — пропустить только этот элемент. Невалидный `fragments`/`fragment_count` не инвалидирует gate.

- [ ] **Step 4: Run test to verify it passes**

```powershell
ctest --test-dir 'C:\Users\sweetener\AppData\Local\Temp\opencode\robofootball-host-build-ucrt' -R '^status_panel_client$' --output-on-failure
```

Expected: PASS.

---

### Task 3: Operational Pi source vs PC-local diagnostics

**Files:**
- Modify: `src/laptop/opencv_app.hpp`
- Modify: `src/laptop/opencv_app.cpp`
- Test: `tests/laptop/opencv_app_test.cpp`

**Interfaces:**
- Consumes: `ParsedStatus` из Task 1–2, `AppState`, `RadarGate`, `FieldRegionDiagnostics`.
- Produces (free functions in `opencv_app.hpp`):

```cpp
void clear_operational_gates(AppState& state);
void apply_pi_status(const ParsedStatus& status, AppState& state);
std::string pc_local_field_label(const FieldRegionDiagnostics& diagnostics);
```

Семантика:
- `clear_operational_gates`: для каждого слота `id=i+1`, `enabled=state.gate_enabled[i]`, `found=false`, `angle_deg=0`, `distance_cm=0`, `rgb=state.gate_colors[i]`.
- `apply_pi_status`: сначала clear; `!valid` → `pi_status_summary = "PI: INVALID status"`; `stale` → `"PI: STALE status"`; иначе summary `"PI <src> fps <fps>"` и заполнение `found/angle/distance` из `status.gates[i]` с `&& state.gate_enabled[i]`. `fps_ui` не трогает.
- `pc_local_field_label`: `"PC LOCAL FIELD ROI ..."` / `"PC LOCAL FIELD ROI INVALID: <reason>"`.

- [ ] **Step 1: Write the failing tests**

В `tests/laptop/opencv_app_test.cpp` добавить:

```cpp
camera_cpp::laptop::AppState source_state;
source_state.gate_enabled = {true, false, false};
camera_cpp::laptop::ParsedStatus fresh;
fresh.valid = true;
fresh.src = "pi";
fresh.fps = 11.5F;
fresh.gates[0] = {1, true, true, false, 42.0F, 1000.0F, 120.0F, true, "ours"};
camera_cpp::laptop::apply_pi_status(fresh, source_state);
CAMERA_TEST_CHECK(source_state.radar_gates[0].found);
CAMERA_TEST_CHECK(source_state.radar_gates[0].angle_deg > 41.9F);
CAMERA_TEST_CHECK(source_state.radar_gates[0].distance_cm > 119.9F);
CAMERA_TEST_CHECK(source_state.pi_status_summary.rfind("PI", 0) == 0);
CAMERA_TEST_CHECK(source_state.fps_ui == 0.0);

camera_cpp::laptop::ParsedStatus stale = fresh;
stale.stale = true;
camera_cpp::laptop::apply_pi_status(stale, source_state);
CAMERA_TEST_CHECK(!source_state.radar_gates[0].found);
CAMERA_TEST_CHECK(source_state.radar_gates[0].angle_deg == 0.0F);
CAMERA_TEST_CHECK(source_state.radar_gates[0].distance_cm == 0.0F);
CAMERA_TEST_CHECK(source_state.pi_status_summary.find("STALE") != std::string::npos);

camera_cpp::laptop::ParsedStatus invalid;
camera_cpp::laptop::apply_pi_status(invalid, source_state);
CAMERA_TEST_CHECK(!source_state.radar_gates[0].found);
CAMERA_TEST_CHECK(source_state.pi_status_summary.find("INVALID") != std::string::npos);

camera_cpp::laptop::FieldRegionDiagnostics diag;
diag.valid = false;
diag.reason = "field_surface_not_found";
CAMERA_TEST_CHECK(camera_cpp::laptop::pc_local_field_label(diag).rfind("PC LOCAL", 0) == 0);
```

Плюс изоляция PC-local: выставить `app.state().source_kind = Pi`, `gate_enabled[0]=true`, применить fresh Pi status, запомнить `found`, вызвать `app.process_frame(rgb)` и проверить, что `found` не изменился.

- [ ] **Step 2: Run test to verify it fails**

```powershell
cmake --build 'C:\Users\sweetener\AppData\Local\Temp\opencode\robofootball-host-build-ucrt' --target kCameraCppOpenCVAppTest --parallel 8
```

Expected: compile FAIL — free functions не объявлены.

- [ ] **Step 3: Implement source selection**

В `opencv_app.cpp`:
- реализовать три функции;
- `OpenCVApp::apply_status` → `apply_pi_status(status, state_)`;
- в `refresh_tracking()` обновление `state_.radar_gates` выполнять только при `state_.source_kind == AppState::SourceKind::Local`;
- `field_label` строить через `pc_local_field_label(...)`;
- удалить `state_.fps_ui = status.fps;` из `apply_status`;
- в `connect_source()` после `apply_connect(...)` вызвать `clear_operational_gates(state_)`.

- [ ] **Step 4: Run test to verify it passes**

```powershell
ctest --test-dir 'C:\Users\sweetener\AppData\Local\Temp\opencode\robofootball-host-build-ucrt' -R '^(status_panel_client|opencv_app)$' --output-on-failure
```

Expected: PASS.

---

### Task 4: Targeted + full verification, TASKS_LOG/VERIFICATION evidence

**Files:**
- Modify: `TASKS_LOG.md`
- Modify: `docs/VERIFICATION.md`

- [ ] **Step 1: Run targeted tests**

```powershell
$env:PATH = 'C:\msys64\ucrt64\bin;C:\msys64\usr\bin;' + $env:PATH
ctest --test-dir 'C:\Users\sweetener\AppData\Local\Temp\opencode\robofootball-host-build-ucrt' -R '^(status_panel_client|opencv_app)$' --output-on-failure
```

Expected: оба теста Passed.

- [ ] **Step 2: Run full applicable CTest**

```powershell
ctest --test-dir 'C:\Users\sweetener\AppData\Local\Temp\opencode\robofootball-host-build-ucrt' --output-on-failure
```

Записать точный итог. Известный pre-existing дефект этой host-сборки: `tracking` падает на `tests/vision/tracking_test.cpp:177` (0xc0000409) на OpenCV 5.0.0; он не должен маскироваться и не должен приписываться M1. Сравнить с baseline 35/34/1.

- [ ] **Step 3: Record evidence**

В `TASKS_LOG.md` добавить датированную секцию: что изменено, RED/GREEN, команды, точные результаты, `Pi/WINDOWS RUNTIME: UNVERIFIED`, `clang-tidy/ASan/UBSan: NOT RUN` (если так). В `docs/VERIFICATION.md` — как запускать parser/source-selection тесты и что Pi-приёмка не выполнялась.

- [ ] **Step 4: Confirm docs-only diff**

```powershell
Get-Item TASKS_LOG.md, docs\VERIFICATION.md | Select-Object Name, LastWriteTime
```

Expected: обе записи обновлены; `FIX_LOG.md` не изменён.

---

### Task 5: Independent review and fixes

**Files:**
- Create: `docs/reports/code-reviews/2026-11-24-m1-vision-source-contract-review.md`

- [ ] **Step 1: Dispatch independent review**

Передать `code-reviewer` субагенту изменённые файлы (`status_panel_client.*`, `opencv_app.*`, оба теста) и spec §4–§11. Требовать findings по: parser correctness, stale/invalid очистке, отсутствию PC fallback, fragment validation, legacy compatibility, отсутствию Pi/G3 изменений.

- [ ] **Step 2: Fix Critical/Important findings**

Каждое исправление — с повторным targeted test. Если findings нет, зафиксировать это.

- [ ] **Step 3: Write review report**

`APPROVED`/`BLOCKED`, reviewer, файлы, findings, fixes, остаточные риски. Саморевью не называть независимым.

---

### Task 6: Source checkpoint archive

**Files:**
- Create: `RoboFootball_Camera_AgentReady_2026-11-24_after_m1-vision-source-contract.zip`
- Create: `CHECKSUMS.sha256` рядом с архивом

- [ ] **Step 1: Build archive**

Упаковать активное дерево `native-cpp/` целиком, исключая build-каталоги, `.git`, `saved_gates.json`, `imgui.ini`. Проверить, что в архив попали: `src/laptop/status_panel_client.*`, `src/laptop/opencv_app.*`, тесты, план, review report, `TASKS_LOG.md`.

- [ ] **Step 2: Verify archive**

```powershell
Expand-Archive -LiteralPath 'RoboFootball_Camera_AgentReady_2026-11-24_after_m1-vision-source-contract.zip' -DestinationPath $env:TEMP\m1_zip_check -Force
Get-FileHash 'RoboFootball_Camera_AgentReady_2026-11-24_after_m1-vision-source-contract.zip' -Algorithm SHA256
```

Expected: распаковка без ошибок, SHA-256 записан в `CHECKSUMS.sha256`.

---

## Self-Review

- **Spec coverage:** §3.1 → Tasks 1–2; §3.4–3.6 → Task 3; §3.8 → Tasks 1–3 tests; §11 criteria 1–8 → Tasks 1–6 evidence.
- **Step scan:** каждый шаг имеет один проверяемый результат; TDD RED/GREEN присутствует в каждом кодовом task.
- **Type consistency:** имена `field_region`, `vision_timing`, `performance`, `fragments_present`, `fragment_count`, `gate_fragments` используются одинаково во всех task.
- **Review Focus:** все шесть failure modes привязаны к тестам Task 1–3.
- **Proportion:** план короче кода; тела функций не переписаны, заданы сигнатуры и правила валидации.
