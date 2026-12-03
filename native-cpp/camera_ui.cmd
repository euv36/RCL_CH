@echo off
setlocal
set "PATH=C:\msys64\ucrt64\bin;C:\msys64\usr\bin;%PATH%"
cd /d "%~dp0"
"%~dp0build-windows-release\src\camera_ui.exe" %*
endlocal
