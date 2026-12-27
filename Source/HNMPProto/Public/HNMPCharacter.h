// HNMP — персонаж игрока.
// Движение реплицирует CharacterMovement (движок), а все действия идут через
// Server-RPC: клиент просит, сервер проверяет и применяет. Оригинальная реализация.
#pragma once

#include "GameFramework/Character.h"
#include "HNMPCharacter.generated.h"

class AHNMPPickupActor;
class UCameraComponent;
class USpringArmComponent;

UCLASS()
class HNMPPROTO_API AHNMPCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AHNMPCharacter();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	/** Локальное нажатие "использовать" (E). Отправляет запрос на сервер. */
	void Interact();

	// ---- Server RPC ----
	UFUNCTION(Server, Reliable, WithValidation)
	void ServerInteract();

	UFUNCTION(Server, Reliable, WithValidation)
	void ServerSetSprinting(bool bNewSprinting);

	UFUNCTION(Server, Reliable, WithValidation)
	void ServerSetCrouching(bool bNewCrouching);

	UFUNCTION(Server, Reliable, WithValidation)
	void ServerRequestDrop();

	/** Что персонаж несёт (для HUD и для логики "одна вещь в руках"). */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "HNMP")
	AHNMPPickupActor* CarriedItem = nullptr;

	UPROPERTY(ReplicatedUsing = OnRep_Sprinting, BlueprintReadOnly, Category = "HNMP")
	bool bSprinting = false;

	void SetCarriedItem(AHNMPPickupActor* Item);

	UFUNCTION(BlueprintPure, Category = "HNMP")
	AHNMPPickupActor* GetCarriedItem() const { return CarriedItem; }

	/** Точка, к которой крепится взятый предмет. */
	USceneComponent* GetCarryAnchor() const { return CarryAnchor; }

	/** Дистанция взаимодействия (проверяется на сервере). */
	UPROPERTY(EditDefaultsOnly, Category = "HNMP")
	float InteractRange = 250.f;

	UPROPERTY(EditDefaultsOnly, Category = "HNMP")
	float WalkSpeed = 300.f;

	UPROPERTY(EditDefaultsOnly, Category = "HNMP")
	float SprintSpeed = 520.f;

	UPROPERTY(EditDefaultsOnly, Category = "HNMP")
	float MaxPitchAim = 65.f;

protected:
	UFUNCTION()
	void OnRep_Sprinting();

	void MoveForward(float Value);
	void MoveRight(float Value);
	void TurnAt(float Value);
	void LookUpAt(float Value);
	void SprintPressed();
	void SprintReleased();
	void CrouchPressed();
	void DropPressed();

	UPROPERTY(VisibleAnywhere, Category = "HNMP")
	USpringArmComponent* CameraBoom = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "HNMP")
	UCameraComponent* FollowCamera = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "HNMP")
	USceneComponent* CarryAnchor = nullptr;
};
