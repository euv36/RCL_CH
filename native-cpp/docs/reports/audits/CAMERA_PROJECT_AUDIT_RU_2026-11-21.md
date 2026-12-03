# RoboCup Soccer Infrared — audit report (initial pass)

**Date:** 2026-11-21  
**Status:** Audit and design preparation; no production implementation changes made.  
**Preferred candidate:** `camera_cpp_pc_split_update.zip`.

## 1. Executive summary

The project has a usable C++20 foundation and a coherent Pi/PC split, but the current gate detector does not meet the requested partial-occlusion and multi-object identity requirements. Its pixel-gap grouping and one-candidate-per-colour-slot selection are too weak for geometric gate reconstruction. The tracker’s current “held” state is a frozen last-known result, not a motion prediction. There is no calibrated fisheye ray LUT, no per-boundary provenance/confidence, and no complete gate geometry model.

The most appropriate next design is a calibrated per-pixel ray LUT, fragment-preserving segmentation, multi-hypothesis gate-model fitting and explicit temporal data association. A mandatory full panorama is not recommended. Ambiguous single-frame cases must remain ambiguous rather than be forced into an incorrect merge.

A major integration constraint was found in the adjacent `robot_core` / `mega_fw` project: the newer stack gives `/dev/serial0` to `robot_core` and uses camera JSON over the Pi→PC/status channel. The camera service should run `--no-serial` in this composition. Do not revive the old textual camera UART protocol.

## 2. Archive inventory and baseline selection

Five supplied archives were examined:

- `camera_ui_window_startup_fix.zip`
- `camera_cpp_pc_split_update.zip`
- `camera_bundle.zip`
- `camera_bundle_reorganized.zip`
- `camera_cpp_pi4_source.zip`

The archives are not interchangeable snapshots. The standalone C++ split package contains newer changes than the standalone Pi4 source archive, while the reorganized bundle includes earlier copies of some modules plus additional skills, prompts, documentation and adjacent robot projects. In particular, the ZeroMQ endpoint direction for PC→Pi command channels differs between the two standalone C++ candidates. The split package uses PC PUB bind and Pi SUB connect and is the correct current candidate based on the documented PC-driven configuration architecture. Do not merge whole archive trees by extraction order.

`camera_ui_window_startup_fix.zip` contains a narrow patch to `src/laptop/opencv_app.cpp` plus a note. It calls `cv::waitKey(1)` before checking the OpenCV window state and only treats an explicit closed state as a close signal. The patch note itself says the Windows build was not run. Keep it as a candidate change; do not apply blindly without a Windows build and regression check.

No reliable git commit history was present in the supplied archive snapshots. Baseline selection is therefore based on file content, docs and protocol topology, not commit ancestry.

## 3. Skills and prompts inspected

The real `skills/` and `prompts/` material was located in the reorganized bundle. The following relevant Skills were read and applied as process guidance:

- Brainstorming.
- Spec-driven development.
- Planning and task breakdown.
- Test-driven development (both bundled variants).
- Systematic debugging (both bundled variants).
- Requesting code review and receiving code review.
- Executing implementation plans and writing plans.
- Raspberry Pi camera debugging.
- Raspberry Pi environment/connection guidance.

The skill process gates matter: inspect the existing project first; write and review a design before a detailed plan; approve the spec before creating the implementation plan; for every new behavior write a test first and verify the expected RED failure before implementation. No implementation task was started during this audit. No separate review agent was available, so no independent reviewer is claimed.

## 4. Build and test verification

### 4.1 Portable candidate build

Environment used:

- GCC 14.2
- CMake 3.31.6
- Ninja 1.12.1
- C++20
- Release configuration
- Existing project warning flags `-Wall -Wextra -Wpedantic`

Result: dependency-available host targets compiled; CTest reported **23 passed, 1 skipped, 0 failed**. The skip is the desktop dependency gate because the necessary GUI dependencies are missing from this environment.

