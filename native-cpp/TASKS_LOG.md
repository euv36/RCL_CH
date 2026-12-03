# TASKS_LOG вЂ” native camera project

This is the forward-looking task ledger. Historical fixes remain in `FIX_LOG.md`; do not rewrite that history into this file.

## Bundle restructuring baseline вЂ” 2026-11-20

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

### M7 `field-radar-view` вЂ” С‚РѕРї-РґР°СѓРЅ РєР°СЂС‚Р° РїРѕР»СЏ РІ UI (Р·Р°РІРµРґРµРЅРѕ 2026-11-26, РЅРµ РЅР°С‡Р°С‚Рѕ)

РРґРµСЏ РїРѕР»СЊР·РѕРІР°С‚РµР»СЏ 2026-11-26: РІ `camera_ui` РїРѕРєР°Р·С‹РІР°С‚СЊ РІРёРґ РїРѕР»СЏ СЃРІРµСЂС…Сѓ СЃ РїРѕР»РѕР¶РµРЅРёРµРј СЂРѕР±РѕС‚Р°, СЃС‚СЂРµР»РєРѕР№ РєСѓСЂСЃР° Рё СЂР°СЃСЃС‚РѕСЏРЅРёСЏРјРё РѕС‚ СЂРѕР±РѕС‚Р° РґРѕ РІРѕСЂРѕС‚ G1/G2 Рё РґРѕ РјСЏС‡Р° G3. РќРµ РїСѓС‚Р°С‚СЊ СЃ СЃСѓС‰РµСЃС‚РІСѓСЋС‰РёРј СЂРµР¶РёРјРѕРј `RADAR` (РґСѓРіРё РІРѕСЂРѕС‚: СѓРіРѕР»/СЂРѕР»СЊ/`dist_cm`).

- [ ] РџРѕСЂСЏРґРѕРє: РїРѕСЃР»Рµ M6, РѕС‚РґРµР»СЊРЅС‹Р№ РјРѕРґСѓР»СЊ; spec РЅРµ СЃРѕР·РґР°РЅР°, implementation Р·Р°РїСЂРµС‰РµРЅР°. Р’ СѓС‚РІРµСЂР¶РґС‘РЅРЅС‹Р№ M1вЂ“M6 roadmap РЅРµ РІС…РѕРґРёС‚.
- [ ] Р РµС€РµРЅРёРµ 2026-11-26: РїРѕР·Р° СЃС‡РёС‚Р°РµС‚СЃСЏ **РЅР° Pi**; СЌРЅРєРѕРґРµСЂС‹ РєРѕР»С‘СЃ Рё MPU6050 РїРѕРґРєР»СЋС‡Р°СЋС‚СЃСЏ РЅР°РїСЂСЏРјСѓСЋ Рє Pi (С‚РёРєРё вЂ” GPIO, РіРёСЂРѕСЃРєРѕРї вЂ” I2C), РЅРµ С‡РµСЂРµР· Mega. UI РїРѕР»СѓС‡Р°РµС‚ РіРѕС‚РѕРІСѓСЋ РїРѕР·Сѓ С‡РµСЂРµР· СЃС‚Р°С‚СѓСЃ-РєРѕРЅС‚СЂР°РєС‚. РљРѕРјРїРѕРЅРµРЅС‚ Pi (camera_service РёР»Рё robot_core) вЂ” СЂРµС€РёС‚СЊ РІ spec 7A; РїСЂРё РїРµСЂРµРµР·РґРµ IMU РЅР° Pi `T_HDG` РґР»СЏ РїРѕР·С‹ РЅРµ РЅСѓР¶РµРЅ, СЃСѓРґСЊР±Сѓ UART-СЃРѕРѕР±С‰РµРЅРёСЏ СЂРµС€РёС‚СЊ С‚Р°Рј Р¶Рµ.
- [ ] РњРѕРґРµР»СЊ РїРѕР·С‹ вЂ” СЂРµС€РµРЅРёРµ РїРѕР»СЊР·РѕРІР°С‚РµР»СЏ 2026-11-26: С„СЊСЋР¶РЅ С‚СЂС‘С… РёСЃС‚РѕС‡РЅРёРєРѕРІ:
  1. СЌРЅРєРѕРґРµСЂС‹ РІ РєРѕР»С‘СЃР°С… вЂ” dead reckoning; С‚РёРєРё С‡РёС‚Р°РµС‚ Pi РЅР°РїСЂСЏРјСѓСЋ (GPIO), РєРѕСЂРѕС‚РєР°СЏ РґРёСЃС‚Р°РЅС†РёСЏ С‚РѕС‡РЅР°СЏ, РЅРѕ omni-РєРѕР»С‘СЃР° РЅР° РєРѕРІСЂРµ РїСЂРѕСЃРєР°Р»СЊР·С‹РІР°СЋС‚, РѕС€РёР±РєР° РЅР°РєР°РїР»РёРІР°РµС‚СЃСЏ;
  2. РєР°РјРµСЂР° вЂ” СЂР°СЃСЃС‚РѕСЏРЅРёРµ РґРѕ РІРѕСЂРѕС‚ Рё РїРѕР»РѕР¶РµРЅРёРµ РѕС‚РЅРѕСЃРёС‚РµР»СЊРЅРѕ РєСЂР°С‘РІ РїРѕР»СЏ; Р°Р±СЃРѕР»СЋС‚РЅР°СЏ РїСЂРёРІСЏР·РєР° Р±РµР· РґСЂРµР№С„Р°, РЅРѕ СЂРµРґРєР°СЏ Рё С‚СЂРµР±СѓРµС‚ ray-LUT, РїСЂРѕС„РёР»СЏ С€РёСЂРёРЅС‹ РІРѕСЂРѕС‚ (СЃ 2026-11-26 РІ РєРѕРґРµ 60 СЃРј, `kOfficialGateWidthCm`) Рё РґРµС‚РµРєС†РёРё Р±РµР»С‹С… Р»РёРЅРёР№ (СЃРµР№С‡Р°СЃ РµС‘ РЅРµС‚: Field ROI вЂ” РјР°СЃРєР° РєРѕРІСЂР°, РєСЂР°Р№/СЃС‚РµРЅС‹ С‚РѕР»СЊРєРѕ РёСЃРєР»СЋС‡Р°СЋС‚СЃСЏ);
  3. РіРёСЂРѕСЃРєРѕРї MPU6050 РЅР° I2C Pi (DMP heading) вЂ” РєСѓСЂСЃ; yaw РґСЂРµР№С„СѓРµС‚, РјР°РіРЅРёС‚РѕРјРµС‚СЂР° РЅРµС‚.
- [ ] Р§РµРіРѕ РЅРµС‚ РІ РєРѕРґРµ: С‡С‚РµРЅРёСЏ СЌРЅРєРѕРґРµСЂРѕРІ Рё IMU РЅР° Pi, РѕС†РµРЅРєРё РїРѕР·С‹, РґРµС‚РµРєС†РёРё Р»РёРЅРёР№ РїРѕР»СЏ, ray-LUT. РќРѕРІРѕРµ UART-СЃРѕРѕР±С‰РµРЅРёРµ СЃ С‚РёРєР°РјРё РЅРµ РЅСѓР¶РЅРѕ вЂ” РґР°РЅРЅС‹Рµ СЌРЅРєРѕРґРµСЂРѕРІ РїСЂРёС…РѕРґСЏС‚ РЅР° Pi СЃ РїР»Р°С‚С‹-Р°РіСЂРµРіР°С‚РѕСЂР°. РќСѓР¶РЅС‹ РєРѕРЅС‚СЂР°РєС‚С‹: РїСЂРёС‘Рј РєР°РґСЂРѕРІ СЌРЅРєРѕРґРµСЂРѕРІ, РїРѕР·Р° РІ СЃС‚Р°С‚СѓСЃРµ, EKF/РєРѕРјРїР»РµРјРµРЅС‚Р°СЂРЅС‹Р№ С„РёР»СЊС‚СЂ.
- [ ] Р–РµР»РµР·Рѕ СЌРЅРєРѕРґРµСЂРѕРІ (СЂРµС€РµРЅРёРµ 2026-11-27): 4 РјР°РіРЅРёС‚РЅС‹Рµ РіРѕР»РѕРІРєРё W0..W3 СЃ Р°РЅР°Р»РѕРіРѕРІС‹РјРё SIN/COS + INDEX; РїР»Р°С‚Р°-Р°РіСЂРµРіР°С‚РѕСЂ вЂ” ADS7828 (I2C 0x48, 8 РєР°РЅР°Р»РѕРІ, VREF +5 Р’) Рё PCF8574 (0x20, 4 INDEX), РѕРґРЅР° С€РёРЅР° I2C, РїРѕРґС‚СЏР¶РєРё 4,7 РєРћРј Рє +5 Р’. РќР° РїСѓС‚Рё Рє Pi 4B СЃС‚РѕРёС‚ Р»РѕРіРёС‡РµСЃРєРёР№ РєРѕРЅРІРµСЂС‚РµСЂ СѓСЂРѕРІРЅРµР№ (РЅРµ СЂРµР·РёСЃС‚РёРІРЅС‹Р№ РґРµР»РёС‚РµР»СЊ) вЂ” СЌР»РµРєС‚СЂРёС‡РµСЃРєРё РєРѕСЂСЂРµРєС‚РЅРѕ; Р»РёРЅРє Arduino в†” Pi вЂ” USB. РћС‚РєСЂС‹С‚Рѕ: С‡РёС‚Р°РµС‚ Р»Рё Pi ADS7828/PCF8574 РЅР°РїСЂСЏРјСѓСЋ РєР°Рє РјР°СЃС‚РµСЂ (С‚РѕРіРґР° Nano РІ СЂР°Р±РѕС‡РµРј РєРѕРЅС‚СѓСЂРµ РЅРµ РЅСѓР¶РµРЅ), РёР»Рё Nano РѕСЃС‚Р°С‘С‚СЃСЏ РјР°СЃС‚РµСЂРѕРј Рё РїРµСЂРµРґР°С‘С‚ СЃСЌРјРїР»С‹ РїРѕ USB РєР°РґСЂРѕРј `T_ENC`. РЈРіРѕР» (atan2) Рё РєР°Р»РёР±СЂРѕРІРєСѓ offset/gain РїРѕ SIN/COS СЃС‡РёС‚Р°С‚СЊ РЅР° Pi; `pigpio` РґР»СЏ РєРІР°РґСЂР°С‚СѓСЂС‹ Р±РѕР»СЊС€Рµ РЅРµ РЅСѓР¶РµРЅ.
- [ ] Р Р°Р·Р±РёС‚СЊ РЅР° РґРІР° slice: **7A `robot-pose`** (headless: С‚РёРєРё + РіРёСЂРѕСЃРєРѕРї + РєР°РјРµСЂРЅС‹Рµ РїРѕРїСЂР°РІРєРё, unit-С‚РµСЃС‚С‹ РЅР° СЃРёРЅС‚РµС‚РёРєРµ Рё Р·Р°РїРёСЃСЏС…) Рё **7B `field-radar-view`** (UI). 7B Р±РµР· РІР°Р»РёРґРЅРѕР№, РЅРµРјР°СЂРєРёСЂРѕРІР°РЅРЅРѕР№ РїРѕР·С‹ РЅРµ СЂРёСЃСѓРµС‚ В«РїСЂРёРјРµСЂРЅРѕВ»: РїСЂРё РїСЂРѕРїР°РґР°РЅРёРё РїРѕРїСЂР°РІРѕРє вЂ” `est`/`DR` СЃ СЏРІРЅРѕР№ РґРµРіСЂР°РґР°С†РёРµР№.
- [ ] РџСЂР°РІРёР»Р° РѕС‚СЂРёСЃРѕРІРєРё: `est` Рё `measured` СЂР°Р·Р»РёС‡Р°С‚СЊ СЏРІРЅРѕ; `field_map.json` РЅРµ РїРµСЂРµР·Р°РїРёСЃС‹РІР°С‚СЊ; stale/missing РёСЃС‚РѕС‡РЅРёРє в†’ `N/A`, РЅРµ `0`.
- РџСЂРѕРІРµСЂРєР°: `WINDOWS UI RUNTIME` РѕР±СЏР·Р°С‚РµР»РµРЅ (СЂРµР°Р»СЊРЅС‹Р№ `camera_ui.exe`, СЃРєСЂРёРЅС€РѕС‚С‹); synthetic layout test РµРіРѕ РЅРµ Р·Р°РјРµРЅСЏРµС‚. РџРѕР·Р° СЂРѕР±РѕС‚Р° РґРѕРїРѕР»РЅРёС‚РµР»СЊРЅРѕ С‚СЂРµР±СѓРµС‚ `ROBOT LOAD VERIFIED` вЂ” РЅРµ РїРѕРґРјРµРЅСЏС‚СЊ PC-РїСЂРѕРІРµСЂРєРѕР№.

