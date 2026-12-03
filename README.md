# RCL_CH — RoboFootball camera

Снимок проекта RoboFootball camera в ветке **`for-recording`**.

> Ветка называется `for-recording`, а не `for recording`: пробелы в именах git-веток запрещены.

## Быстрый старт

Клонируйте именно ветку `for-recording` — в `main` лежит старый проект:

```bash
git clone --branch for-recording https://github.com/euv36/RCL_CH.git
cd RCL_CH
```

Если `git` не установлен: откройте ссылку на GitHub, переключите ветку на
`for-recording`, нажмите **Code → Download ZIP** и распакуйте архив.

Дальше:

- Raspberry Pi: раздел **1.1** — зависимости, сборка и запуск `camera_service`.
- Windows: раздел **1.2** — MSYS2, сборка `camera_record`.
- Запись: раздел **2**, вариант A.
- Если что-то не работает: раздел **6**.

## Что лежит в репозитории

| Путь | Что это |
|---|---|
| `native-cpp/` | Активная версия проекта: C++20, Raspberry Pi 4 + Windows UI |
| `UniKostyl/` | Старый Python/Arduino-проект калибровки робота; не изменялся |

Основная документация проекта — в `native-cpp/docs/`. Полная инструкция по
связке Windows ↔ Raspberry Pi: [`native-cpp/docs/PC_UI_WORKFLOW.md`](native-cpp/docs/PC_UI_WORKFLOW.md).

## 1. Подключение к Raspberry Pi по сети

### Схема

```
Raspberry Pi 4B                         Windows PC
camera_service                          camera_ui
  camera → JPEG + JSON  ── TCP 5555 ──▶  приём видео и статуса
  приём настроек       ◀── TCP 5557 ──  цвета/LAB порогов
  приём CAM SET        ◀── TCP 5559 ──  команды камеры
```

Pi отправляет видео на Windows. Windows открывает порты `5557` и `5559`,
к которым подключается Pi. Видео идёт в обратную сторону: Windows подключается
к Pi на порт `5555`.

Оба устройства должны быть в одной доверенной локальной сети. Соединение
использует обычный TCP/ZeroMQ без шифрования и авторизации — не выставляйте
порты в интернет.

### 1.1. Что нужно на Pi

- Raspberry Pi 4 Model B, 64-bit Raspberry Pi OS.
- Камера, доступная как V4L2-устройство `/dev/video0`. Проект открывает
  камеру через `cv::CAP_V4L2`; libcamera напрямую не используется. Если
  `/dev/video0` нет, `camera_service` завершится с `camera open failed`.
- CMake, C++20-компилятор, OpenCV и libzmq.

Установка зависимостей на Raspberry Pi OS:

```bash
sudo apt update
sudo apt install -y git cmake g++ pkg-config libopencv-dev libzmq3-dev
```

Проверка камеры:

```bash
ls -l /dev/video0
```

Если камера CSI не создаёт `/dev/video0`, сначала включите для неё
V4L2-совместимый режим. Без `/dev/video0` сервис не запустится.

Клонирование (если ещё не клонировали в разделе «Быстрый старт»):

```bash
git clone --branch for-recording https://github.com/euv36/RCL_CH.git
cd RCL_CH/native-cpp
```

Сборка только сервиса (без тестов):

```bash
cmake --preset pi-release
cmake --build --preset pi-release --target camera_service --parallel 2
```

Запуск:

```bash
./build/src/camera_service \
  --device /dev/video0 \
  --laptop-ip <PC_IP> \
  --no-serial
```

- `<PC_IP>` — адрес **Windows-компьютера**, а не Pi. Узнать его на Windows:
  `ipconfig`.
- `--no-serial` обязателен для первой проверки: сначала видео, потом настройки
  ворот, и только потом serial/моторы.
- Сервис слушает TCP `5555` на Pi и сам подключается к PC на `5557` и `5559`.

### 1.2. Что нужно на Windows