OpenCV and libzmq are not installed in the audit environment, so the Pi camera service, V4L2 and actual ZeroMQ-linked targets could not be fully built or run. SDL2/OpenGL/ImGui dependencies for the complete Windows/desktop UI are also not present. A syntax-only check of selected ZeroMQ translation units against a temporary declaration stub is not equivalent to linking/running libzmq.

### 4.2 ASan / UBSan

The accessible host subset was separately built with AddressSanitizer and UndefinedBehaviorSanitizer. Result: **23 passed, 1 skipped, 0 failed**; no sanitizer finding was emitted for the executed tests. This does not cover unbuilt OpenCV/V4L2/ZeroMQ service code or actual camera hardware.

### 4.3 Adjacent robot-core logic

The supplied `robot_core` logic tests were compiled and run read-only: **216 checks, 0 failures**. Three compiler warnings were emitted in test support code (member initialization order, unused `saw_kick`, unused `i16le`). These files were not modified.

### 4.4 Tools and hardware unavailable

- `clang-tidy` is not installed in this environment.
- No `/dev/video*` camera device is available here.
- No Raspberry Pi was connected for a target ARM build or endurance test.
- No live Windows build was run.
- No real Pi performance test or camera calibration was run.

Therefore the ≥24 FPS target is **not yet verified**. The test results above apply only to the host-buildable subset.

## 5. Vision algorithm audit

### Current implementation limitations

1. `gate_cluster` groups bounding boxes using pixel Euclidean gap and other pixel-space limits. This is not a fisheye-aware geometry test.
2. The current path selects one aggregate candidate per configured colour slot; competing same-colour objects cannot be robustly maintained as separate hypotheses.
3. No calibrated `(x,y) → ray/(theta,phi)` LUT or valid ray mask exists in the current camera tracking path.
4. Current tracking output lacks distinct physical left/right edge outputs and their source/confidence.
5. Existing `held` behaviour preserves the last location for a short lost interval; it is not a time-propagated motion model.
6. The existing distance estimator uses a fixed `45 cm` width input and an image-radius formula. This should be profile-configurable and must not be treated as accurate metric range for a wide-angle, off-axis gate without calibration and model validation.
7. Current `calibration` module does not store fisheye intrinsics/projection coefficients, optical centre, extrinsics or ray table.

### Geometry caveat

A monocular fisheye image can be mapped to calibrated viewing rays, but angular width alone does not uniquely identify both range and yaw for an oblique gate. Metric recovery needs additional known constraints: gate width and plane/orientation, camera-to-robot/ground extrinsics, field constraints or trusted odometry/heading. Where such constraints are absent, report angular values and mark range unavailable/ambiguous.

### Proposed approach

Use calibrated ray LUT + keep all colour fragments + gate-model candidate fitting + multi-hypothesis tracker. Preserve three output channels per gate identity: current observed, geometry-reconstructed and temporal prediction. Only produce high-confidence reconstruction when the gate-model fit and supporting evidence justify it. If two same-colour fragments could be either one occluded gate or two separate objects, keep competing hypotheses or mark ambiguous.

## 6. Camera model findings

The vendor specification for the exact ELP-USBFHD01M-L180 model gives a nominal approximate 195° horizontal and 123° vertical field of view. It lists MJPEG modes of 1920×1080 at 30 FPS, 1280×720 at 60 FPS and 640×480 at 100 FPS. This is nominal product data, not a measured calibration of the installed lens. User-supplied camera tests report approximately 120 FPS at 640×480; retain that as a separate local measurement pending repeatable hardware verification.

The older Python reference documents a 180° field and asserts that lower resolutions are central crops. Its dataset/calibration evidence was not found in the supplied archives; do not treat that claim as established camera geometry. The legacy fisheye/warpPolar scripts likewise do not provide a validated physical calibration for the installed unit.

The current C++ Pi path appears to decode a full BGR image before resizing to 640×360. The function named `downscale_and_rotate()` does not rotate in its current implementation. Capture/processing geometry must be specified exactly before generating a LUT. Do not optimise the decode path until stage timings and parity tests are available on the actual Pi camera.

## 7. Runtime and performance risks

