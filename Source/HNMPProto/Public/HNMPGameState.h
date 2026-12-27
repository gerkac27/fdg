// HNMP — общее состояние матча, которое видят все клиенты.
// Только сервер меняет данные, клиенты получают их через RepNotify.
// Оригинальная реализация: лобби хранится как массив маленьких структур,
// чтобы позднее подключение сразу получало актуальную картину.
#pragma once

#include "GameFramework/GameStateBase.h"
#include "HNMPTypes.h"
#include "HNMPGameState.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FHNMPLobbyChanged);

UCLASS()
class HNMPPROTO_API AHNMPGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	AHNMPGameState();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Список игроков для лобби (реплицируется). */
	UPROPERTY(ReplicatedUsing = OnRep_Lobby, BlueprintReadOnly, Category = "HNMP")
	TArray<FHNMPLobbyEntry> Lobby;

	/** Матч стартовал: лобби больше не принимает "готовность". */
	UPROPERTY(ReplicatedUsing = OnRep_MatchStarted, BlueprintReadOnly, Category = "HNMP")
	bool bMatchStarted = false;

	/** Имя хоста (для HUD и списка). */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "HNMP")
	FString HostName;

	/** Версия протокола хоста — клиент сверяет свою. */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "HNMP")
	FString ProtocolVersion;

	/** Событие для UI/Blueprint: список игроков обновился. */
	UPROPERTY(BlueprintAssignable, Category = "HNMP")
	FHNMPLobbyChanged OnLobbyChanged;

	/** Сервер: заменить список лобби. */
	void ServerSetLobby(const TArray<FHNMPLobbyEntry>& NewLobby);

	/** Сервер: отметить старт матча. */
	void ServerSetMatchStarted(bool bStarted);

	UFUNCTION(BlueprintPure, Category = "HNMP")
	int32 GetReadyCount() const;

protected:
	UFUNCTION()
	void OnRep_Lobby();

	UFUNCTION()
	void OnRep_MatchStarted();
};
