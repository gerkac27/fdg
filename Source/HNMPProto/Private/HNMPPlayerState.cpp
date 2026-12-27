// HNMP — реализация PlayerState.
#include "HNMPPlayerState.h"

#include "Engine/World.h"
#include "HNMPGameMode.h"
#include "Net/UnrealNetwork.h"

AHNMPPlayerState::AHNMPPlayerState()
{
	// PlayerState реплицируется автоматически; строка нужна для наглядности.
	bReplicates = true;
}

void AHNMPPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AHNMPPlayerState, DisplayName);
	DOREPLIFETIME(AHNMPPlayerState, bReady);
	DOREPLIFETIME(AHNMPPlayerState, bIsHost);
	DOREPLIFETIME(AHNMPPlayerState, JoinOrder);
}

void AHNMPPlayerState::CopyProperties(APlayerState* PlayerState)
{
	Super::CopyProperties(PlayerState);

	if (AHNMPPlayerState* Other = Cast<AHNMPPlayerState>(PlayerState))
	{
		Other->DisplayName = DisplayName;
		Other->bIsHost = bIsHost;
		Other->JoinOrder = JoinOrder;
		Other->bReady = false; // после переезда готовность подтверждаем заново
	}
}

void AHNMPPlayerState::ServerSetDisplayName(const FString& NewName)
{
	if (!HasAuthority())
	{
		return; // ник меняет только сервер
	}

	const FString Trimmed = NewName.Left(20).TrimStartAndEnd();
	DisplayName = Trimmed.IsEmpty() ? FString(TEXT("Player")) : Trimmed;

	// Имя дублируем в штатное поле, чтобы оно попадало в логи и таблицу игроков.
	SetPlayerName(DisplayName);

	if (AHNMPGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AHNMPGameMode>() : nullptr)
	{
		GM->RefreshLobby();
	}
}

void AHNMPPlayerState::ServerSetReady(bool bNewReady)
{
	if (!HasAuthority())
	{
		return;
	}

	bReady = bNewReady;

	if (AHNMPGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AHNMPGameMode>() : nullptr)
	{
		GM->RefreshLobby();
	}
}
