#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "ReelHUD.generated.h"

class SReelOverlay;

/** 把纯 C++ 的 Slate 覆盖层挂到游戏视口上。 */
UCLASS()
class HERITAGEGAME_API AReelHUD : public AHUD
{
	GENERATED_BODY()

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	TSharedPtr<SReelOverlay> Overlay;
};
