# M7B FIELD MAP Windows visual acceptance — 2026-12-04

Status: **PASS for the host renderer and HighGUI layout** at the requested sizes.

This record covers visual layout, resize/letterbox behavior, zoom, pan and fit-reset
only. It does not claim live Pi input, fixture-runtime behavior, pose correctness,
setup persistence or hardware acceptance. The profile is absent, so the renderer shows
the labeled 2026 preview only and no robot pose.

## Environment

- Windows 10 Pro 10.0.19045, 125% display scaling (`AppliedDPI=120`).
- MSYS2 UCRT64, GCC 16.2.0, CMake 4.5.1, Ninja 1.13.2, C++20, Release.
- OpenCV 5.0.0 with Qt6 GUI (Qt 6.12.0), libzmq 4.3.5.
- Active tree: `RoboFootball_native-cpp_gate_field_test_2026-11-23/native-cpp`.
- Build directory: `build-m7b-visual`, configured with
  `-G Ninja -DCMAKE_BUILD_TYPE=Release -DCAMERA_CPP_REQUIRE_RUNTIME_DEPS=ON -DCAMERA_CPP_WERROR=OFF`.
- Target `camera_ui` built PASS. Executable: `build-m7b-visual/src/camera_ui.exe`.

The source files used here match the merged `for-recording` tree at commit
`84d3f0d4a62cb5c58c593d8b701fd45d6a46ebb6`; this evidence directory is the only
addition made by the visual-acceptance pass.

Executable and source identity:

| File | SHA-256 |
|---|---|
| `build-m7b-visual/src/camera_ui.exe` | `3FD3689EA6E4AFB5EFA13C4A4063D9FE6DBE79F1795DD46FBBF68B28FCE4CB67` |
| `src/laptop/field_map_view.cpp` | `07E354FF327D0513319F7A6D0D3E1B8076029796A336BEE3F0EFB202250D2602` |
| `src/laptop/opencv_app.cpp` | `BF556AE0B06E7F3699B6915BBCF5BF5F5116CF817B3C8AB720682809CE33AD60` |
| `src/laptop/field_map_model.cpp` | `7028F586C5183285E57CD5C8EB56382DC43B0C712D18E055FC3054F29D592916` |
| `src/laptop/field_map_layout.cpp` | `BC0FC2CC6D635D85DD64A3498787206416090CB71D6A501362FFF63E70D6CD60` |

## Method

Temporary harnesses were built outside the repository against the same
`libcamera_laptop_app.a` and OpenCV libraries as `camera_ui`. No project source was
modified by the harnesses.

1. `field_map_dump` called `OpenCVApp::build_field_map_frame()`, saved the native
   960x720 frame, and saved 4:3 content centered inside 1024x576, 1280x720 and
   1600x900 canvases. The 16:9 formats therefore contain black side bars.
2. `field_map_window` opened the real `FIELD MAP` window with
   `WINDOW_NORMAL | WINDOW_KEEPRATIO` at each requested size, called
   `moveWindow(0, 0)`, installed the app's field-map mouse callback, displayed the
   frame and read `cv::getWindowImageRect`.
3. `app_run_field_map` started `OpenCVApp::run()` after `handle_key('d')`. Window
   enumeration confirmed that the real app loop created a separate `FIELD MAP`
   top-level window. Its screenshot was not used because the `Camera` window overlapped
   it.
4. `field_map_interaction` applied one wheel notch (`120 << 16`), a left-button drag
   from (480,360) to (540,420), and `F`, then compared the resulting frames with the
   base frame using `cv::norm(..., NORM_INF)`.

## Results

Actual HighGUI window measurements at 125% DPI:

| Requested | Window size | `getWindowImageRect` | Image geometry |
|---|---|---|---|
| 960x720 | 1218x947 | `37,64,886x665` | 4:3, centered |
| 1024x576 | 1298x767 | `165,64,694x521` | 4:3 content, black side bars |
| 1280x720 | 1618x947 | `197,64,886x665` | 4:3 content, black side bars |
| 1600x900 | 2018x1172 | `237,64,1126x845` | 4:3 content, black side bars |

Visual inspection:

- The field polygon, center line/circle, G1/G2 goals and labels, title, lifecycle
  state, profile ID/revision, `PI NOT CONFIRMED`, G1/G2/G3 `N/A` distances,
  camera/IMU `MISSING age=N/A`, preview warning, and fit/zoom help are legible at
  all four sizes.
- No label-label collision or text clipping was observed. 16:9 formats letterbox as
  intended with the 4:3 map centered.
- The profile is absent, so the frame is explicitly `FIELD PROFILE PREVIEW ONLY`;
  no robot pose, boundary clearance or `SAFETY UNKNOWN` values are fabricated.
- Cosmetic note: top profile text and bottom status text are drawn over the playable
  field, and the left field border passes between some words (for example
  `PROFILE | rcl...` and `G1 DIST | N/A`). Text remains readable; this is recorded as
  a non-blocking layout note, not a label collision or clipping failure.

Interaction evidence (`interaction.txt`):

- `base_vs_zoom=237` — one wheel notch changed the frame.
- `base_vs_pan=233` — drag changed the frame.
- `base_vs_fit=0` — `F` restored the fit-all frame exactly.

## Caveats

- The actual `camera_ui` top-row FIELD MAP button was not proven with synthetic mouse
  or keyboard input. The real app loop's window creation was proven through
  `handle_key('d')`; a manual click checklist remains open.
- This is not the fixture runtime. No fake live pose stream, no ACK/REJECT setup flow
  and no Pi connection were exercised.
- The absent-profile preview is intentionally static and shows no pose. Live Pi
  profile identity, pose freshness, zoom/pan under live data and hardware behavior
  remain unverified.
- 125% DPI affects the outer window size; the image rect remains 4:3 and the renderer
  content is unchanged by DPI.

## Evidence files

- `field_map_960x720.png` — native renderer frame.
- `field_map_1024x576.png`, `field_map_1280x720.png`, `field_map_1600x900.png` —
  letterboxed renderer frames.
- `highgui_960x720.png`, `highgui_1024x576.png`, `highgui_1280x720.png`,
  `highgui_1600x900.png` — actual HighGUI windows with Qt toolbar.
- `interaction_zoom.png`, `interaction_fit.png` — interaction results.
- `interaction.txt` — frame difference measurements.

## Verdict

**PASS for host FIELD MAP visual layout and HighGUI resize behavior** at 960x720,
1024x576, 1280x720 and 1600x900. Full M7B acceptance, fixture runtime, live Pi setup,
live pose and hardware acceptance are not claimed.
