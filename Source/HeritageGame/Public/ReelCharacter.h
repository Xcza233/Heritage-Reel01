// Reel 01 第一人称角色：直接绑定按键（不依赖 Input 资产），所有按键交给 ReelGameMode 统一判定。
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "InputCoreTypes.h"
#include "ReelCharacter.generated.h"

class UCameraComponent;
class AReelProp;
class AReelGameMode;

UCLASS()
class HERITAGEGAME_API AReelCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AReelCharacter();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	AReelProp* GetFocusProp() const { return FocusProp.Get(); }

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UCameraComponent> Camera;

	float InteractDistance = 280.f;

private:
	AReelGameMode* GetReelGameMode() const;
	void UpdateFocus();
	void BindKeyEvent(UInputComponent* Input, const FKey& Key, EInputEvent Event);

	void OnTurn(float Value);
	void OnLookUp(float Value);

	TWeakObjectPtr<AReelProp> FocusProp;
};
