@echo off
setlocal
cd /d "%~dp0" || exit /b 1
set "PY=..\..\..\.camera-venv\Scripts\python.exe"
if /i "%~1"=="check" (
    "%PY%" gesture_predict.py --help
    exit /b
)
echo HC-05 COM7 / 9600. Keep hands out of view until ready.
echo Wait for CONNECTED. Open palm to STOP before Q or Esc.
"%PY%" gesture_predict.py --port COM7
pause
