# TASKS_LOG — native camera project

This is the forward-looking task ledger. Historical fixes remain in `FIX_LOG.md`; do not rewrite that history into this file.

## Bundle restructuring baseline — 2026-11-20

- [x] Reorganized the handoff bundle into `projects/` and `resources/agent/` without changing the internal source layout of either project.
- [x] Kept the legacy Python project intact and designated it read-only.
- [x] Added bundle navigation and architecture documentation.
- [x] Corrected stale README build/documentation references.
- [x] Historical baseline: recorded the initial C++17 vs. C++20/23 discrepancy; resolved by the migration entry below.
- [x] Portable native build/test subset after repackaging: configured with CMake 3.31.6 + Ninja + GCC 14.2 in Release; 75 build steps completed. `ctest`: 23 passed, 1 skipped (`laptop_dependency_gate`, expected skip because desktop dependencies are unavailable).
- [x] Resolve the language standard: C++20 is the production baseline; optional C++23 has a configure-time feature probe.
- [x] Add a Raspberry Pi 4 `pi-release` preset with Release mode and conditional Cortex-A72 tuning (`-mcpu=cortex-a72`).
- [x] Update the Pi temporary-deploy script to build `camera_service` with the explicit C++20 preset and two parallel jobs by default.
- [x] Document compiler/OS recommendations, C++23 limitations, and the boundary between host and real-hardware verification in `docs/CPP_STANDARD.md`.
- [x] Host-side portability builds verified on GCC 14.2 in separate dependency-tolerant x86_64 build directories: C++20 and optional C++23 modes compile all targets available without OpenCV/libzmq; CTest reports 23 passed, 1 desktop dependency-gate skipped, 0 failed in each mode. These were not Pi preset builds.
- [x] Verified generated compile commands contain `-std=c++20` and `-std=c++23` respectively. The actual `pi-release` preset is stricter: it requires OpenCV/libzmq and applies Cortex-A72 flags only for an ARM target.
- [x] Syntax-checked the ZMQ listener/publisher translation units in both standards against a temporary API declaration stub because libzmq is absent on the host; real linking and runtime remain pending.
- [ ] Verify the native ARM build and performance on the actual Raspberry Pi 4 with the connected camera.

## Future work

Add tasks with links to the relevant plan/spec and record verification evidence. Do not mark hardware-dependent tasks complete based only on local compilation.

## Verification notes

- Local Linux C++20 and C++23 builds: PASS for dependency-available targets. OpenCV and libzmq were not found, so `camera_service`/V4L2/ZMQ targets were not built or linked. `color_listener.cpp` and `gate_publisher.cpp` passed syntax-only compilation against a temporary ZeroMQ declaration stub in both standard modes. SDL2/OpenGL/ImGui were not available, so the full desktop UI target was not built.
- CTest in both language modes: 23 passed / 1 skipped / 0 failed. The skip is the desktop dependency-gate test.
- Four `-Wconversion` warnings in the gate-cluster test helper were resolved with explicit conversions.
- No Raspberry Pi or physical camera test was run as part of bundle restructuring or this language-standard migration.

## C++20 / Raspberry Pi 4 migration — 2026-11-20

- Production standard: C++20, required, no compiler extensions.
- Optional mode: C++23, with an `if consteval` configure probe; no C++23-only library API is required by production code.
- Source migration: `std::span` APIs in gate clustering/publishing; `std::jthread` + `std::stop_token` for both ZMQ listeners; `std::numbers::pi_v` and `std::ranges::sort`.
- Pi preset: Release + `-mcpu=cortex-a72` when the configured target is ARM. No `-march=native`.
- Deploy preparation now uses `pi-release`, builds only `camera_service`, and defaults to two compile jobs.
- Hardware state: not re-tested during this configuration migration; FPS/CAM SET claims remain subject to real Pi/camera verification.

## Unified handoff package — 2026-11-21

