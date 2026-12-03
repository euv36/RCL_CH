# M7 review and planning delivery — 2026-11-30

This bundle combines three separately supplied artifacts so that the resulting project snapshot is self-contained:

1. `RCL_CH-for-recording.zip` — project source archive and existing project documentation.
2. `RCL_M6_SOFTWARE_READINESS_NATIVE_2026-11-30.zip` — separate 26-file M6 Native readiness supplement, overlaid under `native-cpp/` without changing production source.
3. `RCL_M7_SPECIFICATION_DRAFTS_2026-11-30.zip` — original M7A/M7B drafts, corrected in this delivery.

## M7 documents

- `native-cpp/docs/superpowers/specs/2026-11-30-m7a-robot-pose.md`
- `native-cpp/docs/superpowers/specs/2026-11-30-m7b-field-radar-view.md`
- `native-cpp/docs/superpowers/plans/2026-11-30-m7a-robot-pose.md`
- `native-cpp/docs/superpowers/plans/2026-11-30-m7b-field-radar-view.md`
- `native-cpp/docs/reports/m7/2026-11-30-m7-review-verification.md`

## Review outcome

The supplied M6 Native report states `SOFTWARE READINESS: BLOCKED`, `WINDOWS UI BUILD/RUN VERIFIED: BLOCKED`, `DETECTION QUALITY: UNVERIFIED`, and `INDEPENDENT READINESS REVIEW: NOT PERFORMED`. Historical M4/M5 `42/42` results are not current M6 readiness evidence.

M7A/M7B remain DRAFT. The plans are planning artifacts only; no implementation, build, test, Pi, camera, I2C/GPIO, USB/serial or robot-load actions were performed.

## Change boundary

Only the two M7 specification drafts and new M7 planning/review documents were added/edited. Production `src/`, `tests/`, CMake files, M1–M6 specifications/plans and user runtime/calibration files were not edited by this M7 planning work.

## Subsequent clarification — I²C ownership

The user subsequently confirmed that the M7A I²C sensor data is acquired directly by Raspberry Pi. Pi is the I²C master/controller for the ADS7828, PCF8574 and MPU6050 path; Nano/USB `T_ENC` relay is not used for these samples. This closes the Pi-vs-Nano ownership choice only. Physical wiring, level shifting, channel mapping, scan timing, INDEX capture and runtime polling ownership remain unverified and are still Gate 0B items. The M7A spec and plan were updated; M7B and production code were not changed.


## Final implementation plans — 2026-12-01

The original M7A and M7B documents in this bundle were DRAFT plans. The controlling final plans are now:

- `native-cpp/docs/superpowers/plans/2026-12-01-m7a-robot-pose-final-plan.md`
- `native-cpp/docs/superpowers/plans/2026-12-01-m7b-robot-setup-field-map-final-plan.md`
- `native-cpp/docs/superpowers/plans/2026-12-01-m7c-autonomous-pi-mega-final-plan.md`
- `native-cpp/docs/superpowers/plans/2026-12-01-m7-master-implementation-plan.md`

M7C specification: `native-cpp/docs/superpowers/specs/2026-12-01-m7c-autonomous-pi-mega-interface.md`.
Decision register and delivery report are under `native-cpp/docs/reports/m7/`.

These final plans incorporate the later decisions: Windows is pre-match Setup Console only; Pi autonomously global-localizes at arbitrary cold start and after out-of-bounds return; W0–W3 encoder integration is deferred; Field Map replaces the old visible RADAR UI; future drive flows through a single Mega boundary. The earlier plans remain in the archive for historical traceability but are superseded.

## Final work plans — 2026-12-01

The archive now includes a controlling final implementation plan for each stage and a single M7 master plan:

- `native-cpp/docs/superpowers/plans/2026-12-01-m7a-robot-pose-final-plan.md`
- `native-cpp/docs/superpowers/plans/2026-12-01-m7b-robot-setup-field-map-final-plan.md`
- `native-cpp/docs/superpowers/plans/2026-12-01-m7c-autonomous-pi-mega-final-plan.md`
- `native-cpp/docs/superpowers/plans/2026-12-01-m7-master-implementation-plan.md`

These supersede the earlier M7A/M7B DRAFT plans retained in their original filenames. See `native-cpp/docs/reports/m7/2026-12-01-m7-final-decision-register.md` and `2026-12-01-m7-final-planning-delivery.md` for the integrated decisions, blockers and verification boundary.


## External review audit and corrections — 2026-12-01

The later review comments were independently checked against the exact supplied archive and source files. Confirmed CMake ownership, v1 localization phase/reason, M7C lifecycle separation and M7B RADAR/CTest migration issues were corrected. Claims describing an earlier M7A final-plan revision were marked stale. M6 remains BLOCKED in the supplied archive; any separate active-tree READY_FOR_HARDWARE claim is unverified without its report/build/review evidence. See `native-cpp/docs/reports/m7/2026-12-01-m7-review-audit-and-corrections.md`.
