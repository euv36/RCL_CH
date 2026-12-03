# M7A/M7B review follow-up — cross-check of two external reviews

**Date:** 2026-11-30  
**Basis:** the exact supplied `RCL_M7_PROJECT_REVIEWED_PI_I2C_2026-11-30.zip`, its M7 specs/plans and reports, `RCL_M6_SOFTWARE_READINESS_NATIVE_2026-11-30.zip`, the earlier `RCL_CH-for-recording.zip`, and the two user-provided review texts.  
**Execution mode:** no M7 implementation started. This is a documentation/planning correction pass only.

## 1. M6 status disagreement between the reviews

The first review claims that the active tree has `SOFTWARE READINESS: READY_FOR_HARDWARE`, Windows UCRT64 build/CTest `42/42`, and an independent M6 review `APPROVED`. Those claims are **not supported by the exact project archive supplied for this check**:

- `native-cpp/docs/reports/m6/software-readiness.md` states `SOFTWARE READINESS: BLOCKED` pending Windows MSYS2 UCRT64 Release build/CTest and independent review (Executive status; evidence matrix lines 22–30).
- The same report states `WINDOWS UI BUILD/RUN VERIFIED: BLOCKED` and `INDEPENDENT READINESS REVIEW: NOT PERFORMED`.
- `native-cpp/TASKS_LOG.md` §M6 Software Preparation / Readiness (30.11.2026), especially lines 279–284, records Linux supplementary CTest 26 passed / 1 skipped / 0 reported failed, Windows UCRT64 not run, and readiness `BLOCKED`.
- The `42/42` results in `TASKS_LOG.md` are historical M4/M5 host runs (M4 lines 251/257; M5 lines 268/270), not an M6 result.
- No separate M6 independent-review report is present in the supplied project archive or M6 supplement.

Therefore the second review is correct about M6 **for the supplied archive**. If the first review refers to a later external working tree not included in this archive, that newer state cannot be verified from the materials supplied here. M7A/M7B retain the M6 `BLOCKED` dependency and its caveats; no status was upgraded.

## 2. M6 file-count clarification

The M6 Native supplement ZIP contains **26 files total**. The subdirectory `docs/reports/m6/` contains **18 files** in the combined project tree. These counts refer to different scopes and are not contradictory.

## 3. M7A findings and corrections

### Confirmed and corrected

1. **Object-state enum was under-specified.** M7A §9.3 described `measured`, `configured` and `estimated`, while the JSON example used `unavailable`; it did not provide one complete v1 object-state enum. M7A now defines exactly five lowercase wire values: `configured`, `measured`, `estimated`, `unavailable`, `invalid`, including coordinate/age semantics and G1/G2/G3 applicability. M7A serializer/test tasks now cover all values and illegal combinations.
2. **Header-only CMake target ambiguity.** M7A Task 3 created only `pose_types.hpp` but called for a compiled library target. The plan now uses `camera_robot_pose_types` as a CMake `INTERFACE` target for the header-only types. The compiled `camera_robot_pose` `STATIC` target is created with the first `.cpp` in Task 4.
3. **Field geometry library linkage was not explicit.** M7A Task 2 now specifies adding `common/field_geometry_profile.cpp` to the existing `camera_common` STATIC target and linking its test to `camera_common`.

### Confirmed and already correctly represented

- Direct Pi I²C acquisition is the user's recorded decision; the Pi-vs-Nano master choice is closed. Physical wiring, level shifting, channel map, bus timing, INDEX capture and the one runtime polling owner remain hardware/architecture gates.
- The M7A plan keeps sensor readers and Pi runtime integration behind Gate 0B. This is correct because hardware is unavailable and the physical topology is not verified.

## 4. M7B findings and corrections

1. **Typed optional `ParsedStatus` member.** The previous plan said “optional robot-pose object” but did not name the concrete C++ type. It now specifies `std::optional<camera_cpp::robot_pose::RobotPoseStatus> robot_pose`, using the shared M7A DTO. A separate `RobotPosePayloadStatus` distinguishes `missing`, `valid`, `invalid` and `unsupported_schema`; `nullopt` is not used to collapse malformed/unsupported data into ordinary absence, and `ParsedStatus::valid` remains envelope-level. The M7B plan also names the CMake linkage from `camera_laptop_status` to `camera_robot_pose_types`.
2. **Layout rectangle dependency.** Task 4 previously assumed “approved layout rectangles” without identifying an artifact or making rectangle approval a gate. M7B now requires `docs/reports/m7b/layout-decision.md`, containing exact integer rectangles on the M5 1280×720 logical canvas and visibility/z-order rules. Task 1 creates the artifact and obtains approval; Task 4 remains blocked until it is approved. The 1024×576 and 1600×900 cases use the M5 letterbox transform, not independent metric layouts.
3. **Fixture mode side effects.** The plan already required a read-only fixture mode; this is strengthened with explicit no-network/no-hardware/no-serial behavior and before/after hashes (or verified absence) for protected runtime/configuration files.
4. **Object-state consumer contract.** M7B now mirrors the exact five-value M7A object-state enum and defines marker/distance rendering for each value. Parser/model test requirements cover all values and G1/G2/G3 legality.

## 5. Other statements from the reviews

- The second review's statement that M7 docs are “only in the archive” is true only if it refers to the original source archive or an external active checkout. The latest combined project ZIP supplied for this review already contains the M7 specs, plans and review report under `native-cpp/docs/`. The archive contains no `.git` metadata, so this check cannot prove the state of a separate live Git working tree.
- The old M2 `tracking` failure is historical. `TASKS_LOG.md` records that it became GREEN on the checked host build (M2, 26.11.2026), followed by full M2 38/38 and M4/M5 42/42 runs. The M6 Linux supplementary run records 26 passed and 1 skipped; it does not report a current tracking failure.
- The M7 plans already required fixture mode to be read-only; the correction makes the absence of configuration writes directly verifiable rather than changing the design intent.

## 6. Change boundary and remaining gates

Changed documents only:

- `docs/superpowers/specs/2026-11-30-m7a-robot-pose.md`
- `docs/superpowers/specs/2026-11-30-m7b-field-radar-view.md`
- `docs/superpowers/plans/2026-11-30-m7a-robot-pose.md`
- `docs/superpowers/plans/2026-11-30-m7b-field-radar-view.md`
- this report

Production `src/`, `tests/`, CMake files, M1–M6 specifications/plans/evidence, user calibration/configuration files and hardware were not changed or accessed.

**Implementation remains blocked** until the corrected M7A/M7B specifications and plans are approved and the required Gate 0A decisions are closed. In particular, coordinate convention, profile schema/identity, fusion filter/state model, uncertainty and freshness thresholds, and camera-observation input semantics are not user-approved yet. Gate 0B hardware/runtime items remain blocked until equipment and schematic/measurement evidence are available. M6 remains `SOFTWARE READINESS: BLOCKED` in the supplied archive.
