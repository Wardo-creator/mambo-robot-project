@echo off
setlocal
cd /d "%~dp0" || exit /b 1
set "PY=..\..\..\.camera-venv\Scripts\python.exe"
if /i "%~1"=="check" (
    "%PY%" gesture_predict.py --help
    exit /b
)
echo HC-05 / 9600. Keep hands out of view until ready.
if /i "%~1"=="space" (
    echo Hold OPEN and tap SPACE, then hold FIST within 3s.
    "%PY%" gesture_predict.py --choose-port --space-confirm
) else (
    echo Hold OPEN for 0.5s, optional V sign, then hold FIST within 5s.
    "%PY%" gesture_predict.py --choose-port
)
pause
