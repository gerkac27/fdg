// HNMP — реализация двери.
#include "HNMPDoorActor.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "HNMPCharacter.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

AHNMPDoorActor::AHNMPDoorActor()
{
	// Дверь - обычный актор с репликацией, чтобы её состояние было видно всем.
	bReplicates = true;
	bAlwaysRelevant = true;   // прототип: дом небольшой, держим двери у всех
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	DoorMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DoorMesh"));
	DoorMesh->SetupAttachment(Root);
	DoorMesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));

	// Заглушка геометрии: куб из Engine Content. Это НЕ ассет игры,
	// в Mod Kit вместо него ставится легальный меш двери через BP-наследник.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		DoorMesh->SetStaticMesh(CubeMesh.Object);
	}

	// Петля слева: куб 100x100x100 -> полотно 8x100x200, сдвинуто от оси вращения.
	DoorMesh->SetRelativeLocation(FVector(0.f, 50.f, 100.f));
	DoorMesh->SetRelativeScale3D(FVector(0.08f, 1.f, 2.f));
}

void AHNMPDoorActor::BeginPlay()
{
	Super::BeginPlay();

	// Стартовое визуальное состояние (на сервере и в одиночной игре).
	TargetYaw = bIsOpen ? OpenAngle : 0.f;
	CurrentYaw = TargetYaw;
}

void AHNMPDoorActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AHNMPDoorActor, bIsOpen);
	DOREPLIFETIME(AHNMPDoorActor, bLocked);
}

void AHNMPDoorActor::PostNetInit()
{
	Super::PostNetInit();

	// Клиент только что получил актор (в т.ч. при позднем подключении):
	// применяем состояние сразу, без анимации "из нуля".
	if (!HasAuthority())
	{
		TargetYaw = bIsOpen ? OpenAngle : 0.f;
		CurrentYaw = TargetYaw;
		if (DoorMesh)
		{
			DoorMesh->SetRelativeRotation(FRotator(0.f, CurrentYaw, 0.f));
		}
	}
}

void AHNMPDoorActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Плавная интерполяция: сеть присылает только bool, угол считаем локально.
	const float NewYaw = FMath::FInterpTo(CurrentYaw, TargetYaw, DeltaSeconds, OpenSpeed);
	if (!FMath::IsNearlyEqual(NewYaw, CurrentYaw, 0.01f))
	{
		CurrentYaw = NewYaw;
		if (DoorMesh)
		{
			DoorMesh->SetRelativeRotation(FRotator(0.f, CurrentYaw, 0.f));
		}
	}
}

void AHNMPDoorActor::OnRep_IsOpen()
{
	TargetYaw = bIsOpen ? OpenAngle : 0.f;
}

void AHNMPDoorActor::ServerToggleDoor(AHNMPCharacter* User)
{
	if (!HasAuthority())
	{
		return; // менять состояние может только сервер
	}

	if (bLocked)
	{
		UE_LOG(LogTemp, Verbose, TEXT("[HNMP] Дверь заперта, открыть нельзя"));
		return;
	}

	// Проверка дистанции на сервере: клиент не может открыть дверь "издалека".
	if (User && FVector::Dist(User->GetActorLocation(), GetActorLocation()) > MaxUseDistance)
	{
		return;
	}

	bIsOpen = !bIsOpen;
	OnRep_IsOpen(); // на сервере RepNotify сам не вызывается
}

void AHNMPDoorActor::ServerSetLocked(bool bNewLocked)
{
	if (HasAuthority())
	{
		bLocked = bNewLocked;
	}
}

bool AHNMPDoorActor::OnInteract_Implementation(AHNMPCharacter* InstigatorCharacter)
{
	if (!HasAuthority())
	{
		return false;
	}

	ServerToggleDoor(InstigatorCharacter);
	return true;
}

FText AHNMPDoorActor::GetInteractPrompt_Implementation()
{
	if (bLocked)
	{
		return FText::FromString(TEXT("Заперто"));
	}
	return FText::FromString(bIsOpen ? TEXT("Закрыть дверь") : TEXT("Открыть дверь"));
}
