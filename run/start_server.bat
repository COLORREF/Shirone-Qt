@echo off
setlocal
cd /d "%~dp0server"
if not exist ".venv\Scripts\python.exe" (
    echo Python virtual environment not found.
    echo Create server\.venv and install server\requirements.txt first.
    exit /b 1
)
echo ============================================================
echo   Flask static preview starting...
echo   Open: http://127.0.0.1:8000/
echo   Press Ctrl+C to stop
echo ============================================================
echo.
".venv\Scripts\python.exe" preview.py
