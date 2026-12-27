// HNMP — общие типы прототипа.
// Оригинальная реализация: структуры придуманы под задачу "лобби + LAN-подключение",
// ничего не копировалось из сторонних модов.
#pragma once

#include "CoreMinimal.h"
#include "HNMPTypes.generated.h"

/** Состояние локальной сетевой машинерии (используется HUD и лаунчером). */
UENUM(BlueprintType)
enum class EHNMPSessionStatus : uint8
{
	Idle      UMETA(DisplayName = "Простой"),
	Creating  UMETA(DisplayName = "Создаём сессию"),
	Hosting   UMETA(DisplayName = "Хостим"),
	Searching UMETA(DisplayName = "Ищем хостов"),
	Joining   UMETA(DisplayName = "Подключаемся"),
	Connected UMETA(DisplayName = "В игре"),
	Failed    UMETA(DisplayName = "Ошибка")
};

/** Роль текущей машины в сессии. */
UENUM(BlueprintType)
enum class EHNMPNetRole : uint8
{
	Standalone UMETA(DisplayName = "Одиночная игра"),
	Host       UMETA(DisplayName = "Хост"),
	Client     UMETA(DisplayName = "Клиент")
};

/** Строка лобби: то, что видит игрок в списке игроков. */
USTRUCT(BlueprintType)
struct FHNMPLobbyEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "HNMP")
	FString PlayerName;

	UPROPERTY(BlueprintReadOnly, Category = "HNMP")
	bool bReady = false;

	UPROPERTY(BlueprintReadOnly, Category = "HNMP")
	bool bIsHost = false;

	UPROPERTY(BlueprintReadOnly, Category = "HNMP")
	int32 PingMs = 0;
};

/** Найденный в локальной сети хост (результат поиска сессий). */
USTRUCT(BlueprintType)
struct FHNMPHostInfo
{
	GENERATED_BODY()

	/** Адрес для прямого подключения, вида "192.168.1.10:7777". */
	UPROPERTY(BlueprintReadOnly, Category = "HNMP")
	FString Address;

	UPROPERTY(BlueprintReadOnly, Category = "HNMP")
	FString HostName;

	UPROPERTY(BlueprintReadOnly, Category = "HNMP")
	FString MapName;

	UPROPERTY(BlueprintReadOnly, Category = "HNMP")
	int32 CurrentPlayers = 0;

	UPROPERTY(BlueprintReadOnly, Category = "HNMP")
	int32 MaxPlayers = 0;

	UPROPERTY(BlueprintReadOnly, Category = "HNMP")
	int32 PingMs = 0;
};

/** Версия сетевого протокола прототипа: клиент и хост должны совпадать. */
namespace HNMPNet
{
	static const FString ProtocolVersion = TEXT("hnmp-0.1");
}
