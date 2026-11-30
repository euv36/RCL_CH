# M6 evidence index

This directory stores M6 readiness and acceptance evidence. It does not replace the approved specification or implementation plan.

## Status semantics

- `PASS`: the named check was actually executed and met its stated criterion.
- `FAIL`: the check was executed and failed.
- `UNVERIFIED`: required evidence does not exist or is insufficient.
- `NOT RUN`: the check was not executed; include the reason.
- `BLOCKED`: execution requires unavailable equipment, data, permission or environment.
- `N/A`: the metric is not applicable to this evidence category. It is not a numeric value.
- `NON-COMPARABLE`: before/after or run conditions differ enough that no performance conclusion is valid.

A host/x86 build, synthetic frames or fake-camera loopback cannot establish Pi ARM64 build, real camera or sustained Pi performance. The three scored runs are independent: store them separately and do not aggregate their FPS values to hide a failure.

## File naming

- `baseline-after/<slice-id>-baseline.md` and `baseline-after/<slice-id>-after.md`: one pair per measured optimization slice. A no-change disposition is recorded in the baseline report and software readiness report.
- `hardware-runs/run-01.md`, `hardware-runs/run-02.md`, `hardware-runs/run-03.md`: exactly three separate scored-run reports; each uses a fresh `camera_service` process and new metrics instance.
- `hardware-runs/summary.md`: verdict summary only; it must retain the individual run values and verdicts without replacing them with a cross-run average.
- `benchmark-readiness.md`: labelled dataset inventory and coverage.
- `software-readiness.md`: evidence matrix for Tasks 2–7. Its 2026-11-30 update section records the independent review and the superseding `READY_FOR_HARDWARE` software status.
- `change-summary.md`: exact scope of the M6 documentation/evidence changes and protected paths.
- `source-manifest.sha256`: sorted source/test/tool/build-input identities, excluding build outputs and user runtime/calibration data. Hashes are over LF-normalized text: five working-copy files with CRLF (`atomic_file_test.cpp`, `json_config_test.cpp`, `opencv_app_test.cpp`, `hsv_color_test.cpp`, `json.hpp`) are content-identical after normalization (verified 2026-11-30).
- `approved-inputs.sha256`: hashes of the approved M6 spec and plan at execution entry. The plan hash refers to the pre-execution text; the plan is a living document whose execution-progress updates are summarized in `change-summary.md`.
- `environment.txt` and `evidence/`: toolchain inventory, configure/build/CTest logs and the limited formatter smoke record. `evidence/windows-ucrt64-review/` holds the independent Windows UCRT64 Release configure/build/CTest logs (42/42 passed, 2026-11-30).
- `baseline-after/host-software-baseline.md`: source-reviewed timing boundaries and profile availability decision.
- `field-roi-fixture-diagnostic.json`: raw output of the limited three-frame ROI diagnostic.

## Templates

- `../../superpowers/templates/m6-baseline-after-report.md`
- `../../superpowers/templates/m6-hardware-scored-run.md`
