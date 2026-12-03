# Pi-owned Setup Session Policy — 2026-12-01

## Purpose

Windows `camera_ui` is a pre-match Setup Console only. The Pi must own the phase that decides whether setup mutations are accepted, and the decision must not rely on Windows remaining connected.

## Implemented pure state gate

`src/robot_pose/robot_setup_session.hpp/.cpp` adds `RobotSetupSession`, a host-testable policy component with distinct runtime phases:

- `Boot`
- `Setup`
- `MatchArmed`
- `MatchActive`
- `Fault`

This runtime phase is intentionally separate from `LocalizationPhase` (`NotInitialized`, `Localizing`, `Tracking`, `RelocalizationRequired`, `Ambiguous`, `Unavailable`, `Invalid`). Runtime phase answers “which operating stage is the robot in?”; localization phase answers “does Pi currently know the robot pose?”

## Rules enforced

- A validated, content-hash-sealed field profile and non-zero configuration revision are required to enter `Setup`.
- A committed profile can be accepted in `Setup` only if the caller's expected current revision matches and the new revision is strictly newer; the profile must validate and its canonical content hash must match.
- `arm_match()` requires the current configuration revision and field profile hash, then freezes configuration by moving to `MatchArmed`.
- Configuration writes, manual pose operations and pose-rate changes are rejected beginning at `MatchArmed`, not only after `MatchActive`.
- `activate_match()` moves to `MatchActive`; Windows may disconnect after this transition because the state gate lives in the Pi runtime layer.
- Only an explicit `finish_match()` returns the state to `Setup`.
- Fault state rejects writes; returning to Setup requires an explicit validated profile reload.
- Manual X/Y/Heading is a setup-only candidate; non-finite values, unnormalizable heading and reference points outside the playable polygon are rejected. Heading is normalized to the signed convention.
- Requested pose publication rates are restricted to the currently approved UI request set: 10, 20, 30 and 50 Hz. The component validates requests but does not schedule/publish data or claim that a rate was physically achieved.
- Physical robot pose is not stored in `RobotSetupSession` and cannot become the next boot pose.

## Deliberate limitations

This component is not a network protocol, config database, GUI or runtime process. It does not open ports, persist settings, issue ACK packets or call the EKF. The Pi Setup API will later wrap this state policy with request IDs, schema version, atomic configuration store and explicit ACK/reject. One Pi service must remain the sole owner of state transitions and profile writes.

## Tests

`robot_setup_session` verifies initial BOOT lock, sealed-profile entry, revision/hash compare-and-set, manual pose/rate setup-only behavior, outside-polygon refusal, MATCH_ARMED config lock, MATCH_ACTIVE independence from Windows, explicit match finish and fault recovery. It passes in the full CTest and the ASan+UBSan suite.
