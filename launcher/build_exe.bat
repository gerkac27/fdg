@echo off
REM Сборка лаунчера в один HNMPLauncher.exe через PyInstaller.
REM Требуется: Python 3.9+ и пакет pyinstaller (pip install pyinstaller).
REM Альтернатива без локального Python: GitHub Actions (см. .github/workflows/build-launcher.yml).

setlocal
cd /d "%~dp0"

python -c "import PyInstaller" >nul 2>nul
if errorlevel 1 (
    echo PyInstaller не найден. Устанавливаю...
    python -m pip install pyinstaller
    if errorlevel 1 (
        echo Не удалось установить PyInstaller.
        exit /b 1
    )
)

python make_icon.py
if errorlevel 1 (
    echo Не удалось собрать иконку.
    exit /b 1
)

python -m PyInstaller --noconfirm --clean hnmp_launcher.spec
if errorlevel 1 (
    echo Сборка не удалась.
    exit /b 1
)

if not exist "dist\HNMPLauncher.exe" (
    echo Ожидался dist\HNMPLauncher.exe, но файла нет.
    exit /b 1
)

echo.
echo Готово: %~dp0dist\HNMPLauncher.exe
endlocal
