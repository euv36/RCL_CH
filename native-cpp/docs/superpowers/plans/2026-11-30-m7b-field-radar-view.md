> **Historical status:** superseded by the reviewed 2026-12-01 final documents. Retained for traceability; do not use as the implementation baseline.

# M7B — Field Radar View Implementation Plan

> **SUPERSEDED — 2026-12-01.** This historical plan is retained for traceability and is not an execution source. Use `2026-12-01-m7b-robot-setup-field-map-final-plan.md` and the cross-slice `2026-12-01-m7-master-implementation-plan.md` instead.

> **Status:** PLAN DRAFT — создан по прямому запросу пользователя 2026-11-30; ожидает отдельного review/approval.
>
> **Required workflow:** follow `SKILLS/project/writing-plans/SKILL.md` and `SKILLS/project/planning-and-task-breakdown/SKILL.md` from the handoff bundle. Keep this plan self-contained; do not create or overwrite a global `tasks/todo.md`.

## Goal

Добавить самостоятельную top-down панель `FIELD MAP` / `FIELD RADAR` в Windows target `camera_ui`, которая отображает готовый Pi `robot_pose` v1, валидированную геометрию поля, G1/G2/G3, heading, uncertainty и состояния stale/degraded. Windows остаётся read-only consumer: не вычисляет robot pose и не подменяет PI data значениями PC LOCAL или старым RADAR.

## Architecture

**Consumer pipeline:** M1 status transport → typed `ParsedStatus.robot_pose` parser → exact `profile_id`/frame/schema match against the same immutable field geometry profile as Pi → pure field-radar view model → canvas/layout transform → OpenCV renderer → separate `FIELD MAP` toggle in `camera_ui`.

M7B is strictly downstream of M7A. `robot_pose` schema v1 and the shared field profile must be frozen before parser/model implementation. Existing `RADAR` remains separate and unchanged. Fixture replay can validate the Windows display without Pi; it must be reported as `WINDOWS UI FIXTURE RUNTIME`, never Pi→Windows E2E or `ROBOT LOAD VERIFIED`.

## Tech Stack

- Existing C++20 CMake project.
- `camera_ui` / OpenCV HighGUI (`src/laptop/opencv_main.cpp`, `opencv_app.*`); never `camera_laptop_ui` SDL2/ImGui.
- Existing M1 `status_panel_client`, `ParsedStatus`, M5 PI/PC separation and 1280×720 logical canvas/letterboxing.
- Pure model/layout tests under `tests/laptop/`; renderer tests use synthetic `cv::Mat` only.
- Existing `windows-debug`, `windows-release` and `msys2-release` presets; full M6 Windows gate must be separately closed before live Pi runtime claims.

## Spec

`docs/superpowers/specs/2026-11-30-m7b-field-radar-view.md` — **DRAFT, corrected 2026-11-30**. It consumes `docs/superpowers/specs/2026-11-30-m7a-robot-pose.md` v1; M7B must follow the approved M7A contract if any wording conflicts.

## Global Constraints

- M7A `robot_pose` schema v1 and the field profile must be approved/frozen before implementing the parser/model. Do not invent missing fields or enum values. Object-state values are exactly `configured`, `measured`, `estimated`, `unavailable`, `invalid` per M7A §9.4.
- `ParsedStatus::robot_pose` is `std::optional<camera_cpp::robot_pose::RobotPoseStatus>` (the shared M7A v1 DTO), with `RobotPosePayloadStatus robot_pose_payload_status` (`enum class` in `camera_cpp::laptop`: `missing`, `valid`, `invalid`, `unsupported_schema`). An absent top-level member is `std::nullopt`, never a default all-zero object. Envelope `ParsedStatus::valid` remains independent from the nested pose parse result.
- Pi and Windows use the same immutable field profile identity. Require exact `profile_id`, profile schema and frame match before drawing a metric field map. Missing/mismatch → `FIELD MAP UNAVAILABLE` / `FIELD MAP PROFILE MISMATCH`, no approximate field, no default 2026 dimensions.
- README reference dimensions 158×219 cm, goal 60×10×7.4 cm and 20 mm lines are only a 2026 reference; local profiles may differ. The existing `FieldMap` constructor dimension parameters are ignored by its current implementation and `field_map.json` v1 is not a full metric profile.
- Preserve M1 status transport/stale (>2.0 s) policy and independently enforce the tighter M7A `robot_pose.age_ms`/source-age policy. Transport-fresh does not mean localization-fresh.
- Do not change existing `RADAR`, M5 UI layout contract, M1/M4 root status fields, PI/PC metrics or PC LOCAL diagnostics.
- Never use PC LOCAL tracking, `fps`, `fps_ui`, legacy `radar_gates` or `dist_cm` as a fallback pose/distance source.
- `MEASURED`, `EST`, `CONFIGURED`, `DR`, `DEGRADED`, `STALE`, `N/A` must be textually distinguishable; color alone is insufficient.
- Do not write to `field_map.json`, `saved_gates.json`, `camera_settings.json`, `distance_calib.json`, `imgui.ini` or any user calibration/config data.
- UI fixture runtime using recorded/synthetic JSON verifies only the Windows display path. It does not verify Pi sensor acquisition, live M1 transport, camera correction or robot load.
- M6 Native Software Readiness supplement (30.11.2026) states `SOFTWARE READINESS: BLOCKED`; Windows MSYS2 UCRT64 build/CTest and independent M6 review are not demonstrated in that package. Historical M4/M5 `42/42` is not current M6 evidence. Fixture-only work may be planned independently; live Pi→Windows/robot-load acceptance requires the applicable M6 gates or an explicit user-approved exception, plus M7A hardware readiness.
- No Pi/SSH, I²C/GPIO, V4L2, camera, USB/serial, motors or robot-load operations without separate explicit permission and safe runbook.

