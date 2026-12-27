# Сборка и запуск на легальной копии Hello Neighbor 1

> Везде используется только ваша лицензионная копия игры и официальный Mod Kit.
> Ничего не патчится, `.exe` игры не подменяется, ассеты игры не выкладываются.

---

## Вариант A. Проект UE4 (быстрый способ проверить сетевую логику)

Нужно: UE4 **той же версии**, что у вашего Mod Kit (посмотрите `Help → About` в редакторе;
в `HNMPProto.uproject` стоит `"EngineAssociation": "4.18"` — поменяйте на свою), Visual Studio 2017/2019
с «Game development with C++».

1. Скопируйте папки `Source/`, `Config/`, `HNMPProto.uproject` в отдельный каталог.
2. ПКМ по `HNMPProto.uproject` → **Generate Visual Studio project files**.
3. Откройте `HNMPProto.sln`, конфигурация **Development Editor**, соберите.
4. Откройте `.uproject`. Создайте две пустые карты:
   * `/Game/HNMP/Maps/L_HNMP_Lobby` — лобби (можно просто пустой уровень + PlayerStart);
   * `/Game/HNMP/Maps/L_HNMP_Menu` — меню выхода.
5. Расставьте в лобби актёры `HNMPDoorActor` и `HNMPPickupActor` (Place Actors → поиск по имени класса).
6. **PIE с двумя игроками:** Play → Number of Players = 2, Net Mode = `Play As Listen Server`.
   Второе окно — это клиент: он видит первого, двери и предметы.

Проверка команд в консоли (`~`) второго окна:

```
HNMPReady            # стать готовым
HNMPStart            # только у хоста
HNMPLeave            # выйти в меню
```

## Вариант B. Внутри официального Mod Kit

1. Откройте копию проекта Mod Kit (не оригинал — чтобы не испортить).
2. Скопируйте туда `Source/` + добавьте модуль в `.uproject` (см. `HNMPProto.uproject`).
3. Если Mod Kit собран на **кастомном** движке без исходников — C++ не соберётся;
   тогда идите по `docs/06_BLUEPRINT_PATH.md` (тот же дизайн в Blueprint).
4. Соберите мод штатным пайплайном Mod Kit (Package Mod / Cook Content) и запустите
   игру через меню модов.

## Сборка лаунчера в `.exe`

**Уже собранный файл:** <https://github.com/gerkac27/fdg/releases/download/v0.1.0/HNMPLauncher.exe> (релиз `v0.1.0`).

**Без локального Python (рекомендую):** запушьте ветку — GitHub Actions соберёт
`HNMPLauncher.exe` на windows-раннере. Готовый файл: вкладка **Actions → build-launcher → run →
Artifacts → `HNMPLauncher-windows`**. На пуш тега `v*` он ещё и прикрепляется к релизу.

**Локально на Windows:**

```bat
cd launcher
build_exe.bat
:: результат: launcher\dist\HNMPLauncher.exe
```

**Вручную:**

```bat
python -m pip install pyinstaller
python make_icon.py
python -m PyInstaller --noconfirm --clean hnmp_launcher.spec
```

## Вариант C. Лаунчер (оболочка запуска, работает с любым вариантом)

```bash
python launcher/run_launcher.py
# или соберите .exe:
cd launcher && build_exe.bat
```

Порядок проверки на двух машинах (сначала хост, потом друг; «просто зайти в акт 1» не сработает —
почему, разобрано в `docs/08_QUICK_TEST_ACT1.md`):

1. **Машина A:** «Обзор...» → `HelloNeighbor.exe` (или `HNMPProto.exe`, или `UE4Editor.exe` +
   поле «Проект Mod Kit»), порт `7777`, «Макс. игроков» 2–4, ник → **«Хостить»**.
   В логе появится: `Адрес для друзей в локальной сети: 192.168.x.y:7777`.
2. **Машина B:** тот же путь к игре, в поле адреса `192.168.x.y:7777` → **«Проверить связь»** (необязательно) → **«Подключиться»**.
3. Обрыв/выход → **«Переподключиться»** на B.

Для запуска **через Mod Kit/редактор** выберите его `.exe` и укажите `.uproject`:
лаунчер поставит проект первым аргументом и добавит `-game` (standalone-режим UE4).

Что лаунчер кладёт в командную строку:

```
# хост
HelloNeighbor.exe /Game/HNMP/Maps/L_HNMP_Lobby?listen?port=7777 -hnmp_host -hnmp_port=7777 -hnmp_name=Player -log ...
# клиент
HelloNeighbor.exe /Game/HNMP/Maps/L_HNMP_Lobby -hnmp_autoconnect -hnmp_join=192.168.x.y:7777 -hnmp_name=Player -log ...
```

Кнопка «Копировать команду» покажет точную строку — удобно, если хотите запускать вручную.

## Сеть и файрвол

* Порт игры по умолчанию **7777/UDP** (UE4 использует UDP, не TCP).
* Windows: при первом запуске разрешите игру в брандмауэре для **частных сетей**.
  Если окно не появилось: «Брандмауэр Защитника Windows» → «Разрешить взаимодействие с приложением» → добавить `.exe`.
* Обе машины должны быть в одной подсети; VPN/гостевые сети с изоляцией клиентов не подойдут.
* Прямое подключение работает и через интернет, если пробросить 7777/UDP на роутере хоста.

## Диагностика

| Симптом | Что смотреть |
|---|---|
| Второй игрок «загружается» и вылетает | Версии мода/движка не совпадают; смотрите лог в лаунчере |
| `Connection timed out` | Порт/файрвол, хост не в режиме `listen` |
| Хост не находится в «HNMPFind» | `OnlineSubsystem` = `Null` в `DefaultEngine.ini`, одна подсеть |
| Двери не двигаются у клиента | Актёр не реплицируется (`bReplicates = true`), либо не в `Always Relevant` |
| Поздний игрок видит закрытую дверь | Не вызывается `PostNetInit`/RepNotify при первом получении актёра |

Логи: `Saved/Logs/*.log` рядом с игрой/проектом и панель «Лог запуска» в лаунчере.
В консоли игры сообщения помечены `[HNMP]`.