The current Pi service loop includes capture, tracking, JSON status building, optional serial work, JPEG encoding and publish in one sequential loop. JPEG encode is a synchronous stage. Status serialization also allocates per frame. There is no demonstrated separation of preview work into a bounded latest-frame queue. The current FPS metric is an EMA, not a full performance profile; min/p95/p99 and dropped frame counts are not provided.

The first performance action should be instrumentation, not speculative threading. Measure capture/decode, conversion, mask/CC, gate hypotheses, tracking, JSON, JPEG and network stages separately. If preview work is a bottleneck, isolate it using a bounded latest-frame queue so stale preview frames drop instead of adding latency; keep robot state/control status independent of preview backpressure.

## 8. Robot integration boundary

The adjacent supplied robot stack documents `robot_core` as the owner of `/dev/serial0` and camera-status JSON as its camera input. It documents a binary Pi↔Mega protocol with CRC8 and marks the old text camera UART protocol as legacy/retired. When using this combined stack, run `camera_service --no-serial`; let `robot_core` handle the Mega link. Camera changes should be sent via additive JSON fields, not via a competing direct serial writer.

The exact deployed core/firmware combination still needs a deployment check. If a different legacy hardware deployment is being used, this integration contract must be reconfirmed before touching `/dev/serial0`.

## 9. Competition rule research — status as of 2026-11-21

### International RoboCupJunior 2026

The official 2026 global Soccer rulebook is published by the RoboCupJunior Soccer League Committee. The official field specification dated 2026-06-03 defines a 158×219 cm playing field and a goal inner opening of **600 mm wide × 100 mm high × 74 mm deep**. These figures are valid for that official specification and must be profile data, not global constants.

The 2026 rules also distinguish Soccer Infrared and Soccer Vision. The official 2026 field specification explicitly prescribes matte yellow interior surfaces for one goal and matte blue for the other; a brighter blue shade is recommended to distinguish it from the black outer wall. It does not specify RGB/HSV/Lab camera thresholds. The field specification also warns that lighting conditions may not be perfect. The global 2026 rulebook instructs teams to check event-specific requirements, and the 2027 draft explicitly allows local/regional/super-regional organizers to adapt rules. Therefore yellow+blue is recorded as the international 2026 physical-field reference only—not as a runtime detector default. Runtime colour models for G1/G2 must be calibrated on the actual installed field under current camera/lighting conditions; no hard-coded colour thresholds and no `G1=blue`/`G2=yellow` identity mapping are permitted.

### International RoboCupJunior 2027

The 2027 page is explicitly titled **Draft 2027** and dated 2026-11-21. The committee page itself states this is a draft. Store it as draft evidence only. The 2026 global field specification should not be assumed to be a separately finalized 2027 field spec without rechecking the 2027 linked field documentation and release state.

### Russia 2026

The RoboFinist 2026 event page lists the Soccer Infrared category and provides a Russian-language RoboCupJunior Soccer 2026 rules PDF. That PDF identifies itself as a translation/adaptation of the global 2026 rules and states the English version has priority; local/regional organizers may adapt the rules. The retrieved package did not establish a distinct national goal-geometry override. Therefore use the global geometry only as a provisional reference after event-level confirmation; do not invent Russian-specific values.

### Asia-Pacific 2026

The official RCAP-MOI 2026 page lists Soccer Infrared Primary and Secondary under Rule 2026. The RCAP league page links the RoboCupJunior global Soccer rulebook. No distinct APAC goal-dimension annex was found in this audit. Use global 2026 geometry as a reference while checking the actual host event's rules and field spec.

### Belarus 2026

The official Belarus/Minsk Open Tournament 2026 page lists the Soccer Infrared category, but the linked local regulation documents found in the bundle/site are 2024-era documents. A historical 2024 PDF cannot substantiate 2026 or 2027 parameters. The Belarus profile must therefore be `needs_confirmation`; do not silently copy the international 2026 geometry into a local Belarus profile as if locally confirmed.

### 2027 regional/national profiles

No verified local Belarus/Russia/APAC 2027 addendum was found in this initial pass. Use explicit `needs_confirmation` status. The global 2027 draft may be recorded as a candidate rule source, not as final local regulations.

