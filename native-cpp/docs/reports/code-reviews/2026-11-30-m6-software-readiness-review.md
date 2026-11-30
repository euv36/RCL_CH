# M6 `camera-optimization-acceptance` — независимый review Software Readiness — 2026-11-30

**Вердикт:** `APPROVED` (Critical: 0, Important: 0, Minor: 5).

**Объект review:** `RCL_M6_SOFTWARE_READINESS_NATIVE_2026-11-30.zip`, SHA-256 `385583078b4008b188ecd29ef4c01a256dad96269dfe9ca1d9ffa79847c68b16` (совпадает с `.sha256`). Пакет содержит только документацию/логи, 26 файлов; исходников и тестов в нём нет.

**Рецензент:** эта сессия (DeepSeek V4.1 Flash), не автор пакета (ChatGPT). Review read-only: код, spec, plan, runtime-файлы не изменялись.

**Область:** M6 Tasks 1–7 (Software Preparation / Readiness). Hardware Tasks 8–12 не выполнялись и в review не входят.

## 1. Итог

- Пакет честно фиксирует `SOFTWARE READINESS: BLOCKED`, `DETECTION QUALITY: UNVERIFIED`, `OFFLINE FULL-PIPELINE PROFILE: UNAVAILABLE`, `OPTIMIZATION: NOT PERFORMED — NO COMPARABLE PROFILE`; host-результаты нигде не выданы за Pi/hardware, 24+ FPS не заявлены.
- Source identity подтверждена: все 172 записи `source-manifest.sha256` соответствуют активному дереву; 5 расхождений — только CRLF→LF-нормализация, содержимое идентично (см. M-1).
- Утверждения Task 2 совпадают с фактическим кодом: p1 = M4 §4.1, окно 3000/минимум 100, кэш ≤1 Гц; JSON-ключи `p1_low_fps_window`, `p1_low_window_samples`, `vision_timing_ms.*`; PI-метрики в UI не падают обратно на legacy root `fps`.
- Независимо выполнен Windows MSYS2 UCRT64 Release build (GCC 16.2.0, CMake 4.5.1, OpenCV 5.0.0, libzmq): сборка 100 %, CTest **42/42 passed**, включая `opencv_app`, `pi_zmq_loopback`, `performance_metrics`, `status_panel_client`, `tracking`, `gate_cluster`. Это закрывает единственный отсутствовавший software-блокер автора.
- После внесения этого review и Windows-записи в матрицу: `SOFTWARE READINESS: READY_FOR_HARDWARE`. `DETECTION QUALITY` остаётся `UNVERIFIED`, hardware — `BLOCKED/UNVERIFIED`; `M6: ACCEPTED` не достигнут и не может быть достигнут без Pi/камеры.

Авторский self-review не переоценивает результат: заявленные ограничения и причины BLOCKED корректны. `INDEPENDENT READINESS REVIEW` закрывается этим отчётом.

## 2. Выполненные проверки

