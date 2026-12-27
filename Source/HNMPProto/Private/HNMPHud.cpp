// HNMP — реализация отладочного HUD.
#include "HNMPHud.h"

#include "Camera/CameraComponent.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HNMPCharacter.h"
#include "HNMPGameInstance.h"
#include "HNMPGameState.h"
#include "HNMPInteractable.h"
#include "HNMPPlayerController.h"

void AHNMPHud::DrawHUD()
{
	Super::DrawHUD();

	UWorld* World = GetWorld();
	UHNMPGameInstance* GI = World ? World->GetGameInstance<UHNMPGameInstance>() : nullptr;
	AHNMPPlayerController* PC = Cast<AHNMPPlayerController>(PlayerOwner);

	CursorY = 24.f;

	// --- Роль ---
	FString RoleText = TEXT("одиночная игра");
	if (World && World->GetNetMode() == NM_Client)
	{
		RoleText = TEXT("клиент");
	}
	else if (World && World->GetNetMode() == NM_ListenServer)
	{
		RoleText = TEXT("хост");
	}

	DrawInfoLine(FString::Printf(TEXT("HNMP prototype  |  роль: %s"), *RoleText),
		FLinearColor(0.4f, 0.9f, 1.f));

	// --- Статус сессии ---
	if (GI)
	{
		if (!GI->StatusMessage.IsEmpty())
		{
			DrawInfoLine(GI->StatusMessage, FLinearColor::White);
		}
		if (!GI->LastJoinAddress.IsEmpty())
		{
			DrawInfoLine(FString::Printf(TEXT("Последний адрес: %s"), *GI->LastJoinAddress),
				FLinearColor(0.7f, 0.7f, 0.7f));
		}

		// --- Найденные хосты ---
		if (GI->FoundHosts.Num() > 0)
		{
			DrawInfoLine(TEXT("--- Хосты в сети (HNMPJoin <ip:port>) ---"), FLinearColor(0.9f, 0.9f, 0.4f));
			for (int32 i = 0; i < GI->FoundHosts.Num(); ++i)
			{
				const FHNMPHostInfo& Host = GI->FoundHosts[i];
				DrawInfoLine(FString::Printf(TEXT("  [%d] %s  %s  %d/%d  %d мс"),
					i, *Host.Address, *Host.HostName, Host.CurrentPlayers, Host.MaxPlayers, Host.PingMs),
					FLinearColor(0.85f, 0.85f, 0.85f));
			}
		}
	}

	// --- Лобби ---
	if (const AHNMPGameState* GS = World ? World->GetGameState<AHNMPGameState>() : nullptr)
	{
		if (GS->Lobby.Num() > 0)
		{
			DrawInfoLine(FString::Printf(TEXT("--- Игроки (%d/%d готовы) ---"),
				GS->GetReadyCount(), GS->Lobby.Num()), FLinearColor(0.6f, 1.f, 0.6f));

			for (const FHNMPLobbyEntry& Entry : GS->Lobby)
			{
				const FString Marker = Entry.bIsHost ? TEXT("ХОСТ") : (Entry.bReady ? TEXT("готов") : TEXT("ждёт"));
				DrawInfoLine(FString::Printf(TEXT("  %s  [%s]  %d мс"),
					*Entry.PlayerName, *Marker, Entry.PingMs), FLinearColor(0.8f, 0.8f, 0.8f));
			}
		}
	}

	// --- Уведомления ---
	if (PC && PC->RecentNotifications.Num() > 0)
	{
		CursorY += 10.f;
		for (const FString& Note : PC->RecentNotifications)
		{
			DrawInfoLine(Note, FLinearColor(1.f, 0.85f, 0.4f), 1.05f);
		}
	}

	// --- Подсказки управления ---
	CursorY = Canvas ? Canvas->ClipY - 110.f : CursorY;
	DrawInfoLine(TEXT("E — использовать   Shift — бег   Ctrl — присесть   G — готовность   Q — выбросить"),
		FLinearColor(0.65f, 0.65f, 0.65f), 1.f);
	DrawInfoLine(TEXT("Консоль (~): HNMPHost <map> | HNMPJoin <ip:port> | HNMPFind | HNMPReady | HNMPStart | HNMPLeave | HNMPReconnect"),
		FLinearColor(0.55f, 0.55f, 0.55f), 1.f);

	// --- Прицел ---
	if (Canvas)
	{
		DrawLine(Canvas->ClipX * 0.5f - 6.f, Canvas->ClipY * 0.5f, Canvas->ClipX * 0.5f + 6.f, Canvas->ClipY * 0.5f,
			FLinearColor(1.f, 1.f, 1.f, 0.6f), 1.f);
		DrawLine(Canvas->ClipX * 0.5f, Canvas->ClipY * 0.5f - 6.f, Canvas->ClipX * 0.5f, Canvas->ClipY * 0.5f + 6.f,
			FLinearColor(1.f, 1.f, 1.f, 0.6f), 1.f);
	}

	DrawInteractPrompt();
}

void AHNMPHud::DrawInfoLine(const FString& Text, const FLinearColor& Color, float Scale)
{
	DrawText(Text, Color, 24.f, CursorY, nullptr, Scale);
	CursorY += 22.f * Scale;
}

void AHNMPHud::DrawInteractPrompt()
{
	UWorld* World = GetWorld();
	const AHNMPCharacter* Character = PlayerOwner ? Cast<AHNMPCharacter>(PlayerOwner->GetPawn()) : nullptr;
	if (!World || !Character)
	{
		return;
	}

	FVector ViewLocation;
	FRotator ViewRotation;
	PlayerOwner->GetPlayerViewPoint(ViewLocation, ViewRotation);

	const FVector End = ViewLocation + ViewRotation.Vector() * Character->InteractRange;
	FCollisionQueryParams Params(FName(TEXT("HNMPHudTrace")), false, Character);

	FHitResult Hit;
	if (!World->LineTraceSingleByChannel(Hit, ViewLocation, End, ECC_Visibility, Params))
	{
		return;
	}

	AActor* HitActor = Hit.GetActor();
	if (HitActor && HitActor->GetClass()->ImplementsInterface(UHNMPInteractable::StaticClass()))
	{
		const FText Prompt = IHNMPInteractable::Execute_GetInteractPrompt(HitActor);
		if (!Prompt.IsEmpty() && Canvas)
		{
			// Подсказка чуть ниже центра экрана.
			DrawText(Prompt.ToString(), FLinearColor::White,
				Canvas->ClipX * 0.5f - 60.f, Canvas->ClipY * 0.5f + 40.f, nullptr, 1.2f);
		}
	}
}
