# Временный запуск нативного сервиса на Raspberry Pi

Статус: процедура впервые задокументирована как `[UNVERIFIED ON HARDWARE]`, но 2026-11-19 пользователь явно разрешил доступ к Pi, и временный запуск был выполнен — details и фактические результаты в `docs/VERIFICATION.md`. Ниже остаётся описание самой процедуры.

## Принципы безопасности

- Запуск только во временном каталоге `/tmp/camera_cpp_smoke`; постоянный systemd-сервис не создаётся и не включается.
- Сервис запускается только с `--no-serial`; последовательный порт и робот не трогаются.
- Перед запуском сохраняются и хешируются существующие конфигурационные файлы; после остановки они восстанавливаются.
- `ssh` и `rsync` используют уже настроенный ключ оператора; пароли и ключи в репозиторий не попадают.
- Если не выполняется хотя бы один шаг, результат остаётся `[UNVERIFIED ON HARDWARE]` и в отчёте пишется `BLOCKED`, а не `done`.

## Требования к сборке

Для Raspberry Pi 4 используется профиль `pi-release`: C++20, Release и `-mcpu=cortex-a72` при ARM-сборке. Рекомендуется Raspberry Pi OS 64-bit (AArch64). Установите `build-essential`, `cmake`, `pkg-config`, `libopencv-dev` и `libzmq3-dev`; скрипт включает строгую проверку наличия runtime-зависимостей. Требования к GCC/CMake, optional C++23 и команды ручной сборки описаны в `docs/CPP_STANDARD.md`.

Скрипт использует `PI_BUILD_JOBS=2` по умолчанию, чтобы не создавать избыточную нагрузку по памяти. Значение можно переопределить в окружении.

## Переменные окружения

```bash
export PI_HOST=10.90.163.51          # Raspberry Pi address
export PI_USER=twox
export PI_DIR=/tmp/camera_cpp_smoke
export PC_HOST=10.90.163.120        # Windows PC address (camera_ui)
```

`PC_HOST` — IP Windows-компьютера, на котором `camera_ui` слушает команды на TCP 5557/5559 (передаётся как `--laptop-ip`). Значение `10.90.163.120` было видно в баннере SSH на Pi как адрес клиента, но обязательно сверьте его с `ipconfig` на Windows. Pi публикует видео на всех интерфейсах через `--bind-host '*'`. Для локальной проверки без UI на другом компьютере используйте `127.0.0.1`.

## 1. Подготовка и резервная копия

```bash
bash scripts/deploy_pi_temp.sh
```

Скрипт:

1. проверяет наличие `ssh`, `rsync`, `cmake` и компилятора на Pi;
2. создаёт `$PI_DIR` и `$PI_DIR/backup/<метка времени>`;
3. копирует туда найденные `saved_gates.json`, `camera_settings.json`, `field_map.json`, `distance_calib.json` и сохраняет `sha256sum`;
4. синхронизирует исходники из этого репозитория без `build*/`, `local/`, `.git`, `graphify-out/`;
5. собирает только `camera_service` в `$PI_DIR/build` через preset `pi-release` (C++20, Release, Cortex-A72 tuning на ARM) с двумя параллельными задачами по умолчанию;
6. **не запускает** сервис автоматически.

## 2. Временный запуск

```bash
ssh "${PI_USER}@${PI_HOST}" \
  "cd ${PI_DIR} && nohup ./build/src/camera_service \
   --no-serial --bind-host '*' --laptop-ip '${PC_HOST}' \
   --port-video 5555 --port-colors 5557 --cam-settings-port 5559 \
   > service.log 2>&1 & echo \$! > service.pid"
```

Проверка слушающего порта:

```bash
ssh "${PI_USER}@${PI_HOST}" "ss -ltnp | grep ':5555'"
```

Ожидается: процесс `camera_service`, порт 5555 слушается. Если порт занят старым Python-сервисом, не используйте `--port-video 5555`; выберите временные порты по разделу Task 20 плана и передайте их в smoke-скрипт.

## 3. Захват мультипарт-кадра

С ноутбука:

```bash
python tests/integration/pi_service_smoke.py \
  --host "$PI_HOST" --duration 5 \
  --output local/pi_smoke_summary.json
```

Ожидается: кадры с префиксом JPEG `FF D8` и суффиксом `FF D9`, второй кадр — корректный JSON с полями `src`, `gates`, `fps`. Скрипт печатает JSON-сводку и возвращает код 0 только если получено хотя бы одно валидное сообщение.

## 4. Необязательная проверка CAM SET

По умолчанию отключена, так как изменяет физические настройки камеры. Для осознанного запуска:

```bash
python tests/integration/pi_service_smoke.py \
  --host "$PI_HOST" --duration 5 --probe-cam-set
```

Безопасное значение — целочисленный `gamma` в пределах legacy-диапазона `72..500`. Ответа на сокете CAM SET нет: успех определяется только по логу `service.log` и readback камеры. Значение нужно вернуть из резервной копии.

## 5. Остановка и восстановление

```bash
bash scripts/stop_pi_temp.sh
```

Скрипт читает `service.pid`, проверяет, что процесс действительно является `camera_service` из `$PI_DIR`, посылает `TERM`, ждёт исчезновения порта и печатает результат. После остановки:

```bash
ssh "${PI_USER}@${PI_HOST}" "ss -ltnp | grep ':5555' || echo 'port closed'"
```

Восстановление конфигов:

```bash
ssh "${PI_USER}@${PI_HOST}" \
  "cd ${PI_DIR} && LATEST=\$(ls -1d backup/* | tail -1) && \
   for f in saved_gates.json camera_settings.json field_map.json distance_calib.json; do \
     if [ -f \"\$LATEST/\$f\" ]; then cp -a \"\$LATEST/\$f\" ./\"\$f\"; fi; \
   done && sha256sum saved_gates.json camera_settings.json field_map.json distance_calib.json 2>/dev/null"
```

Сравните хеши с сохранёнными до запуска.

## 6. Документирование

Фактические команды, вывод, версии пакетов, тайминги и все незавершённые пункты вносятся в `docs/VERIFICATION.md`. Пока hardware-прогон не выполнен, все утверждения остаются `[UNVERIFIED ON HARDWARE]`.

M3 addendum (2026-11-27): if `saved_gates.json.bak` exists, copy it with `saved_gates.json` as user data and include it in the checksum; if absent, skip it. Never include `.bak` in source archives.