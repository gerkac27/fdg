"""Логика лаунчера HNMP.

Здесь нет ничего от чужих лаунчеров: только stdlib и собственные решения.
Лаунчер ничего не патчит в игре — он лишь:
  1) запускает игру с нужными аргументами (хост или клиент);
  2) ведёт профиль (путь, карта, порт, ник, последний адрес);
  3) проверяет доступность машины хоста обычным ping;
  4) показывает лог запущенного процесса и умеет его корректно закрыть.
"""

from __future__ import annotations

import json
import os
import platform
import re
import shlex
import subprocess
import sys
import threading
import time
from collections import deque
from dataclasses import asdict, dataclass, field
from pathlib import Path
from typing import Callable, Deque, List, Optional

DEFAULT_PORT = 7777
DEFAULT_MAX_PLAYERS = 4      # прототип рассчитан на 2–4 игрока
MIN_PLAYERS, MAX_PLAYERS = 2, 4
DEFAULT_MAP = "/Game/HNMP/Maps/L_HNMP_Lobby"
DEFAULT_NAME = "Player"

#: Возможные имена исполняемых файлов (проверяются по порядку).
GAME_EXE_CANDIDATES = (
    "HelloNeighbor.exe",
    "HelloNeighbor-Win64-Shipping.exe",
    "HelloNeighborModKit.exe",
    "HNMPProto.exe",
    "HNMPProto-Win64-Shipping.exe",
    "UE4Editor.exe",
)

#: Символы, недопустимые в нике (ломают разбор аргументов командной строки).
NAME_FORBIDDEN_RE = re.compile(r"[?&=%#\\/\x00-\x1f]+")
NAME_SPACES_RE = re.compile(r"\s+")


class LauncherError(RuntimeError):
    """Ошибка, которую можно показать пользователю текстом."""


# ---------------------------------------------------------------------------
# Профиль
# ---------------------------------------------------------------------------
@dataclass
class Profile:
    """Сохраняемые настройки лаунчера."""

    game_exe: str = ""
    lobby_map: str = DEFAULT_MAP
    port: int = DEFAULT_PORT
    max_players: int = DEFAULT_MAX_PLAYERS
    player_name: str = DEFAULT_NAME
    last_address: str = f"127.0.0.1:{DEFAULT_PORT}"
    extra_args: List[str] = field(default_factory=list)
    recent_addresses: List[str] = field(default_factory=list)
    #: Blueprint-режим: подключаемся прямым URL, без -hnmp_* аргументов мода
    #: (нужно, если мод сделан на Blueprint и не читает командную строку).
    blueprint_mode: bool = False
    #: Путь к .uproject — нужен, если запускаем через редактор/Mod Kit, а не игру.
    editor_project: str = ""
    #: Retail-режим: обычная Steam-игра с модом в папке Mods. Игра запускается
    #: без аргументов карты — хост/подключение делает само меню мода внутри игры.
    retail_mode: bool = False

    def to_json(self) -> str:
        return json.dumps(asdict(self), ensure_ascii=False, indent=2)

    @classmethod
    def from_dict(cls, data: dict) -> "Profile":
        profile = cls()
        for key, value in (data or {}).items():
            if not hasattr(profile, key):
                continue
            if key == "port":
                try:
                    value = clamp_port(value)
                except LauncherError:
                    continue
            if key == "max_players":
                try:
                    value = clamp_max_players(value)
                except LauncherError:
                    continue
            if key in ("extra_args", "recent_addresses"):
                if not isinstance(value, list):
                    continue
                value = [str(item) for item in value]
            setattr(profile, key, value)
        return profile


def config_dir() -> Path:
    """Каталог настроек: %APPDATA%/HNMPLauncher на Windows, ~/.config/hnmp-launcher иначе."""
    override = os.environ.get("HNMP_LAUNCHER_HOME")
    if override:
        return Path(override)
    if platform.system().lower() == "windows":
        appdata = os.environ.get("APPDATA")
        if appdata:
            return Path(appdata) / "HNMPLauncher"
    return Path.home() / ".config" / "hnmp-launcher"


def config_path(base_dir: Optional[Path] = None) -> Path:
    return Path(base_dir or config_dir()) / "profile.json"


def load_profile(base_dir: Optional[Path] = None) -> Profile:
    path = config_path(base_dir)
    try:
        with path.open("r", encoding="utf-8") as handle:
            return Profile.from_dict(json.load(handle))
    except (OSError, ValueError):
        return Profile()


