// HNMP — реализация персонажа.
#include "HNMPCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "HNMPInteractable.h"
#include "HNMPPickupActor.h"
#include "Net/UnrealNetwork.h"

AHNMPCharacter::AHNMPCharacter()
{
	// Персонаж обязан реплицироваться — иначе остальные его не увидят.
	bReplicates = true;
	SetReplicateMovement(true);

	PrimaryActorTick.bCanEverTick = false;

	GetCapsuleComponent()->InitCapsuleSize(40.f, 90.f);

	// Камера: штатная связка spring arm + camera, как в любом UE4-шаблоне.
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 0.f;              // вид от первого лица
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bEnableCameraLag = false;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom);
	FollowCamera->bUsePawnControlRotation = false;

	// Место в руках: сюда крепится предмет (см. AHNMPPickupActor::OnRep_Holder).
	CarryAnchor = CreateDefaultSubobject<USceneComponent>(TEXT("CarryAnchor"));
	CarryAnchor->SetupAttachment(FollowCamera);
	CarryAnchor->SetRelativeLocation(FVector(60.f, 25.f, -20.f));

	// Тело поворачивается за взглядом — это реплицируется движением.
	bUseControllerRotationYaw = true;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;

	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
	GetCharacterMovement()->bOrientRotationToMovement = false;

	// Скелетный меш специально не задаём: в Mod Kit его назначают в BP-наследнике
	// (легальные ассеты игры), а в пустом проекте он просто пустой.
}

void AHNMPCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AHNMPCharacter, CarriedItem);
	DOREPLIFETIME(AHNMPCharacter, bSprinting);
}

void AHNMPCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	if (!PlayerInputComponent)
	{
		return;
	}

	// Оси заданы в Config/DefaultInput.ini (WASD + мышь).
	PlayerInputComponent->BindAxis("HNMP_MoveForward", this, &AHNMPCharacter::MoveForward);
	PlayerInputComponent->BindAxis("HNMP_MoveRight", this, &AHNMPCharacter::MoveRight);
	PlayerInputComponent->BindAxis("HNMP_Turn", this, &AHNMPCharacter::TurnAt);
	PlayerInputComponent->BindAxis("HNMP_LookUp", this, &AHNMPCharacter::LookUpAt);

	PlayerInputComponent->BindAction("HNMP_Sprint", IE_Pressed, this, &AHNMPCharacter::SprintPressed);
	PlayerInputComponent->BindAction("HNMP_Sprint", IE_Released, this, &AHNMPCharacter::SprintReleased);
	PlayerInputComponent->BindAction("HNMP_Crouch", IE_Pressed, this, &AHNMPCharacter::CrouchPressed);
	PlayerInputComponent->BindAction("HNMP_Drop", IE_Pressed, this, &AHNMPCharacter::DropPressed);
}

// ---------------------------------------------------------------------------
// Движение и взгляд (только на своём клиенте)
// ---------------------------------------------------------------------------
void AHNMPCharacter::MoveForward(float Value)
{
	if (!IsLocallyControlled() || FMath::IsNearlyZero(Value))
	{
		return;
	}
	AddMovementInput(GetActorForwardVector(), Value);
}

void AHNMPCharacter::MoveRight(float Value)
{
	if (!IsLocallyControlled() || FMath::IsNearlyZero(Value))
	{
		return;
	}
	AddMovementInput(GetActorRightVector(), Value);
}

void AHNMPCharacter::TurnAt(float Value)
{
	if (IsLocallyControlled() && !FMath::IsNearlyZero(Value))
	{
		AddControllerYawInput(Value);
	}
}

void AHNMPCharacter::LookUpAt(float Value)
{
	if (!IsLocallyControlled() || FMath::IsNearlyZero(Value))
	{
		return;
	}

	AddControllerPitchInput(Value);

	// Ограничиваем вертикаль, чтобы камера не переворачивалась.
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		FRotator View = PC->GetControlRotation();
		View.Pitch = FMath::Clamp(View.Pitch, -MaxPitchAim, MaxPitchAim);
		PC->SetControlRotation(View);
	}
}

// ---------------------------------------------------------------------------
// Действия -> сервер
// ---------------------------------------------------------------------------
void AHNMPCharacter::Interact()
{
	if (IsLocallyControlled())
	{
		ServerInteract();
	}
}

bool AHNMPCharacter::ServerInteract_Validate()
{
	return true;
}

void AHNMPCharacter::ServerInteract_Implementation()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Сервер сам считает луч: клиент не может "дотянуться" до объекта в другом конце дома.
	const FVector EyeLocation = GetActorLocation() + FVector(0.f, 0.f, BaseEyeHeight);
	const FRotator Aim = GetBaseAimRotation();
	const FVector End = EyeLocation + Aim.Vector() * InteractRange;

	FCollisionQueryParams Params(FName(TEXT("HNMPInteract")), false, this);
	FHitResult Hit;

	if (!World->LineTraceSingleByChannel(Hit, EyeLocation, End, ECC_Visibility, Params))
	{
		return;
	}

	AActor* HitActor = Hit.GetActor();
	if (HitActor && HitActor->GetClass()->ImplementsInterface(UHNMPInteractable::StaticClass()))
	{
		IHNMPInteractable::Execute_OnInteract(HitActor, this);
	}
}

bool AHNMPCharacter::ServerSetSprinting_Validate(bool bNewSprinting)
{
	return true;
}

void AHNMPCharacter::ServerSetSprinting_Implementation(bool bNewSprinting)
{
	bSprinting = bNewSprinting; // разлетится клиентам через OnRep_Sprinting
	GetCharacterMovement()->MaxWalkSpeed = bSprinting ? SprintSpeed : WalkSpeed;
}

void AHNMPCharacter::OnRep_Sprinting()
{
	// Клиентский визуал: у чужих персонажей тоже видно, бегут они или идут.
	GetCharacterMovement()->MaxWalkSpeed = bSprinting ? SprintSpeed : WalkSpeed;
}

bool AHNMPCharacter::ServerSetCrouching_Validate(bool bNewCrouching)
{
	return true;
}

void AHNMPCharacter::ServerSetCrouching_Implementation(bool bNewCrouching)
{
	// ACharacter::bIsCrouched реплицируется движком, отдельное поле не нужно.
	if (bNewCrouching)
	{
		Crouch();
	}
	else
	{
		UnCrouch();
	}
}

bool AHNMPCharacter::ServerRequestDrop_Validate()
{
	return true;
}

void AHNMPCharacter::ServerRequestDrop_Implementation()
{
	if (CarriedItem)
	{
		CarriedItem->ServerDrop();
	}
}

void AHNMPCharacter::SetCarriedItem(AHNMPPickupActor* Item)
{
	if (!HasAuthority())
	{
		return;
	}
	CarriedItem = Item;
}

// ---------------------------------------------------------------------------
// Локальные кнопки
// ---------------------------------------------------------------------------
void AHNMPCharacter::SprintPressed() { ServerSetSprinting(true); }
void AHNMPCharacter::SprintReleased() { ServerSetSprinting(false); }
void AHNMPCharacter::CrouchPressed() { ServerSetCrouching(!bIsCrouched); }
void AHNMPCharacter::DropPressed() { ServerRequestDrop(); }