## Review Focus

1. **Wrong product target.** Change `camera_ui`, never `camera_laptop_ui`/SDL2.
2. **Profile drift.** Reject missing/mismatched Pi/Windows `profile_id`, schema or frame; never draw a guessed scale.
3. **Fresh transport, stale pose.** Apply M1 transport freshness and M7A pose/source-age thresholds independently.
4. **False current values.** Invalid/missing pose must not render at origin or last-known position; PC LOCAL/legacy RADAR must not replace Pi pose.
5. **Fixture test overclaimed.** Mark fixture runtime separately; only real Pi payload and robot-load evidence can close E2E gates.

## Decision Gate 0 — prerequisites before M7B production code

- [ ] M7A v1 contract approved/frozen (field names, enum values, nullability, age/sequence semantics and object state semantics).
- [ ] Field coordinate convention and G1/G2 mapping approved in M7A.
- [ ] One versioned field geometry profile schema and exact `profile_id`/content identity approved.
- [ ] Pi and Windows profile distribution method approved; both receive the same immutable profile.
- [ ] Pose/source age thresholds and UI semantics approved; M1 >2.0 s transport stale remains a separate earlier fail-safe.
- [ ] Panel placement/visibility relative to source controls, camera preview, PI panel and existing `RADAR` agreed against M5 layout; exact integer rectangles are approved in `docs/reports/m7b/layout-decision.md` on the 1280×720 logical canvas.

**Dependency rule:** if any contract/profile item remains open, only design/test fixture preparation is allowed; do not hardcode a guessed parser/model contract.

## File Structure (planned)

| Path | Action | Responsibility |
|---|---|---|
| `src/laptop/status_panel_client.hpp/.cpp` | modify after M7A freeze | Typed parsing and retention of additive PI `robot_pose` |
| `tests/laptop/status_panel_client_test.cpp` | extend | M7A JSON valid/null/invalid/stale/profile mismatch regression |
| shared `src/common/field_geometry_profile.*` | consume from M7A | Read-only validated field geometry profile and content identity |
| `src/laptop/field_radar_model.hpp/.cpp` | create | Pure field-frame to view-model mapping; no pose estimation |
| `tests/laptop/field_radar_model_test.cpp` | create | State/marker/distance/freshness/profile behavior |
| `src/laptop/field_radar_layout.hpp/.cpp` | create | Logical-canvas rectangles and letterbox-aware geometry |
| `tests/laptop/field_radar_layout_test.cpp` | create | Three M5 sizes, clipping/overlap/scale tests |
| `src/laptop/field_radar_view.hpp/.cpp` | create | OpenCV drawing of the model into a panel image |
| `tests/laptop/field_radar_view_test.cpp` | create | Synthetic render and invalid/stale/degraded visual regression |
| `src/laptop/state.hpp`, `src/laptop/opencv_app.hpp/.cpp` | modify | Separate Field Map state/toggle/integration; preserve existing RADAR |
| `tests/laptop/opencv_app_test.cpp` | extend | Panel toggle and no-regression behavior |
| `src/laptop/opencv_main.cpp` | modify only if needed | Read-only fixture replay/dev path for actual `camera_ui` runtime |
| `tests/fixtures/robot_pose/` | create | Clearly labeled schema fixtures, never hardware evidence |
| `docs/reports/m7b/` | create | Parser/UI fixture evidence, screenshots and hardware acceptance reports |
| `src/CMakeLists.txt` | modify | Register model/layout/view targets and tests |