def save_profile(profile: Profile, base_dir: Optional[Path] = None) -> Path:
    path = config_path(base_dir)
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_suffix(".tmp")
    with tmp.open("w", encoding="utf-8") as handle:
        handle.write(profile.to_json())
    tmp.replace(path)  # атомарная замена: профиль не побьётся при сбое
    return path


# ---------------------------------------------------------------------------
# Валидация
# ---------------------------------------------------------------------------
def clamp_port(value) -> int:
    try:
        port = int(str(value).strip())
    except (TypeError, ValueError):
        raise LauncherError(f"Порт должен быть числом, получено: {value!r}")
    if not 1 <= port <= 65535:
        raise LauncherError("Порт должен быть в диапазоне 1..65535")
    return port


def clamp_max_players(value) -> int:
    """Ограничение прототипа: от 2 до 4 игроков."""
    try:
        players = int(str(value).strip())
    except (TypeError, ValueError):
        raise LauncherError(f"Максимум игроков должен быть числом, получено: {value!r}")
    if not MIN_PLAYERS <= players <= MAX_PLAYERS:
        raise LauncherError(f"Максимум игроков: {MIN_PLAYERS}..{MAX_PLAYERS}")
    return players


def sanitize_name(name: str) -> str:
    """Ник без пробелов и «опасных» символов.

    Правила те же, что в UHNMPGameInstance::SanitizeName: убираем символы,
    ломающие разбор аргументов (? & = % # \\ /), пробелы заменяем на «_»,
    ограничиваем длину 20 символами. Unicode (кириллица) разрешён.
    """
    cleaned = NAME_FORBIDDEN_RE.sub("", (name or "").strip())
    cleaned = NAME_SPACES_RE.sub("_", cleaned).strip("_")
    return cleaned[:20] or DEFAULT_NAME


def validate_exe(path: str) -> Optional[str]:
    """Возвращает текст ошибки или None, если файл похож на игру."""
    if not path:
        return "Не указан путь к исполняемому файлу игры."
    exe = Path(path)
    if not exe.exists():
        return f"Файл не найден: {exe}"
    if not exe.is_file():
        return f"Это не файл: {exe}"
    if exe.suffix.lower() not in (".exe", ""):
        return "Ожидался .exe игры или редактора Mod Kit."
    return None


def find_game_exe(folder: str) -> Optional[Path]:
    """Ищет в папке известные имена исполняемых файлов (без обхода всей файловой системы)."""
    if not folder:
        return None
    base = Path(folder)
    if not base.is_dir():
        return None
    for name in GAME_EXE_CANDIDATES:
        candidate = base / name
        if candidate.is_file():
            return candidate
    # Fallback: первый попавшийся .exe верхнего уровня.
    for candidate in sorted(base.glob("*.exe")):
        return candidate
    return None


def normalize_address(raw: str, default_port: int = DEFAULT_PORT) -> str:
    """'192.168.1.5' -> '192.168.1.5:7777'.

    Понимает 'ip', 'ip:port', 'http://ip:port', '[::1]:7777' (упрощённо).
    """
    text = (raw or "").strip()
    if not text:
        raise LauncherError("Пустой адрес подключения.")

    if "://" in text:
        text = text.split("://", 1)[1]
    text = text.split("/", 1)[0]

    if text.startswith("["):  # IPv6 в скобках, порт после ']'
        host, _, rest = text.partition("]")
        host = host.lstrip("[")
        port_part = rest.lstrip(":")
        port = clamp_port(port_part) if port_part else default_port
        return f"[{host}]:{port}"

    if text.count(":") == 1:
        host, _, port_part = text.partition(":")
        if not host:
            raise LauncherError(f"Не разобрать адрес: {raw!r}")
        return f"{host}:{clamp_port(port_part)}"

    if text.count(":") > 1:  # IPv6 без скобок — порт не указываем
        return f"[{text}]:{default_port}"

    return f"{text}:{default_port}"


def address_host(address: str) -> str:
    """Вытащить хост из 'ip:port' / '[::1]:port' — для ping."""
    text = (address or "").strip()
    if text.startswith("["):
        return text.partition("]")[0].lstrip("[")
    if text.count(":") == 1:
        return text.split(":", 1)[0]
    return text


