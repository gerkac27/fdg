@echo off
REM Сборка лаунчера в один .exe через PyInstaller.
REM Требуется: Python 3.9+ и пакет pyinstaller (pip install pyinstaller).

setlocal
cd /d "%~dp0"

python -c "import PyInstaller" >nul 2>nul
if errorlevel 1 (
    echo PyInstaller не найден. Установите: pip install pyinstaller
    exit /b 1
)

python -m PyInstaller --noconfirm --onefile --windowed --name HNMPLauncher run_launcher.py
if errorlevel 1 (
    echo Сборка не удалась.
    exit /b 1
)

echo.
echo Готово: %~dp0dist\HNMPLauncher.exe
endlocal
