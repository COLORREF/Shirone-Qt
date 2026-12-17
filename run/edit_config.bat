@echo off
setlocal
cd /d "%~dp0server"
if not exist ".venv\Scripts\python.exe" (
    echo Create the Python environment in run\server first.
    echo python -m venv .venv
    echo .venv\Scripts\python -m pip install -r requirements-editor.txt
    pause
    exit /b 1
)
".venv\Scripts\python.exe" config_editor.py
if errorlevel 1 (
    echo Check editor dependencies with .venv\Scripts\python -m pip install -r requirements-editor.txt
    pause
    exit /b 1
)