# ---------------------------------------------------------------------------
# Аргументы запуска
# ---------------------------------------------------------------------------
def _common_args(profile: Profile, role: str) -> List[str]:
    """Общие аргументы.

    Blueprint- и retail-режимы не передают `-hnmp_*`: в первом мод читает только URL,
    во втором хост/подключение делает меню мода внутри игры.
    """
    args: List[str] = []
    if not (profile.blueprint_mode or profile.retail_mode):
        args.extend([
            f"-hnmp_name={sanitize_name(profile.player_name)}",
            f"-hnmp_port={clamp_port(profile.port)}",
            f"-hnmp_maxplayers={clamp_max_players(profile.max_players)}",
            f"-hnmp_role={role}",
        ])
    args.extend(["-log", "-windowed", "-ResX=1280", "-ResY=720"])
    args.extend(str(item) for item in profile.extra_args if str(item).strip())
    return args


def build_host_args(profile: Profile) -> List[str]:
    """Хост: запускаем карту сразу как listen-сервер (это работает и в Blueprint-моде)."""
    # Retail: игру запускаем «как обычно», сервер поднимает меню мода внутри игры.
    if profile.retail_mode:
        return _common_args(profile, "host")

    map_name = (profile.lobby_map or DEFAULT_MAP).strip()
    port = clamp_port(profile.port)
    max_players = clamp_max_players(profile.max_players)
    args = [f"{map_name}?listen?port={port}?MaxPlayers={max_players}"]
    if not profile.blueprint_mode:
        args.append("-hnmp_host")  # попросить мод объявить LAN-сессию
    args.extend(_common_args(profile, "host"))
    return _with_editor(profile, args)


def build_join_args(profile: Profile, address: Optional[str] = None) -> List[str]:
    """Клиент.

    * обычный режим: грузим карту лобби, мод сам делает ClientTravel по -hnmp_join;
    * Blueprint-режим: передаём адрес первым аргументом — движок едет по URL сразу,
      и моду не нужно разбирать командную строку.
    """
    addr = normalize_address(address or profile.last_address, clamp_port(profile.port))

    # Retail: адрес запомнили (он показывается в лаунчере), а подключение —
    # в меню мода внутри игры.
    if profile.retail_mode:
        return _common_args(profile, "client")

    if profile.blueprint_mode:
        args = [addr]
    else:
        args = [
            (profile.lobby_map or DEFAULT_MAP).strip(),
            "-hnmp_autoconnect",
            f"-hnmp_join={addr}",
        ]
    args.extend(_common_args(profile, "client"))
    return _with_editor(profile, args)


def is_editor_exe(exe: str) -> bool:
    """Похоже ли, что запускаем редактор/Mod Kit, а не собранную игру."""
    name = Path(exe or "").name.lower()
    return "editor" in name or "modkit" in name


def _with_editor(profile: Profile, args: List[str]) -> List[str]:
    """Для редактора первым аргументом идёт .uproject, плюс режим -game (standalone)."""
    if not is_editor_exe(profile.game_exe):
        return args

    project = (profile.editor_project or "").strip()
    if not project:
        raise LauncherError(
            "Выбран редактор/Mod Kit: укажите путь к .uproject в поле «Проект Mod Kit»."
        )
    if not Path(project).exists():
        raise LauncherError(f"Файл проекта не найден: {project}")

    return [project] + args + ["-game"]


def build_command_preview(exe: str, args: List[str]) -> str:
    """Человекочитаемая командная строка (для копирования в консоль)."""
    parts = [exe] + list(args)
    return " ".join(shlex.quote(part) for part in parts)


# ---------------------------------------------------------------------------
# Проверка доступности хоста
# ---------------------------------------------------------------------------
def ping_host(host: str, timeout: float = 1.5) -> Optional[float]:
    """ICMP-ping до машины. Возвращает задержку в мс или None.

    Именно ICMP, а не проверка порта: UE4 слушает игровой порт по UDP и на
    TCP-подключение не ответит. Поэтому лаунчер честно говорит
    «машина доступна / нет», не выдумывая статус порта.
    """
    if not host:
        return None

    system = platform.system().lower()
    if system == "windows":
        cmd = ["ping", "-n", "1", "-w", str(int(timeout * 1000)), host]
        encoding = "cp866"
    elif system == "darwin":
        cmd = ["ping", "-c", "1", "-W", str(int(timeout * 1000)), host]
        encoding = "utf-8"
    else:
        cmd = ["ping", "-c", "1", "-W", str(max(1, int(timeout))), host]
        encoding = "utf-8"

    try:
        result = subprocess.run(
            cmd, capture_output=True, text=True, encoding=encoding,
            errors="ignore", timeout=timeout + 3,
        )
    except (OSError, subprocess.SubprocessError):
        return None

    if result.returncode != 0:
        return None

    # Windows: "time=12ms" / "time<1ms"; *nix: "time=12.3 ms"
    match = re.search(r"(?:time|время|temps|Zeit)[=<]\s*([\d.,]+)\s*ms", result.stdout, re.IGNORECASE)
    if not match:
        return 0.0
    try:
        return float(match.group(1).replace(",", "."))
    except ValueError:
        return 0.0