## Phase 1 — Freeze upstream contract and geometry identity

### Task 1: Close M7B consumer decision register

**Files:**
- Modify only after approval: `docs/superpowers/specs/2026-11-30-m7b-field-radar-view.md`
- Create: `docs/reports/m7b/decision-register.md`
- Create: `docs/reports/m7b/layout-decision.md` — proposed and approved logical-canvas rectangles for FIELD MAP and neighboring zones.

**Steps:**
1. Record the approved M7A schema version, exact field names, enum/null semantics and age/sequence rules.
2. Record field profile schema, profile identity/checksum and Pi↔Windows deployment method.
3. Inspect the existing M5 layout source and record a proposed rectangle table for source controls, camera preview, PI panel, gate status, logs, existing RADAR and FIELD MAP; rectangles use integer coordinates on the 1280×720 logical canvas and include visibility/z-order rules.
4. Obtain explicit user approval of the rectangle table and record it in `layout-decision.md`; do not treat proposed coordinates as approved. Derive the three physical/window sizes only through the existing M5 letterbox transform.
5. Mark unresolved items `OPEN` and block dependent implementation tasks; do not add speculative defaults.

**Verification:** independent spec-to-register consistency review. No build applies.

**Acceptance:** no unresolved upstream contract/profile semantics before Tasks 2–7.

**Dependencies:** user approval of M7A and the shared field profile. **BLOCKED until Decision Gate 0 is closed.**

### Task 2: Extend M1 parser with typed `robot_pose` data

**Files:**
- Modify: `src/laptop/status_panel_client.hpp`
- Modify: `src/laptop/status_panel_client.cpp`
- Modify: `tests/laptop/status_panel_client_test.cpp`
- Modify: `src/CMakeLists.txt` — link existing `camera_laptop_status` to the header-only `camera_robot_pose_types` INTERFACE target so the parser consumes the shared M7A DTO without duplicating its definition.

**Steps (TDD):**
1. Add failing fixtures for valid, degraded/DR, unavailable, invalid, missing, unsupported schema, profile mismatch, null-vs-zero, per-source stale and per-wheel status.
2. Extend typed `ParsedStatus` with `std::optional<camera_cpp::robot_pose::RobotPoseStatus> robot_pose`; include the shared M7A DTO header. Add `enum class RobotPosePayloadStatus { missing, valid, invalid, unsupported_schema }` and `ParsedStatus::robot_pose_payload_status` so `nullopt` does not collapse malformed/unsupported into ordinary absence; keep `ParsedStatus::valid` independent. Keep PI data separate from PC UI and PC LOCAL diagnostics.
3. Preserve M1 transport stale policy (>2.0 s); do not reuse it as pose freshness threshold.
4. Reject unknown schema/invalid numeric values; do not fall back to `radar_gates`, `fps`, `fps_ui` or legacy `dist_cm`.

**Verification:** build existing status client test target; run `ctest --preset windows-debug -R '^status_panel_client$' --output-on-failure`.

**Acceptance:** existing M1/M5 parser behavior unchanged; valid `robot_pose` parsed exactly; missing/stale remains unavailable, not zero.

**Dependencies:** Task 1; M7A contract frozen.

### Task 3: Build pure Field Radar view model

**Files:**
- Create: `src/laptop/field_radar_model.hpp`
- Create: `src/laptop/field_radar_model.cpp`
- Create: `tests/laptop/field_radar_model_test.cpp`
- Modify: `src/CMakeLists.txt`

**Steps (TDD):**
1. Test valid profile/pose, profile mismatch, absent pose, valid heading without position, DR, stale, invalid, and all five object states (`configured`, `measured`, `estimated`, `unavailable`, `invalid`) including G1/G2/G3 legality and marker/distance visibility.
2. Map only matching field-frame data to a view model; do not estimate or integrate pose on Windows.
3. Accept `distance_cm` only from M7A; optionally compare it to coordinate geometry for diagnostics but never replace the producer value in production.
4. Represent unavailable values as optional/null states; never use (0,0) as a missing sentinel.

