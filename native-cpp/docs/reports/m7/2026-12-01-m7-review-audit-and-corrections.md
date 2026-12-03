# M7 External Review Audit and Confirmed Corrections — 2026-12-01

## Scope and source identity

Four separate review texts supplied by the user were evaluated. Repeated findings are cross-referenced instead of counted as separate defects.

Audited the supplied `RCL_M7_FINAL_WORK_PLANS_2026-12-01.zip` (SHA-256 `2eed562da9473af2c17c7a314116b2f15145a5f1377b363293362a9780217dc5`, matched its sidecar), the M7 final plans/specs inside it, the M6 readiness report, `TASKS_LOG.md`, current source CMake files, and the review comments supplied by the user. The archive contains no `.git` metadata. No separate current active checkout was supplied, so any claim about files outside this archive is marked unverified.

No build, CTest, Pi, camera, I²C/GPIO, serial, Mega, motor or robot operation was run.

## Review 1 — 5 alleged defects

1. **CMake target delayed until deferred encoder task — partly applicable, corrected.** The current final M7A plan did not clearly specify when/how the compiled `camera_robot_pose` target was created. It no longer relies on an encoder task, but had an omission. Fixed by creating `camera_robot_pose_types` INTERFACE in Task 1.2 and `camera_robot_pose` STATIC in the first compiled camera-observation task (Task 2.1). Subsequent active modules append to the existing target.
2. **No GlobalFieldLocalizer task — not applicable to the current final plan.** The supplied 2026-12-01 final M7A plan already contains Task 2.2 `GlobalFieldLocalizer` with file paths, hypothesis generation, ambiguity rejection and fixtures, plus Task 2.3 localization lifecycle. This criticism describes an earlier plan revision. No missing task was invented; the existing task was retained and cross-linked from the spec/master.
3. **Deferred Tasks 4/5 still executable — not applicable to the current final plan; underlying spec acceptance was defective.** The final 2026-12-01 M7A plan has no executable wheel Tasks 4/5. It reserves only an optional typed interface. However, the older M7A spec §§5, 8, 11 and 12 still required encoder acquisition/tests/hardware acceptance and DR. Corrected those spec sections: wheel hardware/kinematics/test evidence are explicitly future-only and not current M7A DoD.
4. **Encoder scenarios in Task 10/13/14 — stale for the final plan.** Those task numbers refer to the earlier M7A plan, not the current 2026-12-01 final plan. The final plan already excludes physical wheel acquisition. The spec’s old acceptance content was corrected as described above.
5. **M7B CTest `radar_panel` after removal — not present in the current final plan.** The final M7B plan did not contain the obsolete regex. The current baseline `src/CMakeLists.txt` does register `radar_panel`; the final plan now explicitly says to use it only during migration, remove its CMake test registration when the old UI test is retired, and run the new `field_map_*` suites afterward.

## Review 2 — M6 claim and plan issues

1. **Claim that M6 is `READY_FOR_HARDWARE` in an external active tree — not verifiable from supplied material, and contradicted by this archive.** In this archive `docs/reports/m6/software-readiness.md` line 10 states `SOFTWARE READINESS: BLOCKED`; lines 22–30 show Windows Release not run and independent review not performed. `TASKS_LOG.md` lines 273–284 also say Windows UCRT64 was not run and readiness is BLOCKED. The historical 42/42 entries are in M4/M5 sections, not M6. There is no `.git` metadata or a newer M6 report in the supplied archive. Therefore M6 remains BLOCKED in this package; an external active-tree update would need its exact report, build logs and independent review evidence before changing the status.
2. **CMake target issue — confirmed as an omission in the final plan; corrected.** See Review 1 item 1.
3. **W0–W3 in current typed task — partially applicable.** The final plan already says interface only/future. Clarified that it is an optional header-level seam and must not introduce current per-wheel sensor DTOs, readers or hardware CMake targets. The current v1 JSON omits per-wheel encoder data.
4. **M7B dependency on absent CMake DTO target — confirmed omission, corrected.** M7A Task 1.2 now creates `camera_robot_pose_types` INTERFACE. M7B Task 1.1 links `camera_laptop_status` PUBLIC to it and consumes its public include paths. No duplicate DTO or unimplemented target is assumed.
5. **`radar_panel` regression command — not present in current final plan; migration instructions added.** The baseline test exists in the source CMake and is retained only until UI migration; final tests switch to `field_map_model`, `field_map_layout`, `field_map_view` and relevant existing status/app/layout tests.
6. **M7C runtime/lifecycle names — confirmed conceptual ambiguity, corrected.** Runtime/match phase, pose localization phase and motion authorization are now three independent state machines with explicit mapping tables in M7C and master plan.
7. **M7C integration order — clarified.** Source/deployment audit may precede M7A, but all pose-consuming runtime integration is explicitly gated on the frozen/implemented M7A API and a selected runtime owner.