- [x] Active `native-cpp` source overlaid from `camera_cpp_pc_split_update.zip` (Windows UI / Raspberry Pi service split).
- [x] Preserved the full legacy reference, agent prompts, and all bundled skills from `camera_bundle_reorganized.zip`.
- [x] Preserved existing local calibration/configuration files from the full bundle; the split update itself intentionally omits user config files.
- [x] Updated live PC-address examples to the user's corrected Windows PC address `192.168.1.10`; historical verification logs remain historical records.
- [ ] Rebuild and run the merged package; no new build, test, or hardware run is claimed by this packaging step.


## Context archive refresh — 2026-11-22

- [x] Added the localization design dossier, master prompt, wheel STEP model and previews under `resources/project-context/localization/`.
- [x] Added the assistant working rules in Markdown and DOCX under `resources/agent/`.
- [x] Refreshed bundle navigation, manifest and SHA-256 inventory.
- [x] No localization/odometry production subsystem was implemented; this was a context and archive refresh.
- [ ] No new build/test/hardware verification is claimed by this packaging entry.

- [x] Integrated the supplied one-file Windows HighGUI startup/visibility patch into `src/laptop/opencv_app.cpp`; preserved its patch note under `docs/reports/`.
- [ ] Patch integration was not followed by a Windows build or runtime test in this packaging environment.

## Gate implementation + per-feature camera optimization workflow — 2026-11-23

- [x] Located the active gate design proposal: `docs/superpowers/specs/2026-11-21-fisheye-gate-detection-design.md`; the user explicitly approved its calibrated ray-LUT + fragment-preserving multi-hypothesis architecture and separately authorised implementation on 2026-11-23.
- [x] Located the camera optimization plan: `docs/superpowers/plans/2026-11-20-camera-audit-refactor.md` and Raspberry Pi camera performance Skill.
- [x] Located legacy gate instructions in `../legacy-reference/PROMPT.md` / `PLAN.md`; marked as historical because pixel-gap merge / one-candidate-per-colour conflicts with the newer multi-hypothesis design.
- [x] Added `docs/GATE_AND_CAMERA_OPTIMIZATION_WORKFLOW_RU.md` linking the gate capability sequence to a mandatory camera optimization pass after each function.
- [x] Added per-function independent code review, build/test verification and complete ZIP checkpoint requirements to agent instructions and bootstrap prompts.
- [ ] No gate feature or production source code was implemented by this documentation update.
- [ ] Gate architecture approval and separate implementation authorization remain pending.
- [ ] Pi camera performance remains unverified; no live device access or performance claim is made by this documentation update.


## Approved gate detection — field ROI and fragment evidence — 2026-11-23

**User approval:** user confirmed the `calibrated ray-LUT + fragment-preserving multi-hypothesis gate detection` architecture and explicitly commanded development. Scope: active `projects/native-cpp/` gate/camera code, tests, docs and checkpoint packaging. No remote Pi deployment or runtime config/camera setting changes were performed.

