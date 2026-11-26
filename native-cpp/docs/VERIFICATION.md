# Verification report

## Task 12 — temporary Pi smoke procedure

Status: static checks — `[VERIFIED]`; earlier live run — `[UNVERIFIED ON HARDWARE]`. Actual hardware run was performed later on 2026-11-19 after the user explicitly provided Pi IP and authorized access; see "Hardware run 2026-11-19" below.

Static checks performed locally:

```powershell
& 'C:\msys64\usr\bin\bash.exe' -n scripts/deploy_pi_temp.sh
& 'C:\msys64\usr\bin\bash.exe' -n scripts/stop_pi_temp.sh
python -m py_compile tests/integration/pi_service_smoke.py
git diff --check
```

Result: all commands exited 0; generated `__pycache__/` removed and ignored.

Not verified until a human explicitly authorizes Pi access:

- build on Pi with system OpenCV/ZMQ;
- ports 5555/5557/5559 availability and temporary service start;
- multipart JPEG/JSON capture for 5 seconds;
- CAM SET application and config checksum restoration;
- port closure after `scripts/stop_pi_temp.sh`.

Local loopback coverage of the same wire contract already passed in Task 11 (`pi_zmq_loopback`, 127.0.0.1:15555/15557/15559, fake V4L2), but it is not a hardware proof.

## Hardware run 2026-11-19 — `[VERIFIED ON HARDWARE]`

Пользователь явно дал IP `192.168.1.50` и разрешил подключиться и запустить прогу камеры. Pi не прошивался, системный сервис не создавался, последовательный порт и робот не трогались.

**Что выполнялось**
1. SSH-проверка через локальный helper (пароль уже настроен пользователем): `hostname`, `whoami`, `uptime` → `pi`, uptime 3 min, `temp=25.3'C`.
2. Сборка исходников `ba30c23` в `/tmp/camera_cpp_smoke`: OpenCV 4.10.0, libzmq найдены, `camera_service` собран без ошибок (laptop-цели пропущены — на Pi нет SDL2/ImGui).
3. Временный запуск без systemd:
   ```bash
   cd /tmp/camera_cpp_smoke
   nohup ./build/src/camera_service --no-serial --bind-host 192.168.1.50 \
     --port-video 5555 --port-colors 5557 --cam-settings-port 5559 \
     > service.log 2>&1 & echo $! > service.pid
   ```
   PID `1537`; слушаются `5557` (colors) и `5559` (cam_settings); лог подтверждает PUB `tcp://192.168.1.50:5555`, камера `/dev/video0 1920x1080 MJPG @30`.
4. Smoke-приём с ноутбука:
   ```powershell
   python tests/integration/pi_service_smoke.py --host 192.168.1.50 --duration 5 --output local/pi_smoke_summary.json
   ```
   Результат: `ok=true`, `messages=1`, `valid_jpeg=1`, `valid_json=1`, `fps≈10.75`, `frame_wh=[640,360]`, `src=pi`.
5. После включения G1 жёлтым цветом через PUB на `5557` повторный smoke: `ok=true`, `enabled=true`, `role=ours`, `found=false` (в поле зрения камеры нет жёлтых ворот). Конфиг сохранён в `/tmp/camera_cpp_smoke/saved_gates.json`.

**Не проверялось**
- CAM SET с изменением физических настроек камеры (`--probe-cam-set` не запускался).
- Остановка сервиса и восстановление конфигов: сервис намеренно оставлен запущенным для дальнейших тестов пользователя.
- Прошивка firmware, работа с роботом, сон ноутбука — не выполнялись.

Все сообщения про достоверность обнаружения ворот остаются относительными к текущему кадру: `found=false` в пустой комнате — ожидаемый результат.

## OpenCV HighGUI client `camera_ui` — `[VERIFIED LOCALLY]`, Pi `[UNVERIFIED ON HARDWARE]`

Новый клиент заменяет legacy `cv_kostyl.py`: одно приложение показывает видео Pi и все панели (CAM SET, RADAR, HSV MASK, INFO). Pi в этой итерации не модифицировался и не подключался.

**Сборка и локальные тесты**

```powershell
$env:Path = 'C:\msys64\mingw64\bin;C:\msys64\usr\bin;' + $env:Path
& 'C:\msys64\mingw64\bin\cmake.exe' -S . -B build-msys2
& 'C:\msys64\mingw64\bin\cmake.exe' --build build-msys2
& 'C:\msys64\mingw64\bin\ctest.exe' --test-dir build-msys2 --output-on-failure
```

