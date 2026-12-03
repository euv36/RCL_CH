# M7C — Autonomous Pi Runtime and Future Mega Integration: Final Implementation Plan

> **Status:** USER APPROVED — IMPLEMENTATION IN PROGRESS (2026-12-01). Hardware, serial, firmware and robot actions remain separately gated.

## 1. Goal

Prepare stable Pi-side software boundaries so that autonomy and boundary safety can later send movement commands through one Mega adapter without changing EKF or Setup Console. Exact process owner, command units and wire protocol remain blocked pending actual `robot_core` and Mega firmware source.

## 2. Dependency order

- Phase 0 source/deployment audit may be prepared independently of M7A.
- M7A headless DTO, GlobalFieldLocalizer, localization lifecycle and `robot_pose` v1 contract are prerequisites for implementing `RobotState/PoseProvider` integration and any runtime adapter that consumes pose.
- M7B Setup Console is pre-match only and is not a prerequisite for the Pi match loop; the Pi-local configuration/match lock must operate without a Windows connection.
- No Phase 3 autonomy/runtime adapter may be implemented before the M7A API is frozen and the exact runtime owner is selected.

## 3. Independent state machines

Keep runtime/match phase, M7A localization phase and motion authorization as three separate state domains. Do not collapse them into one enum or serialize them under the same field: runtime phase controls setup/match writes, pose phase reports localization, and motion authorization gates each individual command.


| Domain | Canonical states | Owner |
|---|---|---|
| Pi runtime/match phase | `BOOT`, `SETUP`, `MATCH_ARMED`, `MATCH_ACTIVE`, `FAULT` | Pi runtime/configuration owner |
| Pose localization phase | `not_initialized`, `localizing`, `tracking`, `relocalization_required`, `ambiguous`, `unavailable`, `invalid` | M7A GlobalFieldLocalizer / lifecycle |
| Motion authorization | `INHIBITED`, `READY`, `SAFE_HOLD`, `TRANSPORT_FAULT` | Pi autonomy/safety/transport layer |

`RELOCALIZATION_REQUIRED` is a pose phase, not a match phase. `SAFE_HOLD` is a movement authorization state, not a pose phase. `MATCH_ACTIVE` can remain active while pose is relocalizing and motion is held.

## 4. Work breakdown

### Phase 0 — obtain source evidence

#### Task 0.1 — obtain actual `robot_core` source and deployment
- full repository snapshot/commit, CMake targets, entry points, systemd/launcher files, process flags and service dependencies;
- identify camera, IMU, I²C/GPIO and UART descriptor owners;
- map autonomy/tactics and existing movement command types;
- verify whether `camera_service` is launched with `--no-serial` when another process owns `/dev/serial0`.

**Acceptance:** a source-cited runtime ownership diagram and selected single Pi runtime owner. **BLOCKED** until supplied.

#### Task 0.2 — obtain current Mega firmware and physical interface evidence
- exact firmware source/commit and build environment;
- schematic, BOM, UART wiring/voltage levels, motor-driver channel mapping;
- actual watchdog/failsafe implementation and packet parsing;
- identify the Pi-side transport currently used, if any.

**Acceptance:** a verified protocol inventory, not inferred from old notes or the legacy `UniKostyl` sketch. **BLOCKED** until supplied.

### Phase 1 — stable software interfaces (host-only)

#### Task 1.1 — define RobotState/PoseProvider boundary
- consume M7A immutable pose status, localization phase, profile identity, source ages and uncertainty;
- expose current/invalid/relocalization-required state; no EKF internals;
- add fake provider tests for valid, stale, unavailable, ambiguous and profile mismatch.

#### Task 1.2 — define MotionIntent
- inspect the existing robot_core autonomy/motion model before choosing representation;
- choose documented body-frame units, coordinate sign, limits, duration/expiry and behavior/source ID;
- do not encode a UART packet or raw PWM assumptions in high-level autonomy.

