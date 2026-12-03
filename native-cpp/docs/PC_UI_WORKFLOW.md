# Windows UI + Raspberry Pi camera service

## Target topology

The graphical application (`camera_ui`) runs natively on the Windows PC. The
Raspberry Pi runs only `camera_service` and keeps camera capture, robot-side
vision/tracking and the optional Arduino serial link.

| Direction | Port | ZeroMQ roles | Payload |
|---|---:|---|---|
| Pi -> PC | 5555 | Pi PUB binds; PC SUB connects | multipart JPEG + status JSON |
| PC -> Pi | 5557 | PC PUB binds; Pi SUB connects | gate RGB + LAB thresholds + role |
| PC -> Pi | 5559 | PC PUB binds; Pi SUB connects | CAM SET JSON command |

Do not run the GUI through PuTTY X11 forwarding. X11 forwards every window draw
and mouse event over SSH and is much slower than running the UI on Windows.

## Raspberry Pi startup

The PC and Pi must be mutually reachable on the relevant network. Determine the
Windows PC address from `ipconfig`; the value passed as `--laptop-ip` is the PC
address, not the Pi address. The Pi SSH login banner showed `10.90.163.120` as
the connecting client, but confirm that address with `ipconfig` before using it.

Start the service on Pi (replace the example PC address with the Windows PC's
actual reachable address):

```bash
cd ~/camera_work/camera_pi4_package/camera_cpp
./build/src/camera_service \
  --device /dev/video0 \
  --laptop-ip 10.90.163.120 \
  --no-serial
```

For a robot run, omit `--no-serial` only after separately confirming the
correct UART and robot-safe state. The service binds video/status TCP 5555 on
the Pi and connects its command SUB sockets to the PC at TCP 5557 and 5559.

## Saved gate configuration

`saved_gates.json` is user data and is intentionally excluded from the source
update archive. Extracting the update over the Pi project therefore does not
replace the calibration already stored on the Pi. The Windows GUI also needs a
local `saved_gates.json` if you want the existing gate colors/thresholds to be
shown immediately: copy the Pi file to the Windows project root with WinSCP
before starting `camera_ui`. Otherwise, select each gate in the live preview and
use `SAVE G1`, `SAVE G2` or `SAVE G3`; the GUI will save locally and transmit the
RGB/LAB settings to Pi.

## Windows firewall

Allow inbound TCP connections to the Windows `camera_ui.exe` (or create inbound
Private-network rules for TCP ports 5557 and 5559). These are the PC-side PUB
endpoints. The Pi connects outward to them. The video connection is the reverse:
the PC connects outward to Pi TCP 5555.

From an elevated PowerShell window, the two Private-profile rules can be added
with:

```powershell
New-NetFirewallRule -DisplayName "Camera UI ZMQ colors 5557" -Direction Inbound -Action Allow -Protocol TCP -LocalPort 5557 -Profile Private
New-NetFirewallRule -DisplayName "Camera UI ZMQ CAM SET 5559" -Direction Inbound -Action Allow -Protocol TCP -LocalPort 5559 -Profile Private
```

Only do this on a network profile you trust. If the active Windows network is
Public, do not broaden the rules to Public; change the trusted network profile
or use an application-specific allow rule instead.

## Windows build (recommended: MSYS2 UCRT64)

Build `camera_ui` natively on Windows with a single consistent compiler/toolchain
and matching OpenCV + libzmq development packages. The currently documented
MSYS2 packages are available in the UCRT64 repository. Install MSYS2, open the
**MSYS2 UCRT64** terminal (not the plain MSYS or MinGW64 terminal), update it,
and install the dependencies:

```bash
pacman -Syu
pacman -S --needed \
  mingw-w64-ucrt-x86_64-gcc \
  mingw-w64-ucrt-x86_64-cmake \
  mingw-w64-ucrt-x86_64-make \
  mingw-w64-ucrt-x86_64-pkgconf \
  mingw-w64-ucrt-x86_64-opencv \
  mingw-w64-ucrt-x86_64-zeromq
```

Close/reopen the UCRT64 terminal if the update requests it. From that terminal,
open the project folder and set the dependency prefix before configuring:

```bash
export CAMERA_CPP_TOOLCHAIN_PREFIX=C:/msys64/ucrt64
cmake --preset windows-release
cmake --build --preset windows-release --target camera_ui --parallel 2
```