## Verification notes

- Local Linux C++20 and C++23 builds: PASS for dependency-available targets. OpenCV and libzmq were not found, so `camera_service`/V4L2/ZMQ targets were not built or linked. `color_listener.cpp` and `gate_publisher.cpp` passed syntax-only compilation against a temporary ZeroMQ declaration stub in both standard modes. SDL2/OpenGL/ImGui were not available, so the full desktop UI target was not built.
- CTest in both language modes: 23 passed / 1 skipped / 0 failed. The skip is the desktop dependency-gate test.
- Four `-Wconversion` warnings in the gate-cluster test helper were resolved with explicit conversions.
- No Raspberry Pi or physical camera test was run as part of bundle restructuring or this language-standard migration.

## C++20 / Raspberry Pi 4 migration вЂ” 2026-11-20

- Production standard: C++20, required, no compiler extensions.
- Optional mode: C++23, with an `if consteval` configure probe; no C++23-only library API is required by production code.
- Source migration: `std::span` APIs in gate clustering/publishing; `std::jthread` + `std::stop_token` for both ZMQ listeners; `std::numbers::pi_v` and `std::ranges::sort`.
- Pi preset: Release + `-mcpu=cortex-a72` when the configured target is ARM. No `-march=native`.
- Deploy preparation now uses `pi-release`, builds only `camera_service`, and defaults to two compile jobs.
- Hardware state: not re-tested during this configuration migration; FPS/CAM SET claims remain subject to real Pi/camera verification.

## Unified handoff package вЂ” 2026-11-21

- [x] Active `native-cpp` source overlaid from `camera_cpp_pc_split_update.zip` (Windows UI / Raspberry Pi service split).
- [x] Preserved the full legacy reference, agent prompts, and all bundled skills from `camera_bundle_reorganized.zip`.
- [x] Preserved existing local calibration/configuration files from the full bundle; the split update itself intentionally omits user config files.
- [x] Updated live PC-address examples to the user's corrected Windows PC address `10.90.163.120`; historical verification logs remain historical records.
- [ ] Rebuild and run the merged package; no new build, test, or hardware run is claimed by this packaging step.


## Context archive refresh вЂ” 2026-11-22

- [x] Added the localization design dossier, master prompt, wheel STEP model and previews under `resources/project-context/localization/`.
- [x] Added the assistant working rules in Markdown and DOCX under `resources/agent/`.
- [x] Refreshed bundle navigation, manifest and SHA-256 inventory.
- [x] No localization/odometry production subsystem was implemented; this was a context and archive refresh.
- [ ] No new build/test/hardware verification is claimed by this packaging entry.

- [x] Integrated the supplied one-file Windows HighGUI startup/visibility patch into `src/laptop/opencv_app.cpp`; preserved its patch note under `docs/reports/`.
- [ ] Patch integration was not followed by a Windows build or runtime test in this packaging environment.

## Gate implementation + per-feature camera optimization workflow вЂ” 2026-11-23

- [x] Located the active gate design proposal: `docs/superpowers/specs/2026-11-21-fisheye-gate-detection-design.md`; the user explicitly approved its calibrated ray-LUT + fragment-preserving multi-hypothesis architecture and separately authorised implementation on 2026-11-23.
- [x] Located the camera optimization plan: `docs/superpowers/plans/2026-11-20-camera-audit-refactor.md` and Raspberry Pi camera performance Skill.
- [x] Located legacy gate instructions in `../legacy-reference/PROMPT.md` / `PLAN.md`; marked as historical because pixel-gap merge / one-candidate-per-colour conflicts with the newer multi-hypothesis design.
- [x] Added `docs/GATE_AND_CAMERA_OPTIMIZATION_WORKFLOW_RU.md` linking the gate capability sequence to a mandatory camera optimization pass after each function.
- [x] Added per-function independent code review, build/test verification and complete ZIP checkpoint requirements to agent instructions and bootstrap prompts.
- [ ] No gate feature or production source code was implemented by this documentation update.
- [ ] Gate architecture approval and separate implementation authorization remain pending.
- [ ] Pi camera performance remains unverified; no live device access or performance claim is made by this documentation update.


## Approved gate detection вЂ” field ROI and fragment evidence вЂ” 2026-11-23

**User approval:** user confirmed the `calibrated ray-LUT + fragment-preserving multi-hypothesis gate detection` architecture and explicitly commanded development. Scope: active `projects/native-cpp/` gate/camera code, tests, docs and checkpoint packaging. No remote Pi deployment or runtime config/camera setting changes were performed.

- [x] Reinterpreted the three last user frames using their explicit annotations: frame 1 blue gate upper-left; frame 2 blue gate upper-right; frame 3 yellow gate left and blue gate right. Camera also sees walls/space outside field boards. G1/G2 must not be tied to colour or image side.
- [x] Added adaptive Lab carpet/field mask with 24 px search margin at 640Г—360 to suppress outside-wall/background while retaining goal pixels at the perimeter. It fails closed when field surface/coverage is invalid.
- [x] Added explicit RGB/BGR input byte-order selection; Pi source sets BGR and PC UI source sets RGB.
- [x] Preserve every field-filtered connected colour component in `GateTrackResult.fragments` before legacy clustering; additive `fragments`/`fragment_count` JSON fields keep existing status fields compatible.
- [x] Add field-region diagnostics and per-stage vision timing to Pi JSON; add process FPS/min interframe, interframe timing, estimated missed periods, RSS and CPU percentage.
- [x] Add field ROI boundary and per-component boxes in PC UI; diagnostics Canny runs at half resolution and reuses output buffers.
- [x] Optimization pass: cache field morphology kernels; reuse connected-components labels/stats/centroids matrices and component vectors; add a 100-frame cache-footprint stability regression in C++ OpenCV test source.
- [x] Add 3 user-provided 1920Г—1080 field samples, manifest and `tools/evaluate_field_region_samples.py`.
- [x] Python field sample evaluator PASS: blue ROI retention 100% on all 3 samples; yellow ROI retention 97.225% on sample 3; four outer-corner acceptance 0%; field coverages 48.289%, 52.393%, 50.344%. Approximate annotation-only diagnostic, not full detection accuracy or calibration.
- [x] Host C++20 build on GCC 14.2/CMake 3.31.6 with `-Wall -Wextra -Wpedantic`: 75/75 build steps; CTest 23 pass, 1 expected skip, 0 fail.
- [x] `python -m py_compile tools/evaluate_field_region_samples.py` passed.
- [ ] OpenCV tracking C++ test, Pi service build and full OpenCV/libzmq compile remain BLOCKED in this container because OpenCV/libzmq development packages are unavailable; `clang-tidy` is not installed.
- [ ] Live Raspberry Pi run/FPS/latency/RAM/CPU/thermal test and Windows UI runtime test are still required. No remote hardware action was performed.
- [ ] Full fisheye camera calibration/Ray-LUT, physical gate model fitting, multi-hypothesis tracking/occlusion reconstruction and confidence output are NOT part of this completed increment.

