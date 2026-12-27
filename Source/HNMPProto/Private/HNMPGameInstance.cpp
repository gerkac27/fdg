// HNMP — реализация менеджера сессии.
// Все вызовы — штатный UE4 API (IOnlineSubsystem / IOnlineSession / ClientTravel).
// Логика специально разделена на два уровня:
//   1) LAN-сессия (чтобы хост был виден в списке и можно было найти его автоматически);
//   2) прямое подключение по адресу (работает даже если OnlineSubsystem капризничает).
#include "HNMPGameInstance.h"

#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/PlatformProcess.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "OnlineSubsystem.h"
#include "TimerManager.h"

UHNMPGameInstance::UHNMPGameInstance()
{
	// Ничего тяжёлого в конструкторе: сессия создаётся уже после старта движка.
}

void UHNMPGameInstance::Init()
{
	Super::Init();
	ParseCommandLine();

	if (bAutoHostArg)
	{
		SetStatus(EHNMPSessionStatus::Idle, TEXT("Ожидаем старт listen-сервера из командной строки"));
	}
}

void UHNMPGameInstance::Shutdown()
{
	// Аккуратно гасим сессию, чтобы хост не остался "висеть" в списках LAN.
	if (IOnlineSessionPtr Sessions = GetSessions())
	{
		if (Sessions->GetNamedSession(NAME_GameSession))
		{
			Sessions->DestroySession(NAME_GameSession);
		}
	}
	Super::Shutdown();
}

// ---------------------------------------------------------------------------
// Разбор аргументов лаунчера
// ---------------------------------------------------------------------------
void UHNMPGameInstance::ParseCommandLine()
{
	const FString CmdLine = FCommandLine::Get();

	bAutoHostArg = FParse::Param(*CmdLine, TEXT("hnmp_host"));
	bAutoJoinArg = FParse::Param(*CmdLine, TEXT("hnmp_autoconnect"));

	FParse::Value(*CmdLine, TEXT("hnmp_map="), MapArg);
	FParse::Value(*CmdLine, TEXT("hnmp_join="), JoinAddressArg);
	FParse::Value(*CmdLine, TEXT("hnmp_name="), NameArg);
	FParse::Value(*CmdLine, TEXT("hnmp_port="), PortArg);
	FParse::Value(*CmdLine, TEXT("hnmp_maxplayers="), MaxPlayersArg);

	if (PortArg <= 0 || PortArg > 65535)
	{
		PortArg = 7777;
	}

	// Прототип держит 2–4 игроков: больше — уже другой уровень нагрузки и тестов.
	MaxPlayersArg = FMath::Clamp(MaxPlayersArg, 2, 4);
	if (!JoinAddressArg.IsEmpty())
	{
		LastJoinAddress = JoinAddressArg;
	}
}

void UHNMPGameInstance::TryAutoConnect()
{
	// Вызывается один раз из локального PlayerController::BeginPlay.
	if (bAutoConnectDone)
	{
		return;
	}
	bAutoConnectDone = true;

	if (bAutoJoinArg && !JoinAddressArg.IsEmpty())
	{
		JoinGame(JoinAddressArg);
		return;
	}

	if (bAutoHostArg)
	{
		// Listen-сервер уже поднят самой командной строкой (Map?listen?port=...),
		// здесь достаточно объявить LAN-сессию, чтобы хост нашли другие игроки.
		PendingHostMap = MapArg;
		PendingPort = PortArg;
		PendingMaxPlayers = MaxPlayersArg;
		CreateLanSession();
	}
}

// ---------------------------------------------------------------------------
// Хостинг
// ---------------------------------------------------------------------------
void UHNMPGameInstance::HostGame(const FString& MapName, int32 Port, int32 MaxPlayers)
{
	PendingHostMap = MapName.IsEmpty() ? MapArg : MapName;
	PendingPort = (Port > 0 && Port <= 65535) ? Port : PortArg;
	PendingMaxPlayers = FMath::Clamp(MaxPlayers, 2, 4);

	SetStatus(EHNMPSessionStatus::Creating,
		FString::Printf(TEXT("Создаём сессию: карта %s, порт %d"), *PendingHostMap, PendingPort));

	// Если сессия уже была — сначала корректно закрываем, иначе CreateSession откажет.
	if (IOnlineSessionPtr Sessions = GetSessions())
	{
		if (Sessions->GetNamedSession(NAME_GameSession))
		{
			DestroySessionHandle = Sessions->AddOnDestroySessionCompleteDelegate_Handle(
				FOnDestroySessionCompleteDelegate::CreateUObject(this, &UHNMPGameInstance::HandleDestroySessionComplete));
			Sessions->DestroySession(NAME_GameSession);
			return; // создание продолжится в HandleDestroySessionComplete
		}
	}

	CreateLanSession();
}