#### Task 1.3 — define BoundarySafetySupervisor API
- inputs: RobotState, validated field profile, actual robot footprint/reference point, MotionIntent, measured braking/latency envelope;
- outputs: `ALLOW`, `LIMIT`, `REJECT`, `STOP_REQUIRED`, `SAFETY_UNKNOWN` plus reason;
- fail closed on missing/stale/ambiguous pose, profile mismatch, unknown footprint or braking data;
- separate center-to-boundary, body-edge clearance and uncertainty/braking margins;
- tests cover straight edge approach, corner approach with rotated footprint, uncertain pose, unknown profile, re-localization required and stale intent.

#### Task 1.4 — define DriveCommandSink
- accepts only supervisor-approved semantic drive command;
- includes sequence, creation time, expiry and explicit result (`accepted`, `rejected`, `fault`);
- fake sink allows host testing with no serial dependency;
- estimator never calls sink directly.

### Phase 2 — design one-owner Mega transport (after Phase 0)

#### Task 2.1 — derive packet mapping from actual firmware
- settle framing/version/capability negotiation, command IDs, wheel order, units, polarity, ranges and integrity check;
- settle sequence/lease, stale packet rejection, ACK/NACK, telemetry and timeout;
- settle short-write/partial-frame/reconnect behavior and shutdown/join semantics;
- specify Mega watchdog and outputs on missing/stale/invalid commands;
- one Pi process and one writer own `/dev/serial0`.

#### Task 2.2 — pure codec and transport-fault tests
- byte-exact fixtures generated from verified firmware contract;
- CRC/frame/parser tests, sequence, expiry, partial writes, disconnect/reconnect, malformed packets;
- no hardware/serial device in host tests.

**Acceptance:** protocol codec and fake transport reviewed; exact firmware correspondence documented. **BLOCKED** until Phase 0.

### Phase 3 — autonomy integration and movement interlock (after M7A API freeze; later authorized implementation)

#### Task 3.1 — connect global pose to controller gating (M7A prerequisite)
- after M7A is implemented and its `RobotPoseProvider`/localization phase contract is frozen, cold boot and post-out-of-bounds states deny ordinary motion until fresh global pose;
- no stale/last-known pose can authorize motion;
- if global localization is ambiguous/unavailable, enter approved safe hold; no search movement without separate policy.

#### Task 3.2 — implement BoundarySafetySupervisor in Pi command path
- only after robot footprint, reference origin and brake envelope are measured;
- predict swept footprint against playable polygon using pose uncertainty;
- constrain/reject command based on measured thresholds;
- boundary warnings in Windows are diagnostic, not the interlock.

#### Task 3.3 — connect DriveCommandSink to one MegaTransport
- only after firmware/transport audit and separate approval;
- preserve one serial owner; `camera_service` does not open UART if autonomy/Mega process owns it;
- no duplicate command publisher or second UART open.

### Phase 4 — bench and robot acceptance (separate permission)

- test with wheels mechanically lifted and robot secured;
- verify each wheel channel/order/polarity/limit;
- verify timeout, watchdog, disconnect, malformed command and safe output;
- measure braking and boundary approach response at controlled low speed;
- only then perform supervised field tests with ground-truth pose and explicit safe runbook.

## 5. Explicit deferred work

Physical W0–W3 integration (ADS7828, PCF8574, SIN/COS, INDEX, acquisition and wheel kinematics) is a later separate milestone. Current M7C may consume a future wheel-observation interface but does not implement its hardware source.

## 6. Acceptance criteria

- No direct estimator-to-motor/UART dependency.
- All movement passes through `MotionIntent` → BoundarySafetySupervisor → DriveCommandSink → single MegaTransport.
- Pi can operate with Windows disconnected.
- Invalid/ambiguous/relocalizing pose cannot authorize normal movement.
- Exact command protocol is traced to the current firmware source, not historical assumptions.
- Mega-side watchdog/safe outputs and actual brake envelope are measured before declaring safety accepted.

## 7. Authorization boundary

No UART, firmware, motor, Pi deployment or robot movement work without separate explicit user authorization and a safe runbook. This plan itself is not that authorization.