## 10. Relevant Skills actually inspected

The supplied real skill files were located and read; the audit followed their inspect-first/design-before-plan/TDD gates. Relevant skills include brainstorming, spec-driven development, planning and task breakdown, TDD, systematic debugging, code review/review response, executing plans/writing plans, Raspberry Pi camera debugging and Raspberry Pi environment/connection procedures. See `resources/agent/skills/` in the supplied reorganized bundle for the originals.

No subagent review was available; this is an in-session audit rather than a claimed independent code review.

## 11. Deliverables from this pass

- `docs/superpowers/specs/2026-11-21-fisheye-gate-detection-design.md` — design proposal requiring user review/approval.
- `TASKS_LOG.md` — dated audit entry with verification scope and blockers.
- This report — archive selection, tests, camera, competition and integration findings.

No production C++ source or Python reference file has been changed. The design must be approved before a detailed implementation plan; implementation must then follow strict TDD.

## 12. Primary sources

All links accessed 2026-11-21.

1. RoboCupJunior Soccer Rules 2026: https://robocup-junior.github.io/soccer-rules/master/rules.html
2. RoboCupJunior Soccer Field Specification (2026-06-03): https://robocup-junior.github.io/soccer-rules/master/field_specification.html
3. RoboCupJunior Soccer Rules Draft 2027: https://robocup-junior.github.io/soccer-rules/2027-soccer-draft-rules/rules.html
4. RoboCupJunior official forum post introducing 2027 draft: https://junior.forum.robocup.org/t/2027-draft-rules/5532
5. RoboFinist 2026 event page (Soccer Infrared category and linked rules): https://sportrobotics.ru/event/info/competitions/id/1600
6. RoboFinist 2026 Russian-language Soccer Rules PDF: https://cdn.robofinist.ru/files/369980/filename/%D0%A0%D0%B5%D0%B3%D0%BB%D0%B0%D0%BC%D0%B5%D0%BD%D1%82%20RoboCupJunior%20Soccer%202026.pdf
7. RoboCup Asia-Pacific Soccer league page: https://robocupap.org/robocupjunior-soccer/
8. RCAP-MOI 2026 RoboCupJunior Soccer page: https://moi2026.robocupap.org/robocupjunior-soccer/
9. Минский открытый роботурнир 2026 (Беларусь), категория RoboCupJunior Soccer Infrared и связанные документы 2024 года: https://robofinist.by/event/info/competitions/id/1577
10. ELP exact camera model product specification: https://www.elpcctv.com/elp-full-hd-1080p-usb-camera-module-180-degree-fisheye-lens-ov2710-sensor-640x480-100fps-webcam-p-206.html



## Уточнения пользователя и обновление проектных решений — 2026-11-21

Пользователь уточнил семантику целей: G1 и G2 — две физические воротные конструкции; G3 — мяч и не входит в текущую задачу обнаружения ворот. Работы над G3 не выполнять и существующий тракт мяча не изменять.

Для установленной ELP-USBFHD01M-L180 принято номинальное паспортное поле зрения производителя: HFOV около 195°, VFOV около 123° (объектив 1,67 мм, OV2710). Значение 180° из маркетингового названия/суффикса не использовать как геометрическую константу. Параметры должны быть исходной номинальной информацией модели; ray-LUT всё равно строится по калибровке конкретного экземпляра и конкретного image transform. Источник: https://www.elpcctv.com/elp-full-hd-1080p-usb-camera-module-180-degree-fisheye-lens-ov2710-sensor-640x480-100fps-webcam-p-206.html .