void UHNMPGameInstance::ApplyHostSettings(FOnlineSessionSettings& OutSettings) const
{
	OutSettings.NumPublicConnections = PendingMaxPlayers;
	OutSettings.NumPrivateConnections = 0;
	OutSettings.bShouldAdvertise = true;
	OutSettings.bAllowJoinInProgress = true;
	OutSettings.bIsLANMatch = true;
	OutSettings.bUsesPresence = false;
	OutSettings.bAllowJoinViaPresence = false;
	OutSettings.bAllowInvites = true;

	// Свои поля: по ним клиент отсеивает чужие/несовместимые сборки.
	OutSettings.Set(FName(TEXT("HNMP_VER")), HNMPNet::ProtocolVersion, EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);
	OutSettings.Set(FName(TEXT("HNMP_MAP")), PendingHostMap, EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);
	OutSettings.Set(FName(TEXT("HNMP_PORT")), PendingPort, EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);
}

void UHNMPGameInstance::CreateLanSession()
{
	IOnlineSessionPtr Sessions = GetSessions();
	if (!Sessions.IsValid())
	{
		// Не беда: listen-сервер поднимем и без рекламы в списке.
		SetStatus(EHNMPSessionStatus::Failed,
			TEXT("OnlineSubsystem недоступен. Сервер поднимется, но найти его можно только по IP."));
		StartListenMap();
		return;
	}

	FOnlineSessionSettings Settings;
	ApplyHostSettings(Settings);

	CreateSessionHandle = Sessions->AddOnCreateSessionCompleteDelegate_Handle(
		FOnCreateSessionCompleteDelegate::CreateUObject(this, &UHNMPGameInstance::HandleCreateSessionComplete));

	if (!Sessions->CreateSession(0, NAME_GameSession, Settings))
	{
		Sessions->ClearOnCreateSessionCompleteDelegate_Handle(CreateSessionHandle);
		SetStatus(EHNMPSessionStatus::Failed, TEXT("CreateSession вернул отказ. Поднимаем сервер без рекламы."));
		StartListenMap();
	}
}

void UHNMPGameInstance::HandleCreateSessionComplete(FName SessionName, bool bWasSuccessful)
{
	if (IOnlineSessionPtr Sessions = GetSessions())
	{
		Sessions->ClearOnCreateSessionCompleteDelegate_Handle(CreateSessionHandle);
	}

	if (!bWasSuccessful)
	{
		SetStatus(EHNMPSessionStatus::Failed,
			TEXT("Не удалось объявить LAN-сессию. Играть можно по прямому IP."));
	}
	else
	{
		SetStatus(EHNMPSessionStatus::Hosting,
			FString::Printf(TEXT("Сессия создана. Порт %d, максимум игроков %d"), PendingPort, PendingMaxPlayers));
	}

	StartListenMap();
}

void UHNMPGameInstance::StartListenMap()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		SetStatus(EHNMPSessionStatus::Failed, TEXT("Нет мира для запуска listen-сервера."));
		return;
	}

	// Штатный вариант UE4: открываем карту с опцией listen — это и есть сервер.
	const FString Options = FString::Printf(TEXT("listen?port=%d?MaxPlayers=%d"), PendingPort, PendingMaxPlayers);

	// UGameplayStatics::OpenLevel возвращает void: ошибку «нет карты» увидим в логе движка.
	UGameplayStatics::OpenLevel(this, FName(*PendingHostMap), true, Options);

	SetStatus(EHNMPSessionStatus::Hosting,
		FString::Printf(TEXT("Сервер запущен: карта %s, порт %d"), *PendingHostMap, PendingPort));
}

// ---------------------------------------------------------------------------
// Поиск хостов в локальной сети
// ---------------------------------------------------------------------------
void UHNMPGameInstance::FindLanGames()
{
	IOnlineSessionPtr Sessions = GetSessions();
	if (!Sessions.IsValid())
	{
		SetStatus(EHNMPSessionStatus::Failed,
			TEXT("Поиск недоступен: OnlineSubsystem не инициализирован. Подключайтесь по IP."));
		return;
	}

	SessionSearch = MakeShareable(new FOnlineSessionSearch());
	SessionSearch->bIsLanQuery = true;
	SessionSearch->MaxSearchResults = 50;
	SessionSearch->PingBucketSize = 50;

	FindSessionsHandle = Sessions->AddOnFindSessionsCompleteDelegate_Handle(
		FOnFindSessionsCompleteDelegate::CreateUObject(this, &UHNMPGameInstance::HandleFindSessionsComplete));

	SetStatus(EHNMPSessionStatus::Searching, TEXT("Ищем хостов в локальной сети..."));
	Sessions->FindSessions(0, SessionSearch.ToSharedRef());
}

