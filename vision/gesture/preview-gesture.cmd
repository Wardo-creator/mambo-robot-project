@echo off
setlocal
cd /d "%~dp0" || exit /b 1
echo Vision only. No serial connection.
"..\..\..\.camera-venv\Scripts\python.exe" gesture_predict.py
pause
