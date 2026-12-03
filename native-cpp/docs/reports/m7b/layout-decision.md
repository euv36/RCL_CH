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

At the time of the 2026-12-03 decision, pure model/layout tests passed, while the OpenCV renderer, actual HighGUI resize behavior, mouse coordinates and screenshots remained unverified because OpenCV development headers and libzmq were unavailable in that host environment. The 2026-12-04 visual acceptance below closes that review at 1024×576, 1280×720 and 1600×900.

## Visual acceptance — 2026-12-04

Windows UCRT64, GCC 16.2.0, OpenCV 5.0.0 Qt6: **PASS** for the host renderer and HighGUI layout.

- Checked the native 960×720 frame and actual `FIELD MAP` windows at 960×720, 1024×576, 1280×720 and 1600×900. All image rects remained 4:3 and centered; 16:9 requests letterboxed with black side bars.
- Field geometry, goals, labels, preview marker, profile identity `[PI NOT CONFIRMED]`, `N/A` distances, missing camera/IMU status and fit/zoom help were legible with no label collision or text clipping.
- Wheel zoom, drag pan and `F` fit reset were verified against the renderer frame (`base_vs_zoom=237`, `base_vs_pan=233`, `base_vs_fit=0`).
- Cosmetic note: top and bottom overlays are drawn over the playable field, and the left field border passes between some words. Text remains readable; no layout change is required by this review.
- The absent-profile preview remains preview-only with no pose. Live Pi input, fixture runtime, setup ACK/REJECT and hardware remain unverified. A synthetic click on the actual `camera_ui` top-row button was not proven; the real app loop created the window through `handle_key('d')`, so a manual click checklist remains open.

Evidence: `evidence/windows-visual-2026-12-04/README.md` and the screenshots in that directory.
