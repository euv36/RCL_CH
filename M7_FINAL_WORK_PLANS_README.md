# M7 Final Work Plans — 2026-12-01

Start with `native-cpp/docs/superpowers/plans/2026-12-01-m7-master-implementation-plan.md` for the integrated M7A→M7B→M7C sequence.

Individual final plans:

- M7A: `native-cpp/docs/superpowers/plans/2026-12-01-m7a-robot-pose-final-plan.md`
- M7B: `native-cpp/docs/superpowers/plans/2026-12-01-m7b-robot-setup-field-map-final-plan.md`
- M7C: `native-cpp/docs/superpowers/plans/2026-12-01-m7c-autonomous-pi-mega-final-plan.md`

Supporting documents:

- M7C interface specification: `native-cpp/docs/superpowers/specs/2026-12-01-m7c-autonomous-pi-mega-interface.md`
- Decision register: `native-cpp/docs/reports/m7/2026-12-01-m7-final-decision-register.md`
- Delivery report: `native-cpp/docs/reports/m7/2026-12-01-m7-final-planning-delivery.md`

Key model: Pi is autonomous during the match; Windows is pre-match only; Pi globally re-localizes after cold boot and unknown out-of-bounds return; wheel encoders are deferred; the Field Map replaces the old RADAR UI; future Pi drive commands pass through a separate safety boundary to one Mega transport owner.

All documents remain planning artifacts and require review/approval before implementation. No production code, CMake, tests or runtime configuration is changed by this package.


## Review audit

`RCL_CH-for-recording/native-cpp/docs/reports/m7/2026-12-01-m7-review-audit-and-corrections.md` records which external review findings were valid, stale, unsupported or corrected. The archive M6 status remains BLOCKED; external active-tree claims were not verifiable from the supplied source.