The `windows-release` preset uses MinGW Makefiles. Keep GCC, CMake, OpenCV,
libzmq and their DLLs from the same UCRT64 prefix; do not mix UCRT64, MinGW64,
MSVC or unrelated WinLibs libraries. Run `camera_ui.exe` from the UCRT64 terminal
so the runtime DLL search path includes `C:\msys64\ucrt64\bin`.

Do not mix OpenCV/ZeroMQ headers or DLLs from different MinGW/MSYS2 prefixes.
Run the application with the repository root as its working directory so
`saved_gates.json` is loaded and saved there:

```powershell
.\build-windows-release\src\camera_ui.exe --source=10.90.163.51
```

Replace `10.90.163.51` with the Pi address reachable from Windows. The app's
`CONNECT` action subscribes to Pi video on 5555. The UI sends gate calibration
to 5557 and CAM SET to 5559. Gate messages include the six LAB bounds as well
as RGB and role, so the Pi receives the thresholds actually configured in the
interface.

## Connection semantics

ZeroMQ `connect()` is asynchronous: a successful local socket creation does not
prove that the remote service has sent a frame. `camera_ui` therefore reports a
successful video connection only after the first valid JPEG frame is received.
If the UI shows `No video frames`, check that `camera_service` is running on Pi,
that Pi TCP 5555 is reachable, and that the Pi camera did not fail to open.

The first hardware validation should use `--no-serial`. Verify video first,
then gate settings, then CAM SET, and only then enable serial control.


## Gate field-region / fragment diagnostics — 2026-11-23

The active Pi service now applies an adaptive Lab surface mask before gate-color connected components. It is dilated by 24 processing pixels at 640×360 so a gate touching the board edge is not cut off, while the room/walls outside the field are excluded where the mask has no matching carpet surface. The PC UI runs the same field-region tracking on its portrait preview and shows the region edge in cyan, all raw connected colour fragments in orange (`Gx:Fy`), and the current legacy aggregate in green. The overlay computes edges at half resolution and reuses its mats.

The three user-provided reference frames are in `tests/data/gate_field_samples/`. Their approximate diagnostic ROI evaluation retained 100% of blue pixels in all three annotated goal regions and 97.225% of the yellow ROI in frame 3; the four outer 30×30 corners had 0% mask occupancy. These values are specific to those frames and are not a guarantee about all walls/lighting.

The bundled `saved_gates.json` contains old LAB/RGB thresholds. Before the field test, use the UI: select TARGET G1, drag a rectangle over a solid interior area of its physical gate surface, release, press SAVE G1; repeat for the other physical goal with TARGET G2 and SAVE G2. Do not assign G1/G2 by blue/yellow or image side. Do not modify G3 (ball).

Status diagnostics under the Pi JSON root: `field_region` (`valid`, `state`, `coverage`, `lab_a_mode`, `lab_b_mode`, `boundary_margin_px`); `vision_timing_ms`; `performance`; and under `gates.{1,2,3}` `fragments[]` and `fragment_count`. The legacy aggregate fields remain for compatibility.

## M3 gate calibration safety — 2026-11-27

- G1/G2 only. G3 is the ball; do not use G1/G2 safety changes to alter G3 detector, thresholds or values.
- Press TARGET Gx, then drag a rectangle over a solid interior region in the left preview. SAVE Gx is refused unless TARGET matches and a valid selection exists. The old center 40x40 fallback is forbidden for G1/G2.
- Selection must be at least 8x8 px and 64 px. The preview reports ROI, total/valid pixels, median/mean RGB and Lab range. A non-uniform or tiny region is refused; tighten the rectangle.
- SAVE G1/G2 commits transactionally: local `saved_gates.json` is written atomically, the previous file is copied to `saved_gates.json.bak`, and the UI shows `LOCAL SAVED`. On failure it shows `LOCAL SAVE FAILED` and keeps the previous config; nothing is sent to Pi.
- `UNDO` (button or U) restores only the target G1/G2 record from the one-level `.bak` and survives restart. Corrupt, missing or ambiguous backup is refused.
- A corrupt/unreadable `saved_gates.json` is READ-ONLY; fix or rename it explicitly. Missing file is empty and first save is allowed.
- `SENT TO PI; CONFIRMATION UNAVAILABLE` is not a Pi save confirmation. PUB has no ACK.
- `saved_gates.json.bak` is user data: exclude it from source archives, but deploy it as user data when present. Do not include user calibrations in public archives.