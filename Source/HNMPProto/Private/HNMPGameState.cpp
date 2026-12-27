// HNMP — реализация GameState.
#include "HNMPGameState.h"
#include "Net/UnrealNetwork.h"

AHNMPGameState::AHNMPGameState()
{
	// GameState реплицируется по умолчанию, но фиксируем явно — так понятнее.
	bReplicates = true;
	ProtocolVersion = HNMPNet::ProtocolVersion;
}

void AHNMPGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AHNMPGameState, Lobby);
	DOREPLIFETIME(AHNMPGameState, bMatchStarted);
	DOREPLIFETIME(AHNMPGameState, HostName);
	DOREPLIFETIME(AHNMPGameState, ProtocolVersion);
}

void AHNMPGameState::ServerSetLobby(const TArray<FHNMPLobbyEntry>& NewLobby)
{
	if (!HasAuthority())
	{
		return; // защита: список меняет только сервер
	}

	Lobby = NewLobby;
	OnLobbyChanged.Broadcast();
}

void AHNMPGameState::ServerSetMatchStarted(bool bStarted)
{
	if (!HasAuthority())
	{
		return;
	}

	bMatchStarted = bStarted;
	OnLobbyChanged.Broadcast();
}

int32 AHNMPGameState::GetReadyCount() const
{
	int32 Count = 0;
	for (const FHNMPLobbyEntry& Entry : Lobby)
	{
		if (Entry.bReady)
		{
			++Count;
		}
	}
	return Count;
}

void AHNMPGameState::OnRep_Lobby()
{
	// Клиент: обновляем UI. Для позднего подключения этот вызов произойдёт
	// сразу после первого получения свойства.
	OnLobbyChanged.Broadcast();
}

void AHNMPGameState::OnRep_MatchStarted()
{
	OnLobbyChanged.Broadcast();
}