Результат: configure OK, сборка без предупреждений, `100% tests passed out of 35`, 15.33 sec. `git diff --check` чисто.

**Запуск на ПК**

```powershell
$env:Path = 'C:\msys64\mingw64\bin;C:\msys64\usr\bin;' + $env:Path
& '.\build-msys2\src\camera_ui.exe'
```

В поле источника ввести `192.168.1.50` и нажать CONNECT (или Enter). Окно `Camera` 1280x720 показывает портретный кадр и результат трекинга; верхний ряд кнопок переключает режимы и панели, `SAVE G1..3` сохраняет цвета ворот, `BIND FIELD` привязывает поле, `CAM SET` отправляет настройки камеры на Pi каждые 5 с.

Для `cmd.exe`:

```cmd
set "PATH=C:\msys64\mingw64\bin;C:\msys64\usr\bin;%PATH%"
build-msys2\src\camera_ui.exe
```

HighGUI в MSYS2 использует Qt6; необходимые DLL установлены пакетом `mingw-w64-x86_64-qt6-base`.

**Не проверялось**

- Живое подключение к Pi `192.168.1.50` и приём кадра с порта 5555 в рамках этого rewrite: Pi отключён, явного разрешения на подключение не было.
- Отправка CAM SET и цветов ворот на реальный Pi, работа с роботом по serial, прошивка — не выполнялись.
- Сон ноутбука не выполнялся.


## C++20 / C++23 standard migration — 2026-11-20 — `[VERIFIED LOCALLY]`

**Toolchain:** GCC 14.2.0, CMake 3.31.6, Linux x86_64.

**What was checked**

- Separate dependency-tolerant x86_64 host configurations (not the strict `pi-release` presets): the C++20 feature probe and the C++23 `if consteval` feature probe passed; all targets available without OpenCV/libzmq built in each configuration; CTest: 23 passed, 1 skipped, 0 failed in each mode.
- `compile_commands.json` contains `-std=c++20` and `-std=c++23` for the matching host configurations. The real `pi-release` preset has strict OpenCV/libzmq dependency checks enabled.
- `color_listener.cpp` and `gate_publisher.cpp` passed `-fsyntax-only` with GCC 14.2 in both C++20 and C++23 modes against a temporary minimal ZeroMQ API header. This checks the migrated C++ source syntax, not ABI/link/runtime behavior with the real libzmq library.
- `bash -n scripts/deploy_pi_temp.sh` passed.
- A C++20-specific `char8_t` issue in the clipboard test was corrected by using UTF-8 narrow string literals with the existing `std::string` API. Four `-Wconversion` warnings in the gate-cluster test helper were fixed with explicit float conversions.

**Limitations**

- This host is x86_64. A configure probe with `CAMERA_CPP_PI_NATIVE_TUNING=ON` correctly warned that ARM-only `-mcpu=cortex-a72` flags were not applied; the generated x86 compile commands contained no such flag.
- OpenCV and libzmq are not installed in this environment, so `camera_service`, V4L2 capture and the full Pi video/message pipeline were not built or linked here. The two ZMQ translation units only received syntax-only checks with a temporary stub header; the real ZeroMQ API/link/runtime is still unverified. One desktop dependency-gate test was skipped because SDL2/OpenGL/ImGui dependencies are absent.
- No ARM cross-compiler or Raspberry Pi 4 hardware was used for this migration check. The native AArch64 build, actual camera startup, thermal behavior, CAM SET effect and 24+ FPS under robot load remain `[UNVERIFIED ON HARDWARE]`.


## Gate field-boundary / fragment-preservation increment — 2026-11-23 — `[HOST SUBSET VERIFIED]`, `[PI RUNTIME UNVERIFIED]`

**Scope:** adaptive carpet/field ROI, 24 px (at 640×360) perimeter band, preserve colour connected components before legacy cluster, additive field/fragments/performance status JSON, PC diagnostic overlays. Three user-provided samples and annotations are in `tests/data/gate_field_samples/`.

**User annotations:** frame 1 blue gate upper-left; frame 2 blue gate upper-right; frame 3 yellow gate left + blue gate right. User explicitly confirmed that the fisheye camera sees beyond the field boards into walls/outside space. Gate ID G1/G2 remains independent of color and side.

**Sample evaluator**

```bash
python tools/evaluate_field_region_samples.py --json
python -m py_compile tools/evaluate_field_region_samples.py
```

