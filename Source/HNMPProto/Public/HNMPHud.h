// HNMP — отладочный HUD без UMG-ассетов.
// Рисует роль, статус сессии, список лобби, уведомления и подсказку взаимодействия.
// Оригинальная реализация: обычный AHUD::DrawHUD на Canvas.
#pragma once

#include "GameFramework/HUD.h"
#include "HNMPHud.generated.h"

UCLASS()
class HNMPPROTO_API AHNMPHud : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

protected:
	/** Строка с автоматическим шагом по Y. */
	void DrawInfoLine(const FString& Text, const FLinearColor& Color, float Scale = 1.15f);

	/** Подсказка взаимодействия: клиентский луч для глаза игрока (без влияния на сервер). */
	void DrawInteractPrompt();

	float CursorY = 0.f;
};
