# M7 Review Verification — проверка внешнего ревью M6/M7

**Дата:** 2026-11-30  
**Проверенные материалы:** `RCL_CH-for-recording.zip`, `RCL_M6_SOFTWARE_READINESS_NATIVE_2026-11-30.zip`, `RCL_M7_SPECIFICATION_DRAFTS_2026-11-30.zip`, а также handoff ZIP и файлы исходников, на которые ссылаются M7 specs.  
**Результат:** внешнее ревью содержит существенные ошибки в оценке M6; несколько замечаний по M7 подтверждаются или частично подтверждаются и внесены в M7A/M7B.

## 1. M6: утверждения внешнего ревью, не подтверждённые первичными материалами

| Утверждение внешнего ревью | Что содержит M6 Native supplement | Вердикт |
|---|---|---|
| `SOFTWARE READINESS: READY_FOR_HARDWARE` | `docs/reports/m6/software-readiness.md` line 10: `SOFTWARE READINESS: BLOCKED` pending Windows MSYS2 UCRT64 Release build/CTest and independent review | **Опровергнуто** |
| Windows UCRT64 full build и UI build — PASS | `software-readiness.md` line 23: `WINDOWS UI BUILD/RUN VERIFIED: BLOCKED`; MSYS2 UCRT64 не запускался | **Опровергнуто** |
| Текущий M6 CTest — 42/42 | M6 supplement сообщает Linux Release 26 passed, 1 skipped из 27; `42/42` в `TASKS_LOG.md` (M4/M5 entries lines 251, 257, 268) относится к историческим M4/M5 прогонам | **Неверная атрибуция** |
| Independent M6 readiness review — APPROVED, 0 Critical / 0 Important / 5 Minor | `software-readiness.md` line 30 явно указывает `INDEPENDENT READINESS REVIEW: NOT PERFORMED`, только self-review; отдельный M6 review report в ZIP отсутствует | **Опровергнуто** |
| В архиве M6 уже `READY_FOR_HARDWARE` | `software-readiness.md` lines 11, 13, 28: detection quality `UNVERIFIED`, no comparable profile, optimization not performed | **Опровергнуто** |
| Все M6 artifacts уже входят в `RCL_CH-for-recording.zip` | Проверка ZIP listing: исходный source ZIP не содержит `docs/reports/m6/` и M6 spec/plan; эти документы поступили отдельным 26-file M6 supplement ZIP. Наличие файлов в какой-либо внешней рабочей копии вне переданного ZIP проверить нельзя | **Не соответствует составу архивов** |

Подтверждённые M6 статусы из supplement:

- `SOFTWARE READINESS: BLOCKED`.
- `DETECTION QUALITY: UNVERIFIED` — три JPEG с приблизительными ROI не являются labelled ground truth для M6 §5.3.
- `OFFLINE FULL-PIPELINE PROFILE: UNAVAILABLE`.
- `OPTIMIZATION: NOT PERFORMED — NO COMPARABLE PROFILE`.
- `WINDOWS UI BUILD/RUN VERIFIED: BLOCKED`.
- `PI BUILD VERIFIED`, `CAMERA HARDWARE VERIFIED`, `SUSTAINED PERFORMANCE VERIFIED` — `BLOCKED`.
- `CAM SET READBACK: BLOCKED`.
- `INDEPENDENT READINESS REVIEW: NOT PERFORMED`.

Следовательно, M6 не закрывает hardware readiness. M7 planning может идти как отдельная проектная работа; live camera/pose integration и hardware acceptance нельзя объявлять разрешёнными или проверенными за счёт исторического M4/M5 42/42.

## 2. M7A: подтверждённые замечания и исправления