# ---------------------------------------------------------------------------
# Процесс игры
# ---------------------------------------------------------------------------
class GameProcess:
    """Обёртка над запущенной игрой: чтение лога в отдельном потоке + мягкая остановка."""

    def __init__(self) -> None:
        self._process: Optional[subprocess.Popen] = None
        self._reader: Optional[threading.Thread] = None
        self._lines: Deque[str] = deque(maxlen=3000)
        self._lock = threading.Lock()

    @property
    def is_running(self) -> bool:
        with self._lock:
            return self._process is not None and self._process.poll() is None

    @property
    def pid(self) -> Optional[int]:
        with self._lock:
            return self._process.pid if self._process else None

    def log_text(self) -> str:
        with self._lock:
            return "\n".join(self._lines)

    def start(self, exe: str, args: List[str], on_line: Optional[Callable[[str], None]] = None) -> int:
        """Запустить игру. Возвращает PID. Бросает LauncherError при проблемах."""
        error = validate_exe(exe)
        if error:
            raise LauncherError(error)
        if self.is_running:
            raise LauncherError("Игра уже запущена этим лаунчером.")

        command = [exe] + list(args)
        workdir = str(Path(exe).parent)

        creationflags = 0
        if platform.system().lower() == "windows":
            # Своя группа процессов: корректно закрываем игру целиком.
            creationflags = getattr(subprocess, "CREATE_NEW_PROCESS_GROUP", 0)

        try:
            process = subprocess.Popen(
                command,
                cwd=workdir,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                stdin=subprocess.DEVNULL,
                text=True,
                encoding="utf-8",
                errors="replace",
                bufsize=1,
                creationflags=creationflags,
            )
        except OSError as exc:
            raise LauncherError(f"Не удалось запустить игру: {exc}") from exc

        with self._lock:
            self._process = process
            self._lines.clear()

        self._emit(f"$ {build_command_preview(exe, args)}", on_line)

        self._reader = threading.Thread(
            target=self._read_output, args=(process, on_line), daemon=True
        )
        self._reader.start()
        return process.pid

    def _emit(self, line: str, on_line: Optional[Callable[[str], None]]) -> None:
        stamp = time.strftime("%H:%M:%S")
        text = f"[{stamp}] {line}"
        with self._lock:
            self._lines.append(text)
        if on_line:
            try:
                on_line(text)
            except Exception:  # pragma: no cover - колбэк не должен ломать чтение
                pass

    def _read_output(self, process: subprocess.Popen, on_line: Optional[Callable[[str], None]]) -> None:
        try:
            if process.stdout is not None:
                for line in process.stdout:
                    self._emit(line.rstrip("\r\n"), on_line)
        except (ValueError, OSError):
            pass
        finally:
            try:
                if process.stdout is not None:
                    process.stdout.close()
            except (OSError, ValueError):
                pass
            code = process.poll()
            self._emit(f"--- процесс завершён (код {code}) ---", on_line)

    def stop(self, timeout: float = 6.0) -> bool:
        """Мягко завершить игру. True — процесс больше не работает."""
        with self._lock:
            process = self._process
        if not process or process.poll() is not None:
            return True

        try:
            process.terminate()
        except OSError:
            return process.poll() is not None

        try:
            process.wait(timeout=timeout)
        except subprocess.TimeoutExpired:
            try:
                process.kill()
            except OSError:
                pass
            try:
                process.wait(timeout=timeout)
            except subprocess.TimeoutExpired:
                return False

        return process.poll() is not None


def remember_address(profile: Profile, address: str, limit: int = 8) -> Profile:
    """Добавить адрес в историю (свежие — сверху, без дублей)."""
    addr = normalize_address(address, clamp_port(profile.port))
    history = [item for item in profile.recent_addresses if item != addr]
    profile.recent_addresses = [addr] + history[: limit - 1]
    profile.last_address = addr
    return profile
