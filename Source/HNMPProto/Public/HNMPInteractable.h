// HNMP — интерфейс "с чем можно взаимодействовать" (двери, предметы, будущие рычаги).
// Оригинальная реализация. Сервер вызывает OnInteract только после собственной
// проверки дистанции, поэтому клиент не может "дотянуться" до чужого объекта.
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "HNMPInteractable.generated.h"

class AHNMPCharacter;

UINTERFACE(MinimalAPI, Blueprintable)
class UHNMPInteractable : public UInterface
{
	GENERATED_BODY()
};

class HNMPPROTO_API IHNMPInteractable
{
	GENERATED_BODY()

public:
	/**
	 * Вызывается ТОЛЬКО на сервере (из AHNMPCharacter::ServerInteract_Implementation).
	 * Возвращает true, если действие выполнено.
	 */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "HNMP")
	bool OnInteract(AHNMPCharacter* InstigatorCharacter);

	/** Подсказка для HUD ("Открыть", "Взять предмет", "Заперто"). */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "HNMP")
	FText GetInteractPrompt();
};