- [x] Reinterpreted the three last user frames using their explicit annotations: frame 1 blue gate upper-left; frame 2 blue gate upper-right; frame 3 yellow gate left and blue gate right. Camera also sees walls/space outside field boards. G1/G2 must not be tied to colour or image side.
- [x] Added adaptive Lab carpet/field mask with 24 px search margin at 640×360 to suppress outside-wall/background while retaining goal pixels at the perimeter. It fails closed when field surface/coverage is invalid.
- [x] Added explicit RGB/BGR input byte-order selection; Pi source sets BGR and PC UI source sets RGB.
- [x] Preserve every field-filtered connected colour component in `GateTrackResult.fragments` before legacy clustering; additive `fragments`/`fragment_count` JSON fields keep existing status fields compatible.
- [x] Add field-region diagnostics and per-stage vision timing to Pi JSON; add process FPS/min interframe, interframe timing, estimated missed periods, RSS and CPU percentage.
- [x] Add field ROI boundary and per-component boxes in PC UI; diagnostics Canny runs at half resolution and reuses output buffers.
- [x] Optimization pass: cache field morphology kernels; reuse connected-components labels/stats/centroids matrices and component vectors; add a 100-frame cache-footprint stability regression in C++ OpenCV test source.
- [x] Add 3 user-provided 1920×1080 field samples, manifest and `tools/evaluate_field_region_samples.py`.
- [x] Python field sample evaluator PASS: blue ROI retention 100% on all 3 samples; yellow ROI retention 97.225% on sample 3; four outer-corner acceptance 0%; field coverages 48.289%, 52.393%, 50.344%. Approximate annotation-only diagnostic, not full detection accuracy or calibration.
- [x] Host C++20 build on GCC 14.2/CMake 3.31.6 with `-Wall -Wextra -Wpedantic`: 75/75 build steps; CTest 23 pass, 1 expected skip, 0 fail.
- [x] `python -m py_compile tools/evaluate_field_region_samples.py` passed.
- [ ] OpenCV tracking C++ test, Pi service build and full OpenCV/libzmq compile remain BLOCKED in this container because OpenCV/libzmq development packages are unavailable; `clang-tidy` is not installed.
- [ ] Live Raspberry Pi run/FPS/latency/RAM/CPU/thermal test and Windows UI runtime test are still required. No remote hardware action was performed.
- [ ] Full fisheye camera calibration/Ray-LUT, physical gate model fitting, multi-hypothesis tracking/occlusion reconstruction and confidence output are NOT part of this completed increment.

Plan: `docs/superpowers/plans/2026-11-23-field-region-and-fragment-preservation.md`; design evidence: `docs/superpowers/specs/2026-11-21-fisheye-gate-detection-design.md` §17; independent review limitations: `docs/reports/code-reviews/2026-11-23-field-region-fragment-evidence-review.md`.


### 2026-11-23 — field-aware goal search: carpet boundary + fragment preservation

- [x] User explicitly approved calibrated fisheye ray-LUT + fragment-preserving multi-hypothesis architecture and explicitly authorized implementation.
- [x] Incorporate user corrections for three sample frames: blue goal upper-left; blue goal upper-right; two goals yellow-left/blue-right. Camera sees walls/outside space beyond boards; G1/G2 remain independent of colour/side.
- [x] Implement adaptive Lab field-surface region with coverage validation/fail-closed and a 24 px boundary margin at 640×360.
- [x] Preserve all field-filtered gate-color connected components before legacy clusterer; keep old output contract and add status diagnostics.
- [x] Add PC UI visual diagnostics; cache morphology/connected-components buffers and downsample/reuse overlay edge buffers.
- [x] Add three sample frames, manifest and reproducible python evaluator; evaluator PASS: blue 100% retention, yellow 97.225%, four outer corners 0%.
- [x] Add field-test runbook for transfer/build/start on Pi, with mandatory `--no-serial` and live G1/G2 calibration.
- [x] Host subset build `-Wall -Wextra -Wpedantic`: 75/75; CTest 23 pass, 1 expected skip, 0 fail; Python syntax + evaluator PASS.
- [ ] OpenCV-dependent C++ tracking test, updated PC UI, Pi camera_service compile/link and live camera test: not run because this host lacks OpenCV/libzmq dev packages; user-side Pi build required.
- [ ] Performance/24+ FPS on Pi not measured; ASan/UBSan and clang-tidy not run for OpenCV slice; independent review unavailable.
- [ ] Ray-LUT/calibration loader, geometric gate fit/left-right/centre, multi-hypothesis association/tracking, occlusion and confidence still not implemented.

Evidence: `docs/superpowers/specs/2026-11-21-fisheye-gate-detection-design.md` §17; plan `docs/superpowers/plans/2026-11-23-field-region-and-fragment-preservation.md`; review `docs/reports/code-reviews/2026-11-23-field-region-fragment-evidence-review.md`; runbook `docs/GATE_FIELD_TEST_RUNBOOK_RU.md`; verification `docs/VERIFICATION.md`.

