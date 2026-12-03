# M7B Field Map layout decision — 2026-12-03

## Scope

This is the initial host implementation layout, not a visual Windows acceptance record. The current M5 `Camera` main canvas remains 1280×720 and is not rearranged. The legacy OpenCV RADAR was a separate auxiliary window; the new FIELD MAP replaces that window rather than adding a second map pane to the main canvas. The separate SDL2/ImGui `camera_laptop_ui` remains untouched.

## Initial Field Map window

- Window title: `FIELD MAP`.
- Initial client image: 960×720 (4:3), resizable with aspect ratio preserved.
- Entire image is the map viewport. World coordinates remain in centimetres; screen transform is display-only.
- Fit-all uses a 36 px margin around the playable polygon plus goal depth.
- World X increases from G1 toward G2 (right on screen); world +Y is up on screen.
- Heading: 0° points +Y; +90° points +X; clockwise-positive, normalized `[-180°, 180°)`.
- Mouse wheel: anchored zoom, factor 1.12 per wheel notch, clamped by the pure layout function.
- Left-button drag: pan.
- `F`: return to fit-all.
- Full field and goal depth are included in fit bounds; fit-all is always available to recover the entire field.

## Status overlays

- Top: FIELD MAP title, lifecycle/pose state, optional reason, profile ID/revision and whether Pi confirms the exact profile identity.
- Bottom: G1/G2/G3 distances, source state/age, uncertainty, center-to-boundary distance, body/conservative clearance or `SAFETY UNKNOWN`.
- No exact body footprint is drawn unless a validated footprint profile is provided.

## Profile behavior

- If a valid read-only local `field_geometry_profile.json` exists, the map renders that profile but labels it `PI NOT CONFIRMED` until incoming `robot_pose` matches profile ID, revision and content hash exactly.
- If no profile exists, a standard 2026 field geometry preview (219×158 cm, 60 cm goals) is shown with `PREVIEW` label. The preview does not accept or render robot pose and does not claim that the local +Y physical side or boundary-line convention is calibrated.
- Preview geometry is not written to user config or Pi.

## Verification status

Pure model/layout tests passed. OpenCV renderer, actual HighGUI resize behavior, mouse coordinates and screenshots remain unverified because OpenCV development headers and libzmq are unavailable in this host environment. Before visual acceptance, run on the Windows OpenCV target at 1024×576, 1280×720 and 1600×900, verify letterbox behavior, ensure labels do not collide, and inspect screenshot evidence. Adjust this proposal only after that review.