void UHNMPGameInstance::HandleFindSessionsComplete(bool bWasSuccessful)
{
	IOnlineSessionPtr Sessions = GetSessions();
	if (Sessions.IsValid())
	{
		Sessions->ClearOnFindSessionsCompleteDelegate_Handle(FindSessionsHandle);
	}

	FoundHosts.Reset();

	if (!bWasSuccessful || !SessionSearch.IsValid())
	{
		SetStatus(EHNMPSessionStatus::Failed, TEXT("Поиск не удался. Проверьте сеть или подключитесь по IP."));
		return;
	}

	for (const FOnlineSessionSearchResult& Result : SessionSearch->SearchResults)
	{
		// Отсеиваем чужие/несовместимые сборки по версии протокола.
		FString FoundVersion;
		if (Result.Session.SessionSettings.Get(FName(TEXT("HNMP_VER")), FoundVersion))
		{
			if (FoundVersion != HNMPNet::ProtocolVersion)
			{
				continue;
			}
		}

		FHNMPHostInfo Info;
		Info.MaxPlayers = Result.Session.SessionSettings.NumPublicConnections;
		Info.CurrentPlayers = FMath::Max(0, Info.MaxPlayers - Result.Session.NumOpenPublicConnections);
		Info.PingMs = Result.PingInMs;
		Info.HostName = Result.Session.OwningUserName;

		FString FoundMap;
		Info.MapName = Result.Session.SessionSettings.Get(FName(TEXT("HNMP_MAP")), FoundMap) ? FoundMap : TEXT("?");

		FString ConnectString;
		if (Sessions.IsValid() && Sessions->GetResolvedConnectString(Result, NAME_GameSession, ConnectString))
		{
			Info.Address = ConnectString;
		}
		else
		{
			Info.Address = Result.Session.OwningAddress;
		}

		if (Info.Address.IsEmpty())
		{
			continue; // без адреса подключиться не сможем
		}

		FoundHosts.Add(Info);
	}

	OnHostsFound.Broadcast(FoundHosts);
	SetStatus(EHNMPSessionStatus::Idle, FString::Printf(TEXT("Найдено хостов: %d"), FoundHosts.Num()));
}

void UHNMPGameInstance::JoinFoundHost(int32 Index)
{
	if (!FoundHosts.IsValidIndex(Index))
	{
		SetStatus(EHNMPSessionStatus::Failed, TEXT("Такого хоста нет в списке."));
		return;
	}
	JoinGame(FoundHosts[Index].Address);
}

// ---------------------------------------------------------------------------
// Подключение / реконнект / выход
// ---------------------------------------------------------------------------
void UHNMPGameInstance::JoinGame(const FString& Address)
{
	const FString CleanAddress = Address.TrimStartAndEnd();
	if (CleanAddress.IsEmpty())
	{
		SetStatus(EHNMPSessionStatus::Failed, TEXT("Пустой адрес подключения."));
		return;
	}

	LastJoinAddress = CleanAddress;
	SetStatus(EHNMPSessionStatus::Joining,
		FString::Printf(TEXT("Подключаемся к %s"), *CleanAddress));

	TravelToLastAddress();
}

void UHNMPGameInstance::TravelToLastAddress()
{
	APlayerController* PC = GetFirstLocalPlayerController();
	if (!PC)
	{
		SetStatus(EHNMPSessionStatus::Failed, TEXT("Нет локального игрока — подключение невозможно."));
		return;
	}

	// Прямой травел: "ip:port" или "ip". Сервер должен быть запущен с ?listen.
	PC->ClientTravel(LastJoinAddress, ETravelType::TRAVEL_Absolute);
}

void UHNMPGameInstance::ReconnectLast()
{
	if (LastJoinAddress.IsEmpty())
	{
		SetStatus(EHNMPSessionStatus::Failed, TEXT("Нет адреса для переподключения: сначала подключитесь."));
		return;
	}

	++ReconnectAttempts;
	SetStatus(EHNMPSessionStatus::Joining,
		FString::Printf(TEXT("Переподключение #%d к %s"), ReconnectAttempts, *LastJoinAddress));

	// Небольшая пауза: даём нет-драйверу закрыть старое соединение.
	if (UWorld* World = GetWorld())
	{
		FTimerHandle RetryHandle;
		World->GetTimerManager().SetTimer(RetryHandle,
			FTimerDelegate::CreateUObject(this, &UHNMPGameInstance::TravelToLastAddress), 1.5f, false);
	}
	else
	{
		TravelToLastAddress();
	}
}

