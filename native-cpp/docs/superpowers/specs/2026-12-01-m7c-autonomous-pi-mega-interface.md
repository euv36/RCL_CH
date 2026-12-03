# M7C — Autonomous Pi Runtime, Boundary Safety and Mega Drive Interface

**Status:** DRAFT — architectural specification for future integration. No serial/motor/firmware work authorized.
**Date:** 2026-12-01
**Dependencies:** M7A autonomous pose/relocalization; M7B pre-match setup/configuration; actual `robot_core` and Mega firmware sources.

## 1. Goal

Define the stable boundary between Pi autonomy and Arduino Mega so the later motor integration does not require rewriting M7A localization or M7B Setup Console. The Raspberry Pi remains the sole high-level robot computer. It computes pose, chooses behavior and forms commands. Mega receives validated low-level commands and drives the motor controllers.

## 2. Target chain

```text
Camera + IMU (+ future wheel odometry)
              │
              ▼
     Global Localizer / EKF
              │ RobotState
              ▼
       Pi Autonomy / Tactics
              │ MotionIntent
              ▼
   BoundarySafetySupervisor
              │ approved DriveIntent
              ▼
        DriveCommandSink
              │
    Single-owner MegaTransport
              │ UART (future)
              ▼
         Arduino Mega
              │
        Motor Drivers
```

Windows Setup Console is not part of this chain and can be shut down before the match.

## 3. Separation of responsibilities

- `RobotPoseProvider`: field pose, lifecycle, uncertainty, profile identity and reason codes; no motor/serial API.
- `AutonomyController`: consumes RobotState and emits a semantic `MotionIntent`; does not know UART packet bytes.
- `BoundarySafetySupervisor`: checks current pose, field profile, robot footprint, uncertainty, intent and measured braking envelope; fails closed when safety inputs are unknown.
- `DriveCommandSink`: accepts only a validated and safety-approved semantic command; no estimator internals.
- `MegaTransport`: sole adapter that serializes approved commands for the actual Mega firmware and owns the one UART descriptor.
- Arduino Mega: validates command freshness/integrity, executes low-level motor control and applies independent watchdog/safe-output behavior.

The EKF is never permitted to send motor commands or open `/dev/serial0`.

## 4. Boundary safety contract

Separate three metrics:
1. center/reference-point distance to the playable boundary;
2. body-edge clearance using measured robot footprint and robot-frame origin;
3. conservative clearance after pose uncertainty and braking margin.

The supervisor returns `ALLOW`, `LIMIT`, `REJECT`, `STOP_REQUIRED` or `SAFETY_UNKNOWN`, with a reason. Missing/stale/ambiguous pose, profile mismatch, unknown footprint or unmeasured braking envelope must not produce `SAFE` or unbounded motion. Actual numerical thresholds are measured later, not guessed.

The UI warning in M7B is diagnostic only. The real motion gate must execute on Pi before a command reaches Mega.

## 5. Re-localization and movement interlock

- Cold boot: no previous pose restore; Pi global localizer must initialize first.
- Boundary exit/unknown relocation: invalidate the old current pose and require global re-localization.
- During `relocalization_required`, `ambiguous` or `unavailable`, ordinary movement commands are rejected or mapped to an explicitly approved safe hold.
- After re-entry, a fresh global pose must pass profile/uncertainty/safety gates before autonomy resumes.
- Automatic search motion/rotation while localization is unavailable is not assumed; that requires separate safety design.

## 6. Future WheelOdometrySource

W0–W3 integration is deferred. This specification reserves an optional wheel-odometry input to the pose/robot-state interface, but there are no ADS7828/PCF8574 readers, wheel kinematics or DR claims in the current M7 implementation. Later addition must not alter consumers of `RobotPoseProvider`.

## 7. Pi→Mega protocol boundary

The exact protocol is intentionally unspecified until the actual current `robot_core`, Mega firmware, wiring diagram and deployment files are provided. Do not rely on old `T_DRIVE`/`T_STOP` notes or the legacy text sketch as proof of the current protocol.

The future reviewed protocol must settle:
- framing/version and capability handshake;
- command IDs and units;
- four-wheel ordering, polarity and limits;
- sequence IDs, command expiry/lease and stale-command rejection;
- CRC/checksum and partial-write recovery;
- ACK/NACK, telemetry and timeout behavior;
- loss-of-link behavior and Mega-side watchdog;
- safe motor outputs on timeout, malformed command, Pi restart or UART disconnect;
- one and only one Pi process owning the UART.