Result: PASS for all 3 samples.

| Frame | Field coverage | Blue ROI pixel retention | Yellow ROI retention | Outer-corner accepted pixels |
|---|---:|---:|---:|---:|
| 1: blue upper-left | 48.289% | 100% | n/a | 0% |
| 2: blue upper-right | 52.393% | 100% | n/a | 0% |
| 3: two gates | 50.344% | 100% | 97.225% | 0% |

The python evaluator mirrors the current OpenCV mask at 640×360. Its broad HSV filters are diagnostics only to count pixels inside approximate user-annotated ROIs; they are not production thresholds, exact segmentation labels, gate-ID assignment or complete camera calibration.

**Host build and tests**

Environment: Linux x86_64, GCC 14.2.0, CMake 3.31.6, Ninja, C++20.

```bash
cmake -S . -B /mnt/data/rf-field-build-warn -G Ninja \
  -DCAMERA_CPP_REQUIRE_RUNTIME_DEPS=OFF \
  -DCAMERA_CPP_PI_NATIVE_TUNING=OFF \
  -DBUILD_TESTING=ON \
  -DCMAKE_CXX_FLAGS='-Wall -Wextra -Wpedantic'
cmake --build /mnt/data/rf-field-build-warn -j2
ctest --test-dir /mnt/data/rf-field-build-warn --output-on-failure
```

Result: 75/75 available host build steps; CTest 23 passed, 1 skipped (`laptop_dependency_gate` because desktop dependencies absent), 0 failed. No warnings/errors were emitted by the available-source build log under these flags.

**Important blocked checks**

- OpenCV C++ dev headers/libs and libzmq are absent from this container. Therefore modified `src/vision/tracking.cpp`, modified PC OpenCV UI translation unit, the new OpenCV `tracking_test`, `camera_service`, V4L2 capture and the real ZMQ runtime were not compiled or linked here. The Pi preset is strict and will require the actual dependencies.
- `clang-tidy` is unavailable in this environment. ASan/UBSan could cover only the dependency-available subset and were not run for this increment.
- No Raspberry Pi 4, live camera, Windows UI or robot was accessed. No actual camera FPS, min FPS, latency, stage time, CPU/RSS or dropped-frame figure is claimed. The runtime JSON now exposes these fields for the user to record during live validation.
- The existing `saved_gates.json` in the archive contains historical colors/LAB ranges. They must be recalibrated from the actual live gate surface in the PC UI before evaluating gate fragments. G1/G2 color or position must not be hard-coded.

**Next acceptance:** build `camera_service` with Pi `pi-release`; run foreground with `--no-serial`; verify `field_region.valid=true`, `state=active`, plausible coverage and `boundary_margin_px=24`; select and SAVE calibrated G1/G2 from solid interior gate patches; inspect `fragments` plus PC UI boxes; run at least a sustained 30 s measurement (preferably several minutes) recording average/minimum FPS, p95/p99 latency, per-stage timing, CPU, RSS and dropped periods. Do not claim stable 24+ FPS until the target Pi confirms it.

## M1 `vision-source-contract` — host verification — 2026-11-24 — `[HOST VERIFIED]`, `[PI/WINDOWS RUNTIME UNVERIFIED]`

**Scope:** типизированный разбор Pi-диагностики и фрагментов (`src/laptop/status_panel_client.*`), source-explicit операционный радар и `PC LOCAL`-метка (`src/laptop/opencv_app.*`). Pi producer, wire keys и порты не менялись.

**Как собрать и запустить**

```powershell
$env:PATH = 'C:\msys64\ucrt64\bin;C:\msys64\usr\bin;' + $env:PATH
$build = 'C:\path\to\AppData\Local\Temp\opencode\robofootball-host-build-ucrt-m1'
cmake --build $build --parallel 8

# parser: legacy JSON, typed diagnostics, fragments
cmake --build $build --target kCameraCppStatusPanelClientTest --parallel 8
ctest --test-dir $build -R '^status_panel_client$' --output-on-failure

# source selection / PC-local isolation
cmake --build $build --target kCameraCppOpenCVAppTest --parallel 8
ctest --test-dir $build -R '^opencv_app$' --output-on-failure

# оба целевых теста
ctest --test-dir $build -R '^(status_panel_client|opencv_app)$' --output-on-failure

# полный применимый набор
ctest --test-dir $build --output-on-failure
```

