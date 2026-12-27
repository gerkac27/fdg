// HNMP — контроллер игрока: мост между вводом/UI и сервером.
// Клиент только просит, сервер решает. Оригинальная реализация.
#pragma once

#include "GameFramework/PlayerController.h"
#include "HNMPPlayerController.generated.h"

UCLASS()
class HNMPPROTO_API AHNMPPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AHNMPPlayerController();

	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;

	// ------------------------------------------------------------------
	// RPC: клиент -> сервер (запросы)
	// ------------------------------------------------------------------
	UFUNCTION(Server, Reliable, WithValidation)
	void ServerSetDisplayName(const FString& NewName);

	UFUNCTION(Server, Reliable, WithValidation)
	void ServerSetReady(bool bReady);

	UFUNCTION(Server, Reliable, WithValidation)
	void ServerRequestStartMatch();

	UFUNCTION(Server, Reliable, WithValidation)
	void ServerSendChat(const FString& Text);

	// ------------------------------------------------------------------
	// RPC: сервер -> клиент (уведомления)
	// ------------------------------------------------------------------
	UFUNCTION(Client, Reliable)
	void ClientNotify(const FString& Message);

	/** Последние уведомления для HUD. */
	UPROPERTY(BlueprintReadOnly, Category = "HNMP")
	TArray<FString> RecentNotifications;

	// ------------------------------------------------------------------
	// Консольные команды для проверки прототипа (~ в игре)
	// ------------------------------------------------------------------
	UFUNCTION(Exec) void HNMPHost(const FString& MapName);
	UFUNCTION(Exec) void HNMPJoin(const FString& Address);
	UFUNCTION(Exec) void HNMPReconnect();
	UFUNCTION(Exec) void HNMPLeave();
	UFUNCTION(Exec) void HNMPFind();
	UFUNCTION(Exec) void HNMPReady();
	UFUNCTION(Exec) void HNMPStart();
	UFUNCTION(Exec) void HNMPChat(const FString& Text);

protected:
	void InteractPressed();
	void ReadyPressed();
	void PushNotification(const FString& Message);
};
