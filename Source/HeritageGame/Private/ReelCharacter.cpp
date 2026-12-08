#include "ReelCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "ReelGameMode.h"
#include "ReelProp.h"

AReelCharacter::AReelCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(30.f, 90.f);

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(GetCapsuleComponent());
	Camera->SetRelativeLocation(FVector(0.f, 0.f, 64.f));
	Camera->bUsePawnControlRotation = true;
	Camera->SetFieldOfView(85.f);

	bUseControllerRotationYaw = true;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;

	GetCharacterMovement()->MaxWalkSpeed = 260.f;
	GetCharacterMovement()->BrakingDecelerationWalking = 2000.f;
}

void AReelCharacter::BeginPlay()
{
	Super::BeginPlay();
	UE_LOG(LogTemp, Display, TEXT("[Reel01] Pawn spawned at %s yaw=%.1f, camera at %s"),
		*GetActorLocation().ToString(), GetActorRotation().Yaw, *Camera->GetComponentLocation().ToString());
}

AReelGameMode* AReelCharacter::GetReelGameMode() const
{
	return GetWorld() ? GetWorld()->GetAuthGameMode<AReelGameMode>() : nullptr;
}

void AReelCharacter::BindKeyEvent(UInputComponent* Input, const FKey& Key, EInputEvent Event)
{
	FInputKeyBinding Binding(FInputChord(Key), Event);
	Binding.bConsumeInput = true;
	Binding.bExecuteWhenPaused = false;
	TWeakObjectPtr<AReelCharacter> WeakThis(this);
	Binding.KeyDelegate.GetDelegateForManualSet().BindLambda([WeakThis, Key, Event]()
	{
		if (AReelCharacter* Self = WeakThis.Get())
		{
			if (AReelGameMode* GM = Self->GetReelGameMode())
			{
				GM->HandleKey(Key, Event == IE_Pressed);
			}
		}
	});
	Input->KeyBindings.Add(Binding);
}

void AReelCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	PlayerInputComponent->BindAxisKey(EKeys::MouseX, this, &AReelCharacter::OnTurn);
	PlayerInputComponent->BindAxisKey(EKeys::MouseY, this, &AReelCharacter::OnLookUp);

	const FKey PressKeys[] = {
		EKeys::E, EKeys::F, EKeys::P, EKeys::X, EKeys::H, EKeys::CapsLock, EKeys::I, EKeys::Escape, EKeys::BackSpace, EKeys::Enter,
		EKeys::A, EKeys::D, EKeys::W, EKeys::S, EKeys::Left, EKeys::Right, EKeys::Up, EKeys::Down,
		EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Tilde,
		EKeys::LeftMouseButton, EKeys::MouseScrollUp, EKeys::MouseScrollDown, EKeys::Tab
	};
	for (const FKey& Key : PressKeys)
	{
		BindKeyEvent(PlayerInputComponent, Key, IE_Pressed);
	}
	BindKeyEvent(PlayerInputComponent, EKeys::Tab, IE_Released);
}

void AReelCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	AReelGameMode* GM = GetReelGameMode();
	APlayerController* PC = Cast<APlayerController>(GetController());
	const bool bBlocked = GM && GM->IsMovementBlocked();

	if (PC && !bBlocked)
	{
		float Forward = 0.f, Right = 0.f;
		if (PC->IsInputKeyDown(EKeys::W)) { Forward += 1.f; }
		if (PC->IsInputKeyDown(EKeys::S)) { Forward -= 1.f; }
		if (PC->IsInputKeyDown(EKeys::D)) { Right += 1.f; }
		if (PC->IsInputKeyDown(EKeys::A)) { Right -= 1.f; }

		const FRotator YawRot(0.f, GetControlRotation().Yaw, 0.f);
		if (Forward != 0.f) { AddMovementInput(FRotationMatrix(YawRot).GetUnitAxis(EAxis::X), Forward); }
		if (Right != 0.f) { AddMovementInput(FRotationMatrix(YawRot).GetUnitAxis(EAxis::Y), Right); }
	}

	UpdateFocus();
}

void AReelCharacter::UpdateFocus()
{
	FocusProp = nullptr;
	AReelGameMode* GM = GetReelGameMode();
	if (!GM || GM->IsMovementBlocked())
	{
		return;
	}

	const FVector Start = Camera->GetComponentLocation();
	const FVector End = Start + Camera->GetForwardVector() * InteractDistance;

	// 人物不是交互 / 扫描目标：射线穿过人物，继续寻找他们手里的物品（例如父亲手中的钥匙）
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ReelInteract), false, this);
	for (int32 Attempt = 0; Attempt < 4; ++Attempt)
	{
		FHitResult Hit;
		if (!GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
		{
			return;
		}
		AReelProp* Prop = Cast<AReelProp>(Hit.GetActor());
		if (Prop && Prop->bFigure)
		{
			Params.AddIgnoredActor(Prop);
			continue;
		}
		if (Prop && GM->IsFocusable(Prop))
		{
			FocusProp = Prop;
		}
		return;
	}
}

void AReelCharacter::OnTurn(float Value)
{
	AReelGameMode* GM = GetReelGameMode();
	if (Value != 0.f && !(GM && GM->IsMovementBlocked()))
	{
		AddControllerYawInput(Value);
	}
}

void AReelCharacter::OnLookUp(float Value)
{
	AReelGameMode* GM = GetReelGameMode();
	if (Value != 0.f && !(GM && GM->IsMovementBlocked()))
	{
		// 项目启用了 legacy input scale（Pitch 系数为负），此处取反以获得“鼠标上移=抬头”。
		AddControllerPitchInput(-Value);
	}
}