## Review 3 — five major concerns and minors

1. **Global localizer / lifecycle tasks absent — not applicable to current final M7A plan.** Task 2.2 and Task 2.3 exist with source/test paths and explicit behavior. Verified at lines 124–161 of the supplied final M7A plan.
2. **`camera_robot_pose` target created in deferred Task 4 — no longer applicable but target timing was underspecified.** Corrected by defining header-only DTO target in Task 1.2 and compiled static target in active camera-observation Task 2.1.
3. **Encoder/INDEX/DR acceptance contradiction — confirmed in old spec, corrected.** Current M7A spec DoD now covers camera+IMU only. Per-wheel acquisition/INDEX/kinematics/DR test groups are future milestone only. Current `robot_pose` v1 JSON has no W0–W3 channel objects.
4. **M7A v1 lifecycle/reason absent while M7B needs it — confirmed, corrected.** `robot_pose.localization.phase` and nullable `localization.reason_code` are now part of the v1 proposal; M7B has an exact phase-to-label table. Overall pose `state` remains a separate valid/degraded/unavailable/invalid field.
5. **M7C lifecycle conflict — confirmed, corrected.** Separate runtime, pose and control state machines and mapping table added.
6. **Master MPU6050 availability — clarified.** MPU6050 is an intended auxiliary source but its physical mounting/DMP/reader remain unverified until Gate B. Host-side pure normalization is possible without pretending hardware evidence exists.
7. **M7B object-state section reference — confirmed and corrected.** Object-state wire enum is in M7A §9.4; G1/G2/G3 applicability is §9.5. M7B now cites those separately.
8. **EST/ESTIMATED terminology — standardized.** Robot pose marker label is `EST`; object states retain the exact lowercase wire enum and UI labels are not wire enums.
9. **Serializer boundary — clarified.** M7A `robot_pose` serializer remains additive to M1/M4 root fields; the Pi status-builder adapter is a separate integration task and does not change estimator core dependency.
10. **Missing workflow skills — confirmed limitation.** The referenced `SKILLS/project/writing-plans/SKILL.md` and `planning-and-task-breakdown/SKILL.md` are not in the supplied archive. Existing plan structure is preserved; no claim is made that absent skill files were executed.


## Review 4 — repeated critical findings and additional minor points

This fourth supplied review largely repeats findings already assessed above. Its claims were checked against the **2026-12-01 final plans/specs**, not inferred from the older 2026-11-30 drafts.

