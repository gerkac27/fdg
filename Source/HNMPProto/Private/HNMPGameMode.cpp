// HNMP — реализация серверного GameMode.
#include "HNMPGameMode.h"

#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HNMPCharacter.h"
#include "HNMPGameInstance.h"
#include "HNMPGameState.h"
#include "HNMPHud.h"
#include "HNMPPlayerController.h"
#include "HNMPPlayerState.h"

AHNMPGameMode::AHNMPGameMode()
{
	// Классы по умолчанию: всё наше, ничего из чужого мода.
	DefaultPawnClass = AHNMPCharacter::StaticClass();
	PlayerControllerClass = AHNMPPlayerController::StaticClass();
	PlayerStateClass = AHNMPPlayerState::StaticClass();
	GameStateClass = AHNMPGameState::StaticClass();
	HUDClass = AHNMPHud::StaticClass();

	// В прототипе нам важнее предсказуемость, чем "бесшовность":
	// при старте матча все честно перезаходят на новую карту.
	bUseSeamlessTravel = false;
	bStartPlayersAsSpectators = false;
}

void AHNMPGameMode::BeginPlay()
{
	Super::BeginPlay();

	if (AHNMPGameState* GS = GetWorld() ? GetWorld()->GetGameState<AHNMPGameState>() : nullptr)
	{
		// Проставляем версию протокола и имя хоста, чтобы клиент мог их сверить.
		GS->ProtocolVersion = HNMPNet::ProtocolVersion;
		if (const UHNMPGameInstance* GI = GetGameInstance<UHNMPGameInstance>())
		{
			GS->HostName = GI->GetLocalPlayerName();
		}
	}

	RefreshLobby();
}

void AHNMPGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);

	if (!HasAuthority() || !NewPlayer)
	{
		return;
	}

	if (AHNMPPlayerState* PS = NewPlayer->GetPlayerState<AHNMPPlayerState>())
	{
		// Первый вошедший — хост. Остальные — клиенты.
		PS->bIsHost = (GetNumPlayers() <= 1);
		PS->JoinOrder = GetNumPlayers();

		if (PS->bIsHost)
		{
			if (UHNMPGameInstance* GI = GetGameInstance<UHNMPGameInstance>())
			{
				PS->DisplayName = GI->GetLocalPlayerName();
			}
		}
	}

	RefreshLobby();
	NotifyAllPlayers(FString::Printf(TEXT("%s подключился к сессии"), *NewPlayer->GetName()));
}

void AHNMPGameMode::Logout(AController* Exiting)
{
	Super::Logout(Exiting);
	RefreshLobby();
}

void AHNMPGameMode::RefreshLobby()
{
	AHNMPGameState* GS = GetWorld() ? GetWorld()->GetGameState<AHNMPGameState>() : nullptr;
	if (!GS || !HasAuthority())
	{
		return;
	}

	TArray<FHNMPLobbyEntry> Entries;
	Entries.Reserve(GS->PlayerArray.Num());

	for (APlayerState* BasePS : GS->PlayerArray)
	{
		if (const AHNMPPlayerState* PS = Cast<AHNMPPlayerState>(BasePS))
		{
			FHNMPLobbyEntry Entry;
			Entry.PlayerName = PS->GetDisplayName();
			Entry.bReady = PS->bReady;
			Entry.bIsHost = PS->bIsHost;
			Entry.PingMs = FMath::RoundToInt(PS->GetPingInMilliseconds());
			Entries.Add(Entry);
		}
	}

	GS->ServerSetLobby(Entries);
}

bool AHNMPGameMode::AreClientsReady() const
{
	const AHNMPGameState* GS = GetWorld() ? GetWorld()->GetGameState<AHNMPGameState>() : nullptr;
	if (!GS)
	{
		return false;
	}

	if (!bRequireAllClientsReady)
	{
		return true; // режим отладки: хост может стартовать один
	}

	// Для 2–4 игроков честнее ждать всех: никто не «выпадет» из старта.
	for (const FHNMPLobbyEntry& Entry : GS->Lobby)
	{
		if (!Entry.bIsHost && !Entry.bReady)
		{
			return false;
		}
	}
	return true;
}

bool AHNMPGameMode::StartMatchAndTravel(const FString& GameMap)
{
	if (!HasAuthority())
	{
		return false;
	}

	if (!AreClientsReady())
	{
		NotifyAllPlayers(TEXT("Ждём готовность игроков: не все нажали G"));
		return false;
	}

	if (AHNMPGameState* GS = GetWorld()->GetGameState<AHNMPGameState>())
	{
		GS->ServerSetMatchStarted(true);
	}

	// Порт берём из GameInstance (его же передал лаунчер).
	int32 Port = 7777;
	if (const UHNMPGameInstance* GI = GetGameInstance<UHNMPGameInstance>())
	{
		Port = GI->PortArg;
	}

	const FString TargetMap = GameMap.IsEmpty() ? DefaultGameMap : GameMap;
	const FString TravelUrl = FString::Printf(TEXT("%s?listen?port=%d"), *TargetMap, Port);

	UE_LOG(LogTemp, Log, TEXT("[HNMP] ServerTravel -> %s"), *TravelUrl);
	return GetWorld()->ServerTravel(TravelUrl);
}

bool AHNMPGameMode::IsHostController(AController* Controller) const
{
	const AHNMPPlayerState* PS = Controller ? Controller->GetPlayerState<AHNMPPlayerState>() : nullptr;
	return PS && PS->bIsHost;
}

void AHNMPGameMode::NotifyAllPlayers(const FString& Message) const
{
	UE_LOG(LogTemp, Log, TEXT("[HNMP] %s"), *Message);

	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (AHNMPPlayerController* PC = Cast<AHNMPPlayerController>(It->Get()))
		{
			PC->ClientNotify(Message);
		}
	}
}
