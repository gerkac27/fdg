# Файлы и классы

## Сетевой слой (C++)

| Файл | Класс | Ответственность |
|---|---|---|
| `Source/HNMPProto/Public/HNMPTypes.h` | `EHNMPSessionStatus`, `EHNMPNetRole`, `FHNMPLobbyEntry`, `FHNMPHostInfo`, `HNMPNet::ProtocolVersion` | Общие структуры и версия протокола |
| `Source/HNMPProto/Public/HNMPInteractable.h` | `IHNMPInteractable` | Интерфейс «с чем можно взаимодействовать» (сервер вызывает `OnInteract`) |
| `.../HNMPGameInstance.h/.cpp` | `UHNMPGameInstance` | Хост (`OpenLevel listen`), LAN-сессия (`CreateSession`/`FindSessions`/`DestroySession`), `JoinGame`, `ReconnectLast`, `LeaveGame`, разбор аргументов лаунчера |
| `.../HNMPGameMode.h/.cpp` | `AHNMPGameMode` | Только сервер: назначение классов, `PostLogin`/`Logout`, лобби, старт матча (`ServerTravel`) |
| `.../HNMPGameState.h/.cpp` | `AHNMPGameState` | Реплицируемое лобби, `bMatchStarted`, имя хоста, версия протокола, `OnLobbyChanged` |
| `.../HNMPPlayerState.h/.cpp` | `AHNMPPlayerState` | Ник, готовность, признак хоста, порядок входа, `CopyProperties` для переезда |
| `.../HNMPPlayerController.h/.cpp` | `AHNMPPlayerController` | Server-RPC (`ServerSetReady`, `ServerRequestStartMatch`, `ServerSendChat`, `ServerSetDisplayName`), `ClientNotify`, exec-команды `HNMP*` |
| `.../HNMPCharacter.h/.cpp` | `AHNMPCharacter` | Реплицируемое движение, `ServerInteract` (серверный луч), бег/присед, переносимый предмет, `CarryAnchor` |
| `.../HNMPDoorActor.h/.cpp` | `AHNMPDoorActor` (реализует `IHNMPInteractable`) | `bIsOpen` + `RepNotify`, `bLocked`, плавная анимация, `PostNetInit` для поздних |
| `.../HNMPPickupActor.h/.cpp` | `AHNMPPickupActor` (реализует `IHNMPInteractable`) | `Holder` + `RepNotify`, взятие/бросок только на сервере, привязка к рукам |
| `.../HNMPHud.h/.cpp` | `AHNMPHud` | Отладочный HUD без UMG: роль, статус, лобби, уведомления, подсказка «E» |

## Конфиги

| Файл | Что задаёт |
|---|---|
| `HNMPProto.uproject` | Модуль `HNMPProto`, ассоциация движка (поправьте на свою версию) |
| `Config/DefaultEngine.ini` | `GlobalDefaultGameMode`, LAN-подсистема (`Null`), `IpNetDriver`, карты по умолчанию |
| `Config/DefaultGame.ini` | Имя проекта и версия, настройки упаковки |
| `Config/DefaultInput.ini` | Оси/экшены `HNMP_*` (WASD, мышь, E, Shift, Ctrl, Q, G) |

## Лаунчер (Python, только stdlib)

| Файл | Ответственность |
|---|---|
| `launcher/run_launcher.py` | Точка входа |
| `launcher/hnmp_launcher/core.py` | Профиль, валидация, сборка аргументов, ping, `GameProcess` |
| `launcher/hnmp_launcher/app.py` | Окно tkinter: поля, кнопки, лог |
| `launcher/tests/test_core.py` | 36 unit-тестов логики |
| `launcher/build_exe.bat` + `hnmp_launcher.spec` + `make_icon.py` | Сборка `HNMPLauncher.exe` (PyInstaller, своя иконка) |
| `.github/workflows/build-launcher.yml` | CI: тесты + сборка `.exe` на windows-раннере, артефакт и релиз по тегу |

## Порядок включения (что наследует что)

```
AGameModeBase ──> AHNMPGameMode
AGameStateBase ─> AHNMPGameState
APlayerState ──> AHNMPPlayerState
APlayerController ─> AHNMPPlayerController
ACharacter ────> AHNMPCharacter
AHUD ──────────> AHNMPHud
AActor + IHNMPInteractable ─> AHNMPDoorActor / AHNMPPickupActor
UGameInstance ─> UHNMPGameInstance
```