Plan: `docs/superpowers/plans/2026-11-23-field-region-and-fragment-preservation.md`; design evidence: `docs/superpowers/specs/2026-11-21-fisheye-gate-detection-design.md` В§17; independent review limitations: `docs/reports/code-reviews/2026-11-23-field-region-fragment-evidence-review.md`.


### 2026-11-23 вЂ” field-aware goal search: carpet boundary + fragment preservation

- [x] User explicitly approved calibrated fisheye ray-LUT + fragment-preserving multi-hypothesis architecture and explicitly authorized implementation.
- [x] Incorporate user corrections for three sample frames: blue goal upper-left; blue goal upper-right; two goals yellow-left/blue-right. Camera sees walls/outside space beyond boards; G1/G2 remain independent of colour/side.
- [x] Implement adaptive Lab field-surface region with coverage validation/fail-closed and a 24 px boundary margin at 640Г—360.
- [x] Preserve all field-filtered gate-color connected components before legacy clusterer; keep old output contract and add status diagnostics.
- [x] Add PC UI visual diagnostics; cache morphology/connected-components buffers and downsample/reuse overlay edge buffers.
- [x] Add three sample frames, manifest and reproducible python evaluator; evaluator PASS: blue 100% retention, yellow 97.225%, four outer corners 0%.
- [x] Add field-test runbook for transfer/build/start on Pi, with mandatory `--no-serial` and live G1/G2 calibration.
- [x] Host subset build `-Wall -Wextra -Wpedantic`: 75/75; CTest 23 pass, 1 expected skip, 0 fail; Python syntax + evaluator PASS.
- [ ] OpenCV-dependent C++ tracking test, updated PC UI, Pi camera_service compile/link and live camera test: not run because this host lacks OpenCV/libzmq dev packages; user-side Pi build required.
- [ ] Performance/24+ FPS on Pi not measured; ASan/UBSan and clang-tidy not run for OpenCV slice; independent review unavailable.
- [ ] Ray-LUT/calibration loader, geometric gate fit/left-right/centre, multi-hypothesis association/tracking, occlusion and confidence still not implemented.

Evidence: `docs/superpowers/specs/2026-11-21-fisheye-gate-detection-design.md` В§17; plan `docs/superpowers/plans/2026-11-23-field-region-and-fragment-preservation.md`; review `docs/reports/code-reviews/2026-11-23-field-region-fragment-evidence-review.md`; runbook `docs/GATE_FIELD_TEST_RUNBOOK_RU.md`; verification `docs/VERIFICATION.md`.

## M1 `vision-source-contract` вЂ” С‚РёРїРёР·РёСЂРѕРІР°РЅРЅР°СЏ Pi-РґРёР°РіРЅРѕСЃС‚РёРєР° Рё РёСЃС‚РѕС‡РЅРёРє РІРѕСЂРѕС‚ вЂ” 2026-11-24

**Spec:** `RoboFootball_Conversation_Package_2026-11-24/06_M1_SPECIFICATION_PACKAGE/RoboFootball_SPEC_M1_SOURCE_DIAGNOSTICS_2026-11-24.md` (v1.0, status DRAFT; read-only, РЅРµ СЂРµРґР°РєС‚РёСЂРѕРІР°Р»СЃСЏ).
**Plan:** `docs/superpowers/plans/2026-11-24-m1-vision-source-contract.md` (Tasks 1вЂ“4).
**Review:** [APPROVED](docs/reports/code-reviews/2026-11-24-m1-vision-source-contract-review.md) вЂ” РЅРµР·Р°РІРёСЃРёРјРѕРµ whole-branch review; I-1 (Local positive test) РёСЃРїСЂР°РІР»РµРЅ Рё РїСЂРѕС€С‘Р» scoped re-review; 7 Minors РѕС‚Р»РѕР¶РµРЅС‹.

**Р§С‚Рѕ РёР·РјРµРЅРµРЅРѕ (С‚РѕР»СЊРєРѕ host: РїР°СЂСЃРµСЂ Рё source selection)**

- `src/laptop/status_panel_client.hpp/.cpp`: РґРѕР±Р°РІР»РµРЅС‹ С‚РёРїРёР·РёСЂРѕРІР°РЅРЅС‹Рµ `PiFieldRegionStatus`, `PiVisionTimingStatus`, `PiPerformanceStatus` Рё РїРѕР»СЏ `field_region`/`vision_timing`/`performance` РІ `ParsedStatus`. РћС‚СЃСѓС‚СЃС‚РІСѓСЋС‰Р°СЏ СЃРµРєС†РёСЏ в†’ `present=false`; malformed/out-of-range Р·РЅР°С‡РµРЅРёСЏ в†’ `nullopt` Рё РЅРµ РёРЅРІР°Р»РёРґРёСЂСѓСЋС‚ legacy gates. `frame_wh` РІРЅРµ `[0, INT_MAX]` в†’ `0` РІРјРµСЃС‚Рѕ UB.
- `src/laptop/status_panel_client.hpp/.cpp`: `GateFragmentStatus`, `fragments_present`, `fragment_count`, `gate_fragments`. РњР°СЃСЃРёРІ `fragments` РѕС‚СЃСѓС‚СЃС‚РІСѓРµС‚ vs РїСѓСЃС‚РѕР№ СЂР°Р·Р»РёС‡Р°СЋС‚СЃСЏ; СЌР»РµРјРµРЅС‚ РІР°Р»РёРґРµРЅ РїСЂРё `x,y>=0`, `w,h>0`, `x+w<=frame_w`, `y+h<=frame_h` (РїСЂРё РІР°Р»РёРґРЅРѕРј `frame_wh`); РЅРµРІР°Р»РёРґРЅС‹Р№ СЌР»РµРјРµРЅС‚ РѕС‚Р±СЂР°СЃС‹РІР°РµС‚СЃСЏ РїРѕ РѕРґРЅРѕРјСѓ.
- Numeric hardening: `read_float` РѕС‚РІРµСЂРіР°РµС‚ non-finite/out-of-float-range РґРѕ `static_cast`; gate `id` С‡РёС‚Р°РµС‚СЃСЏ С†РµР»С‹Рј `[0, INT_MAX]` Р±РµР· float round-trip; unsigned id > `INT_MAX` РЅРµ РѕР±РѕСЂР°С‡РёРІР°РµС‚СЃСЏ РІ РѕС‚СЂРёС†Р°С‚РµР»СЊРЅРѕРµ.
- `src/laptop/opencv_app.hpp/.cpp`: `clear_operational_gates`, `apply_pi_status`, `pc_local_field_label`. Р’ Pi-СЂРµР¶РёРјРµ РѕРїРµСЂР°С†РёРѕРЅРЅС‹Р№ СЂР°РґР°СЂ Р·Р°РїРѕР»РЅСЏРµС‚СЃСЏ С‚РѕР»СЊРєРѕ fresh+valid Pi status; stale/invalid РѕС‡РёС‰Р°РµС‚ Pi-Р·РЅР°С‡РµРЅРёСЏ Р±РµР· PC fallback; `refresh_tracking()` РїРёС€РµС‚ `radar_gates` С‚РѕР»СЊРєРѕ РїСЂРё `SourceKind::Local`; PC-local field ROI label РІСЃРµРіРґР° СЃ РїСЂРµС„РёРєСЃРѕРј `PC LOCAL`; `fps_ui` Р±РѕР»СЊС€Рµ РЅРµ РїРµСЂРµР·Р°РїРёСЃС‹РІР°РµС‚СЃСЏ Pi status.
- Tests: `tests/laptop/status_panel_client_test.cpp`, `tests/laptop/opencv_app_test.cpp` (РІРєР»СЋС‡Р°СЏ РёСЃРїСЂР°РІР»РµРЅРёРµ pre-existing missing-initializer warning РІ `opencv_app_test.cpp`). Pi producer, wire keys, РїРѕСЂС‚С‹, G3, CMake, `saved_gates.json`, `imgui.ini`, `FIX_LOG.md` РЅРµ РјРµРЅСЏР»РёСЃСЊ.

**TDD RED/GREEN (host, targeted)**

