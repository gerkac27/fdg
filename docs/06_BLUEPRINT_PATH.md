# Blueprint-путь: тот же дизайн без C++

Если Mod Kit не собирает C++ (кастомный движок без исходников), прототип переносится
в Blueprint **один-в-один по этому же дизайну**. Ниже — карта соответствия и порядок работы.
Это не копия чужого мода: структура классов и правила взяты из нашего C++-прототипа.

## Правила, без которых репликация не заработает

1. У актёра в **Class Defaults → Replication → Replicates = true**.
2. Данные, которые должны приходить клиентам: **Variable → Replicated** (+ `RepNotify`, если нужна реакция).
3. Действия «клиент просит»: **Custom Event → Replicates = Run on Server** (Reliable).
4. Действия «сервер сообщает всем»: **Custom Event → Replicates = Multicast**, либо цикл по `Get All Actors Of Class` (PlayerController) и вызов Client-события (Run on Owning Client).
5. Клиентские эффекты на общих объектах (анимация двери) — **не RPC**, а `OnRep` + `Tick`/`Timeline`.
   Так сеть шлёт один bool, а не 60 кадров в секунду.
6. Сервер меняет состояние; клиент никогда не пишет в реплицируемые переменные напрямую.
7. `Switch Has Authority` — обязательная проверка в любом месте, где меняется состояние.

## Карта соответствия C++ → Blueprint

| C++ | Blueprint | Что настроить |
|---|---|---|
| `AHNMPGameMode` | `BP_HNMPGameMode` (родитель `GameModeBase`) | Class Defaults: Default Pawn = `BP_HNMPCharacter`, Player Controller = `BP_HNMPPC`, Game State = `BP_HNMPGameState`, Player State = `BP_HNMPPlayerState`, HUD = `BP_HNMPHud`. События `OnPostLogin` (Event Post Login) → назначить хостом первого, `RefreshLobby` |
| `AHNMPGameState` | `BP_HNMPGameState` (родитель `GameStateBase`) | Переменные: `Lobby` (Array of `HNMPLobbyEntry` struct, Replicated + RepNotify), `bMatchStarted` (Bool, Replicated + RepNotify) |
| `AHNMPPlayerState` | `BP_HNMPPlayerState` (родитель `PlayerState`) | Переменные: `DisplayName` (String, Replicated), `bReady` (Bool, Replicated), `bIsHost` (Bool, Replicated) |
| `AHNMPPlayerController` | `BP_HNMPPC` (родитель `PlayerController`) | Custom Events: `ServerSetReady(bool)`, `ServerRequestStartMatch()` — Replicates = Run on Server, Reliable. Уведомления: `ClientNotify(String)` — Run on Owning Client |
| `AHNMPCharacter` | `BP_HNMPCharacter` (родитель `BP_HNMPCharacterBase` из Mod Kit или `Character`) | Переменные: `bSprinting` (Bool, Replicated + RepNotify), `CarriedItem` (Actor, Replicated). Компонент `CarryAnchor` (Scene) в камере. Custom Event `ServerInteract` (Run on Server, Reliable) → LineTraceByChannel → интерфейс |
| `AHNMPDoorActor` | `BP_HNMPDoor` (родитель `Actor`, implements `BPI_HNMPInteractable`) | Переменные: `bIsOpen` (Bool, Replicated + RepNotify), `bLocked` (Bool, Replicated). Custom Event `ServerToggle` (Run on Server, Reliable) → `Switch Has Authority` → проверка дистанции → `bIsOpen = !bIsOpen` |
| `AHNMPPickupActor` | `BP_HNMPPickup` (родитель `Actor`, implements `BPI_HNMPInteractable`) | Переменные: `Holder` (Character ref, Replicated + RepNotify). Custom Events `ServerTryGrab`, `ServerDrop` (Run on Server, Reliable) |
| `IHNMPInteractable` | `BPI_HNMPInteractable` (Blueprint Interface) | Функции: `OnInteract(Character) -> bool`, `GetInteractPrompt() -> Text` |
| `AHNMPHud` | `WBP_HNMPHud` (UMG) + `BP_HNMPHud` | Текст статуса, список лобби из `BP_HNMPGameState`, подсказка взаимодействия |

## Пошагово (минимальный рабочий срез)

### 1. Asset-структура