**Verification:** `ctest --preset windows-debug -R '^field_radar_model$' --output-on-failure`.

**Acceptance:** deterministic state/model outputs; no local tracking or legacy distance fallback.

**Dependencies:** Tasks 1–2 and M7A shared field profile.

## Phase 2 — Geometry, layout and renderer

### Task 4: Implement logical-canvas layout and transforms

**Files:**
- Create: `src/laptop/field_radar_layout.hpp`
- Create: `src/laptop/field_radar_layout.cpp`
- Create: `tests/laptop/field_radar_layout_test.cpp`
- Modify: `src/CMakeLists.txt`

**Steps (TDD):**
1. Add known-point tests for field extents, axis inversion, center and heading arrow mapping.
2. Verify 1280×720, 1024×576 and 1600×900 through the existing M5 letterbox scale.
3. Consume only the explicitly approved integer rectangles from `docs/reports/m7b/layout-decision.md`; add overlap/clipping assertions against source controls, camera preview, PI panel, gate status, logs and existing RADAR. If the artifact is absent or not approved, keep Task 4 blocked rather than inventing coordinates.
4. Do not infer metric scale from window dimensions; transform only the validated profile extents.

**Verification:** `ctest --preset windows-debug -R '^field_radar_layout$' --output-on-failure`.

**Acceptance:** stable transform for all three view sizes; no clipped labels/overlap; layout remains logical-canvas based.

**Dependencies:** Tasks 1–3 and M5 layout contract.

### Task 5: Render Field Radar panel using OpenCV

**Files:**
- Create: `src/laptop/field_radar_view.hpp`
- Create: `src/laptop/field_radar_view.cpp`
- Create: `tests/laptop/field_radar_view_test.cpp`
- Modify: `src/CMakeLists.txt`

**Steps (TDD):**
1. Add synthetic `cv::Mat` tests for field profile lines, goal locations, ball, robot marker and heading arrow.
2. Add visible text states `EST`, `DR`, `DEGRADED`, `STALE`, `N/A`, `FIELD MAP UNAVAILABLE` and `FIELD MAP PROFILE MISMATCH`.
3. Hide robot/target marker and derived distances for invalid/missing/stale/profile-mismatch cases; field-only drawing is allowed only with a valid profile.
4. Verify text remains understandable without color cues and uses M5 ASCII label convention.

**Verification:** `ctest --preset windows-debug -R '^field_radar_view$' --output-on-failure`.

**Acceptance:** deterministic visual assertions/screenshots; renderer has no status parser or pose calculation responsibility.

**Dependencies:** Tasks 2–4.

### Task 6: Integrate a separate Field Map panel into `camera_ui`

**Files:**
- Modify: `src/laptop/state.hpp`
- Modify: `src/laptop/opencv_app.hpp`
- Modify: `src/laptop/opencv_app.cpp`
- Extend: `tests/laptop/opencv_app_test.cpp`
- Modify: `src/CMakeLists.txt` only for required linkage.

**Steps (TDD):**
1. Add failing tests for new panel state/toggle, default visibility and transitions while existing RADAR state remains unchanged.
2. Add a distinct `FIELD MAP`/`FIELD RADAR` view state; do not reuse or rename the legacy `RADAR` mode.
3. Integrate the parser/model/layout/renderer path into `camera_ui` only.
4. Keep PI status and PC LOCAL panels semantically separate; no commands/control widgets.

**Verification:** build `camera_ui` and `kCameraCppOpenCVAppTest`; run `ctest --preset windows-debug -R '^(opencv_app|layout_smoke|radar_panel)$' --output-on-failure`.

**Acceptance:** Field Map has independent toggle/rendering; existing RADAR screenshots/tests remain unchanged; target remains OpenCV `camera_ui`.

**Dependencies:** Tasks 1–5.

## Phase 3 — Windows fixture runtime and hardware acceptance

### Task 7: Add explicit fixture replay path and UI evidence

**Files:**
- Modify only if needed: `src/laptop/opencv_main.cpp`
- Create: `tests/fixtures/robot_pose/README.md` and schema fixture files
- Create: `docs/reports/m7b/ui-fixture-runtime.md`
- Create: `docs/reports/m7b/screenshots/`

