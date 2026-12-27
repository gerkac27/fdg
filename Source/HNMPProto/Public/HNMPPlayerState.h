// HNMP — состояние конкретного игрока (имя, готовность, признак хоста).
// Всё реплицируется, менять может только сервер. Оригинальная реализация.
#pragma once

#include "GameFramework/PlayerState.h"
#include "HNMPPlayerState.generated.h"

UCLASS()
class HNMPPROTO_API AHNMPPlayerState : public APlayerState
{
	GENERATED_BODY()

public:
	AHNMPPlayerState();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Переносим имя при переезде/переподключении, чтобы не терять ник. */
	virtual void CopyProperties(APlayerState* PlayerState) override;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "HNMP")
	FString DisplayName = TEXT("Player");

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "HNMP")
	bool bReady = false;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "HNMP")
	bool bIsHost = false;

	/** 1 — хост, дальше по порядку подключения. */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "HNMP")
	int32 JoinOrder = 0;

	UFUNCTION(BlueprintPure, Category = "HNMP")
	FString GetDisplayName() const { return DisplayName; }

	/** Сервер: установить ник (приходит от клиента его же PlayerController'ом). */
	void ServerSetDisplayName(const FString& NewName);

	/** Сервер: установить готовность. */
	void ServerSetReady(bool bNewReady);
};
