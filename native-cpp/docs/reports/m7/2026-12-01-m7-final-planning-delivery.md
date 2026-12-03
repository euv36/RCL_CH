# M7 Final Planning Delivery — 2026-12-01

## Were final plans already present?

No. The supplied project archive contained two M7 implementation plans, both marked `PLAN DRAFT`: M7A Robot Pose and M7B Field Radar View. It did not contain a unified M7 master implementation plan or an M7C autonomous runtime/Mega integration plan. The two existing plans also predated the latest user clarifications (Windows pre-match only, autonomous Pi global relocalization, deferred W0–W3, and Field Map replacing the old RADAR UI).

## Created final planning set

1. `docs/superpowers/plans/2026-12-01-m7a-robot-pose-final-plan.md`
2. `docs/superpowers/plans/2026-12-01-m7b-robot-setup-field-map-final-plan.md`
3. `docs/superpowers/plans/2026-12-01-m7c-autonomous-pi-mega-final-plan.md`
4. `docs/superpowers/plans/2026-12-01-m7-master-implementation-plan.md`
5. Supporting M7C interface specification: `docs/superpowers/specs/2026-12-01-m7c-autonomous-pi-mega-interface.md`
6. Final decision register: `docs/reports/m7/2026-12-01-m7-final-decision-register.md`

The earlier M7A/M7B plans are retained unchanged in their original filenames for traceability and marked as superseded by the new final plans in the project delivery index.

## Decisions reflected

- Raspberry Pi is the autonomous match-time computer; Windows is pre-match Setup Console only.
- Startup at unknown X/Y/Heading and post-out-of-bounds return both require fresh autonomous camera global localization on Pi.
- No persisted physical pose is restored after reboot/repositioning.
- W0–W3 physical integration is deferred. Current plan uses camera metric observations and IMU heading support; IMU-only cannot provide XY translation DR.
- New Field Map replaces the old user-facing RADAR panel in `camera_ui`; legacy backend status fields are retained until their consumers are audited.
- Future chain is Pi autonomy → BoundarySafetySupervisor → DriveCommandSink → one MegaTransport owner → Arduino Mega → motor drivers.
- EKF is isolated from UART and motor control. Exact Mega protocol is not guessed because current `robot_core` and Mega firmware source are absent from this archive.

## Source evidence and blockers

The source archive has `camera_service` but does not include the current `robot_core` or Mega firmware tree. Current `camera_service` opens the camera before entering its frame/status loop and can optionally open `/dev/serial0`; it cannot be selected as the sole runtime owner by assumption. A concrete Pi runtime owner and Mega protocol require the missing source/deployment evidence.

The supplied M6 Native readiness report states `SOFTWARE READINESS: BLOCKED`; the Windows MSYS2 UCRT64 Release build/CTest and independent review are not demonstrated. This delivery does not change that status.

## Verification/change boundary

- Documentation/plans only; no production `src/`, `tests/`, CMake, firmware, calibration or runtime configuration changes.
- No CMake configure/build or CTest run.
- No Pi/SSH, camera, I²C/GPIO, USB/serial, `/dev/serial0`, Mega, motor or robot operation.
- The source archive did not include `SKILLS/project/writing-plans/SKILL.md` and `SKILLS/project/planning-and-task-breakdown/SKILL.md`. Existing plan style has been preserved; no claim is made that absent workflow instructions were executed.

## Status

The final planning set has been created and archived. It is still a plan set, not implementation approval. Review/approval and gate closure are required before execution.


## Independent review cross-check and corrections — 2026-12-01

All four user-supplied review texts were checked against this exact archive, source `src/CMakeLists.txt`, M6 report and task log. Some findings describe earlier plan revisions and do not apply to the current 2026-12-01 final plans: the final M7A plan already has explicit GlobalFieldLocalizer and localization-lifecycle tasks; the final M7B plan had no stale `radar_panel` CTest regex. Confirmed gaps were fixed: explicit CMake DTO/static target ownership and M7A→M7B link, current M7A spec wheel-scope/acceptance contradictions, `robot_pose.localization.phase`/`reason_code` contract and M7B mapping, M7C state-machine separation and execution dependencies, and RADAR test migration sequence. Full verdict is in `2026-12-01-m7-review-audit-and-corrections.md`.

M6 remains `SOFTWARE READINESS: BLOCKED` in the supplied archive. The claim that a different active tree has become `READY_FOR_HARDWARE` is not verifiable here: no .git metadata or newer M6 evidence was included. No code/build/test/hardware work was performed.


### Review verdict matrix

| Finding | Verdict against the supplied 2026-12-01 package | Action |
|---|---|---|
| No global localizer/re-localization tasks | Stale: explicit M7A Tasks 2.2/2.3 already existed | Cross-linked and rechecked |
| CMake target created only in deferred encoder task | Real omission in build-order detail | INTERFACE target in Task 1.2; STATIC target in Task 2.1 |
| W0–W3/INDEX/DR still required in current acceptance | Real contradiction in inherited M7A spec | Current DoD is camera+IMU; wheel work future-only |
| M7A v1 missing localization phase/reason | Real contract gap | Added phase/reason fields, enum and M7B mapping/tests |
| M7C lifecycle enum conflict | Real ambiguity | Split runtime, pose and motion-authorization state machines |
| M7B final CTest still runs removed `radar_panel` | Not a final-regression defect | Transitional-only during migration; final regex excludes it |
| M6 is already READY_FOR_HARDWARE in active tree | Unverifiable; supplied archive says BLOCKED | Kept BLOCKED; require current report/build/review evidence to change |
| Setup protocol has no task owner | Not a remaining issue in final M7B plan | Task 3.1 protocol contract; Task 3.2 persistence; Task 3.3 UI client |

Full point-by-point reasoning is in `2026-12-01-m7-review-audit-and-corrections.md`.
