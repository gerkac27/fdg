"""Окно лаунчера HNMP (tkinter, только стандартная библиотека).

Лаунчер — это обычный «пускач»: он формирует аргументы командной строки,
запускает игру, показывает её лог и умеет закрыть процесс. Никаких патчей,
никакого обхода лицензии: используется ваша же легальная копия игры/Mod Kit.
"""

from __future__ import annotations

import socket
import threading
import tkinter as tk
from pathlib import Path
from tkinter import filedialog, messagebox, ttk
from typing import Optional

from . import __version__
from .core import (
    DEFAULT_MAP,
    DEFAULT_NAME,
    GameProcess,
    LauncherError,
    Profile,
    address_host,
    build_command_preview,
    build_host_args,
    build_join_args,
    clamp_max_players,
    clamp_port,
    find_game_exe,
    load_profile,
    normalize_address,
    ping_host,
    remember_address,
    sanitize_name,
    save_profile,
    validate_exe,
)


def local_lan_ip() -> str:
    """Свой адрес в локальной сети (без отправки пакетов).

    UDP-сокет «подключается» к внешнему адресу и просто смотрит, какой
    локальный интерфейс выбрала ОС. Так мы показываем игроку адрес для друзей.
    """
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    try:
        sock.connect(("8.8.8.8", 80))
        return sock.getsockname()[0]
    except OSError:
        return "127.0.0.1"
    finally:
        sock.close()


