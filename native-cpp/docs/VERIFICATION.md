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

Пользователь явно дал IP `10.132.122.51` и разрешил подключиться и запустить прогу камеры. Pi не прошивался, системный сервис не создавался, последовательный порт и робот не трогались.

**Что выполнялось**
1. SSH-проверка через локальный helper (пароль уже настроен пользователем): `hostname`, `whoami`, `uptime` → `twox`, uptime 3 min, `temp=25.3'C`.
2. Сборка исходников `ba30c23` в `/tmp/camera_cpp_smoke`: OpenCV 4.10.0, libzmq найдены, `camera_service` собран без ошибок (laptop-цели пропущены — на Pi нет SDL2/ImGui).
3. Временный запуск без systemd:
   ```bash
   cd /tmp/camera_cpp_smoke
   nohup ./build/src/camera_service --no-serial --bind-host 10.132.122.51 \
     --port-video 5555 --port-colors 5557 --cam-settings-port 5559 \
     > service.log 2>&1 & echo $! > service.pid
   ```
   PID `1537`; слушаются `5557` (colors) и `5559` (cam_settings); лог подтверждает PUB `tcp://10.132.122.51:5555`, камера `/dev/video0 1920x1080 MJPG @30`.
4. Smoke-приём с ноутбука:
   ```powershell
   python tests/integration/pi_service_smoke.py --host 10.132.122.51 --duration 5 --output local/pi_smoke_summary.json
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

В поле источника ввести `10.132.122.51` и нажать CONNECT (или Enter). Окно `Camera` 1280x720 показывает портретный кадр и результат трекинга; верхний ряд кнопок переключает режимы и панели, `SAVE G1..3` сохраняет цвета ворот, `BIND FIELD` привязывает поле, `CAM SET` отправляет настройки камеры на Pi каждые 5 с.

Для `cmd.exe`:

```cmd
set "PATH=C:\msys64\mingw64\bin;C:\msys64\usr\bin;%PATH%"
build-msys2\src\camera_ui.exe
```

HighGUI в MSYS2 использует Qt6; необходимые DLL установлены пакетом `mingw-w64-x86_64-qt6-base`.

**Не проверялось**

- Живое подключение к Pi `10.132.122.51` и приём кадра с порта 5555 в рамках этого rewrite: Pi отключён, явного разрешения на подключение не было.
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
$build = 'C:\Users\sweetener\AppData\Local\Temp\opencode\robofootball-host-build-ucrt-m1'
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

Окружение: Windows 10 19045, MSYS2 UCRT64, GCC 16.2.0, CMake/CTest 4.5.1, MinGW Makefiles, `Release`, OpenCV 5.0.0, build dir `C:\Users\sweetener\AppData\Local\Temp\opencode\robofootball-host-build-ucrt-m1` (инкрементальная сборка после Tasks 1–3).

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

---

# M2 `field-roi` — histogram contract, diagnostics and fail-closed input — 2026-11-26

**Spec:** `docs/superpowers/specs/2026-11-25-m2-field-roi.md` — APPROVED 2026-11-26, SHA-256 `A33D1E103D3D3E79B120C0E27871C88903A8CD20F9A1F5846ED5C6B4B135D58E`.
**Plan:** `docs/superpowers/plans/2026-11-23-field-region-and-fragment-preservation.md`, M2 addendum; native/inline execution approved by the user 2026-11-26.

## Изменения

- `src/vision/lab_histogram.hpp/.cpp` — новый seam: `HistogramModeResult{contract_valid, mode}`, `histogram_mode_from_histogram()`, `histogram_mode()`. Чтение бинов линейное после проверки continuous; malformed → `contract_valid=false`, валидные нули → `mode=-1`.
- `src/vision/tracking.cpp` — использует seam; различает `field_surface_histogram_invalid` и `field_surface_not_found`; заполняет `candidate_pixels`, `processing_width`, `processing_height`, `color_order`; invalid input очищает диагностику, field-маски и gate state; `enabled=false` очищает все field-маски.
- `src/vision/tracking.hpp` — новые диагностические поля и `reset_gate_state()`.
- `src/pi_camera/service_main.cpp` — публикация четырёх новых опциональных полей в `field_region`.
- `src/laptop/status_panel_client.hpp/.cpp` — опциональные поля `PiFieldRegionStatus`, `read_optional_string()`, диапазоны `candidate_pixels >= 0`, `processing_width/height >= 1`, `color_order` только `"BGR"`/`"RGB"`. Исправлен `read_optional_int`: unsigned-значение ниже положительного `min_value` теперь `nullopt`.
- `tests/vision/lab_histogram_test.cpp` — раскладки 1×256 и 256×1, malformed, valid-empty, empty mask.
- `tests/vision/tracking_test.cpp` — усиленный T1, diagnostics metadata, invalid input (nullptr/empty/1-channel), stale-state после valid, coverage bounds, три JPEG, BGR/RGB parity, scale/rotation, gain/channel envelope.
- `tests/laptop/status_panel_client_test.cpp` — new/old/wrong-type JSON для четырёх полей.
- `src/CMakeLists.txt` — `lab_histogram.cpp` в `camera_vision_cv`, target `lab_histogram`, `CAMERA_TEST_DATA_DIR` для `tracking`.

## TDD

- Task 1 RED: target `kCameraCppLabHistogramTest` не существовал/не собирался без `lab_histogram.cpp`; после добавления seam тест сначала упал на предположении плана о non-continuous `colRange` (single-row slice continuous на OpenCV 5) и на `dims=1`; исправлены тест и валидатор. GREEN.
- `tracking` RED до исправления: `check failed: field_diag.valid at line 177`, exit `0xc0000409`. После seam — GREEN. Дополнительно устаревшая точка `mask(160,80)` заменена на `mask(160,100)` (24 px band оставляет отверстие в центре ворот; фрагмент ворот сохранён и проверен).
- Task 2 RED: compile errors на отсутствующие диагностические поля; GREEN после реализации.
- Task 3/4 — regression guards, прошли после Tasks 1–2.
- Task 5 RED: compile errors на новые поля; затем RED на `processing_height=0` (unsigned min не проверялся) — helper исправлен; GREEN.
- T11 engine-level RED: тест `test_histogram_contract_failure_is_reported` написан после ревью; поведение уже существовало, поэтому RED получен мутацией `histogram_invalid = false` — тест упал на `reason == "field_surface_histogram_invalid"` (line 198). Мутация откатана, GREEN.
- Non-continuous histogram test: построен через `spaced.col(0).rowRange(0,256)`, потому что `1×512.colRange(0,256)` continuous.

## Команды и результаты

```powershell
$env:PATH = 'C:\msys64\ucrt64\bin;C:\msys64\usr\bin;' + $env:PATH
$env:CAMERA_CPP_TOOLCHAIN_PREFIX = 'C:/msys64/ucrt64'
$build = 'C:\Users\sweetener\AppData\Local\Temp\opencode\robofootball-host-build-ucrt-m1'
cmake -S 'C:\Users\sweetener\Desktop\camera\RoboFootball_native-cpp_gate_field_test_2026-11-23\native-cpp' -B $build
cmake --build $build --parallel 2
ctest --test-dir $build -R '^(tracking|lab_histogram|status_panel_client)$' --output-on-failure
ctest --test-dir $build --output-on-failure
python tools\evaluate_field_region_samples.py --json
```

Окружение: Windows 10 19045, MSYS2 UCRT64, GCC 16.2.0, CMake/CTest 4.5.1, MinGW Makefiles, `Release`, OpenCV 5.0.0.

- Build all: success, включая `camera_service` и `camera_ui`.
- Targeted: `100% tests passed out of 3` (`tracking`, `lab_histogram`, `status_panel_client`); total 4.11 s.
- Full: `100% tests passed out of 38`; total 20.13 s; 0 failures (final run after the review fix).
- Python evaluator: top-level `"passed": true`; все три кадра `"pass": true`, blue retention 1.0, corners 0.
- Baseline до изменений: 37 tests, 36 passed, 1 failed (`tracking`, line 177); после — 38/38.

## Ограничения

- [x] Host build/CTest и Python smoke evaluator выполнены.
- [ ] `Pi RUNTIME: UNVERIFIED` — `pi-release` build, OpenCV 4.10, камера/V4L2, service runtime не выполнялись.
- [ ] `WINDOWS RUNTIME: UNVERIFIED` — `camera_ui.exe` не запускался.
- [ ] FPS/латентность/thermal/CPU/RSS не измерялись; 24+ FPS не заявляется.
- [ ] `clang-tidy/ASan/UBSan: NOT RUN`.
- [x] Независимый review выполнен (code-reviewer, 2026-11-26): 0 Critical, 1 Important — engine-level T11 не был покрыт; исправлен тестом `test_histogram_contract_failure_is_reported` (mutation RED→GREEN, suite 38/38).
- [ ] Deferred minors (4): (2) `histogram_mode()` не ловит `cv::Exception` при несовпадении mask/channel — недостижимо из внутренних вызовов; (3) невалидные `a_search_min/max` отражаются как `field_surface_histogram_invalid`, а не как ошибка конфигурации; (4) очистка field-масок не унифицирована (coverage-invalid оставляет `field_surface_mask_`); (5) reset-ассерты не проверяют coverage/margin/modes/`results[0].mask`.
- [x] Doc corrections from review: точный bbox фрагмента не заявляется, формулировка TASKS_LOG/VERIFICATION смягчена до проверяемого пересечения; status плана обновлён dated-заметкой.
- [ ] Приёмочный датасет §16 spec отсутствует; три JPEG — smoke-фикстуры, не универсальное качество.
- [x] Pi/SSH/network/camera/V4L2/service/serial/robot/firmware действий не было; git не инициализировался, коммитов нет.

## M3 gate-calibration-safety — 2026-11-27

Host verification completed: build `camera_ui camera_laptop_app`; targeted `gate_store`, `gate_sampling`, `preview_support`, `gate_status`, `gate_publisher`, `color_listener`, `opencv_app`; full CTest 41/41. Windows UI runtime was not manually exercised; Pi build/runtime, hardware camera and 24+ FPS remain unverified. Commands are in `docs/superpowers/plans/2026-11-27-m3-gate-calibration-safety.md`.

## M4 pi-performance-telemetry — 2026-11-28

- Spec: `docs/superpowers/specs/2026-11-25-m4-pi-performance-telemetry.md` (APPROVED 2026-11-28, SHA-256 `1896FFF7F1F0D817BB3633325E9BA99F11CA426A6613A8462A5DEC3D9B137218`); plan: `docs/superpowers/plans/2026-11-28-m4-pi-performance-telemetry.md`.
- Implemented `src/pi_camera/performance_metrics.{hpp,cpp}` (`camera_pi_logic`), `tests/pi_camera/performance_metrics_test.cpp`, wiring in `src/pi_camera/service_main.cpp`, extended `tests/integration/pi_zmq_loopback_test.cpp` and the parser fixture in `tests/laptop/status_panel_client_test.cpp`.
- Host build (Windows, MSYS2 UCRT64, GCC 16.2.0, CMake/CTest 4.4.4): all targets built; targeted `capture_config|downscale_reuse|status_builder|performance_metrics|pi_zmq_loopback|status_panel_client` 6/6 passed; full CTest **42/42** passed (26.60 s first full run, 28.68 s final re-run; includes `tracking`, `opencv_app`, `pi_zmq_loopback` 11.47 s).
- Not verified: `PI BUILD: UNVERIFIED` (`pi-release`), `PI RUNTIME: UNVERIFIED`, hardware camera, thermal, sustained FPS and 24+ FPS. A ~10 s fake-camera loopback run is not a sustained Pi measurement.
- No Pi/SSH/network/camera/V4L2/service/serial/robot/firmware actions; no runtime config files (`saved_gates.json`, `saved_gates.json.bak`, `camera_settings.json`, `field_map.json`, `distance_calib.json`, `imgui.ini`) were modified.

### M4 review fix pass — 2026-11-28

Independent review: 0 Critical, 3 Important, 8 Minor. Fixed in one pass:
- I1 `--no-perf-line` is now covered by a bounded 40-frame loopback run: zero `PI fps now=` lines while `performance.frames_processed_run >= 1`.
- I2 host resource honesty is asserted at the wire: on Windows the status has no `cpu_percent`/`rss_mb`, and the line contains `cpu=n/a rss=n/a`.
- I3 per-frame 1%-low cost removed: `p1_low_fps_window` is cached and recomputed at most once per second (spec §4.1 explicitly allows this); new unit test 13 pins the cache. No pre-M4 executable baseline exists, so the spec §10.2 before/after host comparison was not performed; the Pi profile remains open.
- After the fixes: build passed, targeted `performance_metrics` + `pi_zmq_loopback` passed, full CTest **42/42** in 29.71 s.
- Deferred minors recorded in the session ledger: resource age without values; hard-coded loopback line bound; missing cycle/publish invariant test; non-finite `dt` not filtered; test-state counters not asserted; legacy root `fps`/fallback not asserted on the wire; dead `started_`/unused include.
- Ruling: `p1_low_window_samples` counts valid `dt` entries, not `frames_processed - 1`; differs only when `dt <= 0` is rejected and is the more honest count.
- Pi build/runtime, hardware camera, thermal, sustained FPS and 24+ FPS remain unverified.
## M6 Software Preparation / Readiness — 2026-11-30

Execution mode: Native, approved by user. Scope executed: Tasks 1–7 only. Work performed in an isolated filesystem copy because the supplied source tree has no `.git` metadata; no Git history or commit is claimed. Hardware Tasks 8–12 were not executed.

### Task 1 — Evidence templates

Created `docs/superpowers/templates/m6-baseline-after-report.md`, `docs/superpowers/templates/m6-hardware-scored-run.md`, and `docs/reports/m6/README.md`. Templates preserve M4 metric names, M1/M5 missing-value and PI/PC separation semantics, and require a fresh `camera_service` process and metrics instance for each scored run.

### Task 2 — M4/M5 source and test audit

Reviewed `PerformanceMetrics`, the service JSON publisher, M1 status parser, M5 PI/PC formatting and their owning tests. Confirmed M4 p1 uses up to 3000 valid intervals, requires at least 100, computes the mean of the worst `ceil(1% * M)` intervals and converts with `1000 / mean_dt_ms`; its cached value is recomputed at no more than 1 Hz. `minimum_inter_frame_fps_run` remains a separate lifetime minimum. Optional values remain absent/`N/A`; PI UI metrics and PC-local metrics have separate sources.

Focused available Linux host tests: `status_builder`, `performance_metrics`, `status_panel_client` — 3/3 passed. `pi_zmq_loopback` and OpenCV-gated `opencv_app` could not be built because native OpenCV and libzmq development dependencies are absent. A one-off temporary formatter helper passed PI/PC source-separation checks, but its source was not retained; it is advisory only and not a reproducible project test. No contract defect was reproduced; no source/test fix was made.

### Task 3 — Detection benchmark readiness

Audited the three supplied 1920×1080 JPEG fixtures and their manifest. Ran `python tools/evaluate_field_region_samples.py --json`; all three limited ROI diagnostics passed (blue ROI retention 100% in all three; yellow ROI retention 97.23% in the third; outside-corner occupancy 0%). This is not a full detection-quality benchmark. Gate instance precision/recall, G1/G2 identity sequences, temporal fragment/occlusion semantics, confidence/provenance and G3/ball labels remain missing. `DETECTION QUALITY: UNVERIFIED`. Raw output: `docs/reports/m6/field-roi-fixture-diagnostic.json`.

### Task 4 — Host build and static-analysis evidence

The active execution environment is Linux x86_64, GNU g++ 14.2.0, CMake 3.31.6, Python 3.13.5, Python OpenCV wheel 4.13.0. Native OpenCV C++ development files, libzmq development files and clang-tidy are unavailable; Windows MSYS2 UCRT64 is not present.

Supplementary Linux C++20 Release configuration/build succeeded for all targets configured with the available dependencies. CTest: 26 passed, 1 skipped of 27 (`laptop_dependency_gate`). The Windows `windows-release` preset and complete OpenCV/ZeroMQ/UI target matrix were not run. Focused ASan/UBSan-instrumented builds and CTest for `status_builder`, `performance_metrics`, `status_panel_client`: 3/3 passed. The full sanitizer build/suite was not completed. `clang-tidy` was checked and is `NOT RUN — executable not installed`. Full logs and environment inventory are under `docs/reports/m6/evidence/`.

### Task 5 — Baseline/profile feasibility

Created sorted SHA-256 source manifest with 172 entries and separately hashed approved M6 spec/plan at execution entry. Documented existing timing boundaries and their aggregation limits in `docs/reports/m6/baseline-after/host-software-baseline.md`. The three static JPEGs and Python ROI evaluator are not a repeatable native full-pipeline replay; no narrower comparable native component profile was available. `OFFLINE FULL-PIPELINE PROFILE: UNAVAILABLE`.

### Task 6 — Optimization disposition

`OPTIMIZATION: NOT PERFORMED — NO COMPARABLE PROFILE`. No production optimization was selected or performed. This follows the approved plan's no-change path; no production source, tests, CMake or runtime configuration were changed.

### Task 7 — Readiness decision

`SOFTWARE READINESS: BLOCKED`. Reasons: required Windows MSYS2 UCRT64 Release build/full CTest not run; OpenCV/libzmq-gated integration and UI tests unavailable in this environment; adequate labelled detection-quality dataset is missing; independent readiness review was not performed. The Native executor performed a self-review only; no independent reviewer/subagent was available. Hardware evidence remains `BLOCKED` / `UNVERIFIED`; there is no Pi build, real camera, CAM SET device readback or sustained FPS claim.

Evidence index: `docs/reports/m6/README.md`; detailed matrix: `docs/reports/m6/software-readiness.md`. No M1–M5 spec/plan, M6 spec, production source, test source, CMake file, runtime setting or calibration file was changed.

M6 documentation self-review additionally compared template timing column names with the actual `vision_timing_ms` publisher in `service_main.cpp`. A shorthand-name mismatch in the newly created templates was corrected to the exact JSON keys (`color_conversion`, `field_region`, `mask`, `connected_components`, `cluster`, `total`). No source/specification contract was modified.

## M6 independent readiness review — 2026-11-30

Independent reviewer: separate session, not the M6 author. Verdict `APPROVED` (0 Critical / 0 Important / 5 Minor). Report: `docs/reports/code-reviews/2026-11-30-m6-software-readiness-review.md`.

### Package identity

- ZIP SHA-256 `385583078B4008B188ECD29EF4C01A256DAD96269DFE9CA1D9FFA79847C68B16` matches the supplied `.sha256`.
- `SHA256SUMS.txt`: 25 entries, 0 mismatch/missing.
- `approved-inputs.sha256`: spec hash matches the spec file; plan hash refers to the pre-execution plan text, which was not preserved (Minor M-2). Execution-progress edits are summarized in `change-summary.md`.
- `source-manifest.sha256`: 172/172 scope entries reachable in the active tree; 167 byte-identical, 5 differ only by CRLF→LF (`atomic_file_test.cpp`, `json_config_test.cpp`, `opencv_app_test.cpp`, `hsv_color_test.cpp`, `third_party/nlohmann/json.hpp`) and are content-identical to the input archive. Policy documented in `docs/reports/m6/README.md` (Minor M-1).
- Append-only checked: active `TASKS_LOG.md` (271 lines) and `docs/VERIFICATION.md` (306 lines) were prefixes of the packet versions.

### Contract checks

- `PerformanceMetrics`: 3000-sample maximum window, 100-sample minimum, `k = ceil(0.01 * M)` worst-interval mean, `1000 / mean_dt_ms`, cached at most 1 Hz; `minimum_inter_frame_fps_run` separate.
- `service_main.cpp`: additive `vision_timing_ms` keys and `performance` keys `p1_low_fps_window`, `p1_low_window_samples`, `average_publish_fps_run`; legacy root `fps` unchanged.
- `status_panel_client` / `ui_status`: missing PI metrics remain absent/`N/A`; no legacy-root fallback; PC metrics separate.
- `tests/laptop/opencv_app_test.cpp` asserts PI NOW/EMA/AVG/MIN/P1, `N/A` and PC NOW/AVG; passed on Windows.
- Three JPEG fixtures and `manifest.json` hashes match `benchmark-readiness.md`; the Python ROI evaluator was reproduced with identical coverage/retention.

### Windows host verification

MSYS2 UCRT64, GCC 16.2.0, CMake/CTest 4.5.1, Release, C++20, OpenCV 5.0.0, libzmq 4.3.5, `BUILD_TESTING=ON`, `CMAKE_PREFIX_PATH=C:/msys64/ucrt64`. Equivalent to `windows-release` for generator/type/prefix; `CAMERA_CPP_WERROR` not set. Configure/build exit 0; `camera_ui.exe`, `camera_service.exe` and all test targets built. Full CTest: **42/42 passed**, 0 skipped, 28.86 s, including `opencv_app`, `pi_zmq_loopback`, `performance_metrics`, `status_panel_client`, `tracking`, `gate_cluster`. Logs and hashes: `docs/reports/m6/evidence/windows-ucrt64-review/`.

### Updated status

`SOFTWARE READINESS: READY_FOR_HARDWARE` (software gate). `DETECTION QUALITY: UNVERIFIED`; `PI BUILD`, `PI RUNTIME`, `CAMERA HARDWARE`, `CAM SET readback`, `SUSTAINED PERFORMANCE`, `ROBOT LOAD` remain `BLOCKED`/`UNVERIFIED`; `M6: ACCEPTED` not claimed. Full sanitizer suite and `clang-tidy` remain not completed. No production source, test, CMake, runtime or calibration change was made by the review or by applying the packet.
