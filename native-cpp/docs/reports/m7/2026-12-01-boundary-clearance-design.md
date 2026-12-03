# Boundary clearance geometry design — 2026-12-01

## Purpose

The reference point may remain inside the field while the robot body has already reached or crossed the playable boundary. Field Map and the future Pi-side safety supervisor therefore need separate geometry values rather than a single center-distance label.

## Input contract

- Validated `FieldGeometryProfile` with a simple playable polygon and an explicit boundary-line convention.
- `RobotFootprintProfile` with an explicitly supplied body polygon relative to the pose reference point.
- Footprint vertices use `robot_body_right_forward_cm_v1`: local `+X` points to robot right and local `+Y` points forward.
- Current `Pose2CmDeg` in the user's field convention.
- Optional position and heading sigma, approved multipliers, and an explicit additional margin.

No robot length/width is defaulted from the illustrative user image or competition maximum envelope.

## Heading transform

With field heading clockwise from field `+Y`, body-to-field transformation is:

\[
 x_f = x_r + x_b\cos\theta + y_b\sin\theta
\]
\[
 y_f = y_r - x_b\sin\theta + y_b\cos\theta
\]

Thus at heading 0° the body forward axis is field +Y; at +90° it is field +X (G1→G2).

## Returned quantities

1. `center_to_boundary_cm`: signed distance from robot reference point to closest playable boundary; positive inside, zero on boundary, negative outside.
2. `body_edge_clearance_cm`: signed minimum clearance from transformed body footprint to playable field; positive when fully inside, zero when touching/crossing, negative when fully outside without intersection.
3. `uncertainty_margin_cm`: position sigma × configured multiplier + maximum body-point displacement from heading sigma + explicit margin.
4. `conservative_clearance_cm`: body-edge clearance minus uncertainty margin, only when both position and heading uncertainty are available and valid.

The function does not emit `SAFE`, `WARN`, `STOP`, or `ALLOW`; no numeric warning thresholds or braking model have been approved. A missing footprint or uncertainty does not create a positive safety claim.

## Verification coverage

- centered robot;
- heading +90° transform under the custom convention;
- reference point still inside while body crosses the boundary;
- fully outside robot with signed negative distances;
- combined position/heading uncertainty buffer;
- missing uncertainty withholding conservative clearance;
- invalid frame, non-finite pose and invalid sigma fail closed.

`boundary_clearance` test is included in full CTest and the ASan+UBSan suite.

## Limitations

- It is 2D planar geometry. It assumes the footprint is a simple polygon and the field profile is already validated.
- It does not predict swept path, velocity, braking distance, compliance or actuator delay.
- It is not integrated into a drive command path and is not yet published in `robot_pose` status.
- The robot reference point, footprint polygon and uncertainty thresholds must be measured/approved before actual safety claims.
