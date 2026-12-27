// HNMP — менеджер сессии (хост / поиск / подключение / выход / реконнект).
// Оригинальная реализация на штатном IOnlineSubsystem (LAN, NULL-подсистема).
// Задача класса: дать игре и лаунчеру один простой API и не размазывать
// сетевую логику по GameMode/PlayerController.
#pragma once

#include "Engine/GameInstance.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "OnlineSessionSettings.h"
#include "HNMPTypes.h"
#include "HNMPGameInstance.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FHNMPSessionStatusChanged, EHNMPSessionStatus, NewStatus, const FString&, Message);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHNMPHostListUpdated, const TArray<FHNMPHostInfo>&, Hosts);

UCLASS()
class HNMPPROTO_API UHNMPGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	UHNMPGameInstance();

	virtual void Init() override;
	virtual void Shutdown() override;

	// ---------------------------------------------------------------
	// Параметры, которые передаёт лаунчер командной строкой:
	//   -hnmp_host -hnmp_map=<map> -hnmp_port=7777 -hnmp_name=<ник>
	//   -hnmp_join=<ip[:port]> -hnmp_autoconnect
	// ---------------------------------------------------------------
	UPROPERTY(BlueprintReadOnly, Category = "HNMP|Args") bool bAutoHostArg = false;
	UPROPERTY(BlueprintReadOnly, Category = "HNMP|Args") bool bAutoJoinArg = false;
	UPROPERTY(BlueprintReadOnly, Category = "HNMP|Args") FString MapArg;
	UPROPERTY(BlueprintReadOnly, Category = "HNMP|Args") FString JoinAddressArg;
	UPROPERTY(BlueprintReadOnly, Category = "HNMP|Args") FString NameArg;
	UPROPERTY(BlueprintReadOnly, Category = "HNMP|Args") int32 PortArg = 7777;
	/** Максимум игроков в сессии (прототип рассчитан на 2–4). */
	UPROPERTY(BlueprintReadOnly, Category = "HNMP|Args") int32 MaxPlayersArg = 4;

	// ---------------------------------------------------------------
	// Состояние, которое читают HUD и UI.
	// ---------------------------------------------------------------
	UPROPERTY(BlueprintReadOnly, Category = "HNMP") EHNMPSessionStatus Status = EHNMPSessionStatus::Idle;
	UPROPERTY(BlueprintReadOnly, Category = "HNMP") FString StatusMessage;
	UPROPERTY(BlueprintReadOnly, Category = "HNMP") FString LastJoinAddress;
	UPROPERTY(BlueprintReadOnly, Category = "HNMP") TArray<FHNMPHostInfo> FoundHosts;
	UPROPERTY(BlueprintReadOnly, Category = "HNMP") int32 ReconnectAttempts = 0;

	UPROPERTY(BlueprintAssignable, Category = "HNMP") FHNMPSessionStatusChanged OnStatusChanged;
	UPROPERTY(BlueprintAssignable, Category = "HNMP") FHNMPHostListUpdated OnHostsFound;

	// ---------------------------------------------------------------
	// Публичный API
	// ---------------------------------------------------------------
	/** Поднять listen-сервер на указанной карте. */
	UFUNCTION(BlueprintCallable, Category = "HNMP")
	void HostGame(const FString& MapName, int32 Port, int32 MaxPlayers);

	/** Прямое подключение по адресу "ip" или "ip:port". */
	UFUNCTION(BlueprintCallable, Category = "HNMP")
	void JoinGame(const FString& Address);

	/** Повторить последнее подключение (базовый реконнект). */
	UFUNCTION(BlueprintCallable, Category = "HNMP")
	void ReconnectLast();

	/** Выйти в указанную карту (обычно меню/лобби) и погасить сессию. */
	UFUNCTION(BlueprintCallable, Category = "HNMP")
	void LeaveGame(const FString& BackMap);

	/** Поиск хостов в локальной сети. */
	UFUNCTION(BlueprintCallable, Category = "HNMP")
	void FindLanGames();

	/** Подключиться к найденному хосту по индексу из FoundHosts. */
	UFUNCTION(BlueprintCallable, Category = "HNMP")
	void JoinFoundHost(int32 Index);

	UFUNCTION(BlueprintPure, Category = "HNMP") FString GetLocalPlayerName() const;
	UFUNCTION(BlueprintPure, Category = "HNMP") bool IsHostMachine() const;

	/** Вызывается локальным PlayerController'ом в BeginPlay: разбирает аргументы лаунчера. */
	void TryAutoConnect();

protected:
	void ParseCommandLine();
	void SetStatus(EHNMPSessionStatus NewStatus, const FString& Message);
	IOnlineSessionPtr GetSessions() const;
	FString SanitizeName(const FString& InName) const;

	/** Объявить LAN-сессию (реклама для поиска). */
	void CreateLanSession();
	/** Открыть карту в режиме listen-сервера. */
	void StartListenMap();
	/** Прямой ClientTravel на последний адрес. */
	void TravelToLastAddress();

	// Колбэки OnlineSubsystem
	void HandleCreateSessionComplete(FName SessionName, bool bWasSuccessful);
	void HandleFindSessionsComplete(bool bWasSuccessful);
	void HandleDestroySessionComplete(FName SessionName, bool bWasSuccessful);
	void ApplyHostSettings(FOnlineSessionSettings& OutSettings) const;

	UPROPERTY()
	FString PendingHostMap;

	int32 PendingPort = 7777;
	int32 PendingMaxPlayers = 4;
	bool bAutoConnectDone = false;

	FDelegateHandle CreateSessionHandle;
	FDelegateHandle FindSessionsHandle;
	FDelegateHandle DestroySessionHandle;

	TSharedPtr<FOnlineSessionSearch> SessionSearch;
};
