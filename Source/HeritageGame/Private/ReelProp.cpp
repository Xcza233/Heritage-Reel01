#include "ReelProp.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

AReelProp::AReelProp()
{
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Pivot = CreateDefaultSubobject<USceneComponent>(TEXT("Pivot"));
	Pivot->SetupAttachment(Root);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	CubeMesh = CubeFinder.Object;
	CylinderMesh = CylinderFinder.Object;
	SphereMesh = SphereFinder.Object;
	BaseMaterial = MatFinder.Object;
}

UStaticMeshComponent* AReelProp::AddPart(EReelShape Shape, const FVector& RelLocation, const FVector& SizeCm,
	const FLinearColor& Color, const FRotator& RelRotation, bool bOnPivot)
{
	UStaticMesh* Mesh = CubeMesh;
	if (Shape == EReelShape::Cylinder) { Mesh = CylinderMesh; }
	else if (Shape == EReelShape::Sphere) { Mesh = SphereMesh; }

	UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(this);
	Comp->SetupAttachment(bOnPivot ? Pivot.Get() : Root.Get());
	Comp->SetStaticMesh(Mesh);
	Comp->SetRelativeLocation(RelLocation);
	Comp->SetRelativeRotation(RelRotation);
	// 基础形状均为 100cm
	Comp->SetRelativeScale3D(SizeCm / 100.f);
	Comp->SetCollisionProfileName(TEXT("BlockAll"));
	Comp->SetMobility(EComponentMobility::Movable);
	Comp->RegisterComponent();
	AddInstanceComponent(Comp);

	UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(BaseMaterial, this);
	MID->SetVectorParameterValue(TEXT("Color"), Color);
	Comp->SetMaterial(0, MID);
	PartMaterials.Add(MID);
	PartColors.Add(Color);
	return Comp;
}

FVector AReelProp::AddLimb(const FVector& Start, float Pitch, float Yaw, float Length, float Thickness, const FLinearColor& Color)
{
	const FRotator Rot(Pitch, Yaw, 0.f);
	const FVector Dir = Rot.RotateVector(FVector(0.f, 0.f, -1.f));
	AddPart(EReelShape::Box, Start + Dir * (Length * 0.5f), FVector(Thickness, Thickness, Length), Color, Rot);
	return Start + Dir * Length;
}

void AReelProp::IgnorePawnCollision()
{
	TArray<UStaticMeshComponent*> Comps;
	GetComponents<UStaticMeshComponent>(Comps);
	for (UStaticMeshComponent* Comp : Comps)
	{
		Comp->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	}
}

void AReelProp::MakeHeldVisual()
{
	TArray<UStaticMeshComponent*> Comps;
	GetComponents<UStaticMeshComponent>(Comps);
	for (UStaticMeshComponent* Comp : Comps)
	{
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetCastShadow(false);
	}
	SetActorEnableCollision(false);
}

void AReelProp::ApplyColors(const FLinearColor* Override)
{
	for (int32 i = 0; i < PartMaterials.Num(); ++i)
	{
		if (PartMaterials[i])
		{
			PartMaterials[i]->SetVectorParameterValue(TEXT("Color"), Override ? *Override : PartColors[i]);
		}
	}
}

void AReelProp::SetHighlighted(bool bInHighlighted)
{
	if (bHighlighted == bInHighlighted)
	{
		return;
	}
	bHighlighted = bInHighlighted;
	static const FLinearColor HighlightColor(1.0f, 0.82f, 0.0f);
	ApplyColors(bHighlighted ? &HighlightColor : nullptr);
}

void AReelProp::SetGlitch(bool bInGlitch)
{
	bGlitch = bInGlitch;
	GlitchState = 0;
	if (!bGlitch)
	{
		ApplyColors(nullptr);
		if (bIsPresent)
		{
			SetActorHiddenInGame(false);
		}
	}
}

void AReelProp::SetPartTexture(UStaticMeshComponent* Part, UMaterialInterface* Material, UTexture* Texture)
{
	if (!Part || !Material || !Texture)
	{
		return;
	}
	UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Material, this);
	MID->SetTextureParameterValue(TEXT("SlateUI"), Texture);
	Part->SetMaterial(0, MID);
}

void AReelProp::ApplyPresence(bool bPresent)
{
	bIsPresent = bPresent;
	SetActorHiddenInGame(!bPresent);
	SetActorEnableCollision(bPresent);
	if (!bPresent)
	{
		SetHighlighted(false);
	}
}

void AReelProp::SetPivotYaw(float Yaw, bool bInstant)
{
	TargetYaw = Yaw;
	if (bInstant)
	{
		CurrentYaw = Yaw;
		Pivot->SetRelativeRotation(FRotator(0.f, CurrentYaw, 0.f));
	}
}

FBox AReelProp::GetVisualBounds() const
{
	FBox Box(ForceInit);
	TArray<UStaticMeshComponent*> Comps;
	GetComponents<UStaticMeshComponent>(Comps);
	for (const UStaticMeshComponent* Comp : Comps)
	{
		Box += Comp->Bounds.GetBox();
	}
	return Box;
}

FVector AReelProp::GetLabelLocation() const
{
	const FBox Box = GetVisualBounds();
	return FVector(Box.GetCenter().X, Box.GetCenter().Y, Box.Max.Z + 6.f);
}

void AReelProp::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!FMath::IsNearlyEqual(CurrentYaw, TargetYaw, 0.05f))
	{
		CurrentYaw = FMath::FInterpTo(CurrentYaw, TargetYaw, DeltaSeconds, 3.0f);
		Pivot->SetRelativeRotation(FRotator(0.f, CurrentYaw, 0.f));
	}

	if (bGlitch && bIsPresent && !bHighlighted)
	{
		GlitchClock -= DeltaSeconds;
		if (GlitchClock <= 0.f)
		{
			GlitchClock = FMath::FRandRange(0.05f, 0.16f);
			const float R = FMath::FRand();
			const int32 NewState = R < 0.08f ? 2 : (R < 0.40f ? 1 : 0);
			if (NewState != GlitchState)
			{
				GlitchState = NewState;
				static const FLinearColor GhostTint(0.55f, 0.80f, 1.0f);
				ApplyColors(GlitchState == 1 ? &GhostTint : nullptr);
				// 状态 2：短暂消失一帧（碰撞仍保留，不影响交互）
				SetActorHiddenInGame(GlitchState == 2);
			}
		}
	}
}
