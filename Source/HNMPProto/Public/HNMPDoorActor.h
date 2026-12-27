// HNMP — дверь с серверной логикой.
// Открытие/закрытие: клиент просит -> сервер меняет bIsOpen -> RepNotify
// разносит состояние всем, включая поздних игроков. Оригинальная реализация.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HNMPInteractable.h"
#include "HNMPDoorActor.generated.h"

class AHNMPCharacter;
class USceneComponent;
class UStaticMeshComponent;

UCLASS()
class HNMPPROTO_API AHNMPDoorActor : public AActor, public IHNMPInteractable
{
	GENERATED_BODY()

public:
	AHNMPDoorActor();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Позднее подключение: гарантированно применить уже известное состояние. */
	virtual void PostNetInit() override;

	/** Открыта ли дверь. Реплицируется с RepNotify. */
	UPROPERTY(ReplicatedUsing = OnRep_IsOpen, BlueprintReadOnly, Category = "HNMP")
	bool bIsOpen = false;

	/** Заперта ли дверь (меняет только сервер/Blueprint-логика). */
	UPROPERTY(Replicated, EditAnywhere, BlueprintReadOnly, Category = "HNMP")
	bool bLocked = false;

	/** На сколько градусов открывается. */
	UPROPERTY(EditAnywhere, Category = "HNMP")
	float OpenAngle = 95.f;

	/** Скорость анимации открытия (условные единицы интерполяции). */
	UPROPERTY(EditAnywhere, Category = "HNMP")
	float OpenSpeed = 6.f;

	/** Максимальная дистанция, с которой сервер разрешит дёргать дверь. */
	UPROPERTY(EditAnywhere, Category = "HNMP")
	float MaxUseDistance = 300.f;

	/** Сервер: переключить дверь. Вызывается из интерфейса и из Blueprint. */
	UFUNCTION(BlueprintCallable, Category = "HNMP")
	void ServerToggleDoor(AHNMPCharacter* User);

	/** Сервер: запереть/отпереть (например, по событию в уровне). */
	UFUNCTION(BlueprintCallable, Category = "HNMP")
	void ServerSetLocked(bool bNewLocked);

	// --- IHNMPInteractable ---
	virtual bool OnInteract_Implementation(AHNMPCharacter* InstigatorCharacter) override;
	virtual FText GetInteractPrompt_Implementation() override;

protected:
	UFUNCTION()
	void OnRep_IsOpen();

	UPROPERTY(VisibleAnywhere, Category = "HNMP")
	USceneComponent* Root = nullptr;

	/** Полотно двери. Меш — заглушка из контента движка, не из игры. */
	UPROPERTY(VisibleAnywhere, Category = "HNMP")
	UStaticMeshComponent* DoorMesh = nullptr;

	/** Текущий угол, который плавно догоняет целевой. */
	float CurrentYaw = 0.f;

	/** Целевой угол (0 или OpenAngle). */
	float TargetYaw = 0.f;
};