class LauncherApp:
    def __init__(self, root: tk.Tk) -> None:
        self.root = root
        self.profile = load_profile()
        self.game = GameProcess()
        self._ping_thread: Optional[threading.Thread] = None

        self.root.title(f"HNMP Launcher {__version__} — прототип мультиплеера Hello Neighbor 1")
        self.root.geometry("860x680")
        self.root.minsize(760, 560)

        self._build_ui()
        self._load_into_ui(self.profile)
        self.root.protocol("WM_DELETE_WINDOW", self._on_close)
        self._log("Готово. Укажите путь к игре, затем «Хостить» или «Подключиться».")

    # ------------------------------------------------------------------
    # UI
    # ------------------------------------------------------------------
    def _build_ui(self) -> None:
        pad = {"padx": 6, "pady": 4}
        style = ttk.Style()
        try:
            style.theme_use("clam")
        except tk.TclError:
            pass

        header = ttk.Label(
            self.root,
            text="HNMP Launcher — оригинальный прототип кооператива для Hello Neighbor 1",
            font=("Segoe UI", 12, "bold"),
        )
        header.pack(anchor="w", padx=10, pady=(10, 4))

        game_frame = ttk.LabelFrame(self.root, text="Игра")
        game_frame.pack(fill="x", padx=10, pady=4)

        self.exe_var = tk.StringVar()
        self.map_var = tk.StringVar(value=DEFAULT_MAP)
        self.port_var = tk.StringVar(value="7777")
        self.name_var = tk.StringVar(value=DEFAULT_NAME)
        self.max_var = tk.StringVar(value="4")
        self.addr_var = tk.StringVar()
        self.extra_var = tk.StringVar()
        self.bp_var = tk.BooleanVar(value=False)
        self.project_var = tk.StringVar()
        self.retail_var = tk.BooleanVar(value=False)

        ttk.Label(game_frame, text="Исполняемый файл:").grid(row=0, column=0, sticky="w", **pad)
        ttk.Entry(game_frame, textvariable=self.exe_var).grid(row=0, column=1, columnspan=3, sticky="we", **pad)
        ttk.Button(game_frame, text="Обзор...", command=self._browse_exe).grid(row=0, column=4, **pad)
        ttk.Button(game_frame, text="Найти в папке", command=self._autofind_exe).grid(row=0, column=5, **pad)

        ttk.Label(game_frame, text="Карта лобби:").grid(row=1, column=0, sticky="w", **pad)
        ttk.Entry(game_frame, textvariable=self.map_var).grid(row=1, column=1, columnspan=5, sticky="we", **pad)

        ttk.Label(game_frame, text="Порт:").grid(row=2, column=0, sticky="w", **pad)
        ttk.Entry(game_frame, textvariable=self.port_var, width=10).grid(row=2, column=1, sticky="w", **pad)

        ttk.Label(game_frame, text="Ник:").grid(row=2, column=2, sticky="e", **pad)
        ttk.Entry(game_frame, textvariable=self.name_var, width=22).grid(row=2, column=3, sticky="w", **pad)

        ttk.Label(game_frame, text="Макс. игроков:").grid(row=2, column=4, sticky="e", **pad)
        ttk.Combobox(
            game_frame, textvariable=self.max_var, values=["2", "3", "4"],
            width=4, state="readonly",
        ).grid(row=2, column=5, sticky="w", **pad)

        ttk.Label(game_frame, text="Доп. аргументы:").grid(row=3, column=0, sticky="w", **pad)
        ttk.Entry(game_frame, textvariable=self.extra_var).grid(row=3, column=1, columnspan=5, sticky="we", **pad)

        ttk.Checkbutton(
            game_frame,
            text="Blueprint-режим: подключаться прямым URL (без аргументов мода)",
            variable=self.bp_var,
        ).grid(row=4, column=0, columnspan=6, sticky="w", **pad)

        # Запуск через редактор/Mod Kit: первым аргументом идёт .uproject (нужно поле ниже).
        ttk.Label(game_frame, text="Проект Mod Kit (.uproject):").grid(row=5, column=0, sticky="w", **pad)
        ttk.Entry(game_frame, textvariable=self.project_var).grid(
            row=5, column=1, columnspan=4, sticky="we", **pad)
        ttk.Button(game_frame, text="Обзор...", command=self._browse_project).grid(row=5, column=5, sticky="w", **pad)

        # Retail: обычная Steam-игра, мод лежит в папке Mods. Аргументы игре не передаём —
        # хост/подключение делает меню мода внутри игры (консоль в релизе обычно закрыта).
        ttk.Checkbutton(
            game_frame,
            text="Retail (Steam-игра + мод в Mods): запускать без аргументов, host/join — в меню мода",
            variable=self.retail_var,
        ).grid(row=6, column=0, columnspan=6, sticky="w", **pad)

        game_frame.columnconfigure(1, weight=1)
        game_frame.columnconfigure(3, weight=1)

        net_frame = ttk.LabelFrame(self.root, text="Подключение")
        net_frame.pack(fill="x", padx=10, pady=4)

        ttk.Label(net_frame, text="Адрес хоста (ip[:port]):").grid(row=0, column=0, sticky="w", **pad)
        ttk.Entry(net_frame, textvariable=self.addr_var).grid(row=0, column=1, sticky="we", **pad)
        ttk.Button(net_frame, text="Проверить связь", command=self._check_host).grid(row=0, column=2, **pad)

        ttk.Label(net_frame, text="История:").grid(row=1, column=0, sticky="w", **pad)
        self.history_box = ttk.Combobox(net_frame, state="readonly")
        self.history_box.grid(row=1, column=1, sticky="we", **pad)
        self.history_box.bind("<<ComboboxSelected>>", self._pick_history)

        net_frame.columnconfigure(1, weight=1)

        buttons = ttk.Frame(self.root)
        buttons.pack(fill="x", padx=10, pady=6)

        ttk.Button(buttons, text="Хостить", command=self._host).pack(side="left", padx=4)
        ttk.Button(buttons, text="Подключиться", command=self._join).pack(side="left", padx=4)
        ttk.Button(buttons, text="Переподключиться", command=self._reconnect).pack(side="left", padx=4)
        ttk.Button(buttons, text="Копировать команду", command=self._copy_command).pack(side="left", padx=4)
        ttk.Button(buttons, text="Остановить игру", command=self._stop).pack(side="left", padx=4)

        log_frame = ttk.LabelFrame(self.root, text="Лог запуска")
        log_frame.pack(fill="both", expand=True, padx=10, pady=(4, 4))

        self.log_text = tk.Text(log_frame, height=14, wrap="none", state="disabled", font=("Consolas", 9))
        scroll = ttk.Scrollbar(log_frame, orient="vertical", command=self.log_text.yview)
        self.log_text.configure(yscrollcommand=scroll.set)
        self.log_text.pack(side="left", fill="both", expand=True, padx=(6, 0), pady=6)
        scroll.pack(side="right", fill="y", padx=(0, 6), pady=6)

        ttk.Button(log_frame, text="Очистить", command=self._clear_log).pack(side="bottom", anchor="e", padx=6, pady=4)

        self.status_var = tk.StringVar(value="Ожидание")
        status = ttk.Label(self.root, textvariable=self.status_var, relief="sunken", anchor="w")
        status.pack(fill="x", side="bottom")

    def _load_into_ui(self, profile: Profile) -> None:
        self.exe_var.set(profile.game_exe)
        self.map_var.set(profile.lobby_map or DEFAULT_MAP)
        self.port_var.set(str(profile.port))
        self.max_var.set(str(profile.max_players))
        self.name_var.set(profile.player_name or DEFAULT_NAME)
        self.addr_var.set(profile.last_address or "")
        self.extra_var.set(" ".join(profile.extra_args))
        self.bp_var.set(bool(profile.blueprint_mode))
        self.project_var.set(profile.editor_project or "")
        self.retail_var.set(bool(profile.retail_mode))
        self.history_box["values"] = profile.recent_addresses
        if profile.recent_addresses:
            self.history_box.current(0)

    # ------------------------------------------------------------------
    # Вспомогательное
    # ------------------------------------------------------------------
    def _log(self, message: str) -> None:
        self.log_text.configure(state="normal")
        self.log_text.insert("end", message.rstrip() + "\n")
        self.log_text.see("end")
        self.log_text.configure(state="disabled")

    def _log_threadsafe(self, message: str) -> None:
        self.root.after(0, lambda: self._log(message))

    def _clear_log(self) -> None:
        self.log_text.configure(state="normal")
        self.log_text.delete("1.0", "end")
        self.log_text.configure(state="disabled")

    def _collect_profile(self) -> Profile:
        profile = Profile()
        profile.game_exe = self.exe_var.get().strip()
        profile.lobby_map = self.map_var.get().strip() or DEFAULT_MAP
        profile.port = clamp_port(self.port_var.get())
        profile.max_players = clamp_max_players(self.max_var.get())
        profile.player_name = sanitize_name(self.name_var.get())
        profile.last_address = normalize_address(self.addr_var.get() or "127.0.0.1", profile.port)
        profile.extra_args = [part for part in self.extra_var.get().split() if part]
        profile.recent_addresses = list(self.profile.recent_addresses)
        profile.blueprint_mode = bool(self.bp_var.get())
        profile.editor_project = self.project_var.get().strip()
        profile.retail_mode = bool(self.retail_var.get())
        return profile

    def _require_exe(self, profile: Profile) -> bool:
        error = validate_exe(profile.game_exe)
        if error:
            messagebox.showerror("HNMP Launcher", error)
            return False
        return True

    def _start_game(self, profile: Profile, args, on_ok: str) -> None:
        try:
            pid = self.game.start(profile.game_exe, args, on_line=self._log_threadsafe)
        except LauncherError as exc:
            messagebox.showerror("HNMP Launcher", str(exc))
            return

        self.profile = profile
        save_profile(profile)
        self.status_var.set(on_ok)
        self._log(f"Запущено, PID {pid}. {on_ok}")
        self.root.after(1500, self._check_alive)

    def _check_alive(self) -> None:
        if not self.game.is_running:
            self.status_var.set("Игра не запущена (завершилась?)")

    # ------------------------------------------------------------------
    # Кнопки
    # ------------------------------------------------------------------
    def _browse_exe(self) -> None:
        path = filedialog.askopenfilename(
            title="Выберите исполняемый файл игры или Mod Kit",
            filetypes=[("Исполняемые файлы", "*.exe"), ("Все файлы", "*.*")],
        )
        if path:
            self.exe_var.set(path)

    def _browse_project(self) -> None:
        path = filedialog.askopenfilename(
            title="Выберите .uproject проекта Mod Kit / прототипа",
            filetypes=[("Unreal project", "*.uproject"), ("Все файлы", "*.*")],
        )
        if path:
            self.project_var.set(path)

    def _autofind_exe(self) -> None:
        folder = filedialog.askdirectory(title="Выберите папку с игрой / Mod Kit")
        if not folder:
            return
        found = find_game_exe(folder)
        if found:
            self.exe_var.set(str(found))
            self._log(f"Найден исполняемый файл: {found}")
        else:
            messagebox.showwarning("HNMP Launcher", "В этой папке не найден .exe игры.")

    def _pick_history(self, _event=None) -> None:
        value = self.history_box.get()
        if value:
            self.addr_var.set(value)

    def _host(self) -> None:
        try:
            profile = self._collect_profile()
        except LauncherError as exc:
            messagebox.showerror("HNMP Launcher", str(exc))
            return
        if not self._require_exe(profile):
            return

        args = build_host_args(profile)
        lan_address = f"{local_lan_ip()}:{profile.port}"
        self._log(f"Адрес для друзей в локальной сети: {lan_address}")
        if profile.retail_mode:
            self._log("Retail-режим: в игре откройте раздел «Модификации» → уровень мода → кнопка «Хостить» "
                      f"(порт {profile.port}, до {profile.max_players} игроков).")
        self._start_game(profile, args, f"Хостим на порту {profile.port} (до {profile.max_players} игроков)")
        remember_address(profile, f"127.0.0.1:{profile.port}")
        save_profile(profile)
        self.profile = profile
        self.history_box["values"] = profile.recent_addresses

    def _join(self, address: Optional[str] = None) -> None:
        try:
            profile = self._collect_profile()
            addr = normalize_address(address or profile.last_address, profile.port)
        except LauncherError as exc:
            messagebox.showerror("HNMP Launcher", str(exc))
            return
        if not self._require_exe(profile):
            return

        profile.last_address = addr
        remember_address(profile, addr)
        self.addr_var.set(addr)
        self.history_box["values"] = profile.recent_addresses

        args = build_join_args(profile, addr)
        if profile.retail_mode:
            self._log(f"Retail-режим: в игре «Модификации» → мод → «Подключиться» → адрес {addr}.")
        self._start_game(profile, args, f"Подключаемся к {addr}")

    def _reconnect(self) -> None:
        address = self.addr_var.get().strip() or self.profile.last_address
        if not address:
            messagebox.showinfo("HNMP Launcher", "Нет адреса: сначала подключитесь хотя бы раз.")
            return
        if self.game.is_running:
            self._log("Игра ещё запущена — закрываем перед переподключением.")
            self.game.stop()
        self._join(address)

    def _stop(self) -> None:
        if not self.game.is_running:
            self.status_var.set("Игра не запущена")
            return
        self._log("Завершаем игру...")
        if self.game.stop():
            self.status_var.set("Игра остановлена")
        else:
            self.status_var.set("Не удалось завершить процесс")
            self._log("Процесс не завершился штатно: закройте игру вручную.")

    def _copy_command(self) -> None:
        try:
            profile = self._collect_profile()
        except LauncherError as exc:
            messagebox.showerror("HNMP Launcher", str(exc))
            return
        command = build_command_preview(profile.game_exe, build_host_args(profile))
        self.root.clipboard_clear()
        self.root.clipboard_append(command)
        self._log("Команда хоста скопирована в буфер обмена:")
        self._log(command)

    def _check_host(self) -> None:
        raw = self.addr_var.get().strip()
        if not raw:
            messagebox.showinfo("HNMP Launcher", "Введите адрес хоста.")
            return
        try:
            addr = normalize_address(raw, clamp_port(self.port_var.get()))
        except LauncherError as exc:
            messagebox.showerror("HNMP Launcher", str(exc))
            return

        host = address_host(addr)
        self.status_var.set(f"Проверяем {host}...")
        self._log(f"Проверка доступности {host} (ICMP)...")

        def worker() -> None:
            rtt = ping_host(host)
            if rtt is None:
                self._log_threadsafe(f"{host}: не отвечает на ping. Это не значит, что игра недоступна: "
                                     f"ICMP часто блокируется. Пробуйте подключаться.")
            else:
                self._log_threadsafe(f"{host}: доступен, {rtt:.0f} мс")
            self.root.after(0, lambda: self.status_var.set("Проверка завершена"))

        self._ping_thread = threading.Thread(target=worker, daemon=True)
        self._ping_thread.start()

    def _on_close(self) -> None:
        if self.game.is_running:
            if not messagebox.askyesno("HNMP Launcher", "Игра запущена. Завершить её и закрыть лаунчер?"):
                return
            self.game.stop()
        try:
            if self.exe_var.get().strip():
                save_profile(self._collect_profile())
        except LauncherError:
            pass
        self.root.destroy()


def main() -> None:
    root = tk.Tk()
    LauncherApp(root)
    root.mainloop()


if __name__ == "__main__":  # pragma: no cover
    main()