```
/Game/HNMP/
  BP/      BP_HNMPGameMode, BP_HNMPGameState, BP_HNMPPlayerState, BP_HNMPPC,
           BP_HNMPCharacter, BP_HNMPDoor, BP_HNMPPickup, BP_HNMPHud
  BPI/     BPI_HNMPInteractable
  UI/      WBP_HNMPHud
  Maps/    L_HNMP_Lobby, L_HNMP_House, L_HNMP_Menu
```

### 2. Проверка «двое видят друг друга»

* `BP_HNMPCharacter`: Replicates = true, `Replicate Movement` = true, `Net Update Frequency` = 30.
* В `L_HNMP_Lobby` поставьте два `PlayerStart`.
* Play → Number of Players = 2 → Play As Listen Server.
* Ожидание: у обоих видно второй персонаж, движение плавное.

### 3. Дверь (эталон)

* `BP_HNMPDoor`: Replicates = true, `Net Cull Distance` = 0, `Always Relevant` = true (для прототипа).
* Переменная `bIsOpen` (Bool): **Replicated**, **RepNotify** → событие `OnRep_IsOpen` → сохранить целевой угол.
* `Event Tick`: `RInterp To` текущего угла к целевому → `Set Relative Rotation` у полотна.
* Custom Event `ServerToggle` → **Replicates: Run on Server**, Reliable:
  `Switch Has Authority` → (дистанция < 300) → `Switch on bLocked` → `Set bIsOpen = !bIsOpen`.
* `BPI_HNMPInteractable → OnInteract`: вызвать `ServerToggle` (из персонажа интерфейс вызывается на сервере).
* **Позднее подключение:** в `Event BeginPlay` вызвать ту же логику, что в `OnRep_IsOpen`
  (движок не гарантирует RepNotify при самом первом получении значения) — это аналог нашего `PostNetInit`.

### 4. Предмет

* `BP_HNMPPickup`: Replicates = true, переменная `Holder` (Character, Replicated + RepNotify).
* `OnRep_Holder`: если `Holder` валиден → `Attach Actor To Component` (CarryAnchor персонажа),
  `Set Actor Enable Collision = false`; иначе → `Detach From Actor`, включить коллизию.
* `OnInteract` (выполняется на сервере через `ServerInteract` персонажа):
  если `Holder == Instigator` → `ServerDrop`, иначе `ServerTryGrab` (проверки дистанции и «руки заняты»).

### 5. Лобби и старт

* `BP_HNMPGameState.Lobby` заполняется на сервере: `Event Post Login` → `RefreshLobby`
  (цикл по `Get Game State → Player Array` → собрать структуры) → записать в `Lobby`.
* Готовность: клиент вызывает `ServerSetReady` (Run on Server) → сервер пишет `bReady` в `PlayerState`
  → `RefreshLobby`.
* Старт: хост вызывает `ServerRequestStartMatch` → сервер проверяет `bIsHost` →
  `Open Level (by Name)` с `Options = "listen?port=7777"` (сервер) — клиенты переедут автоматически.

### 6. HUD

* Минимально: `WBP_HNMPHud` c текстами «роль», «статус», список игроков; привязки к
  `Get Game State → Lobby` и `bMatchStarted`.
* Подсказку взаимодействия: `Line Trace By Channel` из камеры (каждый кадр дешево на 250 см)
  → интерфейс `GetInteractPrompt`.

## Запуск из лаунчера в Blueprint-режиме

Поставьте галочку **«Blueprint-режим: подключаться прямым URL»**. Тогда лаунчер не передаёт
`-hnmp_*` аргументы, а делает так:

```
# хост
HelloNeighbor.exe /Game/HNMP/Maps/L_HNMP_Lobby?listen?port=7777 -log -windowed
# клиент
HelloNeighbor.exe 192.168.1.5:7777 -log -windowed
```

Движок сам выполняет travel по URL — моду не нужно разбирать командную строку (в Blueprint это
неудобно). Ник в этом режиме берётся из имени игрока ОС; при необходимости добавьте свой
ini-файл и читайте его через `Get Game User Settings`/`Load Game from Slot`.

## Ограничения Blueprint-пути

* LAN-поиск сессий (`Find Sessions`) в BP зависит от сборки движка; если узла нет —
  работаем только по `ip:port` (лаунчер это умеет).
* Нет `Server`-RPC с валидацией — проверки дистанции/состояния делайте внутри серверного события.
* Позднее подключение надёжнее всего через `BeginPlay`-инициализацию из реплицированного состояния
  (см. п. 3), а не через надежду на первый RepNotify.