| Проверка | Результат |
|---|---|
| ZIP SHA-256 vs `.sha256` | PASS |
| `SHA256SUMS.txt` (25 записей) | PASS, 0 mismatch/missing |
| `approved-inputs.sha256`: spec | PASS, `6FE969B2…80E9` совпадает с файлом spec |
| `approved-inputs.sha256`: plan | Хэш `13B1C5CD…8CCC` не совпадает с plan в пакете (`5E96AEA5…A717`) — см. M-2 |
| `source-manifest.sha256`: охват | 172/172 файлов scope (src, tests, tools, third_party, cmake, CMakeLists, CMakePresets) |
| `source-manifest.sha256`: содержимое | 167/172 совпали побайтно; 5/172 — CRLF→LF, после нормализации совпали все 5 (M-1) |
| `TASKS_LOG.md`: append-only | PASS: активные 271 строка — префикс пакетных 284 |
| `docs/VERIFICATION.md`: append-only | PASS: активные 306 строк — префикс пакетных 345 |
| p1 формула и окно | PASS: `performance_metrics.{hpp,cpp}`, `k=ceil(0.01*M)`, mean worst k, `1000/mean_ms`, cache 1 s |
| JSON publisher | PASS: `service_main.cpp` строки 625–652 |
| M1 parser / M5 formatter | PASS: optional-поля, `N/A`, PI/PC раздельно, legacy fallback отсутствует |
| `opencv_app_test.cpp` assertions | PASS: PI NOW/EMA/AVG/MIN/P1, N/A, PC NOW/AVG присутствуют; тест прошёл на Windows |
| Fixtures | PASS: 3 JPEG SHA-256 и `manifest.json` совпадают с `benchmark-readiness.md` |
| Python ROI diagnostic | PASS, воспроизведён: coverage 0.4829/0.5239/0.5034, blue retention 1.0, yellow 0.9723, corners 0.0 |
| Windows UCRT64 Release build | PASS: `camera_ui.exe`, `camera_service.exe`, все тестовые targets |
| Windows full CTest | PASS: 42/42, 0 skipped/failed, 28.86 s |
| Host→Pi inference | Отсутствует: все hardware-категории отдельно BLOCKED/UNVERIFIED |
| Checkpoint | Соответствует no-change path: code-change ZIP не требуется (plan Task 6/7) |

Windows-прогон выполнялся на активном дереве с эквивалентными `windows-release` настройками: generator MinGW Makefiles, Release, C++20, `CMAKE_PREFIX_PATH=C:/msys64/ucrt64`, `BUILD_TESTING=ON`, `CAMERA_CPP_WERROR=OFF`. Это не буквальный `cmake --preset windows-release` (binaryDir вынесен в Temp), но состав targets/флагов тот же.

## 3. Findings

### M-1 (Minor) — source manifest посчитан по LF-нормализованной копии

5 из 172 записей не совпадают с байтами активного дерева: `tests/common/atomic_file_test.cpp`, `tests/common/json_config_test.cpp`, `tests/laptop/opencv_app_test.cpp`, `tests/vision/hsv_color_test.cpp`, `third_party/nlohmann/json.hpp`. Это ровно все текстовые файлы с CRLF в активном дереве. После CRLF→LF нормализации их SHA-256 совпадают с manifest и с записями входного архива `RCL_CH-for-recording.zip`; разница в размерах равна числу CRLF (например, `json.hpp`: 978 962 → 953 436). Содержимое идентично, риска нет.

**Почему важно:** без этой оговорки будущий аудитор увидит 5/172 mismatch и заподозрит изменение исходников. **Рекомендация:** одной строкой в `docs/reports/m6/README.md` зафиксировать политику «hashes are over LF-normalized text; CRLF working copies are content-identical» либо пересчитать manifest по рабочему дереву.

### M-2 (Minor) — approved plan не сохранён в исходном виде

`approved-inputs.sha256` содержит хэш плана `13B1C5CD…8CCC`, но единственный доступный файл плана — исполненная версия `5E96AEA5…A717`. Исходного текста плана нет ни в пакете, ни в активном дереве, ни во входном ZIP. Изменения плана (progress/checkboxes) задокументированы в `change-summary.md`, но проверить постфактум, что изменены только они, невозможно.

**Рекомендация:** хранить копию утверждённого плана рядом с `approved-inputs.sha256` либо явно указать, что plan — living document и его хэш фиксирует только точку старта.

### M-3 (Minor) — sanitizer evidence не содержит флагов сборки

`software-readiness.md` документирует команду с `-fsanitize=address,undefined`, но в `sanitizer-configure.log`/`sanitizer-focused-build.log` нет compile flags или `compile_commands.json`; по логам нельзя независимо подтвердить, что бинарники действительно инструментированы. Прогон заявлен как supplementary, full sanitizer не выполнялся, поэтому на readiness это не влияет.

