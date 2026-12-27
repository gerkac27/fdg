"""Собирает launcher/icon.ico из launcher/icon.png — без внешних зависимостей.

ICO умеет хранить PNG-полезную нагрузку (Vista+), поэтому достаточно упаковать
наш собственный PNG в контейнер ICO: 6 байт заголовка + 16 байт записи + данные.
Иконка нарисована для этого проекта (не взята из игры и не чужая).
"""

from __future__ import annotations

import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent


def png_to_ico(png_path: Path, ico_path: Path) -> Path:
    payload = png_path.read_bytes()
    if not payload.startswith(b"\x89PNG\r\n\x1a\n"):
        raise SystemExit(f"{png_path} — это не PNG")

    header = struct.pack("<HHH", 0, 1, 1)                      # reserved, type=icon, count=1
    entry = struct.pack(
        "<BBBBHHII",
        0, 0,                       # 0 = 256 px (ширина/высота)
        0, 0,                       # палитра не нужна, reserved
        1, 32,                      # planes, bit depth
        len(payload),
        6 + 16,                     # смещение данных сразу после заголовка и записи
    )
    ico_path.write_bytes(header + entry + payload)
    return ico_path


def main() -> None:
    png = ROOT / "icon.png"
    if not png.exists():
        raise SystemExit("Нет launcher/icon.png — сначала положите иконку 256x256.")
    ico = png_to_ico(png, ROOT / "icon.ico")
    print(f"Готово: {ico} ({ico.stat().st_size} байт)")


if __name__ == "__main__":
    sys.exit(main())