Требуется MSYS2 UCRT64 с OpenCV 5 для `opencv_app`; `status_panel_client` зависит только от nlohmann/json и common-кода.

**Что покрывают тесты**

| Тест | Покрытие |
|---|---|
| `status_panel_client` | Legacy JSON без nested-секций: `valid`, `fps`, `src`, `frame_wh`, `gates.*` работают, все три секции `present=false`. Полный typed payload: точные `coverage`, `lab_a_mode`/`lab_b_mode`, `boundary_margin_px`, тайминги, FPS, `estimated_missed_frame_periods`. Malformed values: out-of-range, wrong types, не-object секции, `1e100`, huge unsigned id, unsigned wrap → `nullopt`/`0`, legacy gates остаются валидными. Fragments: отсутствующий vs пустой массив различаются (`fragments_present`, `fragment_count`, размеры); невалидные прямоугольники (`x<0`, `w=0`, выход за `frame_wh`, не-object, дробные `x/w`, битые `area_px/cx/cy`) отбрасываются по одному; при отсутствии/`[0,0]`/`[640,0]` frame-границы не применяются. Gate `id`: huge unsigned/float значения не оборачиваются и не дают UB. |
| `opencv_app` | `clear_operational_gates`: сброс `found/angle_deg/distance_cm`, сохранены `enabled` и цвета. Fresh valid Pi status заполняет радар и summary `PI …`; локально отключённый gate не показывается `found`; stale и invalid очищают значения без PC fallback. `pc_local_field_label`: `PC LOCAL …` для valid и `PC LOCAL FIELD ROI INVALID: …` для invalid. Изоляция: при `source_kind=Pi` `process_frame()` не меняет операционный радар. Local positive path: sentinel `enabled=false/id=99/color` восстанавливается `process_frame()` до `id=1`, `enabled`, `gate_colors[0]`; mutation `Local→None` ловится. |

**Результаты 2026-11-24**

Окружение: Windows 10 19045, MSYS2 UCRT64, GCC 16.2.0, CMake/CTest 4.5.1, MinGW Makefiles, `Release`, OpenCV 5.0.0, build dir `C:\path\to\AppData\Local\Temp\opencode\robofootball-host-build-ucrt-m1` (инкрементальная сборка после Tasks 1–3).

- Build: exit 0, 138.5 s, `[100%] Built target camera_service`. Предупреждений M1-файлов нет; остаётся pre-existing `tests/laptop/gate_publisher_test.cpp:48:74` `-Wmissing-field-initializers` (файл не менялся).
- Targeted: `100% tests passed out of 2` — `#26 status_panel_client` Passed 0.02 s, `#31 opencv_app` Passed 0.74 s; total 0.77 s; ctest exit 0.
- Full: `97% tests passed, 1 tests failed out of 35` (35 tests, 34 passed, 1 failed); total 19.29 s; ctest exit 8.
- Independent whole-branch review: `APPROVED` после I-1 fix (test-only Local positive case, mutation RED line 141, source restored byte-for-byte). Повторный targeted прогон после фикса: 2/2; full: 35/34/1, единственное падение — pre-existing `tracking`. Счётчики этого прогона не менялись.

**Pre-existing failure (не M1)**

`#19 tracking` — `Exit code 0xc0000409`, `check failed: field_diag.valid at line 177` в `tests/vision/tracking_test.cpp:177` на OpenCV 5.0.0. Baseline 35/34/1 совпадает с текущим прогоном; новых падений нет, дефект не исправлялся и не маскировался.

**Ограничения**

- [x] Host build, parser tests и source-selection/UI unit tests прошли на Windows/UCRT64.
- [ ] Windows UI runtime (`camera_ui.exe`) не запускался; проверен только unit-тест source selection. `WINDOWS RUNTIME: UNVERIFIED`.
- [ ] Pi build (`pi-release`), Pi runtime, камера/V4L2, serial и робот не проверялись. `Pi RUNTIME: UNVERIFIED`.
- [ ] `clang-tidy/ASan/UBSan: NOT RUN`.
- [ ] 24+ FPS не подтверждён: измерений FPS/латентности/CPU/RSS не было.
- [x] Независимое whole-branch code review — `APPROVED` после I-1 fix и scoped re-review: `docs/reports/code-reviews/2026-11-24-m1-vision-source-contract-review.md`. 7 Minors отложены; ограничения ревью перечислены в отчёте.
- [ ] Pi или robot-level acceptance не выполнялись и не заявляются. Pi/SSH/network/camera/robot действий не было.