1. **Аппаратная схема не была достаточно отделена от факта.** M7 task ledger содержит более раннее описание GPIO ticks и более позднее описание аналоговых SIN/COS через ADS7828 `0x48` плюс INDEX через PCF8574 `0x20`; I²C master не выбран. M7A §3.1/§5.1 теперь явно маркирует это как запись ledger, а не физически проверенную схему.
2. **INDEX edge capture.** Текущий уровень PCF8574 при polling не доказывает, что короткий INDEX pulse будет зарегистрирован. В M7A теперь разделены `index_level`, edge/event и `index_capture_mode` (`edge_latched`, `polled_level`, `unavailable`); pulse timing нельзя выдумывать.
3. **Синхронность ADC samples.** Если чтение каналов выполняется последовательно, нельзя выдавать все четыре wheel samples за одновременные. Спецификация требует per-channel timestamp или измеренный scan offset.
4. **Field geometry.** В исходном `FieldMap::FieldMap(float, float, float)` аргументы размеров игнорируются. Это прямо отражено в M7A/M7B; constructor defaults запрещено использовать как фактический профиль.
5. **Официальные размеры поля.** README содержит reference 2026 geometry 158×219 cm, goal 60×10×7.4 cm, line 20 mm, но предупреждает о местной адаптации. Размеры не активируются автоматически как runtime profile.
6. **Camera transform.** `downscale_and_rotate()` в проверенном `v4l2_capture.cpp` выполняет `cv::resize` до 640×360; поворота в этой функции нет. M7A теперь требует повторный аудит полной трансформационной цепочки до утверждения координатной математики.
7. **M7A/M7B общий profile.** M7A теперь требует один immutable, versioned field geometry profile и публикацию `profile_id`; M7B обязана сверить точный profile id/schema/frame и закрываться при mismatch.
8. **Status contract.** JSON example M7A приведён к безопасному `unavailable` состоянию с `null`, без демонстрационных полевых координат. Уточнены значения `age_ms`, source age, object age, per-wheel health и uncertainty.
9. **Открытые решения сохранены.** Runtime owner, I²C master, реальная wheel geometry, filter, coordinate frame, camera calibration и numerical acceptance thresholds не объявлены принятыми.

## 3. M7B: подтверждённые замечания и исправления

1. Требование exact profile match формализовано: Pi и Windows используют один versioned immutable profile; missing/mismatch приводит к `FIELD MAP UNAVAILABLE` / `FIELD MAP PROFILE MISMATCH`, без приблизительной геометрии.
2. M1 transport stale (>2.0 s) и M7A pose freshness теперь отдельные проверки. Status может быть transport-fresh, но pose уже stale.
3. Добавлен отдельный уровень `WINDOWS UI FIXTURE RUNTIME` для запуска `camera_ui.exe` с fixture/replay payloads. Это доказывает только отображение на Windows, а не живой Pi→Windows path и не `ROBOT LOAD VERIFIED`.
4. Полная приёмка по-прежнему требует live Pi→Windows payload и отдельный `ROBOT LOAD VERIFIED`.
5. Существующий `RADAR`, `camera_laptop_ui` (SDL target), PC LOCAL и legacy `dist_cm` запрещены как fallback.
6. M6 dependency синхронизирована с действительным M6 Native report (`BLOCKED`), а не с неподтверждённым `READY_FOR_HARDWARE`.

## 4. Созданные планы

- `docs/superpowers/plans/2026-11-30-m7a-robot-pose.md` — отдельный план M7A; отделяет software decision gate 0A от hardware decision gate 0B. Это позволяет планировать deterministic host-side core без оборудования, не выдумывая факты о физической схеме.
- `docs/superpowers/plans/2026-11-30-m7b-field-radar-view.md` — отдельный план M7B; зависит от замороженного M7A v1 contract и общего field profile. Разделяет fixture UI runtime и live hardware acceptance.

Оба плана подготовлены по `writing-plans` и `planning-and-task-breakdown`: Goal, Architecture, Tech Stack, Spec, Global Constraints, Review Focus, decision gates, точные будущие paths, TDD steps, build/test verification и acceptance criteria.

## 5. Границы выполненной работы

- Изменены только M7A/M7B specification drafts и созданы M7A/M7B implementation plans плюс этот review report.
- M6 specification/plan/evidence и M1–M5 specs/plans не изменялись.
- Production source, tests и CMake files не изменялись.
- Сборки, тесты, Pi/камера/I²C/GPIO/USB/serial и robot-load не запускались.
- M7A и M7B остаются `DRAFT`; создание plans не означает одобрение спецификаций или разрешение реализации.

## Subsequent user decision — direct Pi I²C acquisition (2026-11-30)

После исходного ревью пользователь уточнил: I²C-данные поступают на Raspberry Pi непосредственно; Pi является I²C master/controller для M7A sensor path, а Nano не ретранслирует ADS7828/PCF8574/MPU6050 samples через USB `T_ENC`. Поэтому фраза исходного ревью «I²C master не выбран» описывает состояние на момент первичного аудита и более не является актуальным открытым решением.

Открытым остаётся не выбор Pi-vs-Nano, а физическая проверка прямой Pi I²C топологии: схема/BOM, level shifting, адреса и каналы, bus timing, INDEX capture и runtime polling owner. См. `2026-11-30-pi-direct-i2c-decision.md`. Аппаратные действия не выполнялись.