void UHNMPGameInstance::LeaveGame(const FString& BackMap)
{
	if (IOnlineSessionPtr Sessions = GetSessions())
	{
		if (Sessions->GetNamedSession(NAME_GameSession))
		{
			DestroySessionHandle = Sessions->AddOnDestroySessionCompleteDelegate_Handle(
				FOnDestroySessionCompleteDelegate::CreateUObject(this, &UHNMPGameInstance::HandleDestroySessionComplete));
			Sessions->DestroySession(NAME_GameSession);
		}
	}

	ReconnectAttempts = 0;
	SetStatus(EHNMPSessionStatus::Idle, TEXT("Вышли из сессии"));

	const FString Target = BackMap.IsEmpty() ? FString(TEXT("/Game/HNMP/Maps/L_HNMP_Menu")) : BackMap;
	UGameplayStatics::OpenLevel(this, FName(*Target));
}

void UHNMPGameInstance::HandleDestroySessionComplete(FName SessionName, bool bWasSuccessful)
{
	if (IOnlineSessionPtr Sessions = GetSessions())
	{
		Sessions->ClearOnDestroySessionCompleteDelegate_Handle(DestroySessionHandle);
		Sessions->RemoveNamedSession(NAME_GameSession);
	}

	// Если закрывали сессию перед повторным HostGame — продолжаем создание.
	if (Status == EHNMPSessionStatus::Creating)
	{
		CreateLanSession();
	}
}

// ---------------------------------------------------------------------------
// Утилиты
// ---------------------------------------------------------------------------
void UHNMPGameInstance::SetStatus(EHNMPSessionStatus NewStatus, const FString& Message)
{
	Status = NewStatus;
	StatusMessage = Message;

	// Видно в консоли игры (~) — удобно для проверки прототипа без UI.
	UE_LOG(LogTemp, Log, TEXT("[HNMP] %s"), *Message);
	OnStatusChanged.Broadcast(NewStatus, Message);
}

IOnlineSessionPtr UHNMPGameInstance::GetSessions() const
{
	IOnlineSubsystem* Subsystem = IOnlineSubsystem::Get();
	return Subsystem ? Subsystem->GetSessionInterface() : nullptr;
}

FString UHNMPGameInstance::SanitizeName(const FString& InName) const
{
	// Правила совпадают с лаунчером (core.sanitize_name):
	//  - выкидываем символы, ломающие разбор URL/аргументов;
	//  - пробелы превращаем в "_";
	//  - ограничиваем длину 20 символами;
	//  - кириллица и другие юникод-буквы разрешены.
	FString Result;
	for (const TCHAR Ch : InName)
	{
		if (Ch == TEXT('?') || Ch == TEXT('&') || Ch == TEXT('=') || Ch == TEXT('%')
			|| Ch == TEXT('#') || Ch == TEXT('\\') || Ch == TEXT('/') || Ch < 0x20)
		{
			continue;
		}

		Result.AppendChar(FChar::IsWhitespace(Ch) ? TEXT('_') : Ch);

		if (Result.Len() >= 20)
		{
			break;
		}
	}
	// Убираем "_" по краям (аналог strip("_") в лаунчере), не полагаясь на версии API Trim.
	int32 Start = 0;
	while (Start < Result.Len() && Result[Start] == TEXT('_'))
	{
		++Start;
	}
	int32 End = Result.Len();
	while (End > Start && Result[End - 1] == TEXT('_'))
	{
		--End;
	}
	Result = Result.Mid(Start, End - Start);

	return Result.IsEmpty() ? FString(TEXT("Player")) : Result;
}

FString UHNMPGameInstance::GetLocalPlayerName() const
{
	if (!NameArg.IsEmpty())
	{
		return SanitizeName(NameArg);
	}

	if (const APlayerController* PC = GetFirstLocalPlayerController())
	{
		if (const APlayerState* PS = PC->PlayerState)
		{
			const FString Existing = PS->GetPlayerName();
			if (!Existing.IsEmpty())
			{
				return SanitizeName(Existing);
			}
		}
	}

	return SanitizeName(FPlatformProcess::ComputerName());
}

bool UHNMPGameInstance::IsHostMachine() const
{
	const UWorld* World = GetWorld();
	return World && World->GetNetMode() != NM_Client;
}
