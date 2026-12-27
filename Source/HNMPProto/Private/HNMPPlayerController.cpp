// HNMP — реализация PlayerController.
#include "HNMPPlayerController.h"

#include "Components/InputComponent.h"
#include "Engine/World.h"
#include "HNMPCharacter.h"
#include "HNMPGameInstance.h"
#include "HNMPGameMode.h"
#include "HNMPPlayerState.h"

AHNMPPlayerController::AHNMPPlayerController()
{
	bReplicates = true;
}

void AHNMPPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (!IsLocalController())
	{
		return;
	}

	if (UHNMPGameInstance* GI = GetGameInstance<UHNMPGameInstance>())
	{
		// 1) Сообщаем серверу свой ник (важно для клиента: у сервера нет нашего GameInstance).
		ServerSetDisplayName(GI->GetLocalPlayerName());

		// 2) Если игра запущена лаунчером с -hnmp_host/-hnmp_autoconnect — выполняем это.
		GI->TryAutoConnect();
	}
}

void AHNMPPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	if (!InputComponent)
	{
		return;
	}

	// Имена экшенов заданы в Config/DefaultInput.ini.
	InputComponent->BindAction("HNMP_Interact", IE_Pressed, this, &AHNMPPlayerController::InteractPressed);
	InputComponent->BindAction("HNMP_Ready", IE_Pressed, this, &AHNMPPlayerController::ReadyPressed);
}

// ---------------------------------------------------------------------------
// Ввод
// ---------------------------------------------------------------------------
void AHNMPPlayerController::InteractPressed()
{
	if (AHNMPCharacter* Character = Cast<AHNMPCharacter>(GetPawn()))
	{
		Character->Interact(); // персонаж сам отправит запрос на сервер
	}
}

void AHNMPPlayerController::ReadyPressed()
{
	const AHNMPPlayerState* PS = GetPlayerState<AHNMPPlayerState>();
	const bool bNowReady = PS ? !PS->bReady : true;
	ServerSetReady(bNowReady);
}

// ---------------------------------------------------------------------------
// Серверные RPC
// ---------------------------------------------------------------------------
bool AHNMPPlayerController::ServerSetDisplayName_Validate(const FString& NewName)
{
	// Валидация: никаких переводов строк и огромных строк от клиента.
	return NewName.Len() <= 40;
}

void AHNMPPlayerController::ServerSetDisplayName_Implementation(const FString& NewName)
{
	if (AHNMPPlayerState* PS = GetPlayerState<AHNMPPlayerState>())
	{
		PS->ServerSetDisplayName(NewName);
	}
}

bool AHNMPPlayerController::ServerSetReady_Validate(bool bReady)
{
	return true;
}

void AHNMPPlayerController::ServerSetReady_Implementation(bool bReady)
{
	if (AHNMPPlayerState* PS = GetPlayerState<AHNMPPlayerState>())
	{
		PS->ServerSetReady(bReady);
	}
}

bool AHNMPPlayerController::ServerRequestStartMatch_Validate()
{
	return true;
}

void AHNMPPlayerController::ServerRequestStartMatch_Implementation()
{
	AHNMPGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AHNMPGameMode>() : nullptr;
	if (!GM)
	{
		return;
	}

	if (!GM->IsHostController(this))
	{
		ClientNotify(TEXT("Только хост может начать матч."));
		return;
	}

	GM->StartMatchAndTravel(FString());
}

bool AHNMPPlayerController::ServerSendChat_Validate(const FString& Text)
{
	return Text.Len() <= 140;
}

void AHNMPPlayerController::ServerSendChat_Implementation(const FString& Text)
{
	const AHNMPPlayerState* Sender = GetPlayerState<AHNMPPlayerState>();
	const FString Line = FString::Printf(TEXT("%s: %s"),
		Sender ? *Sender->GetDisplayName() : TEXT("?"), *Text);

	// Простейший "мультикаст": сервер рассылает строку по всем контроллерам.
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (AHNMPPlayerController* Other = Cast<AHNMPPlayerController>(It->Get()))
		{
			Other->ClientNotify(Line);
		}
	}
}

// ---------------------------------------------------------------------------
// Клиентские уведомления
// ---------------------------------------------------------------------------
void AHNMPPlayerController::ClientNotify_Implementation(const FString& Message)
{
	PushNotification(Message);
}

void AHNMPPlayerController::PushNotification(const FString& Message)
{
	UE_LOG(LogTemp, Log, TEXT("[HNMP] %s"), *Message);

	RecentNotifications.Add(Message);
	while (RecentNotifications.Num() > 5)
	{
		RecentNotifications.RemoveAt(0);
	}
}

// ---------------------------------------------------------------------------
// Консольные команды (только для локального игрока)
// ---------------------------------------------------------------------------
void AHNMPPlayerController::HNMPHost(const FString& MapName)
{
	if (!IsLocalController())
	{
		return;
	}
	if (UHNMPGameInstance* GI = GetGameInstance<UHNMPGameInstance>())
	{
		GI->HostGame(MapName, GI->PortArg, GI->MaxPlayersArg);
	}
}

void AHNMPPlayerController::HNMPJoin(const FString& Address)
{
	if (!IsLocalController())
	{
		return;
	}
	if (UHNMPGameInstance* GI = GetGameInstance<UHNMPGameInstance>())
	{
		GI->JoinGame(Address);
	}
}

void AHNMPPlayerController::HNMPReconnect()
{
	if (UHNMPGameInstance* GI = GetGameInstance<UHNMPGameInstance>())
	{
		GI->ReconnectLast();
	}
}

void AHNMPPlayerController::HNMPLeave()
{
	if (UHNMPGameInstance* GI = GetGameInstance<UHNMPGameInstance>())
	{
		GI->LeaveGame(FString());
	}
}

void AHNMPPlayerController::HNMPFind()
{
	if (UHNMPGameInstance* GI = GetGameInstance<UHNMPGameInstance>())
	{
		GI->FindLanGames();
	}
}

void AHNMPPlayerController::HNMPReady()
{
	ReadyPressed();
}

void AHNMPPlayerController::HNMPStart()
{
	ServerRequestStartMatch();
}

void AHNMPPlayerController::HNMPChat(const FString& Text)
{
	ServerSendChat(Text);
}