- Task 1 вЂ” RED: build `kCameraCppStatusPanelClientTest` exit 2, compile error `'ParsedStatus' has no member named 'field_region'/'vision_timing'/'performance'`. GREEN: build exit 0; `status_panel_client` Passed.
- Task 1 numeric fix вЂ” RED: unsigned `lab_a_mode = 18446744073709551615` С‡РёС‚Р°Р»СЃСЏ РєР°Рє signed `-1` Рё РѕСЃС‚Р°РІР°Р»СЃСЏ engaged; `check failed: !huge_unsigned.field_region.lab_a_mode.has_value() at line 141`, exit `0xc0000409`. Huge-double `1e100` RED РЅРµ РЅР°Р±Р»СЋРґР°Р»СЃСЏ (GCC РґР°РІР°Р» `+inf`, РєРѕС‚РѕСЂС‹Р№ РѕС‚РІРµСЂРіР°Р»СЃСЏ Рё РґРѕ С„РёРєСЃР°) вЂ” СЌС‚РѕС‚ РєРµР№СЃ РґРѕР±Р°РІР»РµРЅ РєР°Рє regression guard, Р° РЅРµ РєР°Рє РґРѕРєР°Р·Р°С‚РµР»СЊСЃС‚РІРѕ РїР°РґРµРЅРёСЏ. GREEN: `status_panel_client` Passed.
- Task 1b вЂ” RED: gate id `1e30` РґРѕС…РѕРґРёР» РґРѕ out-of-range `static_cast<int>` (UB); `check failed: huge_gate_id.gates[0].id == 1 at line 233`, exit `0xc0000409`. GREEN: `status_panel_client` Passed.
- Task 2 вЂ” RED: build exit 2, `'ParsedStatus' has no member named 'fragments_present'/'fragment_count'/'gate_fragments'` (28 errors). GREEN: `status_panel_client` Passed, РїСЂРµРґСѓРїСЂРµР¶РґРµРЅРёР№ РЅРµС‚.
- Task 3 вЂ” RED: build `kCameraCppOpenCVAppTest` exit 2, `'clear_operational_gates'/'apply_pi_status'/'pc_local_field_label' is not a member of 'camera_cpp::laptop'`. GREEN: `opencv_app` Passed.
- Task 3 fix round 1 вЂ” mutation RED (РІСЂРµРјРµРЅРЅРѕ РїРµСЂРµСЃС‚Р°РІР»РµРЅ РїРѕСЂСЏРґРѕРє `clear_operational_gates`/`!valid`, Р·Р°С‚РµРј С„Р°Р№Р» РІРѕСЃСЃС‚Р°РЅРѕРІР»РµРЅ РїРѕР±Р°Р№С‚РѕРІРѕ РїРѕ SHA-256 `EC3F9B0CвЂ¦`): `check failed: !invalid_state.radar_gates[0].found at line 110`, exit `0xc0000409`; GREEN `opencv_app` Рё `status_panel_client` Passed.
- Task 5 I-1 fix вЂ” test-only Local positive case (`opencv_app_test.cpp:134-143`); mutation `Localв†’None` РґР°Р» RED `check failed: app.state().radar_gates[0].enabled at line 141`, exit `0xc0000409`; `opencv_app.cpp` РІРѕСЃСЃС‚Р°РЅРѕРІР»РµРЅ РїРѕР±Р°Р№С‚РѕРІРѕ (SHA-256 `EC3F9B0CвЂ¦E1819`), GREEN targeted 2/2 Рё full 35/34/1 (С‚РѕР»СЊРєРѕ pre-existing `tracking`); scoped re-review вЂ” ADDRESSED.

**РџСЂРѕРІРµСЂРєР° СЌС‚РѕРіРѕ РїСЂРѕРіРѕРЅР° вЂ” 2026-11-24**

РћРєСЂСѓР¶РµРЅРёРµ: Windows 10 19045, MSYS2 UCRT64, GCC 16.2.0, CMake/CTest 4.5.1, MinGW Makefiles, `Release`, OpenCV 5.0.0. Build dir: `C:\Users\sweetener\AppData\Local\Temp\opencode\robofootball-host-build-ucrt-m1` (РёРЅРєСЂРµРјРµРЅС‚Р°Р»СЊРЅР°СЏ СЃР±РѕСЂРєР° РїРѕСЃР»Рµ Tasks 1вЂ“3).

```powershell
$env:PATH = 'C:\msys64\ucrt64\bin;C:\msys64\usr\bin;' + $env:PATH
$build = 'C:\Users\sweetener\AppData\Local\Temp\opencode\robofootball-host-build-ucrt-m1'
cmake --build $build --parallel 8
ctest --test-dir $build -R '^(status_panel_client|opencv_app)$' --output-on-failure
ctest --test-dir $build --output-on-failure
```

- Build: exit 0, 138.5 s, `[100%] Built target camera_service`. Р•РґРёРЅСЃС‚РІРµРЅРЅРѕРµ РїСЂРµРґСѓРїСЂРµР¶РґРµРЅРёРµ вЂ” pre-existing `tests/laptop/gate_publisher_test.cpp:48:74: warning: missing initializer for member 'camera_cpp::laptop::GateColorOut::lab' [-Wmissing-field-initializers]`; СЌС‚РѕС‚ С„Р°Р№Р» M1 РЅРµ РјРµРЅСЏР»СЃСЏ.
- Targeted: `100% tests passed out of 2` вЂ” `#26 status_panel_client` 0.02 s, `#31 opencv_app` 0.74 s; total 0.77 s; ctest exit 0.
- Full: 35 tests, 34 passed, 1 failed (`97% tests passed, 1 tests failed out of 35`); total 19.29 s; ctest exit 8.

**Pre-existing failure (РЅРµ M1)**

`#19 tracking` вЂ” `Exit code 0xc0000409`, `check failed: field_diag.valid at line 177` РІ `tests/vision/tracking_test.cpp:177` РЅР° OpenCV 5.0.0. Baseline 35/34/1 СЃРѕРІРїР°РґР°РµС‚ СЃ СЌС‚РёРј РїСЂРѕРіРѕРЅРѕРј 35/34/1; РЅРѕРІС‹С… РїР°РґРµРЅРёР№ РЅРµС‚, РґРµС„РµРєС‚ РЅРµ РёСЃРїСЂР°РІР»СЏР»СЃСЏ Рё РЅРµ РјР°СЃРєРёСЂРѕРІР°Р»СЃСЏ, Рє M1 РЅРµ РѕС‚РЅРѕСЃРёС‚СЃСЏ.

**Р“РµР№С‚С‹**

- [x] Targeted `status_panel_client` + `opencv_app` passed.
- [x] Full applicable CTest СЃРѕРІРїР°РґР°РµС‚ СЃ baseline 35/34/1, РµРґРёРЅСЃС‚РІРµРЅРЅРѕРµ РїР°РґРµРЅРёРµ вЂ” pre-existing `tracking`.
- [x] Independent whole-branch review вЂ” APPROVED РїРѕСЃР»Рµ I-1 fix Рё scoped re-review; 7 Minors РѕС‚Р»РѕР¶РµРЅС‹.
- [x] `No Pi/SSH/network/camera/robot actions`; СЌС‚РѕС‚ РїСЂРѕРіРѕРЅ Task 4 РЅРµ РёСЃРїРѕР»СЊР·РѕРІР°Р» git/РєРѕРјРјРёС‚С‹ Рё РЅРµ Р·Р°РїСѓСЃРєР°Р» СЃСѓР±Р°РіРµРЅС‚РѕРІ.
- [ ] `Pi/WINDOWS RUNTIME: UNVERIFIED` вЂ” Windows UI runtime (`camera_ui.exe`) РЅРµ Р·Р°РїСѓСЃРєР°Р»СЃСЏ; Pi build/runtime РЅРµ РІС‹РїРѕР»РЅСЏР»РёСЃСЊ.
- [ ] `clang-tidy/ASan/UBSan: NOT RUN`.
- [ ] 24+ FPS РЅРµ РёР·РјРµСЂСЏР»СЃСЏ Рё РЅРµ РґРѕРєР°Р·Р°РЅ.

Verification details: `docs/VERIFICATION.md` (СЃРµРєС†РёСЏ M1 `vision-source-contract` вЂ” 2026-11-24).

## M2 `field-roi` вЂ” histogram contract, diagnostics and fail-closed input вЂ” 2026-11-26

**Spec:** `docs/superpowers/specs/2026-11-25-m2-field-roi.md` вЂ” APPROVED 2026-11-26, SHA-256 `A33D1E103D3D3E79B120C0E27871C88903A8CD20F9A1F5846ED5C6B4B135D58E` (РїСЂРѕРІРµСЂРµРЅ РїРµСЂРµРґ СЂРµР°Р»РёР·Р°С†РёРµР№).
**Plan:** `docs/superpowers/plans/2026-11-23-field-region-and-fragment-preservation.md`, M2 addendum; РїРѕР»СЊР·РѕРІР°С‚РµР»СЊ РѕРґРѕР±СЂРёР» РїР»Р°РЅ Рё РІС‹Р±СЂР°Р» native/inline РёСЃРїРѕР»РЅРµРЅРёРµ 2026-11-26.

