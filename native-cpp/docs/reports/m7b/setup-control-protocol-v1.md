# M7B Setup Control Protocol v1 — host contract

**Status:** Implemented as pure DTO/parser/validator; no live service/client binding.

## Request envelope

```json
{
  "protocol_version": 1,
  "request_id": "setup-0001",
  "command": "set_initial_point",
  "expected_configuration_revision": 4,
  "profile_identity": {
    "profile_id": "field-A",
    "revision": "rev-4",
    "content_sha256": "<64 lowercase hex characters>"
  },
  "calibration_id": "camera-cal-3",
  "payload": {"x_cm": 0.0, "y_cm": -40.0}
}
```

`request_id` is the correlation/idempotency key. `expected_configuration_revision` is the optimistic concurrency guard that the Pi owner must check. Exact profile identity is required for validate/commit and manual pose/rate requests. `read_configuration` may omit profile identity and uses an empty payload.

## Allowed commands

| Command | Payload | Semantics |
|---|---|---|
| `read_configuration` | `{}` | Read current Pi-owned configuration/status |
| `validate_configuration` | Non-empty configuration object | Validate without committing |
| `commit_configuration` | Non-empty configuration object | Commit atomically on Pi after revision/profile/lifecycle checks |
| `set_initial_point` | Exactly finite `x_cm`, `y_cm` | Change XY only; preserve current heading |
| `set_initial_pose` | Exactly finite `x_cm`, `y_cm`, `heading_deg` in [-180,180] | Setup-only full initial pose correction |
| `set_pose_rate` | Exactly integer `rate_hz` = 10/20/30/50 | Request pose publication rate |

Unknown commands and unknown keys in manual-pose/rate payloads reject. No drive, motor, wheel, or match-time movement command exists in this protocol.

## Response envelope

```json
{
  "protocol_version": 1,
  "request_id": "setup-0001",
  "status": "ACK",
  "configuration_revision": 5,
  "configuration_content_sha256": "<64 lowercase hex characters>",
  "runtime_phase": "setup",
  "reason_code": null,
  "payload": {"committed": true}
}
```

ACK requires the committed configuration revision and content hash and must not carry a rejection reason. REJECT requires a stable `reason_code` and reports the Pi runtime phase. The Windows UI must not display `SAVED` before a matching ACK.

## Runtime responsibilities not implemented here

- Single Pi owner/process selection after the `robot_core`/deployment audit.
- Actual stale-revision comparison and duplicate-request idempotency cache.
- Pi lifecycle enforcement: writes/manual pose accepted only in `SETUP`, rejected from `MATCH_ARMED` onward.
- Atomic config commit/rollback and ACK after durable commit.
- Network transport, Windows client pending/timeout/disconnect UI, and live acceptance.