**Steps:**
1. Create a test/developer-only `--status-fixture` or injected fixture provider that feeds saved M7A JSON through the same production parser/model path without connecting to Pi.
2. Make fixture mode read-only and explicit; it must not open network/Pi/serial/hardware paths or write runtime configuration or pose state. Capture before/after hashes (or verified absence) for `field_map.json`, `saved_gates.json`, `camera_settings.json`, `distance_calib.json`, `imgui.ini` and any other runtime file touched by the application; fixture tests must prove no side effects.
3. Run real `camera_ui.exe` with the fixture provider through valid, degraded, unavailable, stale, invalid and profile mismatch payloads.
4. Capture screenshots at the three M5 reference sizes and complete the manual UI checklist.
5. Label every output `WINDOWS UI FIXTURE RUNTIME`; record source fixture hash and binary identity.

**Verification:** run actual Windows `camera_ui.exe` in fixture mode; inspect screenshots and logs; ensure no network/serial/hardware access occurred.

**Acceptance:** UI fixture runtime passes display/interaction checklist only; no `PI→Windows E2E`, `CAMERA HARDWARE VERIFIED` or `ROBOT LOAD VERIFIED` claims.

**Dependencies:** Tasks 1–6, Windows UI build availability. The current M6 supplement has Software Readiness `BLOCKED`; this task cannot be marked complete until the applicable Windows build/CTest gate is closed or separately waived by the user.

### Task 8: Verify live Pi→Windows contract and ROBOT LOAD

**Files:**
- Create: `docs/reports/m7b/live-runtime/`
- Create: `docs/reports/m7b/robot-load/`

**Steps:**
1. After M7A hardware acceptance, run the real M7A producer and transport with the approved profile installed on both devices.
2. Verify exact profile identity, status freshness, pose age, sequence/restart behavior and all state transitions over live M1 transport.
3. Run the approved safe robot-load scenario only with a separately approved runbook and current explicit permission.
4. Record logs, screenshots, profile hashes, Pi/Windows build identities and independent review.

**Verification:** live Pi→Windows semantic contract and robot-load checklist with raw evidence.

**Acceptance:** only actual Pi payload plus robot-load evidence can set `ROBOT LOAD VERIFIED`; fixture evidence never substitutes.

**Dependencies:** M7A Task 14 hardware pass, applicable M6 gates or explicit user-approved exception, hardware availability, safe runbook and separate explicit permission. **BLOCKED — hardware is currently unavailable.**

### Task 9: Final M7B regression and independent review

**Files:**
- Create: `docs/reports/m7b/acceptance-summary.md`
- Create: `docs/reports/code-reviews/2026-11-30-m7b-field-radar-review.md`

**Steps:**
1. Run the full available Windows test suite and existing M5/RADAR regressions.
2. Compare layout/screenshot baselines and verify field profile hash equality across Pi and Windows evidence.
3. Have an independent reviewer inspect code, contract semantics, visual behavior and evidence labels.
4. List every unavailable hardware item as `BLOCKED`/`UNVERIFIED`; do not turn fixture-only success into full M7B acceptance.

**Verification:** saved full test log, screenshots, source manifest and independent review.

**Acceptance:** all software gates pass, no Critical/Important review findings remain; hardware acceptance stays separate until Task 8.

**Dependencies:** Tasks 1–7; Task 8 for full overall acceptance.

## Final acceptance gates

- [ ] M7A v1 and shared field geometry profile are approved/frozen.
- [ ] Same immutable profile identity deployed to Pi and Windows; mismatch fails closed.
- [ ] M1 parser extension handles null/stale/invalid without fallback.
- [ ] Pure model/layout/renderer tests pass.
- [ ] `camera_ui` has a separate Field Map panel; legacy RADAR unchanged.
- [ ] Fixture-driven Windows UI runtime is proven and labeled as fixture-only.
- [ ] Full Windows build/CTest and applicable M6 software gates are satisfied.
- [ ] Live Pi→Windows runtime and ROBOT LOAD pass with separate permission.
- [ ] Independent review has no unresolved Critical/Important findings.

**Execution mode:** not selected for M7. The earlier Native choice was explicitly made for M6; it is not assumed to carry over. This plan is not authorization to implement or access hardware.


---

## Supersession notice — 2026-12-01

This earlier draft plan is retained for traceability only. The controlling final work breakdown is `2026-12-01-m7b-robot-setup-field-map-final-plan.md`. It supersedes this draft on autonomous Pi operation, random-start/re-entry localization, W0–W3 deferral, Windows pre-match-only use, and Field Map replacement of the old RADAR UI. Do not execute tasks from this older draft where they conflict with the final plan.