- [x] `src/vision/lab_histogram.hpp/.cpp`: layout-РЅРµР·Р°РІРёСЃРёРјРѕРµ С‡С‚РµРЅРёРµ РіРёСЃС‚РѕРіСЂР°РјРјС‹ (Р»РёРЅРµР№РЅС‹Р№ РёРЅРґРµРєСЃ), РѕС‚РґРµР»СЊРЅС‹Р№ `contract_valid` РѕС‚ РЅРѕРјРµСЂР° Р±РёРЅР°. OpenCV 5.0.0 РІРѕР·РІСЂР°С‰Р°РµС‚ `dims=1`, `1Г—256`, `CV_32F`; РІР°Р»РёРґРЅС‹ 1D Рё 2D single-row/single-column 256-bin continuous `CV_32F`.
- [x] `src/vision/tracking.cpp`: A/B СЂРµР¶РёРјС‹ РёСЃРїРѕР»СЊР·СѓСЋС‚ seam; `field_surface_histogram_invalid` РѕС‚Р»РёС‡Р°РµС‚СЃСЏ РѕС‚ РІР°Р»РёРґРЅРѕР№ РїСѓСЃС‚РѕР№ РіРёСЃС‚РѕРіСЂР°РјРјС‹ `field_surface_not_found`.
- [x] `FieldRegionDiagnostics`: `candidate_pixels`, `processing_width`, `processing_height`, `color_order`; Р·Р°РїРѕР»РЅСЏСЋС‚СЃСЏ РЅР° processing-СЂР°Р·СЂРµС€РµРЅРёРё.
- [x] Invalid input (`nullptr`/РїСѓСЃС‚РѕР№/РЅРµ 3-РєР°РЅР°Р»СЊРЅС‹Р№) РґР°С‘С‚ `invalid_input`, РѕС‡РёС‰Р°РµС‚ field-РјР°СЃРєРё Рё gate state РґРѕ early return. `enabled=false` РґР°С‘С‚ `valid=true`, `reason="disabled"`, РјР°СЃРєРё РїРѕР»СЏ РѕС‡РёС‰РµРЅС‹.
- [x] `reset_gate_state()` РІС‹РЅРµСЃРµРЅ РёР· РїРѕРІС‚РѕСЂР° РІ С†РёРєР»Рµ: stability/distance/last position/bbox/dist СЃР±СЂР°СЃС‹РІР°СЋС‚СЃСЏ, raw/filtered/component masks РѕСЃРІРѕР±РѕР¶РґР°СЋС‚СЃСЏ, component buffers РѕС‡РёС‰Р°СЋС‚СЃСЏ.
- [x] Pi JSON: РѕРїС†РёРѕРЅР°Р»СЊРЅС‹Рµ `candidate_pixels`, `processing_width`, `processing_height`, `color_order`; M1-РїР°СЂСЃРµСЂ С‡РёС‚Р°РµС‚ РёС… РєР°Рє `nullopt` РїСЂРё РѕС‚СЃСѓС‚СЃС‚РІРёРё/РЅРµРІРµСЂРЅРѕРј С‚РёРїРµ/РІС‹С…РѕРґРµ Р·Р° РґРёР°РїР°Р·РѕРЅ, РЅРµ РёРЅРІР°Р»РёРґРёСЂСѓСЏ СЃС‚Р°С‚СѓСЃ.
- [x] Tests: РЅРѕРІС‹Р№ `lab_histogram`; СѓСЃРёР»РµРЅРЅС‹Р№ T1; invalid input, stale-state, coverage bounds, engine-level `field_surface_histogram_invalid`, С‚СЂРё СЂРµР°Р»СЊРЅС‹С… JPEG, BGR/RGB parity, 90В°+720Г—1280, gain/channel envelope, Pi JSON new/old/wrong-type.
- [x] Host build (Windows 10 19045, MSYS2 UCRT64, GCC 16.2.0, CMake/CTest 4.5.1, OpenCV 5.0.0, Release): all targets, РІРєР»СЋС‡Р°СЏ `camera_service` Рё `camera_ui`.
- [x] Targeted `tracking|lab_histogram|status_panel_client`: 3/3 passed. Full CTest: 38/38 passed. `python tools/evaluate_field_region_samples.py --json`: `passed: true`.
- [x] РР·РІРµСЃС‚РЅС‹Р№ RED `tracking` (`field_diag.valid`, line 177) СЃС‚Р°Р» GREEN РЅР° РїСЂРѕРІРµСЂРµРЅРЅРѕР№ host-СЃР±РѕСЂРєРµ.
- [x] Ruling: СѓСЃС‚Р°СЂРµРІС€Р°СЏ РїСЂРѕРІРµСЂРєР° `mask(160,80)!=0` Р·Р°РјРµРЅРµРЅР° РЅР° `mask(160,100)!=0`, РїРѕС‚РѕРјСѓ С‡С‚Рѕ 24 px band РѕСЃС‚Р°РІР»СЏРµС‚ РѕС‚РІРµСЂСЃС‚РёРµ РІ С†РµРЅС‚СЂРµ 58Г—72 РІРѕСЂРѕС‚; СЃРѕС…СЂР°РЅРµРЅРёРµ РєРѕРјРїРѕРЅРµРЅС‚Р° РїСЂРѕРІРµСЂСЏРµС‚СЃСЏ РїРµСЂРµСЃРµС‡РµРЅРёРµРј С„СЂР°РіРјРµРЅС‚Р° СЃ РїРѕР»РЅС‹РјРё РІРѕСЂРѕС‚Р°РјРё Рё РѕС‚СЃСѓС‚СЃС‚РІРёРµРј РїРµСЂРµСЃРµС‡РµРЅРёСЏ СЃ РґРёСЃС‚СЂР°РєС‚РѕСЂРѕРј. Ruling: `read_optional_int` С‚РµРїРµСЂСЊ РѕС‚РІРµСЂРіР°РµС‚ unsigned-Р·РЅР°С‡РµРЅРёСЏ РЅРёР¶Рµ РїРѕР»РѕР¶РёС‚РµР»СЊРЅРѕРіРѕ `min_value` (РЅР°С€С‘Р» С‚РµСЃС‚ `processing_height=0`).
- [ ] Pi build (`pi-release`) Рё Pi runtime РЅРµ РІС‹РїРѕР»РЅСЏР»РёСЃСЊ; OpenCV 4.10 РїРѕРІРµРґРµРЅРёРµ РѕСЃС‚Р°С‘С‚СЃСЏ РіРёРїРѕС‚РµР·РѕР№. `Pi RUNTIME: UNVERIFIED`.
- [ ] Windows UI runtime (`camera_ui.exe`) РЅРµ Р·Р°РїСѓСЃРєР°Р»СЃСЏ. `WINDOWS RUNTIME: UNVERIFIED`.
- [ ] FPS/Р»Р°С‚РµРЅС‚РЅРѕСЃС‚СЊ/thermal, ASan/UBSan/clang-tidy Рё РїСЂРёС‘РјРѕС‡РЅС‹Р№ РґР°С‚Р°СЃРµС‚ В§16 вЂ” РЅРµ РІС‹РїРѕР»РЅСЏР»РёСЃСЊ.
- [x] РќРµР·Р°РІРёСЃРёРјС‹Р№ review РІС‹РїРѕР»РЅРµРЅ (code-reviewer, 2026-11-26): 0 Critical, 1 Important (engine-level T11) вЂ” РёСЃРїСЂР°РІР»РµРЅ С‚РµСЃС‚РѕРј СЃ mutation REDв†’GREEN; 6 Minor: 2 (С„РѕСЂРјСѓР»РёСЂРѕРІРєР° bbox, СЃС‚Р°С‚СѓСЃ РїР»Р°РЅР°) РёСЃРїСЂР°РІР»РµРЅС‹, 4 РѕС‚Р»РѕР¶РµРЅС‹ РІ ledger.
- [x] Pi/SSH/network/camera/V4L2/service/serial/robot/firmware РґРµР№СЃС‚РІРёР№ РЅРµ Р±С‹Р»Рѕ; git РЅРµ РёРЅРёС†РёР°Р»РёР·РёСЂРѕРІР°Р»СЃСЏ, РєРѕРјРјРёС‚РѕРІ РЅРµС‚.

Verification details: `docs/VERIFICATION.md` (СЃРµРєС†РёСЏ M2 `field-roi` вЂ” 2026-11-26).

## РЁРёСЂРёРЅР° РІРѕСЂРѕС‚ 60 СЃРј Рё СЂРµС€РµРЅРёРµ РїРѕ РїРѕР·Рµ РґР»СЏ M7 вЂ” 2026-11-26

**РџСЂСЏРјРѕРµ СѓРєР°Р·Р°РЅРёРµ РїРѕР»СЊР·РѕРІР°С‚РµР»СЏ 2026-11-26:** РїРѕР·Р° СЂРѕР±РѕС‚Р° РґР»СЏ M7 СЃС‡РёС‚Р°РµС‚СЃСЏ РЅР° Pi (РЅРµ РІ Windows UI); С€РёСЂРёРЅР° РІРѕСЂРѕС‚ вЂ” 60 СЃРј РІРµР·РґРµ. РЈС‚РѕС‡РЅРµРЅРёРµ 2026-11-26: СЌРЅРєРѕРґРµСЂС‹ РєРѕР»С‘СЃ Рё РіРёСЂРѕСЃРєРѕРї РїРѕРґРєР»СЋС‡Р°СЋС‚СЃСЏ Рє Pi, РїРѕСЌС‚РѕРјСѓ С‚РёРєРё Рё IMU С‡РёС‚Р°СЋС‚СЃСЏ Р»РѕРєР°Р»СЊРЅРѕ; РЅРѕРІРѕРµ UART-СЃРѕРѕР±С‰РµРЅРёРµ СЃ С‚РёРєР°РјРё РЅРµ С‚СЂРµР±СѓРµС‚СЃСЏ.