1. **Global localizer/re-localization work breakdown — not a remaining defect.** M7A final plan Task 2.2 creates `global_field_localizer.hpp/.cpp` and a dedicated hypothesis/ambiguity test; Task 2.3 creates `localization_lifecycle.hpp/.cpp` and tests cold boot and post-out-of-bounds re-entry. This reviewer finding would have been valid for an earlier plan version, but is stale for the final 2026-12-01 plan.
2. **CMake target creation — real omission, corrected.** The final plan now has a specific header-only `camera_robot_pose_types` INTERFACE target in M7A Task 1.2 and creates `camera_robot_pose` STATIC in Task 2.1, the first active compiled module. The deferred wheel milestone is not involved.
3. **Encoder/INDEX/DR acceptance — real contradiction in the inherited M7A spec, corrected.** Current M7A §5.1, §8/§9 and §11–§12 distinguish future encoder requirements from present DoD. No current per-wheel payload, ADS7828/PCF8574 reader, INDEX test, wheel kinematics or encoder-derived DR acceptance remains. The typed optional interface is only an extension seam.
4. **Lifecycle/reason in M7A v1 — real contract gap, corrected.** `robot_pose.localization.phase` and nullable `robot_pose.localization.reason_code` are explicit in M7A §9.3, the example payload and M7A Task 4.1. M7B Task 1.1 parses both and tests every phase. It does not invent display state from the overall `state` alone.
5. **M7C lifecycle enum conflict — real ambiguity, corrected.** M7C now has separate runtime/match, localization and motion-authorization state machines. The master plan carries the same canonical sets and explains the mapping.
6. **M7B tests still mentioning `radar_panel` — not a final verification defect.** The final plan names the baseline test only as a temporary migration test while the legacy target exists. After migrating/removing the old RADAR UI it removes that UI-only test registration and uses the new `field_map_*` suites. The final targeted CTest regex excludes `radar_panel`.
7. **M7B object-state cross-reference — checked.** The five-value object-state enum is M7A §9.4; G1/G2/G3 applicability is §9.5. M7B references those sections explicitly.
8. **M7B DR fixtures — checked.** Current fixtures cover camera/IMU states and explicitly mark translational DR as future-only until a real odometry input exists.
9. **Master MPU6050 claim — checked.** Master plan now labels MPU6050 as an intended auxiliary heading source whose physical mounting, DMP and Pi reader are unverified until Gate B.
10. **Setup protocol ownership — resolved at planning level.** M7B Task 3.1 owns the versioned setup-control protocol definition and pure contract tests using a fake Pi endpoint; Task 3.2 owns Pi-side persistence after runtime-owner audit; Task 3.3 owns the Windows client. It is not left solely to a blocked M7C phase.
11. **Serializer boundary — clarified.** M7A has a pure serializer to a `robot_pose` JSON value and a separate thin publisher adapter that attaches one top-level field to M1/M4 status. The estimator/serializer core does not depend on `StatusBuilder`.
12. **SETUP/MATCH_ARMED lock — corrected across the package.** Config/manual pose/rate writes are accepted only in `SETUP`; once Pi enters `MATCH_ARMED` (snapshot locked), and in `MATCH_ACTIVE`, all such mutations are rejected.

No additional uncorrected Important finding from this fourth review was confirmed against the current final package.

## Additional cross-document inconsistency found during the independent pass

- M7C correctly defined the immutable configuration lock at `MATCH_ARMED`, but older M7A/M7B wording sometimes described manual/config writes as blocked only after `MATCH_ACTIVE`. That leaves a gap between arming and match start. Corrected across M7A spec/plan, M7B spec/plan and the master plan: all setup mutations/manual pose/rate changes are accepted only in `SETUP` and rejected from `MATCH_ARMED` onward; `MATCH_ACTIVE` remains locked as well.

## Verified CMake/source facts

- Existing `src/CMakeLists.txt` has `camera_common` STATIC.
- Existing `camera_laptop_status` STATIC links `camera_warnings` and `camera_common`; its public header include dirs include `src`.
- Existing tests include CTest names `status_panel_client`, `opencv_app`, `layout_smoke`, and legacy `radar_panel`.
- The new M7A plan defines `camera_robot_pose_types` (INTERFACE) before M7B and `camera_robot_pose` (STATIC) at first active compiled camera observation module; the M7B plan adds the DTO link to `camera_laptop_status`.

## Final disposition

- M6: **BLOCKED in supplied archive**; separate external active-tree READY_FOR_HARDWARE claim is unverified.
- Review 1 and Review 3 several alleged defects refer to an earlier M7 plan revision; they are not present in the current final plan, though related M7A spec/acceptance inconsistencies were real and corrected.
- Confirmed remaining planning gaps (CMake ownership, v1 localization phase/reason, M7C state separation, source dependency order, M7B migration test plan) are corrected in current specs/plans.
- No production code, CMake, tests or hardware were changed/run by this documentation correction. The only added project file is this audit report; the other changes are documentation/plans/specifications.
