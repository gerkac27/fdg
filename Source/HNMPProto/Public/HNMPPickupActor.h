// HNMP — предмет, который можно взять и бросить.
// Кто держит предмет — решает сервер; клиенты только видят RepNotify.
// Оригинальная реализация: без физики, чтобы не бороться с рассинхроном.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HNMPInteractable.h"
#include "HNMPPickupActor.generated.h"

class AHNMPCharacter;
class UStaticMeshComponent;

UCLASS()
class HNMPPROTO_API AHNMPPickupActor : public AActor, public IHNMPInteractable
{
	GENERATED_BODY()

public:
	AHNMPPickupActor();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PostNetInit() override;

	/** Логический id предмета (для будущих квестов/ключей). */
	UPROPERTY(EditAnywhere, Replicated, BlueprintReadOnly, Category = "HNMP")
	FName ItemId = TEXT("Item");

	/** Кто держит предмет. nullptr — лежит в мире. */
	UPROPERTY(ReplicatedUsing = OnRep_Holder, BlueprintReadOnly, Category = "HNMP")
	AHNMPCharacter* Holder = nullptr;

	UPROPERTY(EditAnywhere, Category = "HNMP")
	float MaxGrabDistance = 300.f;

	/** Сервер: попытаться взять предмет. */
	UFUNCTION(BlueprintCallable, Category = "HNMP")
	void ServerTryGrab(AHNMPCharacter* By);

	/** Сервер: положить предмет на землю. */
	UFUNCTION(BlueprintCallable, Category = "HNMP")
	void ServerDrop();

	// --- IHNMPInteractable ---
	virtual bool OnInteract_Implementation(AHNMPCharacter* InstigatorCharacter) override;
	virtual FText GetInteractPrompt_Implementation() override;

protected:
	UFUNCTION()
	void OnRep_Holder();

	/** Единая точка применения состояния "в руках / на земле". */
	void ApplyHolderState(bool bSnap);

	UPROPERTY(VisibleAnywhere, Category = "HNMP")
	UStaticMeshComponent* Mesh = nullptr;
};