Пользователь также подтвердил необходимость конечной интеграции с Arduino для исполнительных команд (какие колёса, скорость, длительность) в соответствии с тактикой. Архитектурная граница сохраняется: vision публикует наблюдения G1/G2; тактический слой `robot_core` выбирает действие и формирует wheel commands; `mega_fw` исполняет их. В предоставленном комплекте обнаружен кандидатный `robot_core`/`TacticsFSM` и бинарный UART v1, но исходная документация маркирует реальный Linux I/O и запуск на Raspberry Pi как непроверенные на аппаратуре. Текущий `T_DRIVE` содержит PWM для четырёх колёс и флаги, но не поле duration; периодическая отправка и watchdog предполагают, что длительность манёвра управляется на Pi тактическим циклом. Требуется уточнить, подходит ли такая семантика или пользователь ожидает автономный timed-command на Arduino, что потребует изменения протокола и прошивки.

Обновлённая проектная спецификация учитывает эти уточнения. Производственный код не менялся.


## Решение пользователя по управлению Arduino — 2026-11-21

Пользователь выбрал вариант А: Raspberry Pi (`robot_core`) управляет длительностью манёвра таймером/условиями в неблокирующем тактическом цикле и регулярно передаёт Arduino актуальные PWM-команды четырёх колёс. Arduino (`mega_fw`) остаётся исполнительным контроллером; отдельная duration-команда и изменение бинарного UART v1 не требуются. Camera vision не формирует wheel commands и не пишет в `/dev/serial0`.

Проверка `camera_bundle_reorganized.zip` подтвердила, что `robot_core/src/main.cpp` имеет частоту control tick по умолчанию 100 Hz (10 ms) и вызывает `uart.send_drive(cmd)` в каждом тике. `mega_fw/PROTOCOL.md` описывает `T_DRIVE` как пакет 13 байт с четырьмя PWM и флагами, без duration; линк — 115200 baud, 8N1. Передача при 100 Hz — 1300 byte/s, примерно 11,3% от эффективных 11520 byte/s. Watchdog Mega равен 300 ms и сбрасывается валидными `T_DRIVE`/`T_STOP`; при таймауте прошивка останавливает колёса и отключает исполнительные механизмы.

Обнаружен блокирующий риск для реальной интеграции: кандидатный `robot_core/src/uart_link_linux.cpp` использует `O_NONBLOCK`, игнорирует результат записи/короткую запись в `send_drive()` и запускает RX-поток через `detach()` без join при остановке. Это требует отдельной TDD-обработки до испытаний с поднятыми колёсами/на поле. Документация по-прежнему маркирует Linux I/O и физическую связку Pi↔Mega как `UNVERIFIED ON HW`; выбор варианта А не означает, что интеграция уже реализована или проверена на роботе.


### Goal appearance / colour calibration decision — 2026-11-21

- [x] Checked the official RoboCupJunior 2026 field specification: one goal interior is matte yellow, the other matte blue; brighter blue is recommended. This is a field appearance requirement, not camera colour-threshold data.
- [x] Checked the official 2026 rules and the 2027 draft: event organizers may require/adopt local specifics; a draft is not a finalized 2027 field standard. Event-level regulation must be checked before tournament use.
- [x] User decision: do not add any default gate colours or hard-coded RGB/HSV/Lab thresholds. Lighting, white balance, exposure, material shade and venue conditions make fixed camera values unsafe.
- [x] Design requirement: calibrate separate G1/G2 appearance models from multiple samples on the actual field, with the camera in the deployed mode; bind G1/G2 through setup/calibration, never by a hard-coded blue/yellow mapping or left/right image position.
- [x] Colour is only one gate-candidate cue. Include calibration validity/degradation state, re-calibration guidance and cautious high-confidence-only adaptation; missing calibration must not silently fall back to hard-coded thresholds.
- [ ] Design and test the PC calibration workflow, per-field calibration persistence/provenance, lighting-change detection and model-drift protection.

Primary sources reviewed:
1. RoboCupJunior Soccer Field Specification (2026-06-03), Goals and Lighting sections: https://robocup-junior.github.io/soccer-rules/master/field_specification.html
2. RoboCupJunior Soccer Rules 2026: https://robocup-junior.github.io/soccer-rules/master/rules.html
3. RoboCupJunior Soccer Rules Draft 2027 (published 2026-11-20): https://robocup-junior.github.io/soccer-rules/2027-soccer-draft-rules/rules.html

No production C++ source, Python reference file or firmware was changed for this decision.