- [x] `src/vision/distance.hpp`: `kOfficialGateWidthCm = 60.0F` вЂ” РµРґРёРЅСЃС‚РІРµРЅРЅС‹Р№ РёСЃС‚РѕС‡РЅРёРє Р·РЅР°С‡РµРЅРёСЏ; default-РїР°СЂР°РјРµС‚СЂ `DistanceEstimator` С‚РµРїРµСЂСЊ 60 СЃРј РІРјРµСЃС‚Рѕ 45. РўРµРј Р¶Рµ С…РµР»РїРµСЂРѕРј РґРѕР±Р°РІР»РµРЅР° С€РёСЂРёРЅР° РїРѕ СЃР»РѕС‚Сѓ: `object_width_cm(slot)` вЂ” G1/G2 60 СЃРј, G3 (`kBallDiameterCm = 4.2F`) 42 РјРј.
- [x] `src/vision/tracking.cpp:326`: Р»РѕРєР°Р»СЊРЅР°СЏ `gate_width_cm = 45.0F` Р·Р°РјРµРЅРµРЅР° РЅР° `object_width_cm(slot)`; РґР»СЏ G1/G2 С„Р°РєС‚РёС‡РµСЃРєРё 60 СЃРј, РґР»СЏ G3 вЂ” 4.2 СЃРј.
- [x] `src/common/field_map.hpp`: РґРµС„РѕР»С‚ `FieldMap(..., gate_width_cm)` 450 в†’ 600 (РјРј). РџР°СЂР°РјРµС‚СЂС‹ РєРѕРЅСЃС‚СЂСѓРєС‚РѕСЂР° РЅРµ РёСЃРїРѕР»СЊР·СѓСЋС‚СЃСЏ (`FieldMap::FieldMap(float, float, float)` РёС… РёРіРЅРѕСЂРёСЂСѓРµС‚), РїСЂР°РІРєР° С‚РѕР»СЊРєРѕ РґР»СЏ СЃРѕРіР»Р°СЃРѕРІР°РЅРЅРѕСЃС‚Рё РµРґРёРЅРёС†.
- [x] `tests/vision/distance_test.cpp`: РІС…РѕРґС‹ 45.0F Р·Р°РјРµРЅРµРЅС‹ РЅР° `kOfficialGateWidthCm`; РґРѕР±Р°РІР»РµРЅС‹ РїСЂРѕРІРµСЂРєРё sentinel `-1` (С€РёСЂРёРЅР° РёР· РєРѕРЅСЃС‚СЂСѓРєС‚РѕСЂР° = 60 СЃРј) Рё РјР°РїРїРёРЅРіР° `object_width_cm(0/1)=60`, `object_width_cm(2)=4.2`.
- [x] Host build (Windows, MSYS2 UCRT64, GCC 16.2.0, CMake/CTest 4.5.1, build dir `...\Temp\opencode\robofootball-host-build-ucrt-m1`): РґРІР° РёРЅРєСЂРµРјРµРЅС‚Р°Р»СЊРЅС‹С… РїСЂРѕРіРѕРЅР°, exit 0, РІСЃРµ С†РµР»Рё РІРєР»СЋС‡Р°СЏ `camera_service` Рё `camera_ui`. Targeted `distance|tracking`: 2/2 passed; full CTest РїРѕСЃР»Рµ РѕР±РѕРёС… РёР·РјРµРЅРµРЅРёР№: **38/38 passed**, РєР°Рє baseline M2 вЂ” РЅРѕРІС‹С… РїР°РґРµРЅРёР№ РЅРµС‚.
- [ ] Pi build (`pi-release`) Рё Pi runtime РЅРµ РІС‹РїРѕР»РЅСЏР»РёСЃСЊ. `PI RUNTIME: UNVERIFIED`.
- [ ] Windows UI runtime РЅРµ Р·Р°РїСѓСЃРєР°Р»СЃСЏ. `WINDOWS RUNTIME: UNVERIFIED`.
- Р­С„С„РµРєС‚ РјР°СЃС€С‚Р°Р±Р°: РїСЂРё 60 СЃРј `dist_cm` РІРѕСЂРѕС‚ РґР»СЏ С‚РµС… Р¶Рµ РїРёРєСЃРµР»СЊРЅС‹С… СЂР°РґРёСѓСЃРѕРІ РІС‹СЂР°СЃС‚Р°РµС‚ РІ 60/45 = 1.333Г—; РґР»СЏ G3 РїСЂРё 4.2 СЃРј вЂ” РїР°РґР°РµС‚ РІ 45/4.2 в‰€ 10.7Г— РѕС‚РЅРѕСЃРёС‚РµР»СЊРЅРѕ РїСЂРµР¶РЅРёС… Р·РЅР°С‡РµРЅРёР№. РџСЂРѕРІРµСЂРµРЅРѕ С‚РѕР»СЊРєРѕ Р°СЂРёС„РјРµС‚РёРєРѕР№, РЅР° Р¶РµР»РµР·Рµ РЅРµС‚.
- РћРіСЂР°РЅРёС‡РµРЅРёРµ РјРѕРґРµР»Рё: `radius` вЂ” РїРѕР»РѕРІРёРЅР° РґРёР°РіРѕРЅР°Р»Рё bbox (`gate_cluster.cpp:328`), С„РѕСЂРјСѓР»Р° `widthВ·(frame_width/ПЂ)/r` РЅРµ РѕС‚РєР°Р»РёР±СЂРѕРІР°РЅР° Рё РЅРµ РјРµС‚СЂРёС‡РµСЃРєР°СЏ РґР»СЏ РІРЅРµРѕСЃРµРІРѕРіРѕ fisheye. Р”РёСЃС‚Р°РЅС†РёСЏ РґРѕ РјСЏС‡Р° СЃ 4.2 СЃРј СЃС‚Р°РЅРµС‚ РїСЂР°РІРґРѕРїРѕРґРѕР±РЅРµРµ РїРѕ РјР°СЃС€С‚Р°Р±Сѓ, РЅРѕ РЅРµ СЃС‚Р°РЅРµС‚ С‚РѕС‡РЅРѕР№; РјРµС‚СЂРёРєР° вЂ” Р·Р°РґР°С‡Р° 7A/ray-LUT.
- Р РµС€РµРЅРёРµ РїРѕ M7 (РїРѕР·Р° РЅР° Pi) РІРЅРµСЃРµРЅРѕ РІ СЂР°Р·РґРµР» `Future work` в†’ M7 `field-radar-view`.


## M3 gate-calibration-safety вЂ” 2026-11-27

- Implemented Tasks 1вЂ“7: transactional GateStore backup/UNDO; robust gate sampling; preview selection mapping; gate status formatter; publisher bool results; Pi listener whole-batch transactional commit; camera_ui target/selection/safe G1-G2 SAVE, LAB/R/В±/reset/role/UNDO/Pub status.
- Host: build `camera_ui camera_laptop_app` passed; targeted `gate_store`, `gate_sampling`, `preview_support`, `gate_status`, `gate_publisher`, `color_listener`, `opencv_app` passed; full CTest 41/41.
- Windows UI runtime: UNVERIFIED. Pi build/runtime: UNVERIFIED. Hardware camera: UNVERIFIED. 24+ FPS: not proven.
- No `saved_gates.json` or `saved_gates.json.bak` user calibration was created or overwritten.
### M3 review fixes пїЅ 2026-11-27
- Independent review: C1 and I1-I11 fixed; regression tests added for source/reset/refusal/empty-frame/Pi narrowing/raw role/undo/status.
- Host build camera_ui + camera_laptop_app: passed. Targeted opencv_app/gate_status/color_listener: 3/3. Full CTest: 41/41.
- Deferred minors: dead private calibrate_lab; CAM SET bool status; first-save detail wording; exact raw role-key normalization; empty-batch publisher/listener contract.
- Windows UI runtime, Pi build/runtime, camera/hardware and 24+ FPS remain unverified.

### M3 review test coverage note - 2026-11-27

Implemented review fixes C1 + I1-I11 in one pass. Added regression tests for reset/role/undo write failures, undo corrupt backup, refused-after-success, empty frame, raw malformed role preservation, status metrics, and Pi unsigned id/rgb. Remaining untested gaps: C1 source-change invalidation (no public connect seam), prepopulated Pi listener rejection, GateStore existing-backup live-failure rollback, and adjust_lab(0) R path. Host build and full CTest 41/41 passed; Windows UI/Pi/hardware/24+ FPS remain unverified. No saved_gates user files touched.


### M3 Windows UI manual validation - 2026-11-27
User confirmed the Windows UI manual validation works exactly as described; PAU logs PAUSED/RESUMED. T20 Windows UI manual checklist passed.
Pi build/runtime, hardware camera and 24+ FPS remain unverified. Manual run used temp working dir; real saved_gates.json user data untouched.

## M4 pi-performance-telemetry вЂ” 2026-11-28

- Spec APPROVED: `docs/superpowers/specs/2026-11-25-m4-pi-performance-telemetry.md`, SHA-256 `1896FFF7F1F0D817BB3633325E9BA99F11CA426A6613A8462A5DEC3D9B137218`.
- Plan: `docs/superpowers/plans/2026-11-28-m4-pi-performance-telemetry.md`.
- Implemented `src/pi_camera/performance_metrics.{hpp,cpp}`; `service_main.cpp` now feeds `PerformanceMetrics` and `PerformanceReporter`; `performance` JSON is additive with unavailable values omitted; `--no-perf-line` added; legacy root `fps` unchanged.
- Tests: new `tests/pi_camera/performance_metrics_test.cpp` (12 scenarios); `pi_zmq_loopback` extended with `performance` keys, second-frame `fps_now`, terminal-line cadence and a 1-frame exit-0 run; parser fixture includes the new keys.
- Host (Windows, MSYS2 UCRT64, GCC 16.2.0, CMake/CTest 4.4.4): build passed; targeted `capture_config|downscale_reuse|status_builder|performance_metrics|pi_zmq_loopback|status_panel_client` 6/6 passed; full CTest 42/42 (26.60 s first full run, 28.68 s final re-run).
- `PI BUILD: UNVERIFIED`; `PI RUNTIME: UNVERIFIED`; hardware camera, thermal, sustained FPS and 24+ FPS not measured. No Pi/network/runtime actions; user config files untouched.

### M4 review fix pass - 2026-11-28

- Independent review: 0 Critical, 3 Important, 8 Minor. I1 `--no-perf-line` covered by a 40-frame loopback run with zero `PI fps now=` lines; I2 host wire asserts no `cpu_percent`/`rss_mb` and line contains `cpu=n/a rss=n/a`; I3 p1 recompute cached to at most 1 Hz (spec В§4.1 allows), unit test 13 added.
- Host: build passed; targeted `performance_metrics|pi_zmq_loopback` passed; full CTest 42/42 in 29.71 s.
- Deferred minors: resource age without values, hard-coded line bound, cycle/publish invariant, non-finite dt, test-state counters, legacy fps/fallback wire asserts, dead `started_`.
- Spec В§10.2 before/after host measurement not performed (no pre-M4 baseline); Pi profile remains open. Pi build/runtime, hardware, thermal, 24+ FPS: UNVERIFIED.

## M5 windows-ui-observability - 2026-11-28