`camera_service` must not compete with the Mega owner; preserve `--no-serial` where another process owns the UART. Actual runtime owner remains unselected because the supplied archive lacks current `robot_core` source.

## 8. Independent runtime, pose and motion-authorization states

Do not combine the Pi match/runtime phase with the M7A pose-localization phase. They are separate state machines with separate owners and transition rules.

### 8.1 Pi runtime/match phase (owned locally by Pi)

Canonical values:
- `BOOT` — process/runtime starting; no match command is authorized.
- `SETUP` — pre-match configuration/manual pose/rate operations may be accepted after validation.
- `MATCH_ARMED` — immutable match snapshot is locked; waiting for match start; setup mutations are rejected.
- `MATCH_ACTIVE` — match runtime is active; Windows may be disconnected; no setup mutations are accepted.
- `FAULT` — unrecoverable runtime/service fault; motion remains inhibited.

`RELOCALIZATION_REQUIRED` is **not** a match/runtime phase. It belongs to M7A localization phase. `SAFE_HOLD` is **not** a match/runtime phase; it is a motion-authorization/control state.

### 8.2 Pose-localization phase (owned by M7A)

The `robot_pose.localization.phase` wire enum is: `not_initialized`, `localizing`, `tracking`, `relocalization_required`, `ambiguous`, `unavailable`, `invalid`. Overall pose state (`valid`, `degraded`, `unavailable`, `invalid`) remains a separate quality field. See M7A §9 and M7B UI mapping.

### 8.3 Motion authorization state (owned by Pi safety/control layer)

Canonical values:
- `INHIBITED` — no normal drive command may be sent (BOOT, SETUP, MATCH_ARMED, missing pose or incomplete safety inputs).
- `READY` — runtime is MATCH_ACTIVE, M7A phase is tracking, pose/profile/freshness are acceptable and BoundarySafetySupervisor approves a specific MotionIntent.
- `SAFE_HOLD` — normal motion is withheld during re-localization, ambiguous/unavailable pose, boundary-risk denial or unverified safety-critical data.
- `TRANSPORT_FAULT` — Mega transport or watchdog/command acknowledgement is faulty; no new ordinary command is issued.

### 8.4 Mapping and transitions

| Pi runtime phase | M7A localization phase | Motion authorization | Meaning |
|---|---|---|---|
| `BOOT` | `not_initialized` | `INHIBITED` | Start from unknown physical pose; never restore old pose |
| `SETUP` | any M7A phase | `INHIBITED` | Configure/validate; manual setup correction is allowed only here |
| `MATCH_ARMED` | `tracking` or still localizing | `INHIBITED` | Config locked; no ordinary motion before match start and safety pass |
| `MATCH_ACTIVE` | `tracking` + overall `valid` | `READY` only per-intent after safety supervisor allows | Autonomous match operation; Windows may be absent |
| `MATCH_ACTIVE` | `relocalization_required`, `ambiguous`, `unavailable` or `invalid` | `SAFE_HOLD` | Pi continues global localization; stale/last-known pose cannot authorize motion |
| `MATCH_ACTIVE` | `tracking` + `degraded` | `INHIBITED` or `SAFE_HOLD` until approved quality policy permits a specific command | Do not infer motion permission from lifecycle alone |
| any | any | `TRANSPORT_FAULT` | Mega link/watchdog/fault handling inhibits normal commands |
| `FAULT` | any | `INHIBITED` / `TRANSPORT_FAULT` | Runtime fault; explicit recovery required |

On relocalization success, motion does not resume just because M7A returns `tracking`; Pi rechecks pose freshness, profile identity, uncertainty, field clearance and the requested MotionIntent. Setup API writes are accepted only in `SETUP`; `MATCH_ARMED` and `MATCH_ACTIVE` reject them. Windows connectivity never controls the Pi phase.

## 9. Acceptance

Host/fake tests first; firmware and hardware tests are separate later gates. The software boundary is accepted when pose/autonomy/safety/drive interfaces are independently testable, no estimator-to-UART dependency exists, all movement goes through one sink, and missing/ambiguous localization fails closed. Hardware acceptance additionally requires actual Mega firmware source, one UART owner, verified watchdog/safe outputs, lifted-wheel tests, braking measurements and explicit permission.

## 10. Non-goals

No current motor implementation, Mega firmware changes, serial packet selection, W0–W3 integration, Pi deployment or robot movement is included or authorized by this specification.
