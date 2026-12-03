# PC UI / Pi service split — implementation notes

Changes in this update:

- `camera_service` still publishes image + status to PC on TCP 5555.
- Pi-side color and CAM SET SUB sockets now `zmq_connect()` to PC publisher endpoints on TCP 5557 and 5559.
- `--laptop-ip` now identifies the Windows PC address hosting the PUB sockets; default is loopback for local tests.
- `camera_ui` continues to bind the PC-side PUB sockets on 5557/5559 and subscribe to the Pi video publisher on 5555.
- Gate configuration messages now include the saved six-value LAB interval, RGB color and gate role. Previously only RGB and role were sent.
- UI connection messaging no longer calls an asynchronous ZeroMQ `connect()` a successful video connection; it waits for the first decoded image frame.
- CTest integration coverage was changed to mirror the real topology: PC PUB binds; Pi SUB connects; Pi PUB binds; PC SUB connects.

Validation limitation: this environment does not have OpenCV or libzmq development packages, so the changed C++ targets could not be compiled here. The updated loopback integration test must be run after configuring on a system with those dependencies.

- Gate calibration is re-published for 10 seconds after the first Pi video frame, avoiding PUB/SUB slow-joiner loss when the service starts after the GUI.
- Updated the active Pi address in user-facing defaults and deployment helpers to `10.90.163.51`; historical audit records remain unchanged.
- If the Pi video stream stalls and then resumes, the PC republishes the saved gate configuration for another 10-second synchronization window.
- User calibration files (`saved_gates.json`, camera settings and field calibration files) are intentionally excluded from the update archive so deployment cannot overwrite personal configuration.

M3 (2026-11-27): `saved_gates.json.bak` is user data; exclude it from update/source archives and copy it with `saved_gates.json` when present.