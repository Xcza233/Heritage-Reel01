#include "ReelHUD.h"

#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "ReelGameMode.h"
#include "SReelOverlay.h"

void AReelHUD::BeginPlay()
{
	Super::BeginPlay();

	APlayerController* PC = GetOwningPlayerController();
	UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
	if (!PC || !PC->IsLocalController() || !Viewport)
	{
		return;
	}

	SAssignNew(Overlay, SReelOverlay)
		.GameMode(GetWorld()->GetAuthGameMode<AReelGameMode>())
		.PlayerController(PC);
	Viewport->AddViewportWidgetContent(Overlay.ToSharedRef(), 10);
}

void AReelHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Overlay.IsValid())
	{
		if (UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr)
		{
			Viewport->RemoveViewportWidgetContent(Overlay.ToSharedRef());
		}
		Overlay.Reset();
	}
	Super::EndPlay(EndPlayReason);
}
