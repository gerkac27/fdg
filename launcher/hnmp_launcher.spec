# -*- mode: python ; coding: utf-8 -*-
"""PyInstaller spec: один файл HNMPLauncher(.exe), без консольного окна.

Сборка:
    cd launcher
    python -m PyInstaller --noconfirm hnmp_launcher.spec
Результат: launcher/dist/HNMPLauncher.exe (Windows) или launcher/dist/HNMPLauncher (Linux/macOS).
"""

from pathlib import Path

ROOT = Path(SPECPATH)  # noqa: F821 — SPECPATH подставляет PyInstaller
ICON = ROOT / "icon.ico"

a = Analysis(  # noqa: F821
    [str(ROOT / "run_launcher.py")],
    pathex=[str(ROOT)],
    binaries=[],
    datas=[],
    hiddenimports=[
        "tkinter",
        "tkinter.ttk",
        "tkinter.filedialog",
        "tkinter.messagebox",
        "hnmp_launcher.core",
        "hnmp_launcher.app",
    ],
    hookspath=[],
    hooksconfig={},
    runtime_hooks=[],
    excludes=["numpy", "PIL", "pytest"],
    noarchive=False,
)

pyz = PYZ(a.pure)  # noqa: F821

exe = EXE(  # noqa: F821
    pyz,
    a.scripts,
    a.binaries,
    a.datas,
    [],
    name="HNMPLauncher",
    debug=False,
    bootloader_ignore_signals=False,
    strip=False,
    upx=False,
    runtime_tmpdir=None,
    console=False,          # оконное приложение: без чёрного консольного окна
    disable_windowed_traceback=False,
    icon=str(ICON) if ICON.exists() else None,
)
