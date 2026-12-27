# HNMP — прототип кооперативного мультиплеера для Hello Neighbor 1

Clean-room прототип: сетевой слой **написан с нуля** под официальный Hello Neighbor Mod Kit и UE4.
Ничего не скопировано из чужих модов (Hello Neighbor Multiplayer Launcher, HNMultiplayer и т.п.),
игра не декомпилируется, DRM/лицензия не обходятся, файлы игры не распространяются.

Что уже есть в репозитории:

| Часть | Что делает |
|---|---|
| `Source/HNMPProto` | C++ модуль: сессия, GameMode/GameState/PlayerState/PlayerController, персонаж, дверь, предмет, HUD |
| `Config` | LAN-подсистема, GameMode по умолчанию, раскладка ввода |
| `launcher` | Оригинальный лаунчер (Python+tkinter): хост/подключение/реконнект, профиль, лог; собирается в `HNMPLauncher.exe` |
| `docs` | План, список классов, сборка/запуск, чек-лист, допущения, Blueprint-путь |

## Быстрый старт (2 минуты)

```bash
# 1) Лаунчер из исходников (Python 3.9+, без зависимостей)
python launcher/run_launcher.py

# 2) Тесты логики лаунчера
python -m unittest discover -s launcher/tests -v
```

В лаунчере: указать `.exe` игры → «Хостить» (на первой машине) → на второй машине ввести
`<IP хоста>:7777` → «Подключиться». Подробности: [docs/03_BUILD_RUN.md](docs/03_BUILD_RUN.md).

## Документация

1. [docs/01_PLAN.md](docs/01_PLAN.md) — план по шагам (что и зачем).
2. [docs/02_FILES.md](docs/02_FILES.md) — список файлов/классов и их ответственность.
3. [docs/03_BUILD_RUN.md](docs/03_BUILD_RUN.md) — сборка и запуск на легальной копии.
4. [docs/04_CHECKLIST.md](docs/04_CHECKLIST.md) — чек-лист проверки прототипа.
5. [docs/05_ASSUMPTIONS.md](docs/05_ASSUMPTIONS.md) — допущения и открытые вопросы.
6. [docs/06_BLUEPRINT_PATH.md](docs/06_BLUEPRINT_PATH.md) — тот же дизайн в Blueprint, если C++ в Mod Kit недоступен.
7. [docs/07_FRIEND_SETUP.md](docs/07_FRIEND_SETUP.md) — как играть с другом без официальной копии (легальные пути).
8. [docs/08_QUICK_TEST_ACT1.md](docs/08_QUICK_TEST_ACT1.md) — «можно просто зайти в акт 1?» — нет: что нужно
   на самом деле и как проверить связь за 15 минут.
9. [docs/09_RETAIL_STEAM.md](docs/09_RETAIL_STEAM.md) — Steam-версия (app 521890) без Mod Kit у игроков:
   мод ставится в саму игру, host/join — из меню мода.
10. [launcher/README.md](launcher/README.md) — лаунчер: запуск, сборка `.exe`, устройство.

## Что уже поддержано

* **2–4 игрока** (сессия, `?MaxPlayers=`, `-hnmp_maxplayers`), матч стартует, когда готовы все клиенты.
* **Лаунчер в `.exe`**: готовый файл — [релиз v0.1.0](https://github.com/gerkac27/fdg/releases/download/v0.1.0/HNMPLauncher.exe) (~11 МБ, без установки);
  пересобрать: `launcher/build_exe.bat` локально или GitHub Actions
  (`.github/workflows/build-launcher.yml`, артефакт `HNMPLauncher-windows`).
* Запуск **через Mod Kit** (поле «Проект Mod Kit» → лаунчер сам ставит `.uproject` и `-game`).
* **Blueprint-режим** подключения прямым URL.
* **Retail-режим** лаунчера: обычная Steam-игра с модом в `Mods` — запуск без аргументов,
  хост/подключение из меню мода внутри игры.

## Важное ограничение (честно)

Hello Neighbor 1 — Blueprint-игра без публичного C++-исходника. Поэтому:

* C++-модуль здесь — **эталон и рабочий прототип** для проекта UE4/Mod Kit, который умеет компилировать код
  (и для проверки логики в PIE с 2 игроками);
* чтобы прототип жил **внутри розничной Hello Neighbor 1**, тот же дизайн переносится в Blueprint
  (Mod Kit пакует контент в `.pak`) — см. `docs/06_BLUEPRINT_PATH.md`.

Ни один из путей не требует правки/подмены исполняемого файла игры.

## Друг без официальной копии

Легальные варианты (бесплатный Mod Kit, Steam Family Sharing, наш прототип без ассетов игры)
описаны в [docs/07_FRIEND_SETUP.md](docs/07_FRIEND_SETUP.md). Сборки под нелегальные копии
в проекте не будет: это обход лицензии и противоречит правилам задачи.

## Лицензия

Код репозитория — ваш: используйте и меняйте свободно. Ассеты игры/Mod Kit остаются под их лицензией;
в коде используются только заглушки из `Engine Content` (куб) и пустые компоненты.