## M1 `vision-source-contract` — типизированная Pi-диагностика и источник ворот — 2026-11-24

**Spec:** `RoboFootball_Conversation_Package_2026-11-24/06_M1_SPECIFICATION_PACKAGE/RoboFootball_SPEC_M1_SOURCE_DIAGNOSTICS_2026-11-24.md` (v1.0, status DRAFT; read-only, не редактировался).
**Plan:** `docs/superpowers/plans/2026-11-24-m1-vision-source-contract.md` (Tasks 1–4).
**Review:** [APPROVED](docs/reports/code-reviews/2026-11-24-m1-vision-source-contract-review.md) — независимое whole-branch review; I-1 (Local positive test) исправлен и прошёл scoped re-review; 7 Minors отложены.

**Что изменено (только host: парсер и source selection)**

- `src/laptop/status_panel_client.hpp/.cpp`: добавлены типизированные `PiFieldRegionStatus`, `PiVisionTimingStatus`, `PiPerformanceStatus` и поля `field_region`/`vision_timing`/`performance` в `ParsedStatus`. Отсутствующая секция → `present=false`; malformed/out-of-range значения → `nullopt` и не инвалидируют legacy gates. `frame_wh` вне `[0, INT_MAX]` → `0` вместо UB.
- `src/laptop/status_panel_client.hpp/.cpp`: `GateFragmentStatus`, `fragments_present`, `fragment_count`, `gate_fragments`. Массив `fragments` отсутствует vs пустой различаются; элемент валиден при `x,y>=0`, `w,h>0`, `x+w<=frame_w`, `y+h<=frame_h` (при валидном `frame_wh`); невалидный элемент отбрасывается по одному.
- Numeric hardening: `read_float` отвергает non-finite/out-of-float-range до `static_cast`; gate `id` читается целым `[0, INT_MAX]` без float round-trip; unsigned id > `INT_MAX` не оборачивается в отрицательное.
- `src/laptop/opencv_app.hpp/.cpp`: `clear_operational_gates`, `apply_pi_status`, `pc_local_field_label`. В Pi-режиме операционный радар заполняется только fresh+valid Pi status; stale/invalid очищает Pi-значения без PC fallback; `refresh_tracking()` пишет `radar_gates` только при `SourceKind::Local`; PC-local field ROI label всегда с префиксом `PC LOCAL`; `fps_ui` больше не перезаписывается Pi status.
- Tests: `tests/laptop/status_panel_client_test.cpp`, `tests/laptop/opencv_app_test.cpp` (включая исправление pre-existing missing-initializer warning в `opencv_app_test.cpp`). Pi producer, wire keys, порты, G3, CMake, `saved_gates.json`, `imgui.ini`, `FIX_LOG.md` не менялись.

**TDD RED/GREEN (host, targeted)**

