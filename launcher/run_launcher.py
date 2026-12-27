"""Точка входа лаунчера.

Запуск из исходников:      python run_launcher.py
Сборка в один .exe:        build_exe.bat  (нужен pyinstaller, см. README)
"""

import sys
from pathlib import Path

# Чтобы работал запуск из любого каталога и из собранного .exe.
sys.path.insert(0, str(Path(__file__).resolve().parent))

from hnmp_launcher.app import main  # noqa: E402

if __name__ == "__main__":
    main()
