@echo off
setlocal
cd /d "%~dp0" || exit /b 1
set "PY=..\..\..\.camera-venv\Scripts\python.exe"
if /i "%~1"=="check" (
    "%PY%" gesture_predict.py --help
    exit /b
)
echo HC-05 / 9600. Keep hands out of view until ready.
echo Wait for CONNECTED. Hold OPEN and tap SPACE in camera window, then hold FIST within 3s. Open palm to STOP.
"%PY%" gesture_predict.py --choose-port
pause