- Task 1 — RED: build `kCameraCppStatusPanelClientTest` exit 2, compile error `'ParsedStatus' has no member named 'field_region'/'vision_timing'/'performance'`. GREEN: build exit 0; `status_panel_client` Passed.
- Task 1 numeric fix — RED: unsigned `lab_a_mode = 18446744073709551615` читался как signed `-1` и оставался engaged; `check failed: !huge_unsigned.field_region.lab_a_mode.has_value() at line 141`, exit `0xc0000409`. Huge-double `1e100` RED не наблюдался (GCC давал `+inf`, который отвергался и до фикса) — этот кейс добавлен как regression guard, а не как доказательство падения. GREEN: `status_panel_client` Passed.
- Task 1b — RED: gate id `1e30` доходил до out-of-range `static_cast<int>` (UB); `check failed: huge_gate_id.gates[0].id == 1 at line 233`, exit `0xc0000409`. GREEN: `status_panel_client` Passed.
- Task 2 — RED: build exit 2, `'ParsedStatus' has no member named 'fragments_present'/'fragment_count'/'gate_fragments'` (28 errors). GREEN: `status_panel_client` Passed, предупреждений нет.
- Task 3 — RED: build `kCameraCppOpenCVAppTest` exit 2, `'clear_operational_gates'/'apply_pi_status'/'pc_local_field_label' is not a member of 'camera_cpp::laptop'`. GREEN: `opencv_app` Passed.
- Task 3 fix round 1 — mutation RED (временно переставлен порядок `clear_operational_gates`/`!valid`, затем файл восстановлен побайтово по SHA-256 `EC3F9B0C…`): `check failed: !invalid_state.radar_gates[0].found at line 110`, exit `0xc0000409`; GREEN `opencv_app` и `status_panel_client` Passed.
- Task 5 I-1 fix — test-only Local positive case (`opencv_app_test.cpp:134-143`); mutation `Local→None` дал RED `check failed: app.state().radar_gates[0].enabled at line 141`, exit `0xc0000409`; `opencv_app.cpp` восстановлен побайтово (SHA-256 `EC3F9B0C…E1819`), GREEN targeted 2/2 и full 35/34/1 (только pre-existing `tracking`); scoped re-review — ADDRESSED.

**Проверка этого прогона — 2026-11-24**

Окружение: Windows 10 19045, MSYS2 UCRT64, GCC 16.2.0, CMake/CTest 4.5.1, MinGW Makefiles, `Release`, OpenCV 5.0.0. Build dir: `C:\path\to\AppData\Local\Temp\opencode\robofootball-host-build-ucrt-m1` (инкрементальная сборка после Tasks 1–3).

```powershell
$env:PATH = 'C:\msys64\ucrt64\bin;C:\msys64\usr\bin;' + $env:PATH
$build = 'C:\path\to\AppData\Local\Temp\opencode\robofootball-host-build-ucrt-m1'
cmake --build $build --parallel 8
ctest --test-dir $build -R '^(status_panel_client|opencv_app)$' --output-on-failure
ctest --test-dir $build --output-on-failure
```

- Build: exit 0, 138.5 s, `[100%] Built target camera_service`. Единственное предупреждение — pre-existing `tests/laptop/gate_publisher_test.cpp:48:74: warning: missing initializer for member 'camera_cpp::laptop::GateColorOut::lab' [-Wmissing-field-initializers]`; этот файл M1 не менялся.
- Targeted: `100% tests passed out of 2` — `#26 status_panel_client` 0.02 s, `#31 opencv_app` 0.74 s; total 0.77 s; ctest exit 0.
- Full: 35 tests, 34 passed, 1 failed (`97% tests passed, 1 tests failed out of 35`); total 19.29 s; ctest exit 8.

**Pre-existing failure (не M1)**

`#19 tracking` — `Exit code 0xc0000409`, `check failed: field_diag.valid at line 177` в `tests/vision/tracking_test.cpp:177` на OpenCV 5.0.0. Baseline 35/34/1 совпадает с этим прогоном 35/34/1; новых падений нет, дефект не исправлялся и не маскировался, к M1 не относится.

**Гейты**

- [x] Targeted `status_panel_client` + `opencv_app` passed.
- [x] Full applicable CTest совпадает с baseline 35/34/1, единственное падение — pre-existing `tracking`.
- [x] Independent whole-branch review — APPROVED после I-1 fix и scoped re-review; 7 Minors отложены.
- [x] `No Pi/SSH/network/camera/robot actions`; этот прогон Task 4 не использовал git/коммиты и не запускал субагентов.
- [ ] `Pi/WINDOWS RUNTIME: UNVERIFIED` — Windows UI runtime (`camera_ui.exe`) не запускался; Pi build/runtime не выполнялись.
- [ ] `clang-tidy/ASan/UBSan: NOT RUN`.
- [ ] 24+ FPS не измерялся и не доказан.

Verification details: `docs/VERIFICATION.md` (секция M1 `vision-source-contract` — 2026-11-24).
