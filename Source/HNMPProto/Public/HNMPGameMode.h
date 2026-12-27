// HNMP — серверный режим игры (живёт только на хосте).
// Задачи: назначить классы (Pawn/Controller/PlayerState/GameState/HUD),
// вести список лобби, разрешать старт матча, аккуратно обрабатывать вход/выход.
// Оригинальная реализация.
#pragma once

#include "GameFramework/GameModeBase.h"
#include "HNMPGameMode.generated.h"

UCLASS()
class HNMPPROTO_API AHNMPGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AHNMPGameMode();

	virtual void BeginPlay() override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;

	/** Пересобрать список лобби из PlayerArray (вызывает только сервер). */
	UFUNCTION(BlueprintCallable, Category = "HNMP")
	void RefreshLobby();

	/** Проверить готовность и перейти в игровую карту. Возвращает false, если рано. */
	UFUNCTION(BlueprintCallable, Category = "HNMP")
	bool StartMatchAndTravel(const FString& GameMap);

	/** Хост — это первый подключившийся игрок. */
	UFUNCTION(BlueprintPure, Category = "HNMP")
	bool IsHostController(AController* Controller) const;

protected:
	/** Карта, куда уходит матч, если вызывающий не указал свою. */
	UPROPERTY(EditDefaultsOnly, Category = "HNMP")
	FString DefaultGameMap = TEXT("/Game/HNMP/Maps/L_HNMP_House");

	/** Сколько "не-хостов" должно нажать Ready. 0 — старт без ожидания. */
	UPROPERTY(EditDefaultsOnly, Category = "HNMP", meta = (ClampMin = "0", ClampMax = "8"))
	int32 RequiredReadyClients = 1;

	void NotifyAllPlayers(const FString& Message) const;
	bool AreClientsReady() const;
};