**Рекомендация:** сохранять `CMakeCache.txt`/`compile_commands.json` или `-v` фрагмент для sanitizer-прогона.

### M-4 (Minor) — обрыв в `environment.txt`

Файл заканчивается строкой `clang-tidy:` без вывода/кода возврата. Статус `NOT RUN` корректно указан в отчётах, но сам inventory-лог выглядит обрезанным. **Рекомендация:** добавить `clang-tidy: not found` или exit code.

### M-5 (Minor, delivery) — пакет не применён к активному дереву

В `native-cpp/` отсутствуют M6 spec/plan, `docs/superpowers/templates/m6-*`, `docs/reports/m6/`; в `TASKS_LOG.md` и `docs/VERIFICATION.md` нет M6-записей. Пакет живёт только в `Downloads`/Temp. Пока документы не внесены, новая сессия по AGENTS.md не увидит M6 вообще, а `software-readiness.md` останется в состоянии `BLOCKED`, хотя Windows-блокер уже закрыт.

**Рекомендация (после явного разрешения пользователя):** скопировать spec/plan/templates/`docs/reports/m6/`, добавить append-only записи M6 в `TASKS_LOG.md`/`VERIFICATION.md`, обновить матрицу/чекбоксы: Windows build/CTest — PASS (42/42), independent review — PASS (этот отчёт), итог — `READY_FOR_HARDWARE`. Runtime-файлы и `saved_gates.json` не трогать.

## 4. Что осталось непроверенным

- Pi ARM64 build/runtime, реальная камера `/dev/video0`, CAM SET device readback, thermal/throttling.
- Sustained 24+ FPS и три scored runs: не выполнялись, значений нет.
- `DETECTION QUALITY`: три JPEG с приблизительными ROI не дают gate precision/recall, identity, occlusion, confidence, G3.
- Windows `camera_ui` runtime с живым Pi; полный sanitizer suite; clang-tidy.

Эти пункты не являются дефектами review: они корректно помечены `BLOCKED`/`UNVERIFIED` и относятся к hardware-стадии.

## 5. Трассировка требований spec

| Требование | Evidence | Статус |
|---|---|---|
| §1 пороги 24/22, ≥60 s, 3 runs | Шаблон `m6-hardware-scored-run.md`; прогонов нет | UNVERIFIED (hardware) |
| §1.2 p1 = M4 §4.1 | Код + `performance_metrics_test` + Windows CTest | PASS |
| §4 раздельные instant/smoothed/run-average, min IF, stage timings | Код и JSON проверены | PASS |
| §5 стадии, запрет host→Pi | Матрица и отчёты разделяют категории | PASS |
| §5.3 quality | `benchmark-readiness.md`, ROI diagnostic | UNVERIFIED (корректно) |
| §6 no-profile path | Task 6 no-change, обоснование | PASS |
| §9 hardware/CAM SET/thermal | Не выполнялось | BLOCKED |
| §10 итоговые статусы | `software-readiness.md` | BLOCKED → READY_FOR_HARDWARE после M-5 |
| §11 документация/checkpoint | Append-only логи; no-change path не требует code ZIP | PASS (после применения) |

## 6. Решение

**APPROVED.** Critical/Important findings нет; Minor-пункты не блокируют software readiness. После выполнения M-5 (внесение документов и записей) и фиксации Windows 42/42 корректный статус — `SOFTWARE READINESS: READY_FOR_HARDWARE`, при сохранении `DETECTION QUALITY: UNVERIFIED` и `HARDWARE ACCEPTANCE: UNVERIFIED`. `M6: ACCEPTED` требует отдельных Pi/hardware-прогонов и нового review hardware-evidence.

Не проверял: Pi/hardware, реальный FPS, Windows UI runtime с камерой. Риск: Windows-сборка выполнена эквивалентными флагами, а не буквальным preset `windows-release`.