Установите [MSYS2](https://www.msys2.org/) и откройте терминал **MSYS2 UCRT64**
(не обычный PowerShell и не MinGW64). Обновите пакеты и установите зависимости:

```bash
pacman -S --needed git \
  mingw-w64-ucrt-x86_64-gcc \
  mingw-w64-ucrt-x86_64-cmake \
  mingw-w64-ucrt-x86_64-make \
  mingw-w64-ucrt-x86_64-pkgconf \
  mingw-w64-ucrt-x86_64-opencv \
  mingw-w64-ucrt-x86_64-zeromq
```

Если ещё не клонировали:

```bash
git clone --branch for-recording https://github.com/euv36/RCL_CH.git
cd RCL_CH/native-cpp
```

Сборка:

```bash
export CAMERA_CPP_TOOLCHAIN_PREFIX=C:/msys64/ucrt64
cmake --preset windows-release
cmake --build --preset windows-release --target camera_ui camera_record --parallel 2
```

`camera_record.exe` появится в `build-windows-release/src/`. Запускайте его из
того же терминала **MSYS2 UCRT64**: там уже прописан путь к DLL OpenCV и libzmq.
Если запускаете из PowerShell, сначала добавьте этот путь:

```powershell
$env:PATH = "C:\msys64\ucrt64\bin;$env:PATH"
```

Иначе Windows может выдать ошибку о missing DLL (`libopencv_...dll`,
`libzmq-...dll`, `libstdc++-6.dll`).

Разрешите входящие подключения к `camera_ui.exe` на TCP `5557` и `5559`
(только для доверенного сетевого профиля Private):

```powershell
New-NetFirewallRule -DisplayName "Camera UI ZMQ colors 5557" -Direction Inbound -Action Allow -Protocol TCP -LocalPort 5557 -Profile Private
New-NetFirewallRule -DisplayName "Camera UI ZMQ CAM SET 5559" -Direction Inbound -Action Allow -Protocol TCP -LocalPort 5559 -Profile Private
```

Эти правила нужны только для UI. Для записи через `camera_record` они не
требуются: утилита сама подключается к Pi на порт `5555`.

Запуск:

```powershell
cd native-cpp
.\build-windows-release\src\camera_ui.exe --source=<PI_IP>
```

`<PI_IP>` — адрес Raspberry Pi. В окне UI можно нажать `CONNECT` и ввести
`<PI_IP>` или `<PI_IP>:5555`.

### 1.3. Проверка соединения

1. На Pi запущен `camera_service`, камера открылась без ошибок.
2. С Windows доступен TCP `5555` на Pi.
3. В `camera_ui` нажато `CONNECT`.
4. UI считается подключённым только после первого корректного JPEG-кадра.

Если видно `No video frames`:

- проверьте, что `camera_service` не упал и камера не занята другим процессом;
- проверьте адрес Pi и порт `5555`;
- проверьте, что Windows и Pi действительно видят друг друга (`ping`);
- на Pi не должно быть одновременно двух процессов, открывающих камеру.

Если не работают настройки ворот или CAM SET — проверьте, что Windows-фаервол
разрешает входящие `5557`/`5559`, а в команде запуска Pi указан правильный
`--laptop-ip`.

## 2. Как снять видео

`camera_service` сам не пишет файл, но в проекте есть отдельная утилита
`camera_record`. Она подключается к тому же потоку Pi, что и UI, и пишет
`640×360` без оверлеев. Для `1920×1080` нужен прямой захват камеры.

### Вариант A — `camera_record` (рекомендуется для демонстрации)

Если ещё не собрали утилиту, соберите её в **MSYS2 UCRT64**:

```bash
cd RCL_CH/native-cpp
cmake --build --preset windows-release --target camera_record --parallel 2
```

Запустите `camera_service` на Pi, затем на Windows:

```powershell
# в PowerShell, если каталог C:\msys64\ucrt64\bin ещё не в PATH
$env:PATH = "C:\msys64\ucrt64\bin;$env:PATH"

.\build-windows-release\src\camera_record.exe `
  --source <PI_IP> --out field_01.mp4 --seconds 60
```

- `--seconds 60` — длительность; `0` или без параметра — до `Ctrl+C`.
- `--fps` — выходной FPS, по умолчанию 30.
- `--port` — порт видео Pi, по умолчанию 5555.
- `.mp4` использует `mp4v`; `.avi` использует MJPG. Если `.mp4` не открылся,
  повторите с `.avi`.

Записывается то, что видит проект, но без элементов интерфейса. Это сжатый
поток `640×360`, а не сырой сенсор.

#### Куда сохраняется файл

`camera_record` пишет файл строго по пути из `--out`. Если путь относительный,
он считается от текущего каталога. Команда выше запускается из `native-cpp`,
поэтому `field_01.mp4` появится в `native-cpp\field_01.mp4`.

Родительскую папку создайте заранее — утилита её не создаёт. Для датасета
удобно сразу раскладывать файлы по сессиям:

```powershell
New-Item -ItemType Directory -Force `
  C:\camera_data\field_roi_acceptance\session_01_normal | Out-Null

.\build-windows-release\src\camera_record.exe `
  --source <PI_IP> `
  --out C:\camera_data\field_roi_acceptance\session_01_normal\clip_01_gate_edge.mp4 `
  --seconds 60
```

Рекомендуемая структура:

```text
C:\camera_data\field_roi_acceptance\
  session_01_normal\
    clip_01_gate_edge.mp4
    clip_02_no_gates.mp4
    clip_03_negative_wall.mp4
  session_02_dim_warm\
  session_03_cold_overexposed\
  annotations\
```

Снимайте в той же зоне поля и с тем же креплением камеры, где будет работать
робот. Внутри одной сессии камеру не двигайте.

### Вариант B — запись окна `camera_ui` (если нужен вид интерфейса)

Подходит, чтобы показать работу последней версии проекта: видео, оверлеи,
трекинг.

1. Запустите `camera_service` на Pi и `camera_ui` на Windows, подключитесь.
2. Запустите запись окна `camera_ui` через OBS (Window Capture) или Windows
   Game Bar (`Win+G`).
3. Сохраните файл.

Ограничения: разрешение `640×360`, в кадре будут элементы интерфейса и
оверлеи; это не сырой поток сенсора.

### Вариант C — запись с камеры Pi в полном разрешении (для датасета M2)

Запись идёт с той же камеры и того же крепления, но напрямую, без
`camera_service`. Это даёт `1920×1080` и не содержит оверлеев UI.

1. Остановите `camera_service`, чтобы освободить камеру.
2. Создайте папку и перейдите в неё — файл появится в текущем каталоге:

```bash
mkdir -p ~/field_roi_acceptance/session_01_normal
cd ~/field_roi_acceptance/session_01_normal
```

3. Для V4L2-камеры (`/dev/video0`):

Если `ffmpeg` не установлен: `sudo apt install -y ffmpeg`.

```bash
ffmpeg -f v4l2 -input_format mjpeg -video_size 1920x1080 -framerate 30 \
  -i /dev/video0 -c:v copy -t 60 clip_01_gate_edge.mkv
```

`-t 60` — длительность в секундах; `Ctrl+C` также останавливает запись.
Если камера отдаёт не MJPEG, уберите `-c:v copy` и задайте кодек, например
`-c:v libx264 -preset veryfast`.

4. Для CSI/libcamera-камеры:

```bash
rpicam-vid -t 60000 --width 1920 --height 1080 --framerate 30 -o clip_01_gate_edge.h264
```

5. После записи снова запустите `camera_service`, когда нужно вернуться к
   онлайн-трекингу.

6. Скачать файлы на Windows (из PowerShell, в нужную папку):

```powershell
scp pi@<PI_IP>:~/field_roi_acceptance/session_01_normal/clip_01_gate_edge.mkv .
```

### Что снимать для приёмочного датасета M2

Минимальный набор — 3 сессии по условиям освещения × 3 типа клипов:

| Сессия | Освещение |
|---|---|
| 1 | нормальное рабочее |
| 2 | тусклое/тёплое |
| 3 | холодное/пересвеченное |

В каждой сессии:

1. Ворота у края поля (по возможности оба цвета).
2. Кадры без ворот.
3. Негативная сцена: стена/комната/посторонний объект за границей поля.

Требования:

- каждый клип не короче 20 секунд, лучше 30–60 секунд;
- камера и крепление не меняются между клипами одной сессии;
- сохраняйте оригиналы без сжатия мессенджерами;
- для аннотаций: поле (полигон/маска), bbox ворот (включая частичные ворота
  у края), область «вне поля/игнорировать»;
- ~10 ключевых кадров на сессию плюс первый и последний кадр каждого клипа.

Сырые видео можно хранить локально; в репозиторий достаточно манифеста,
аннотаций и SHA-256. Подробности приёмочного набора — в
`native-cpp/docs/superpowers/specs/2026-11-25-m2-field-roi.md`.

## 3. Сборка и тесты

Windows (в терминале **MSYS2 UCRT64**):

```bash
export CAMERA_CPP_TOOLCHAIN_PREFIX=C:/msys64/ucrt64
cd native-cpp
cmake --preset windows-release
cmake --build --preset windows-release --parallel 2
ctest --preset windows-release
```

Pi:

```bash
cd native-cpp
cmake --preset pi-release
cmake --build --preset pi-release --parallel 2
ctest --preset pi-release
```

## 4. Текущий статус (важно)

- M1–M5 реализованы и проверены на уровне хоста. Pi build/runtime, реальная
  камера, thermal, sustained FPS и полный Windows manual checklist остаются
  `UNVERIFIED`.
- M6 software readiness: независимый review `APPROVED`, Windows UCRT64 Release
  CTest 42/42, software gate `READY_FOR_HARDWARE`. `M6: ACCEPTED` не заявлен:
  Pi/hardware, CAM SET readback, detection quality и 24+ FPS остаются
  `BLOCKED`/`UNVERIFIED`.
- M7A headless robot pose core и M7B Field Map / setup-control source
  реализованы в host-only режиме. Windows UCRT64 build и CTest (63/63) проходят,
  включая `camera_ui` и OpenCV-тесты. FIELD MAP visual layout прошёл проверку
  на 960x720/1024x576/1280x720/1600x900: 4:3/letterbox, wheel zoom, drag pan и
  `F` fit-all; evidence — `native-cpp/docs/reports/m7b/evidence/windows-visual-2026-12-04/`.
  Ручная проверка кнопки FIELD MAP, Windows setup client, Pi setup runtime и
  fixture runtime ещё не выполнены.
- M7C не реализован: нужны актуальные `robot_core`, Mega firmware и
  deployment-исходники; движение и safety supervisor остаются заблокированы.
- Актуальный журнал: `native-cpp/TASKS_LOG.md`; детали M7B —
  `M7B_NATIVE_IMPLEMENTATION_CHECKPOINT_2026-12-03.md`.
- Цель 24+ FPS не подтверждена измерениями.

## 5. Безопасность и пользовательские данные

- В документации и примерах используются только placeholder-адреса
  `192.168.1.50` (Pi) и `192.168.1.10` (PC). Замените их на свои.
- Не коммитьте `saved_gates.json`, `camera_settings.json`, `field_map.json`,
  `distance_calib.json`, ключи, логи и `imgui.ini` — они исключены через
  `.gitignore`.
- Не открывайте порты `5555/5557/5559` в интернет.

## 6. Если что-то не работает

### `camera_record: cannot connect to <PI_IP>:5555`

1. На Pi проверьте, что сервис слушает порт:

```bash
ss -ltnp | grep 5555
```

2. С Windows проверьте доступность порта:

```powershell
Test-NetConnection <PI_IP> -Port 5555
```

3. Проверьте, что `camera_service` запущен и в его логе нет `camera open failed`.
4. Проверьте, что Pi и Windows в одной сети и адрес Pi правильный.

### `camera_record: no video frames received`

Сервис подключился, но не отдал ни одного JPEG. Смотрите лог
`camera_service`:

- камера занята другим процессом — остановите второй `camera_service`;
- камера не открылась — проверьте `ls -l /dev/video0`;
- камера CSI не создаёт `/dev/video0` — включите V4L2-совместимый режим;
- сервис упал — запустите его в foreground и прочитайте ошибку.

### `camera_service: camera open failed`

Камера недоступна или занята. На Pi:

```bash
ls -l /dev/video*
ps aux | grep camera_service
```

Остановите лишние процессы, которые держат камеру.

### Windows: missing DLL

Запускайте `camera_record.exe` из **MSYS2 UCRT64** или выполните в PowerShell:

```powershell
$env:PATH = "C:\msys64\ucrt64\bin;$env:PATH"
```

### `camera_record: cannot open output video`

- создайте родительскую папку заранее;
- проверьте права на запись;
- попробуйте `.avi` вместо `.mp4`;
- не используйте путь с несуществующим диском.