- Spec APPROVED: `docs/superpowers/specs/2026-11-25-m5-windows-ui-observability.md`, SHA-256 `0D04320106100ACF7BD9BAF075B243D273FA910D017989949906912CD8C5028B`.
- Plan: `docs/superpowers/plans/2026-11-28-m5-windows-ui-observability.md`.
- Implemented Tasks 1-7: M4 fields in `status_panel_client`; new `ui_status` and `opencv_ui_layout`; PC UI NOW/AVG; dense PI/PC panels; fixed 1280x720 canvas with letterbox and mouse mapping; `WINDOW_NORMAL | WINDOW_KEEPRATIO`; INFO Status help in ASCII.
- Fix: main window view size now comes from Win32 `GetClientRect`; Qt `getWindowImageRect` returned a logical/short rect and left the canvas half-size.
- Fix: CAM SET buttons/status moved up; the status line was clipped by the HighGUI toolbar/status bar.
- Host: build passed; full CTest 42/42 (27.35 s). Windows `camera_ui.exe` screenshots inspected at 1280x720, 1024x576, 1600x900: no-source `PI: UNAVAILABLE`, `PC UI NOW/AVG N/A`; invalid source gives one wrapped log entry and a fully visible error; CAM SET shows all 8 controls, buttons and status; INFO Status tab is ASCII.
- Windows manual checklist not fully signed off; Pi build/runtime, hardware camera, thermal and 24+ FPS remain UNVERIFIED. No Pi/network actions; `saved_gates.json` untouched.
- Follow-up fix: bottom LAB sliders were drawn as min/max overlaid on one row. Split into two rows (min above max per channel), moved `LAB (saved)`/`LAB (not calibrated)` legend beside the buttons. Added `bottom_slider_rects()` layout test (no overlaps, within 1280x720). Host build passed; full CTest 42/42 (31.34 s); screenshots at 1280x720/1024x576/1600x900 with saved gates show both rows separated and readable.


## M6 Software Preparation / Readiness — 2026-11-30

- Native execution approved by user. Executed Tasks 1–7 only in an isolated filesystem copy; supplied source tree has no `.git` metadata, so no Git branch/commit is claimed. Hardware Tasks 8–12 remain blocked.
- Created M6 baseline/after and hardware scored-run templates plus evidence index under `docs/superpowers/templates/` and `docs/reports/m6/`.
- M4/M5 source audit: confirmed p1 3000-sample maximum window, 100-sample minimum, worst-ceil-1% interval mean formula, 1 Hz cache and separate lifetime minimum inter-frame FPS. PI metrics remain separate from PC metrics; optional missing values remain N/A. Focused available host suites passed 3/3 (`status_builder`, `performance_metrics`, `status_panel_client`). `pi_zmq_loopback` / OpenCV UI tests were not built because native OpenCV and libzmq development packages are absent. No contract defect found; no code fix made.
- Dataset audit: existing three JPEGs passed only the limited Python field-ROI evaluator; full M6 §5.3 detection quality remains UNVERIFIED. See `docs/reports/m6/benchmark-readiness.md` and `field-roi-fixture-diagnostic.json`.
- Host verification: supplementary Linux x86_64 C++20 Release build passed for all configured targets; CTest 26 passed, 1 skipped of 27. Targeted ASan/UBSan tests passed 3/3. Windows MSYS2 UCRT64 `windows-release` not run; full sanitizer suite not completed; clang-tidy not installed. Logs: `docs/reports/m6/evidence/`.
- Baseline: sorted source SHA-256 manifest (172 entries) and approved input hashes recorded. No repeatable native full-pipeline or comparable component profile is available: `OFFLINE FULL-PIPELINE PROFILE: UNAVAILABLE`.
- Optimization: `OPTIMIZATION: NOT PERFORMED — NO COMPARABLE PROFILE`; no production source, tests, CMake or runtime configuration changed.
- Readiness: `SOFTWARE READINESS: BLOCKED` pending Windows Release verification, unavailable OpenCV/libzmq-gated tests, sufficient labelled quality data and independent readiness review. Native self-review is not an independent review. Pi/hardware/real-camera/CAM SET/FPS evidence remains BLOCKED or UNVERIFIED.
- Detailed execution evidence: `docs/reports/m6/software-readiness.md`; verification record appended to `docs/VERIFICATION.md`.
- Final template self-review caught and corrected a documentation-only mismatch: M6 template stage timing columns now use the actual M4 JSON names (`color_conversion`, `field_region`, `mask`, `connected_components`, `cluster`, `total`) from `service_main.cpp`; no specification or runtime contract was changed.

### M6 independent readiness review — 2026-11-30

- Independent reviewer (separate session, not the M6 author) reviewed packet `RCL_M6_SOFTWARE_READINESS_NATIVE_2026-11-30.zip`, SHA-256 `385583078B4008B188ECD29EF4C01A256DAD96269DFE9CA1D9FFA79847C68B16`: verdict `APPROVED`, 0 Critical / 0 Important / 5 Minor. Report: `docs/reports/code-reviews/2026-11-30-m6-software-readiness-review.md`.
- Identity checks: packet `SHA256SUMS.txt` clean; spec hash matches `approved-inputs.sha256`; source manifest 172/172 entries verified against the active tree — 167 byte-identical, 5 differ only by CRLF→LF and are content-identical to the input archive. `TASKS_LOG.md` and `docs/VERIFICATION.md` confirmed append-only. Approved plan hash refers to pre-execution plan text (plan is a living document).
- Windows host verification performed by the reviewer: MSYS2 UCRT64, GCC 16.2.0, CMake 4.5.1, Release C++20, OpenCV 5.0.0, libzmq 4.3.5. Configure/build PASS; full CTest **42/42 passed** in 28.86 s, including `performance_metrics`, `pi_zmq_loopback`, `status_panel_client`, `opencv_app`, `tracking`, `gate_cluster`. Logs and hashes: `docs/reports/m6/evidence/windows-ucrt64-review/`.
- Software gate updated in `docs/reports/m6/software-readiness.md` to **`SOFTWARE READINESS: READY_FOR_HARDWARE`**; plan Task 2/4/7 statuses and the Software Readiness checkpoint updated accordingly.
- Unchanged: `DETECTION QUALITY: UNVERIFIED`; Pi ARM64 build/runtime, real camera, CAM SET device readback, thermal behavior, sustained 24+ FPS and robot load remain `BLOCKED`/`UNVERIFIED`; `M6: ACCEPTED` is not claimed. No production source, tests, CMake, runtime configuration or calibration file was changed.
- M6 packet documents applied to the active tree on 2026-11-30: spec, plan, both templates and `docs/reports/m6/`.

## M7 implementation — host-only M7A foundation — 2026-12-01

- User explicitly approved the reviewed M7 plans and authorized implementation in `native-cpp`.
- Added headless `camera_robot_pose_types` (INTERFACE) and `camera_robot_pose` (STATIC) targets; no OpenCV/ZeroMQ/device dependency.
- Added explicit field geometry profile model/validation, pose/source/status DTOs, metric camera observation validation, IMU DMP yaw DTO, optional future WheelOdometrySource seam, localization lifecycle state machine and pure `robot_pose` v1 serializer.
- Added six M7 CTest suites: `field_geometry_profile`, `camera_observation`, `robot_pose_types`, `wheel_odometry_source_interface`, `localization_lifecycle`, `robot_pose_status_serializer`.
- Full Linux x86_64 GCC 14.2 / CMake 3.31.6 C++20 Debug build passed. Full CTest: 32 passed, 1 skipped (`laptop_dependency_gate` due unavailable optional laptop dependencies), 0 failed.
- M7A targets and six tests also built/tested with `CAMERA_CPP_WERROR=ON`: 6/6 passed.
- M7A targeted ASan+UBSan build and CTest: 6/6 passed with leak detection enabled.
- GlobalFieldLocalizer and EKF deliberately not started: Gate A0 still lacks frozen physical +Y/G1/G2 identity, camera measurement transform/extrinsics/ray-LUT, ambiguity policy and EKF noise/covariance/innovation gates. No assumptions were fabricated.
- M7A status serializer is pure and not yet attached to live StatusBuilder. M7B/M7C implementation not started. Pi/hardware/runtime/Windows UI/Mega remain UNVERIFIED or BLOCKED.
- No Pi/network/camera/I2C/GPIO/serial/Mega/firmware/motor/robot action; no runtime or user calibration file changed. No `.git` metadata was present, so no branch/commit claimed.
- Detailed report: `docs/reports/m7/implementation-progress-2026-12-01.md`.


## M7 implementation continuation — global localization, estimator, profile store and boundary geometry — 2026-12-01

- Implemented `GlobalFieldLocalizer`: weighted planar alignment from pre-calibrated metric body-frame landmarks; strict source/profile/revision/hash/calibration/frame/freshness checks; preserves G1/G2 and field-symmetry alternatives instead of guessing.
- Implemented `GlobalLocalizationConsensus`: several consecutive fresh consistent frames required; bounded rolling window; resets on ambiguity, out-of-order data or profile identity change.
- Implemented `ImuHeadingAdapter` with explicit calibrated yaw reference epoch/sign/offset; it cannot provide XY translation.
- Implemented 3-state covariance/Kalman measurement-update core and `AutonomousPosePipeline`; camera global pose initializes/relocalizes, IMU corrects heading, unknown out-of-bounds/re-entry clears old pose. Current scope has no translation motion model; W0–W3 remains deferred and camera loss makes current XY unavailable.
- Added strict metric field-profile JSON parser/serializer, canonical SHA-256 integrity and Pi-owned atomic profile store with expected-hash compare-and-set. Only field profile configuration is persisted; physical pose is not.
- Added `RobotFootprintProfile` and `calculate_boundary_clearance`: signed centre-to-boundary, body-edge clearance and uncertainty-adjusted conservative clearance. Geometry-only; no SAFE/ALLOW, motion command or braking prediction.
- Added a tested additive `StatusBuilder::attach_robot_pose` bridge. It is not yet called from live `camera_service`.
- Full clean Linux Debug build (`CAMERA_CPP_WERROR=ON`): PASS. Full CTest: 41 passed, 1 skipped of 42 (optional OpenCV/libzmq laptop dependency gate). ASan+UBSan M7-focused suite: 12/12 passed with leak detection.
- Current host build does not provide OpenCV/libzmq, so live Pi camera and Windows UI targets were unavailable. Real camera pixel-to-metric provider, camera calibration/ray-LUT/extrinsics, physical IMU reader, Pi runtime owner, Windows Setup Console/Field Map, and Mega/motor integration remain unimplemented/unverified.
- No W0–W3/ADS7828/PCF8574/INDEX drivers or wheel kinematics were added. No Pi, network, camera, I²C/GPIO, UART, Mega, firmware, motors or robot movement operations were performed.
- Detailed report: `docs/reports/m7/implementation-progress-2026-12-01.md`; boundary geometry: `docs/reports/m7/2026-12-01-boundary-clearance-design.md`.


