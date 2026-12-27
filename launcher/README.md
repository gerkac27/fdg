# HNMP Launcher

Оригинальный лаунчер прототипа: запускает вашу легальную копию игры (или собранный прототип)
в режиме хоста либо клиента. Ничего в игре не меняет, `.exe` не патчит.

## Готовый файл

Собранная Windows-версия: <https://github.com/gerkac27/fdg/releases/download/v0.1.0/HNMPLauncher.exe> (релиз `v0.1.0`, ~11 МБ).
Файл не подписан сертификатом, поэтому SmartScreen может спросить подтверждение —
это нормально для собственных утилит; исходники и сборка лежат в этом репозитории.

## Запуск из исходников

```bash
python run_launcher.py          # Python 3.9+, Windows/Linux/macOS
```

Зависимостей нет — только стандартная библиотека (`tkinter`, `subprocess`, `socket`).

## Что умеет

* **Хостить** — запускает карту с `?listen?port=<порт>?MaxPlayers=<2..4>` и аргументами мода.
* **Подключиться** — `ClientTravel` по адресу `ip[:port]` (мод читает `-hnmp_join`).
* **Переподключиться** — закрывает игру и подключается на тот же адрес.
* **Проверить связь** — ICMP-ping до машины хоста (честно: проверяется машина, а не UDP-порт).
* **Копировать команду** — показывает точную командную строку.
* **История адресов**, профиль в `%APPDATA%/HNMPLauncher/profile.json`
  (Linux/macOS: `~/.config/hnmp-launcher/profile.json`, можно переопределить `HNMP_LAUNCHER_HOME`).
* **Blueprint-режим** — подключение прямым URL, без аргументов мода (см. `docs/06_BLUEPRINT_PATH.md`).
* **Проект Mod Kit (.uproject)** — если выбран редактор/Mod Kit, лаунчер ставит проект первым
  аргументом и добавляет `-game` (standalone-режим UE4).
* **Retail-режим** — обычная Steam-игра с модом в папке `Mods`: игра запускается без аргументов,
  хост/подключение делается из меню мода внутри игры (консоль в релизе закрыта).
* **Сборка в `.exe`**: `build_exe.bat` (PyInstaller + своя иконка) либо GitHub Actions.
* Показ вашего адреса в локальной сети после «Хостить».
* Лог запущенного процесса и кнопка «Остановить игру» (SIGTERM/terminate → kill при зависании).

## Сборка в один .exe (Windows)

```bat
build_exe.bat
:: внутри: python make_icon.py && python -m PyInstaller --noconfirm --clean hnmp_launcher.spec
```

Результат — `dist/HNMPLauncher.exe` (каталог `dist/` в .gitignore).

Без локального Python: запушьте ветку и заберите артефакт **HNMPLauncher-windows** из
GitHub Actions (`.github/workflows/build-launcher.yml`). На тег `v*` файл прикрепляется к релизу.

## Тесты

```bash
python -m unittest discover -s tests -v
```

## Устройство

| Файл | Что делает |
|---|---|
| `hnmp_launcher/core.py` | Профиль, валидация, сборка аргументов, ping, `GameProcess` |
| `hnmp_launcher/app.py` | Окно tkinter, потоки ping/лога, маршалинг в UI через `root.after` |
| `run_launcher.py` | Точка входа (работает и из собранного `.exe`) |

Аргументы, которые понимает мод:

```
-hnmp_host            режим хоста (объявить LAN-сессию)
-hnmp_autoconnect     сразу подключиться к -hnmp_join
-hnmp_join=ip:port    адрес хоста
-hnmp_port=7777       порт
-hnmp_name=Nick       ник (пробелы заменяются на «_», мусорные символы вырезаются)
-hnmp_maxplayers=4    максимум игроков (2..4)
-hnmp_map=/Game/...   карта (используется модом для рекламы сессии)
```
