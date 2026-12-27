// HNMP — реализация предмета.
#include "HNMPPickupActor.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "HNMPCharacter.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

AHNMPPickupActor::AHNMPPickupActor()
{
	bReplicates = true;
	bAlwaysRelevant = true; // прототип: предметов мало, пусть видят все
	PrimaryActorTick.bCanEverTick = false;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));

	// Заглушка: куб из Engine Content (не ассет игры).
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		Mesh->SetStaticMesh(CubeMesh.Object);
	}
	Mesh->SetRelativeScale3D(FVector(0.3f, 0.3f, 0.3f));
}

void AHNMPPickupActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AHNMPPickupActor, ItemId);
	DOREPLIFETIME(AHNMPPickupActor, Holder);
}

void AHNMPPickupActor::PostNetInit()
{
	Super::PostNetInit();

	// Позднее подключение: если предмет уже в чьих-то руках — сразу крепим.
	if (!HasAuthority())
	{
		ApplyHolderState(true);
	}
}

void AHNMPPickupActor::OnRep_Holder()
{
	ApplyHolderState(false);
}

void AHNMPPickupActor::ApplyHolderState(bool bSnap)
{
	if (Holder && Holder->GetCarryAnchor())
	{
		// Крепим к точке в руках персонажа; коллизию выключаем, чтобы не толкаться.
		AttachToComponent(Holder->GetCarryAnchor(), FAttachmentTransformRules::SnapToTargetNotIncludingScale);
		if (Mesh)
		{
			Mesh->SetRelativeLocation(FVector::ZeroVector);
			Mesh->SetRelativeRotation(FRotator::ZeroRotator);
			Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
	}
	else
	{
		DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
		if (Mesh)
		{
			Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		}
	}

	UE_LOG(LogTemp, Verbose, TEXT("[HNMP] %s -> %s"), *ItemId.ToString(),
		Holder ? *Holder->GetName() : TEXT("земля"));
}

void AHNMPPickupActor::ServerTryGrab(AHNMPCharacter* By)
{
	if (!HasAuthority() || !By || Holder)
	{
		return;
	}

	// Серверные проверки: дистанция и "руки заняты".
	if (FVector::Dist(By->GetActorLocation(), GetActorLocation()) > MaxGrabDistance)
	{
		return;
	}
	if (By->GetCarriedItem() != nullptr)
	{
		return;
	}

	Holder = By;
	By->SetCarriedItem(this);
	ApplyHolderState(true);
}

void AHNMPPickupActor::ServerDrop()
{
	if (!HasAuthority() || !Holder)
	{
		return;
	}

	AHNMPCharacter* PreviousHolder = Holder;

	// Сначала освобождаем руки, потом снимаем ссылку — так не остаётся "висячих" ссылок.
	PreviousHolder->SetCarriedItem(nullptr);
	Holder = nullptr;

	// Кладём предмет перед игроком. Без физики: позиция считается на сервере.
	const FVector DropLocation = PreviousHolder->GetActorLocation()
		+ PreviousHolder->GetActorForwardVector() * 70.f
		+ FVector(0.f, 0.f, 20.f);

	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	SetActorLocation(DropLocation);
	ApplyHolderState(false); // на сервере RepNotify сам не срабатывает
}

bool AHNMPPickupActor::OnInteract_Implementation(AHNMPCharacter* InstigatorCharacter)
{
	if (!HasAuthority() || !InstigatorCharacter)
	{
		return false;
	}

	if (Holder == InstigatorCharacter)
	{
		ServerDrop();
		return true;
	}

	ServerTryGrab(InstigatorCharacter);
	return Holder != nullptr;
}

FText AHNMPPickupActor::GetInteractPrompt_Implementation()
{
	if (Holder)
	{
		return FText::FromString(TEXT("Занято"));
	}
	return FText::FromString(FString::Printf(TEXT("Взять (%s)"), *ItemId.ToString()));
}