## M7 implementation continuation — boundary clearance and Pi Setup Session policy — 2026-12-01

- Added `RobotFootprintProfile` and `calculate_boundary_clearance` as pure 2D geometry; separately returns signed reference-point distance, body-edge clearance and uncertainty-adjusted conservative clearance. No guessed robot dimensions, SAFE label or motion command.
- Added `RobotSetupSession` runtime phase policy (`Boot`, `Setup`, `MatchArmed`, `MatchActive`, `Fault`), separated from localization lifecycle. Profile revision/hash must match to arm; configuration/manual pose/rate changes are locked at MATCH_ARMED. Manual setup pose must be finite and inside the playable field; requested pose rate must be 10/20/30/50 Hz.
- The setup policy is pure and host-tested. It is not yet a Pi network API, persistence service, GUI, scheduler or ACK transport.
- Final clean Linux Debug build with `CAMERA_CPP_WERROR=ON`: passed. Full CTest: 42 passed, 1 skipped of 43. ASan+UBSan focused M7 suite: 13/13 passed with leak detection.
- Reports: `docs/reports/m7/implementation-progress-2026-12-01.md`, `2026-12-01-boundary-clearance-design.md`, and `2026-12-01-setup-session-policy.md`.


## M7B implementation checkpoint — 2026-12-03

- Added strict typed parser for nested `robot_pose` v1 in `src/laptop/robot_pose_status_parser.*`; M1 envelope validity remains independent of nested pose validity/schema.
- Added exact profile identity `profile_revision` + `profile_content_sha256` to the shared pose DTO/serializer so M7B can reject stale/mismatched map profiles instead of matching `profile_id` alone.
- Added pure Field Map model and geometry/layout primitives: profile identity fail-closed, lifecycle labels, object freshness, signed center-to-boundary distance, optional footprint clearance, and `SAFETY UNKNOWN` when footprint/uncertainty is unavailable.
- Added fit-all, world/screen transforms, anchor zoom and pan. Added tests for parser, model and layout.
- Replaced the OpenCV `camera_ui` RADAR top-row entry/window source with one FIELD MAP entry/window; added mouse-wheel zoom, drag pan and F fit-all. Legacy radar gate measurements remain in shared AppState for the separate SDL2/ImGui app and existing consumers; that app was not changed.
- `camera_ui` reads optional `field_geometry_profile.json` read-only. If absent, it displays a clearly marked standard 2026 reference preview only; it does not display robot pose or claim local calibration. Local +Y physical side and boundary-line convention remain unconfirmed until Setup.
- Host build: GNU 14.2, C++20, CMake, `CAMERA_CPP_REQUIRE_RUNTIME_DEPS=OFF`, `CAMERA_CPP_PI_NATIVE_TUNING=OFF`, `CAMERA_CPP_WERROR=ON` — PASS. CTest 46 registered: 45 passed, 1 skipped (`laptop_dependency_gate`; OpenCV/libzmq unavailable).
- OpenCV renderer/app source could not be compiled or visually tested because OpenCV development headers and libzmq are absent. Pi Setup API, ACK/commit, Windows setup client, live runtime and hardware remain unimplemented/unverified.
- No Pi/network/camera/serial/UART/firmware/robot operations. Existing runtime/user config files were not written.


### M7B follow-up — setup-control contract and verification (2026-12-03)

- Added `src/common/setup_control_protocol.*`: shared protocol v1 request/response DTO, JSON parse/serialize and strict validation. Allowed command set excludes all movement/motor operations; `drive` is rejected.
- `set_initial_point` requires finite X/Y and forbids heading; `set_initial_pose` is separate; pose-rate is restricted to 10/20/30/50 Hz. ACK requires committed revision + hash; REJECT requires reason code and runtime phase.
- Added `tests/common/setup_control_protocol_test.cpp`; round-trip and invalid-command/rate/profile/ACK/REJECT tests pass.
- Final host build: PASS; CTest 47 registered / 46 passed / 1 skipped. ASan+UBSan targeted tests: 5/5 PASS.
- Layout decision recorded in `docs/reports/m7b/layout-decision.md`: replace the separate OpenCV RADAR auxiliary window with FIELD MAP; keep the main 1280×720 canvas unchanged. Windows visual/resize approval remains open because OpenCV dev dependencies are absent.

## M7B checkpoint merge and M6 status reconciliation - 2026-12-03

- M7B checkpoint 2026-12-03 merged onto remote `for-recording` HEAD `8251770` (M6 software readiness evidence and independent review). The checkpoint archive itself was based on `89546af` and did not contain the six M6 review evidence files.
- The M7 planning/review documents that say `SOFTWARE READINESS: BLOCKED` describe the pre-merge supplied archive. In the merged tree the independent M6 review is present: verdict `APPROVED`, Windows UCRT64 Release CTest 42/42, software gate `READY_FOR_HARDWARE`. `M6: ACCEPTED` is not claimed; Pi build/runtime, real camera, CAM SET readback, sustained 24+ FPS and robot load remain `BLOCKED`/`UNVERIFIED`.
- Merge preserves all M7A/M7B sources, tests, plans and evidence from the checkpoint, plus the M6 review commit files. No production source behavior, spec, plan, runtime setting or calibration file was changed by the merge itself.
- This entry resolves the documentation conflict only. It is not new hardware or runtime evidence.

## M7B Windows UCRT64 build and CTest verification - 2026-12-03

- Environment: Windows MSYS2 UCRT64, GCC 16.2.0, CMake 4.5.1, Ninja 1.13.2, C++20, Release, OpenCV 5.0.0, libzmq 4.3.5.
- Configure with `CAMERA_CPP_REQUIRE_RUNTIME_DEPS=ON` and `CAMERA_CPP_WERROR=ON`: PASS; OpenCV and libzmq found, laptop UI target enabled.
- `CAMERA_CPP_WERROR=ON` full build does not pass on GCC 16.2: it stops at the pre-existing `tests/laptop/gate_publisher_test.cpp:48` `-Werror=missing-field-initializers` warning. M7 sources compiled before that target. This is not an M7 regression and does not contradict the checkpoint's GCC 14.2 WERROR result; GCC 16.2 WERROR remains open.
- Reconfigured with `CAMERA_CPP_WERROR=OFF`: full build PASS, 220/220 targets, including `camera_ui.exe`, `field_map_view`, `opencv_app`, `camera_laptop_ui.exe`, all robot-pose and setup-control targets. Four warnings: the pre-existing `gate_publisher_test.cpp` missing-initializer warning and three `-Wshadow` warnings in `tests/laptop/opencv_app_test.cpp` (GCC 16.2). None became an error because WERROR was off; the M7 test warnings remain open for a future GCC 16.2 WERROR cleanup.
- CTest: **63/63 passed** in 28.71 s with `--output-on-failure`, including `field_map_view`, `opencv_app`, `layout_smoke`, `pi_zmq_loopback`, `tracking`, `robot_pose_status_parser`, `field_map_model`, `field_map_layout`, `setup_control_protocol` and the M7A suite.
- This closes the Windows compile/CTest gate that the checkpoint left open. It does not close HighGUI visual acceptance at 1024x576/1280x720/1600x900, live Pi setup/runtime, fixture runtime, real camera/IMU input or hardware gates.
- Evidence: `docs/reports/m7b/evidence/windows-ucrt64-2026-12-03/`. No Pi/network/camera/serial/UART/firmware/robot operation; no runtime or calibration file was written.

## M7B FIELD MAP Windows visual acceptance - 2026-12-04

- Built the active-tree `camera_ui` target with MSYS2 UCRT64 GCC 16.2.0, OpenCV 5.0.0 Qt6 and libzmq 4.3.5; configure and target build passed.
- Renderer evidence: native 960x720 frame plus 4:3 content letterboxed into 1024x576, 1280x720 and 1600x900; actual HighGUI `FIELD MAP` windows opened at each requested size and `getWindowImageRect` returned centered 4:3 image rects (886x665, 694x521, 886x665, 1126x845).
- Visual result: field, goals, labels, preview marker, profile identity `[PI NOT CONFIRMED]`, `N/A` distances, missing camera/IMU status and fit/zoom help are legible; no label collision or text clipping. 16:9 sizes letterbox with black side bars. Cosmetic note: top and bottom overlays sit over the playable field and the left field border passes between some words; still readable.
- Interaction: wheel zoom changed the frame (`base_vs_zoom=237`), drag pan changed it (`base_vs_pan=233`), and `F` restored fit exactly (`base_vs_fit=0`).
- The real app loop creates a separate `FIELD MAP` window after `handle_key('d')`; a synthetic click on the actual `camera_ui` top-row button was not proven, so a manual click checklist remains open.
- Caveats: absent-profile preview only, no live pose, no fixture runtime, no Pi setup/ACK path, no hardware. This is visual layout acceptance, not full M7B, Pi runtime or hardware acceptance.
- Evidence: `docs/reports/m7b/evidence/windows-visual-2026-12-04/`. No Pi/network/camera/serial/UART/firmware/robot operation; no runtime or calibration file was written.