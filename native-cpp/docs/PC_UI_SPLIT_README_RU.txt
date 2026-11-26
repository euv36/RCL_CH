CAMERA_CPP: разделение Windows UI / Raspberry Pi service

Обновлённый исходный код находится в camera_pi4_package/camera_cpp.
Распаковывать поверх старой папки проекта можно с -o: пользовательские
конфиги (saved_gates.json, camera_settings.json, field_map.json,
distance_calib.json, imgui.ini) из архива исключены и не будут перезаписаны.

1) На Raspberry Pi обновить исходники, собрать camera_service.
2) На Windows установить MSYS2 UCRT64-зависимости и собрать camera_ui.
3) На Pi запустить camera_service с --laptop-ip <IPv4 Windows PC> --no-serial.
4) На Windows запустить camera_ui.exe из корня проекта и нажать CONNECT.

Полная инструкция: camera_pi4_package/camera_cpp/docs/PC_UI_WORKFLOW.md
Сетевые направления:
  Pi -> PC : TCP 5555 (видео JPEG + status JSON)
  PC -> Pi : TCP 5557 (RGB + LAB пороги + role ворот)
  PC -> Pi : TCP 5559 (CAM SET)

Важно: camera_ui должен работать нативно на Windows, не через PuTTY X11.
Первый аппаратный сетевой прогон нового разделения ещё не выполнен.
