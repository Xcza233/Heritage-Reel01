// Reel 01 场景生成：玄关（可玩）、冻结历史人物与道具、五帧胶卷的独立布景 + SceneCapture。
#include "ReelGameMode.h"

#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/PointLight.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "ReelProp.h"

namespace ReelColors
{
	static const FLinearColor Wall(0.66f, 0.60f, 0.50f);
	static const FLinearColor Wainscot(0.38f, 0.26f, 0.17f);
	static const FLinearColor Floor(0.30f, 0.20f, 0.13f);
	static const FLinearColor Ceiling(0.78f, 0.76f, 0.70f);
	static const FLinearColor Wood(0.40f, 0.25f, 0.14f);
	static const FLinearColor DarkWood(0.17f, 0.10f, 0.06f);
	static const FLinearColor Door(0.45f, 0.30f, 0.18f);
	static const FLinearColor FrontDoor(0.22f, 0.13f, 0.08f);
	static const FLinearColor Paper(0.93f, 0.89f, 0.78f);
	static const FLinearColor Porcelain(0.90f, 0.93f, 0.97f);
	static const FLinearColor Cobalt(0.06f, 0.16f, 0.55f);
	static const FLinearColor Brass(0.85f, 0.65f, 0.22f);
	static const FLinearColor Skin(0.86f, 0.67f, 0.54f);
	static const FLinearColor Film(0.09f, 0.09f, 0.10f);
	static const FLinearColor Rug(0.42f, 0.12f, 0.10f);
}

// 房间尺寸（相对房间原点 O）：X 0..560（大门在 X=0），Y -220..220（客厅门在 Y=-220，鞋柜靠 Y=+220）
static const FVector CabinetLocal(280.f, 196.f, 0.f);
static const float CabinetTopZ = 85.f;
static const FVector RecorderLocal(545.f, 40.f, 240.f);
static const FVector RecorderTarget(150.f, 20.f, 85.f);
static const float RecorderFOV = 100.f;
static const float RecorderRoll = 2.5f;

static FVector OnCabinet(const FVector& O, float X, float Y = 0.f)
{
	return O + CabinetLocal + FVector(X, Y, CabinetTopZ);
}

// ---------------------------------------------------------------------------
// 基础生成
// ---------------------------------------------------------------------------

FVector AReelGameMode::FrameOrigin(int32 Index)
{
	return FVector(0.f, 3200.f + Index * 1500.f, 0.f);
}

FName AReelGameMode::FrameId(int32 FrameIndex, const TCHAR* What)
{
	return FName(*FString::Printf(TEXT("F%d_%s"), FrameIndex + 1, What));
}

void AReelGameMode::DestroyProp(FName Id)
{
	if (AReelProp* P = FindProp(Id))
	{
		Props.Remove(P);
		P->Destroy();
	}
	PropById.Remove(Id);
}

AReelProp* AReelGameMode::SpawnProp(FName Id, const FReelText& Name, const FVector& Location, const FRotator& Rotation)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AReelProp* Prop = GetWorld()->SpawnActor<AReelProp>(AReelProp::StaticClass(), Location, Rotation, Params);
	Prop->PropId = Id;
	Prop->DisplayName = Name;
#if WITH_EDITOR
	if (!Id.IsNone())
	{
		Prop->SetActorLabel(FString::Printf(TEXT("Reel_%s"), *Id.ToString()));
	}
#endif
	Props.Add(Prop);
	if (!Id.IsNone())
	{
		PropById.Add(Id, Prop);
	}
	return Prop;
}

AReelProp* AReelGameMode::SpawnBlock(const FVector& Center, const FVector& Size, const FLinearColor& Color)
{
	AReelProp* Prop = SpawnProp(NAME_None, FReelText(), Center);
	Prop->AddPart(EReelShape::Box, FVector::ZeroVector, Size, Color);
	return Prop;
}

APointLight* AReelGameMode::SpawnLight(const FVector& Location, float Lumens, const FLinearColor& Color, float Radius, bool bTrack)
{
	APointLight* Light = GetWorld()->SpawnActor<APointLight>(APointLight::StaticClass(), Location, FRotator::ZeroRotator);
	if (Light)
	{
		UPointLightComponent* Comp = Cast<UPointLightComponent>(Light->GetLightComponent());
		Comp->SetMobility(EComponentMobility::Movable);
		Comp->SetIntensityUnits(ELightUnits::Lumens);
		Comp->SetIntensity(Lumens);
		Comp->SetLightColor(Color);
		Comp->SetAttenuationRadius(Radius);
		Comp->SetSourceRadius(8.f);
		if (bTrack)
		{
			FoyerLights.Add(Light);
		}
	}
	return Light;
}

// ---------------------------------------------------------------------------
// 房间
// ---------------------------------------------------------------------------

AReelGameMode::FRoomRefs AReelGameMode::BuildRoom(const FVector& O, bool bFrontOpen, bool bLivingOpen, bool bGameplay)
{
	using namespace ReelColors;
	FRoomRefs Refs;

	// 地板 / 天花板
	SpawnBlock(O + FVector(270.f, 0.f, -10.f), FVector(600.f, 480.f, 20.f), Floor);
	SpawnBlock(O + FVector(270.f, 0.f, 300.f), FVector(600.f, 480.f, 20.f), Ceiling);
	// 大门所在墙（X=0），门洞 Y -55..55，高 215
	SpawnBlock(O + FVector(-10.f, -147.5f, 145.f), FVector(20.f, 185.f, 290.f), Wall);
	SpawnBlock(O + FVector(-10.f, 147.5f, 145.f), FVector(20.f, 185.f, 290.f), Wall);
	SpawnBlock(O + FVector(-10.f, 0.f, 252.5f), FVector(20.f, 110.f, 75.f), Wall);
	// 远端墙（X=560）
	SpawnBlock(O + FVector(570.f, 0.f, 145.f), FVector(20.f, 480.f, 290.f), Wall);
	// 鞋柜一侧（Y=+220）
	SpawnBlock(O + FVector(280.f, 230.f, 145.f), FVector(600.f, 20.f, 290.f), Wall);
	// 客厅门一侧（Y=-220），门洞 X 205..315，高 215
	SpawnBlock(O + FVector(92.5f, -230.f, 145.f), FVector(225.f, 20.f, 290.f), Wall);
	SpawnBlock(O + FVector(447.5f, -230.f, 145.f), FVector(265.f, 20.f, 290.f), Wall);
	SpawnBlock(O + FVector(260.f, -230.f, 252.5f), FVector(110.f, 20.f, 75.f), Wall);
	// 护墙板（20 世纪初住宅感）
	SpawnBlock(O + FVector(280.f, 218.f, 45.f), FVector(560.f, 4.f, 90.f), Wainscot);
	SpawnBlock(O + FVector(92.5f, -218.f, 45.f), FVector(225.f, 4.f, 90.f), Wainscot);
	SpawnBlock(O + FVector(447.5f, -218.f, 45.f), FVector(265.f, 4.f, 90.f), Wainscot);
	SpawnBlock(O + FVector(558.f, 0.f, 45.f), FVector(4.f, 440.f, 90.f), Wainscot);
	// 门框
	SpawnBlock(O + FVector(203.f, -219.f, 110.f), FVector(6.f, 6.f, 220.f), DarkWood);
	SpawnBlock(O + FVector(317.f, -219.f, 110.f), FVector(6.f, 6.f, 220.f), DarkWood);
	SpawnBlock(O + FVector(260.f, -219.f, 218.f), FVector(120.f, 6.f, 6.f), DarkWood);
	// 地毯
	{
		AReelProp* RugProp = SpawnBlock(O + FVector(150.f, 0.f, 1.f), FVector(150.f, 110.f, 2.f), ReelColors::Rug);
		RugProp->SetActorEnableCollision(false);
	}

	// 大门（房屋入口门）：铰链在 Y=-55，向室内（+X）打开
	{
		AReelProp* DoorProp = SpawnProp(bGameplay ? Id_FrontDoor : NAME_None, FReelText(TEXT("大门"), TEXT("Front door")), O + FVector(4.f, -55.f, 0.f));
		DoorProp->AddPart(EReelShape::Box, FVector(0.f, 55.f, 107.5f), FVector(6.f, 110.f, 215.f), FrontDoor, FRotator::ZeroRotator, true);
		DoorProp->AddPart(EReelShape::Box, FVector(4.f, 55.f, 165.f), FVector(1.f, 70.f, 60.f), DarkWood, FRotator::ZeroRotator, true);
		DoorProp->AddPart(EReelShape::Sphere, FVector(6.f, 95.f, 100.f), FVector(7.f, 7.f, 7.f), Brass, FRotator::ZeroRotator, true);
		DoorProp->SetPivotYaw(bFrontOpen ? -75.f : 0.f, true);
		DoorProp->bInteractable = bGameplay;
		Refs.FrontDoor = DoorProp;
		// 门外：傍晚的门廊
		SpawnBlock(O + FVector(-90.f, 0.f, -10.f), FVector(160.f, 200.f, 20.f), FLinearColor(0.25f, 0.24f, 0.22f));
		SpawnBlock(O + FVector(-175.f, 0.f, 145.f), FVector(10.f, 200.f, 290.f), FLinearColor(0.18f, 0.22f, 0.30f));
		SpawnBlock(O + FVector(-90.f, -105.f, 145.f), FVector(160.f, 10.f, 290.f), FLinearColor(0.18f, 0.22f, 0.30f));
		SpawnBlock(O + FVector(-90.f, 105.f, 145.f), FVector(160.f, 10.f, 290.f), FLinearColor(0.18f, 0.22f, 0.30f));
		SpawnBlock(O + FVector(-90.f, 0.f, 300.f), FVector(180.f, 220.f, 20.f), FLinearColor(0.18f, 0.22f, 0.30f));
	}

	// 客厅门（玄关通向客厅的内部门）：铰链在 X=205，向客厅（-Y）打开
	{
		AReelProp* DoorProp = SpawnProp(bGameplay ? Id_LivingDoor : NAME_None, FReelText(TEXT("客厅门"), TEXT("Living-room door")), O + FVector(205.f, -226.f, 0.f));
		DoorProp->AddPart(EReelShape::Box, FVector(55.f, 0.f, 107.5f), FVector(110.f, 6.f, 215.f), ReelColors::Door, FRotator::ZeroRotator, true);
		DoorProp->AddPart(EReelShape::Box, FVector(55.f, 3.5f, 150.f), FVector(80.f, 1.f, 70.f), Wood, FRotator::ZeroRotator, true);
		DoorProp->AddPart(EReelShape::Box, FVector(55.f, 3.5f, 60.f), FVector(80.f, 1.f, 70.f), Wood, FRotator::ZeroRotator, true);
		DoorProp->AddPart(EReelShape::Sphere, FVector(96.f, 6.f, 100.f), FVector(7.f, 7.f, 7.f), Brass, FRotator::ZeroRotator, true);
		DoorProp->AddPart(EReelShape::Box, FVector(96.f, 4.f, 90.f), FVector(4.f, 1.f, 8.f), Brass, FRotator::ZeroRotator, true);
		DoorProp->SetPivotYaw(bLivingOpen ? -95.f : 0.f, true);
		DoorProp->bInteractable = bGameplay;
		Refs.LivingDoor = DoorProp;
	}

	// 客厅（门后）
	{
		const FLinearColor LivingWall(0.70f, 0.58f, 0.46f);
		SpawnBlock(O + FVector(270.f, -390.f, -10.f), FVector(380.f, 320.f, 20.f), FLinearColor(0.36f, 0.25f, 0.16f));
		SpawnBlock(O + FVector(270.f, -390.f, 300.f), FVector(380.f, 320.f, 20.f), Ceiling);
		SpawnBlock(O + FVector(70.f, -390.f, 145.f), FVector(20.f, 320.f, 290.f), LivingWall);
		SpawnBlock(O + FVector(470.f, -390.f, 145.f), FVector(20.f, 320.f, 290.f), LivingWall);
		SpawnBlock(O + FVector(270.f, -560.f, 145.f), FVector(420.f, 20.f, 290.f), LivingWall);
		AReelProp* Table = SpawnProp(NAME_None, FReelText(), O + FVector(270.f, -420.f, 0.f));
		Table->AddPart(EReelShape::Cylinder, FVector(0.f, 0.f, 72.f), FVector(110.f, 110.f, 5.f), Wood);
		Table->AddPart(EReelShape::Cylinder, FVector(0.f, 0.f, 36.f), FVector(10.f, 10.f, 72.f), DarkWood);
		Table->AddPart(EReelShape::Cylinder, FVector(0.f, 0.f, 2.f), FVector(50.f, 50.f, 4.f), DarkWood);
		AReelProp* Sofa = SpawnProp(NAME_None, FReelText(), O + FVector(270.f, -530.f, 0.f));
		Sofa->AddPart(EReelShape::Box, FVector(0.f, 0.f, 22.f), FVector(200.f, 50.f, 44.f), FLinearColor(0.35f, 0.18f, 0.16f));
		Sofa->AddPart(EReelShape::Box, FVector(0.f, -18.f, 60.f), FVector(200.f, 14.f, 50.f), FLinearColor(0.35f, 0.18f, 0.16f));
	}

	// 鞋柜（前方开放的两层格子）
	{
		AReelProp* Cab = SpawnProp(bGameplay ? Id_Cabinet : NAME_None, FReelText(TEXT("鞋柜"), TEXT("Shoe cabinet")), O + CabinetLocal);
		Cab->AddPart(EReelShape::Box, FVector(0.f, 0.f, 83.f), FVector(146.f, 46.f, 4.f), Wood);
		Cab->AddPart(EReelShape::Box, FVector(0.f, 0.f, 3.f), FVector(140.f, 44.f, 6.f), DarkWood);
		Cab->AddPart(EReelShape::Box, FVector(-68.f, 0.f, 43.f), FVector(4.f, 44.f, 80.f), Wood);
		Cab->AddPart(EReelShape::Box, FVector(68.f, 0.f, 43.f), FVector(4.f, 44.f, 80.f), Wood);
		Cab->AddPart(EReelShape::Box, FVector(0.f, 20.f, 43.f), FVector(136.f, 4.f, 80.f), DarkWood);
		Cab->AddPart(EReelShape::Box, FVector(0.f, 0.f, 42.f), FVector(132.f, 40.f, 3.f), Wood);
		Cab->bInteractable = bGameplay;
		Refs.Cabinet = Cab;
		// 一直在鞋柜里的孩子拖鞋
		SpawnShoes(NAME_None, O + CabinetLocal + FVector(-38.f, -2.f, 6.f), false);
	}

	// 墙上的旧挂画与衣帽钩（氛围）
	SpawnBlock(O + FVector(560.f - 12.f, -40.f, 170.f), FVector(4.f, 90.f, 60.f), DarkWood);
	SpawnBlock(O + FVector(560.f - 14.f, -40.f, 170.f), FVector(2.f, 80.f, 50.f), FLinearColor(0.55f, 0.50f, 0.38f));
	SpawnBlock(O + FVector(120.f, 216.f, 170.f), FVector(70.f, 6.f, 8.f), DarkWood);

	// 灯光
	SpawnLight(O + FVector(140.f, 0.f, 265.f), 1800.f, FLinearColor(1.f, 0.84f, 0.66f), 700.f, bGameplay);
	SpawnLight(O + FVector(400.f, 20.f, 265.f), 1800.f, FLinearColor(1.f, 0.84f, 0.66f), 700.f, bGameplay);
	SpawnLight(O + FVector(270.f, -390.f, 250.f), 1400.f, FLinearColor(1.f, 0.78f, 0.55f), 520.f, false);
	SpawnLight(O + FVector(-90.f, 0.f, 250.f), 500.f, FLinearColor(0.6f, 0.7f, 1.0f), 300.f, false);

	return Refs;
}

// ---------------------------------------------------------------------------
// 道具
// ---------------------------------------------------------------------------

AReelProp* AReelGameMode::SpawnCake(FName Id, const FVector& Base)
{
	AReelProp* P = SpawnProp(Id, FReelText(TEXT("生日蛋糕"), TEXT("Birthday cake")), Base);
	P->AddPart(EReelShape::Cylinder, FVector(0.f, 0.f, 1.f), FVector(32.f, 32.f, 2.f), FLinearColor(0.95f, 0.95f, 0.95f));
	P->AddPart(EReelShape::Cylinder, FVector(0.f, 0.f, 8.f), FVector(26.f, 26.f, 12.f), FLinearColor(0.96f, 0.88f, 0.74f));
	P->AddPart(EReelShape::Cylinder, FVector(0.f, 0.f, 13.5f), FVector(27.f, 27.f, 2.f), FLinearColor(0.95f, 0.55f, 0.65f));
	for (int32 i = 0; i < 3; ++i)
	{
		const FVector C(FMath::Cos(i * 2.1f) * 6.f, FMath::Sin(i * 2.1f) * 6.f, 0.f);
		P->AddPart(EReelShape::Cylinder, C + FVector(0.f, 0.f, 17.f), FVector(1.6f, 1.6f, 6.f), FLinearColor(0.85f, 0.15f, 0.15f));
		P->AddPart(EReelShape::Sphere, C + FVector(0.f, 0.f, 21.f), FVector(2.2f, 2.2f, 3.2f), FLinearColor(1.f, 0.85f, 0.3f));
	}
	return P;
}

AReelProp* AReelGameMode::SpawnFlowers(FName Id, const FVector& Base)
{
	AReelProp* P = SpawnProp(Id, FReelText(TEXT("花束"), TEXT("Bouquet")), Base);
	P->AddPart(EReelShape::Cylinder, FVector(0.f, 0.f, -2.f), FVector(4.f, 4.f, 26.f), FLinearColor(0.15f, 0.45f, 0.15f));
	P->AddPart(EReelShape::Cylinder, FVector(0.f, 0.f, 6.f), FVector(10.f, 10.f, 14.f), FLinearColor(0.92f, 0.90f, 0.85f));
	const FLinearColor Blooms[] = { FLinearColor(0.85f, 0.10f, 0.15f), FLinearColor(1.f, 0.80f, 0.15f), FLinearColor(0.95f, 0.45f, 0.65f), FLinearColor(0.85f, 0.10f, 0.15f), FLinearColor(0.95f, 0.95f, 0.95f) };
	for (int32 i = 0; i < 5; ++i)
	{
		const FVector C(FMath::Cos(i * 1.26f) * 5.f, FMath::Sin(i * 1.26f) * 5.f, 16.f + (i % 2) * 3.f);
		P->AddPart(EReelShape::Sphere, C, FVector(8.f, 8.f, 8.f), Blooms[i]);
	}
	return P;
}

AReelProp* AReelGameMode::SpawnKeyring(FName Id, const FVector& At)
{
	AReelProp* P = SpawnProp(Id, FReelText(TEXT("钥匙串"), TEXT("Keyring")), At);
	P->AddPart(EReelShape::Cylinder, FVector(0.f, 0.f, 0.f), FVector(7.f, 7.f, 1.2f), ReelColors::Brass, FRotator(90.f, 0.f, 0.f));
	P->AddPart(EReelShape::Box, FVector(-1.5f, 0.f, -6.f), FVector(1.f, 2.2f, 9.f), ReelColors::Brass);
	P->AddPart(EReelShape::Box, FVector(1.5f, 0.f, -5.f), FVector(1.f, 2.2f, 8.f), FLinearColor(0.75f, 0.75f, 0.78f));
	P->AddPart(EReelShape::Sphere, FVector(-1.5f, 0.f, -1.5f), FVector(4.f, 1.2f, 4.f), ReelColors::Brass);
	P->AddPart(EReelShape::Sphere, FVector(1.5f, 0.f, -1.0f), FVector(4.f, 1.2f, 4.f), FLinearColor(0.75f, 0.75f, 0.78f));
	return P;
}

AReelProp* AReelGameMode::SpawnSingleKey(FName Id, const FVector& At)
{
	// 一把旧钥匙：钥匙环朝上露在壶口
	AReelProp* P = SpawnProp(Id, FReelText(TEXT("旧钥匙"), TEXT("Old key")), At);
	P->AddPart(EReelShape::Cylinder, FVector(0.f, 0.f, 3.f), FVector(6.f, 6.f, 1.2f), ReelColors::Brass, FRotator(90.f, 0.f, 0.f));
	P->AddPart(EReelShape::Box, FVector(0.f, 0.f, -2.f), FVector(1.2f, 1.8f, 7.f), ReelColors::Brass);
	return P;
}

AReelProp* AReelGameMode::SpawnJar(FName Id, const FVector& Base, bool bLidOn)
{
	AReelProp* P = SpawnProp(Id, FReelText(TEXT("青花瓷壶"), TEXT("Blue-and-white porcelain jar")), Base);
	P->AddPart(EReelShape::Cylinder, FVector(0.f, 0.f, 12.f), FVector(20.f, 20.f, 24.f), ReelColors::Porcelain);
	P->AddPart(EReelShape::Cylinder, FVector(0.f, 0.f, 13.f), FVector(21.f, 21.f, 5.f), ReelColors::Cobalt);
	P->AddPart(EReelShape::Cylinder, FVector(0.f, 0.f, 4.f), FVector(20.5f, 20.5f, 2.f), ReelColors::Cobalt);
	P->AddPart(EReelShape::Sphere, FVector(0.f, 0.f, 24.f), FVector(20.f, 20.f, 10.f), ReelColors::Porcelain);
	P->AddPart(EReelShape::Cylinder, FVector(0.f, 0.f, 30.f), FVector(11.f, 11.f, 6.f), ReelColors::Porcelain);
	if (bLidOn)
	{
		P->AddPart(EReelShape::Cylinder, FVector(0.f, 0.f, 34.f), FVector(13.f, 13.f, 2.5f), ReelColors::Porcelain);
		P->AddPart(EReelShape::Cylinder, FVector(0.f, 0.f, 34.2f), FVector(13.5f, 13.5f, 1.f), ReelColors::Cobalt);
		P->AddPart(EReelShape::Sphere, FVector(0.f, 0.f, 37.f), FVector(4.5f, 4.5f, 4.5f), ReelColors::Cobalt);
	}
	else
	{
		// 敞开的壶口
		P->AddPart(EReelShape::Cylinder, FVector(0.f, 0.f, 33.1f), FVector(8.f, 8.f, 0.4f), FLinearColor(0.05f, 0.05f, 0.08f));
	}
	return P;
}

AReelProp* AReelGameMode::SpawnLid(FName Id, const FVector& Base)
{
	AReelProp* P = SpawnProp(Id, FReelText(TEXT("壶盖"), TEXT("Jar lid")), Base);
	P->AddPart(EReelShape::Cylinder, FVector(0.f, 0.f, 1.25f), FVector(13.f, 13.f, 2.5f), ReelColors::Porcelain);
	P->AddPart(EReelShape::Cylinder, FVector(0.f, 0.f, 1.5f), FVector(13.5f, 13.5f, 1.f), ReelColors::Cobalt);
	P->AddPart(EReelShape::Sphere, FVector(0.f, 0.f, 4.f), FVector(4.5f, 4.5f, 4.5f), ReelColors::Cobalt);
	return P;
}

AReelProp* AReelGameMode::SpawnShoes(FName Id, const FVector& Base, bool bLeather)
{
	AReelProp* P = SpawnProp(Id, bLeather ? FReelText(TEXT("皮鞋"), TEXT("Leather shoes")) : FReelText(TEXT("拖鞋"), TEXT("Slippers")), Base);
	const FLinearColor C = bLeather ? FLinearColor(0.035f, 0.03f, 0.028f) : FLinearColor(0.75f, 0.45f, 0.50f);
	const FVector Size = bLeather ? FVector(28.f, 10.f, 8.f) : FVector(20.f, 8.f, 4.f);
	for (float Y : { -7.f, 7.f })
	{
		P->AddPart(EReelShape::Box, FVector(0.f, Y, Size.Z * 0.5f), Size, C);
		if (bLeather)
		{
			P->AddPart(EReelShape::Box, FVector(-11.f, Y, 6.f), FVector(8.f, 10.f, 4.f), C);
		}
	}
	return P;
}

// ---------------------------------------------------------------------------
// 人物（简化几何体，但有可辨认的身高、服装、头发与动作）
// ---------------------------------------------------------------------------

AReelProp* AReelGameMode::SpawnFigure(FName Id, EReelFigure Who, EReelPose Pose, const FVector& Feet, float Yaw, FVector* OutRightHand, FVector* OutLeftHand)
{
	struct FDims
	{
		float LegLen, LegT, HipY, TorsoX, TorsoY, TorsoZ, HeadD, ShoulderY, ArmLen, ArmT;
		FLinearColor Top, Bottom, Hair;
		const TCHAR* Name;
	};
	FDims D;
	switch (Who)
	{
	case EReelFigure::Father:
		D = { 86.f, 15.f, 10.f, 24.f, 42.f, 60.f, 25.f, 25.f, 62.f, 10.f,
			FLinearColor(0.13f, 0.17f, 0.30f), FLinearColor(0.22f, 0.22f, 0.24f), FLinearColor(0.10f, 0.08f, 0.07f), TEXT("父亲") };
		break;
	case EReelFigure::Daughter:
		D = { 76.f, 11.f, 8.f, 20.f, 33.f, 44.f, 22.f, 19.f, 56.f, 8.f,
			FLinearColor(0.75f, 0.30f, 0.36f), FLinearColor(0.75f, 0.30f, 0.36f), FLinearColor(0.32f, 0.18f, 0.08f), TEXT("女儿") };
		break;
	default:
		D = { 46.f, 10.f, 6.f, 17.f, 26.f, 34.f, 21.f, 15.f, 34.f, 7.f,
			FLinearColor(0.95f, 0.72f, 0.15f), FLinearColor(0.15f, 0.27f, 0.58f), FLinearColor(0.25f, 0.15f, 0.07f), TEXT("儿子") };
		break;
	}

	const float Lift = Pose == EReelPose::Jump ? 24.f : 0.f;
	float Lean = 0.f;
	if (Pose == EReelPose::Hug) { Lean = 30.f; }
	else if (Pose == EReelPose::LeanHold) { Lean = 16.f; }
	else if (Pose == EReelPose::LidOverJar) { Lean = 14.f; }

	const TCHAR* NameEn = Who == EReelFigure::Father ? TEXT("Father") : (Who == EReelFigure::Daughter ? TEXT("Daughter") : TEXT("Son"));
	AReelProp* P = SpawnProp(Id, FReelText(D.Name, NameEn), Feet, FRotator(0.f, Yaw, 0.f));
	P->bFigure = true;
	P->bScanTarget = false;
	const float HipZ = D.LegLen + Lift;

	// 腿
	for (const float S : { -1.f, 1.f })
	{
		float LegPitch = 0.f;
		if (Pose == EReelPose::Walk || Pose == EReelPose::WalkHold) { LegPitch = 16.f * S; }
		if (Pose == EReelPose::Jump) { LegPitch = -12.f; }
		P->AddLimb(FVector(0.f, S * D.HipY, HipZ), LegPitch, 0.f, D.LegLen, D.LegT, D.Bottom);
	}
	if (Who == EReelFigure::Daughter)
	{
		P->AddPart(EReelShape::Box, FVector(0.f, 0.f, HipZ - 10.f), FVector(32.f, 38.f, 44.f), D.Bottom);
	}

	// 上半身：绕髋部前倾
	const FRotator LeanRot(-Lean, 0.f, 0.f);
	auto Up = [&](const FVector& Rel) { return FVector(0.f, 0.f, HipZ) + LeanRot.RotateVector(Rel); };

	P->AddPart(EReelShape::Box, Up(FVector(0.f, 0.f, D.TorsoZ * 0.5f)), FVector(D.TorsoX, D.TorsoY, D.TorsoZ), D.Top, LeanRot);
	if (Who == EReelFigure::Father)
	{
		// 衬衫领口 + 领带，让父亲更容易辨认
		P->AddPart(EReelShape::Box, Up(FVector(D.TorsoX * 0.5f, 0.f, D.TorsoZ - 10.f)), FVector(1.f, 12.f, 18.f), FLinearColor(0.9f, 0.9f, 0.88f), LeanRot);
		P->AddPart(EReelShape::Box, Up(FVector(D.TorsoX * 0.5f + 0.6f, 0.f, D.TorsoZ - 14.f)), FVector(1.f, 4.f, 20.f), FLinearColor(0.55f, 0.08f, 0.08f), LeanRot);
	}
	const FVector Head = Up(FVector(0.f, 0.f, D.TorsoZ + D.HeadD * 0.58f));
	P->AddPart(EReelShape::Sphere, Head, FVector(D.HeadD, D.HeadD * 0.92f, D.HeadD * 1.05f), ReelColors::Skin);
	P->AddPart(EReelShape::Box, Head + LeanRot.RotateVector(FVector(D.HeadD * 0.48f, 0.f, -1.f)), FVector(4.f, 3.5f, 5.f), ReelColors::Skin * 0.85f, LeanRot);
	// 头发
	P->AddPart(EReelShape::Sphere, Head + LeanRot.RotateVector(FVector(-D.HeadD * 0.12f, 0.f, D.HeadD * 0.22f)), FVector(D.HeadD * 0.95f, D.HeadD * 0.98f, D.HeadD * 0.65f), D.Hair, LeanRot);
	if (Who == EReelFigure::Daughter)
	{
		P->AddPart(EReelShape::Box, Head + LeanRot.RotateVector(FVector(-D.HeadD * 0.38f, 0.f, -D.HeadD * 0.55f)), FVector(7.f, D.HeadD * 1.0f, D.HeadD * 1.5f), D.Hair, LeanRot);
	}
	if (Who == EReelFigure::Father)
	{
		// 眼镜
		P->AddPart(EReelShape::Box, Head + LeanRot.RotateVector(FVector(D.HeadD * 0.47f, 0.f, 3.f)), FVector(1.f, 14.f, 2.5f), FLinearColor(0.05f, 0.05f, 0.05f), LeanRot);
	}

	// 手臂：(Pitch, Yaw)，Pitch 0 = 下垂，90 = 水平向前，180 = 向上
	float RP = 8.f, RY = 6.f, LP = 8.f, LY = -6.f;
	switch (Pose)
	{
	case EReelPose::HoldFront:  RP = 70.f; RY = -20.f; LP = 70.f; LY = 20.f; break;
	case EReelPose::HoldRight:  RP = 62.f; RY = 0.f; break;
	case EReelPose::Surprise:   RP = 145.f; RY = 45.f; LP = 145.f; LY = -45.f; break;
	case EReelPose::LeanHold:   RP = 74.f; RY = -18.f; LP = 74.f; LY = 18.f; break;
	case EReelPose::Jump:       RP = 160.f; RY = 20.f; LP = 165.f; LY = -25.f; break;
	case EReelPose::Hug:        RP = 82.f; RY = 32.f; LP = 82.f; LY = -32.f; break;
	case EReelPose::HugKid:     RP = 95.f; RY = -8.f; LP = 95.f; LY = 8.f; break;
	case EReelPose::LidOverJar: RP = 72.f; RY = -6.f; break;
	case EReelPose::GiveFlower: RP = 88.f; RY = 12.f; LP = 66.f; LY = 26.f; break;
	case EReelPose::Reach:      RP = 92.f; RY = -12.f; LP = 80.f; LY = 10.f; break;
	case EReelPose::Walk:       RP = -18.f; RY = 0.f; LP = 22.f; LY = 0.f; break;
	case EReelPose::WalkHold:   RP = 70.f; RY = -20.f; LP = 70.f; LY = 20.f; break;
	default: break;
	}
	const FVector ShoulderR = Up(FVector(0.f, D.ShoulderY, D.TorsoZ - 5.f));
	const FVector ShoulderL = Up(FVector(0.f, -D.ShoulderY, D.TorsoZ - 5.f));
	const FVector HandR = P->AddLimb(ShoulderR, RP, RY, D.ArmLen, D.ArmT, D.Top);
	const FVector HandL = P->AddLimb(ShoulderL, LP, LY, D.ArmLen, D.ArmT, D.Top);
	P->AddPart(EReelShape::Sphere, HandR, FVector(D.ArmT * 1.1f), ReelColors::Skin);
	P->AddPart(EReelShape::Sphere, HandL, FVector(D.ArmT * 1.1f), ReelColors::Skin);

	if (OutRightHand) { *OutRightHand = P->GetActorTransform().TransformPosition(HandR); }
	if (OutLeftHand) { *OutLeftHand = P->GetActorTransform().TransformPosition(HandL); }
	return P;
}

// ---------------------------------------------------------------------------
// 可玩世界
// ---------------------------------------------------------------------------

void AReelGameMode::BuildWorld()
{
	const FVector O = FVector::ZeroVector;
	BuildRoom(O, false, false, true);

	// 现实：鞋柜上的委托信、旧胶卷，以及从第一秒就在的青花瓷壶（钥匙一直在壶里——知识锁）
	{
		AReelProp* Letter = SpawnProp(Id_Letter, FReelText(TEXT("Alisa 的委托信"), TEXT("Alisa's letter")), OnCabinet(O, -45.f, -4.f), FRotator(0.f, -8.f, 0.f));
		Letter->AddPart(EReelShape::Box, FVector(0.f, 0.f, 0.8f), FVector(30.f, 22.f, 1.6f), ReelColors::Paper);
		Letter->AddPart(EReelShape::Box, FVector(0.f, 0.f, 1.8f), FVector(7.f, 7.f, 0.6f), FLinearColor(0.6f, 0.08f, 0.08f));
		Letter->Layer = EReelLayer::RealityOnly;
		Letter->bInteractable = true;

		AReelProp* Reel = SpawnProp(Id_Reel, FReelText(TEXT("陈旧的胶卷"), TEXT("Old film reel")), OnCabinet(O, -8.f, 2.f));
		Reel->AddPart(EReelShape::Cylinder, FVector(0.f, 0.f, 3.f), FVector(20.f, 20.f, 6.f), ReelColors::Film);
		Reel->AddPart(EReelShape::Cylinder, FVector(0.f, 0.f, 6.5f), FVector(7.f, 7.f, 1.f), FLinearColor(0.6f, 0.6f, 0.62f));
		Reel->AddPart(EReelShape::Box, FVector(12.f, 0.f, 0.6f), FVector(16.f, 3.5f, 0.4f), FLinearColor(0.35f, 0.25f, 0.15f));
		Reel->Layer = EReelLayer::RealityOnly;
		Reel->bScanTarget = true;
		Reel->bInteractable = true;
		Reel->ClueId = TEXT("Reel");

		// 盖着盖子的瓷壶（钥匙在里面）
		AReelProp* Jar = SpawnJar(Id_Jar, OnCabinet(O, 40.f), true);
		Jar->Layer = EReelLayer::RealityOnly;
		Jar->bInteractable = true;
		Jar->bScanTarget = true;
		Jar->ClueId = TEXT("Jar");
		// 掀开后的样子：敞口瓷壶 + 放在一旁的壶盖 + 壶口露出的旧钥匙
		AReelProp* JarOpen = SpawnJar(Id_JarOpen, OnCabinet(O, 40.f), false);
		JarOpen->Layer = EReelLayer::RealityOnly;
		JarOpen->bEnabled = false;
		JarOpen->bInteractable = true;
		JarOpen->bScanTarget = true;
		JarOpen->ClueId = TEXT("Jar");
		AReelProp* JarLid = SpawnLid(Id_JarLid, OnCabinet(O, 61.f, -6.f));
		JarLid->Layer = EReelLayer::RealityOnly;
		JarLid->bEnabled = false;
		AReelProp* RealKey = SpawnSingleKey(Id_RealKey, OnCabinet(O, 40.f) + FVector(0.f, 0.f, 36.f));
		RealKey->Layer = EReelLayer::RealityOnly;
		RealKey->bEnabled = false;
		RealKey->bInteractable = true;
	}

	// 第四帧（缺失帧）的历史重构布景：在玄关的历史层中
	BuildReconstruction(false);

	// 粘贴后的历史覆盖（第五帧状态）：盖好的瓷壶 + 父亲的皮鞋（只是历史的呈现，不会产生第二把钥匙）
	{
		AReelProp* Jar = SpawnJar(Id_OverlayJar, OnCabinet(O, 40.f), true);
		Jar->Layer = EReelLayer::RealityOnly;
		Jar->bEnabled = false;
		Jar->bInteractable = true;
		AReelProp* Shoes = SpawnShoes(Id_OverlayShoes, O + CabinetLocal + FVector(28.f, -2.f, 44.f), true);
		Shoes->Layer = EReelLayer::RealityOnly;
		Shoes->bEnabled = false;
		Shoes->bInteractable = true;
		Shoes->DisplayName = FReelText(TEXT("父亲的皮鞋（历史）"), TEXT("Father's leather shoes (history)"));
	}

	// 后处理：现实（柔和怀旧）、侦查摄影机、冻结历史（黑白 + 颗粒）
	BaseVolume = GetWorld()->SpawnActor<APostProcessVolume>(APostProcessVolume::StaticClass(), FTransform::Identity);
	BaseVolume->bUnbound = true;
	BaseVolume->Priority = 0.f;
	BaseVolume->Settings.bOverride_ColorSaturation = true;
	BaseVolume->Settings.ColorSaturation = FVector4(0.85f, 0.85f, 0.85f, 1.f);
	BaseVolume->Settings.bOverride_ColorGain = true;
	BaseVolume->Settings.ColorGain = FVector4(1.05f, 1.0f, 0.92f, 1.f);
	BaseVolume->Settings.bOverride_VignetteIntensity = true;
	BaseVolume->Settings.VignetteIntensity = 0.45f;

	ScanVolume = GetWorld()->SpawnActor<APostProcessVolume>(APostProcessVolume::StaticClass(), FTransform::Identity);
	ScanVolume->bUnbound = true;
	ScanVolume->Priority = 1.f;   // 低于冻结历史：在历史中使用摄影机时仍保持黑白
	ScanVolume->BlendWeight = 0.f;
	ScanVolume->Settings.bOverride_ColorSaturation = true;
	ScanVolume->Settings.ColorSaturation = FVector4(0.7f, 0.7f, 0.7f, 1.f);
	ScanVolume->Settings.bOverride_ColorGain = true;
	ScanVolume->Settings.ColorGain = FVector4(0.92f, 1.0f, 1.0f, 1.f);
	ScanVolume->Settings.bOverride_VignetteIntensity = true;
	ScanVolume->Settings.VignetteIntensity = 0.8f;

	HistoryVolume = GetWorld()->SpawnActor<APostProcessVolume>(APostProcessVolume::StaticClass(), FTransform::Identity);
	HistoryVolume->bUnbound = true;
	HistoryVolume->Priority = 2.f;
	HistoryVolume->BlendWeight = 0.f;
	HistoryVolume->Settings.bOverride_ColorSaturation = true;
	HistoryVolume->Settings.ColorSaturation = FVector4(0.f, 0.f, 0.f, 1.f);
	HistoryVolume->Settings.bOverride_ColorGain = true;
	HistoryVolume->Settings.ColorGain = FVector4(0.95f, 0.97f, 1.03f, 1.f);
	HistoryVolume->Settings.bOverride_VignetteIntensity = true;
	HistoryVolume->Settings.VignetteIntensity = 0.9f;
	HistoryVolume->Settings.bOverride_FilmGrainIntensity = true;
	HistoryVolume->Settings.FilmGrainIntensity = 0.6f;

	TextureMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/Widget3DPassThrough_Opaque.Widget3DPassThrough_Opaque"));

	BuildFrames();

	// 在玩家出生前就隐藏仅属于历史 / 未启用的物体并关闭其碰撞，避免出生时被挤开
	RefreshPresence();
}

void AReelGameMode::BuildReconstruction(bool bFinalPose)
{
	for (FName Id : { Id_Father, Id_Daughter, Id_Son, Id_HistKeys, Id_Cake, Id_Flowers, Id_HistJar, Id_HistLid })
	{
		DestroyProp(Id);
	}
	const FVector O = FVector::ZeroVector;
	TArray<AReelProp*> Spawned;

	AReelProp* Jar = SpawnJar(Id_HistJar, OnCabinet(O, 40.f), false);
	Jar->bScanTarget = true;
	Jar->bInteractable = true;
	Jar->ClueId = TEXT("Jar");
	Spawned.Add(Jar);

	if (!bFinalPose)
	{
		// 第三帧之后的瞬间：父亲还抱着两个孩子，钥匙仍在父亲手里；蛋糕与花暂放在鞋柜上，壶盖在一旁
		FVector HandR;
		Spawned.Add(SpawnFigure(Id_Father, EReelFigure::Father, EReelPose::Hug, O + FVector(140.f, 5.f, 0.f), 0.f, &HandR));
		Spawned.Add(SpawnFigure(Id_Daughter, EReelFigure::Daughter, EReelPose::HugKid, O + FVector(196.f, -30.f, 0.f), 180.f));
		Spawned.Add(SpawnFigure(Id_Son, EReelFigure::Son, EReelPose::HugKid, O + FVector(190.f, 30.f, 0.f), 180.f));
		AReelProp* Keys = SpawnKeyring(Id_HistKeys, HandR + FVector(0.f, 0.f, -5.f));
		Keys->DisplayName = FReelText(TEXT("父亲手中的钥匙"), TEXT("The keys in Father's hand"));
		Keys->bScanTarget = true;
		Keys->bInteractable = true;
		Keys->ClueId = TEXT("Keys");
		Spawned.Add(Keys);
		AReelProp* Cake = SpawnCake(Id_Cake, OnCabinet(O, -42.f));
		AReelProp* Flowers = SpawnFlowers(Id_Flowers, OnCabinet(O, -10.f, 4.f) + FVector(0.f, 0.f, 4.f));
		Flowers->SetActorRotation(FRotator(0.f, 20.f, 85.f));
		AReelProp* Lid = SpawnLid(Id_HistLid, OnCabinet(O, 61.f, -4.f));
		for (AReelProp* P : { Cake, Flowers, Lid })
		{
			P->bScanTarget = true;
			P->bInteractable = true;
			Spawned.Add(P);
		}
		Cake->ClueId = TEXT("Cake");
		Flowers->ClueId = TEXT("Flowers");
		Lid->ClueId = TEXT("Lid");
	}
	else
	{
		// 第四帧定格：父亲在鞋柜前，手持壶盖正要盖上；女儿拿起蛋糕与花，准备把花递给弟弟
		FVector FatherHand, DaughterR, DaughterL;
		Spawned.Add(SpawnFigure(Id_Father, EReelFigure::Father, EReelPose::LidOverJar, O + CabinetLocal + FVector(40.f, -70.f, 0.f), 90.f, &FatherHand));
		Spawned.Add(SpawnFigure(Id_Daughter, EReelFigure::Daughter, EReelPose::GiveFlower, O + FVector(170.f, 30.f, 0.f), -60.f, &DaughterR, &DaughterL));
		Spawned.Add(SpawnFigure(Id_Son, EReelFigure::Son, EReelPose::Reach, O + FVector(205.f, -40.f, 0.f), 120.f));
		Spawned.Add(SpawnLid(Id_HistLid, FatherHand + FVector(0.f, 0.f, -4.f)));
		Spawned.Add(SpawnCake(Id_Cake, DaughterL + FVector(0.f, 0.f, -9.f)));
		Spawned.Add(SpawnFlowers(Id_Flowers, DaughterR + FVector(0.f, 0.f, -2.f)));
		for (AReelProp* P : Spawned)
		{
			P->IgnorePawnCollision();
		}
	}
	for (AReelProp* P : Spawned)
	{
		P->Layer = EReelLayer::HistoryOnly;
	}
	RefreshPresence();
}

// ---------------------------------------------------------------------------
// 五帧胶卷：每一帧是一个独立布景，由固定、略微倾斜的旧摄影机拍下；
// 同一个布景也是玩家进入该帧时所处的冻结历史（只能观察和扫描，不能修改）
// ---------------------------------------------------------------------------

void AReelGameMode::BuildFrames()
{
	for (int32 i = 0; i < 5; ++i)
	{
		const FVector O = FrameOrigin(i);
		const bool bFrontOpen = (i == 1);
		const bool bLivingOpen = (i >= 3);
		FRoomRefs Room = BuildRoom(O, bFrontOpen, bLivingOpen, false);
		BuildFrameContent(i, O, Room);
		SetupFrameCapture(i, O);
	}
}

void AReelGameMode::BuildFrameContent(int32 Index, const FVector& O, FRoomRefs& Room)
{
	FVector R, L;
	// 完整帧中可扫描的独立物品（人物本身不可扫描）
	auto Item = [this, Index](AReelProp* P, const TCHAR* What, const TCHAR* Clue) -> AReelProp*
	{
		const FName Id = FrameId(Index, What);
		P->PropId = Id;
		PropById.Add(Id, P);
		P->bScanTarget = true;
		P->bInteractable = true;
		P->ClueId = Clue;
		return P;
	};
	switch (Index)
	{
	case 0: // 第一帧：姐弟准备迎接父亲——姐姐捧着蛋糕，弟弟拿着花，客厅门关着，壶盖放在瓷壶旁
	{
		SpawnFigure(NAME_None, EReelFigure::Daughter, EReelPose::HoldFront, O + FVector(190.f, -30.f, 0.f), 180.f, &R, &L);
		Item(SpawnCake(NAME_None, (R + L) * 0.5f + FVector(0.f, 0.f, -9.f)), TEXT("Cake"), TEXT("Cake"));
		SpawnFigure(NAME_None, EReelFigure::Son, EReelPose::HoldRight, O + FVector(195.f, 35.f, 0.f), 180.f, &R);
		Item(SpawnFlowers(NAME_None, R), TEXT("Flowers"), TEXT("Flowers"));
		Item(SpawnJar(NAME_None, OnCabinet(O, 40.f), false), TEXT("Jar"), TEXT("Jar"));
		Item(SpawnLid(NAME_None, OnCabinet(O, 61.f, -4.f)), TEXT("Lid"), TEXT("Lid"));
		break;
	}
	case 1: // 第二帧：父亲推开大门回家，手里拿着两把钥匙；姐姐捧着蛋糕迎接，弟弟兴奋地跳起来
	{
		SpawnFigure(NAME_None, EReelFigure::Father, EReelPose::Surprise, O + FVector(30.f, 0.f, 0.f), 0.f, &R);
		AReelProp* Keys = Item(SpawnKeyring(NAME_None, R + FVector(0.f, 0.f, -4.f)), TEXT("Keys"), TEXT("Keys"));
		Keys->DisplayName = FReelText(TEXT("父亲手中的钥匙"), TEXT("The keys in Father's hand"));
		SpawnFigure(NAME_None, EReelFigure::Daughter, EReelPose::LeanHold, O + FVector(198.f, -30.f, 0.f), 180.f, &R, &L);
		Item(SpawnCake(NAME_None, (R + L) * 0.5f + FVector(0.f, 0.f, -9.f)), TEXT("Cake"), TEXT("Cake"));
		SpawnFigure(NAME_None, EReelFigure::Son, EReelPose::Jump, O + FVector(200.f, 38.f, 0.f), 180.f, &R);
		Item(SpawnFlowers(NAME_None, R), TEXT("Flowers"), TEXT("Flowers"));
		Item(SpawnJar(NAME_None, OnCabinet(O, 40.f), false), TEXT("Jar"), TEXT("Jar"));
		Item(SpawnLid(NAME_None, OnCabinet(O, 61.f, -4.f)), TEXT("Lid"), TEXT("Lid"));
		break;
	}
	case 2: // 第三帧：拥抱。钥匙仍在父亲手里，蛋糕与花暂放在鞋柜上，壶盖仍在一旁
	{
		SpawnFigure(NAME_None, EReelFigure::Father, EReelPose::Hug, O + FVector(140.f, 5.f, 0.f), 0.f, &R);
		AReelProp* Keys = Item(SpawnKeyring(NAME_None, R + FVector(0.f, 0.f, -5.f)), TEXT("Keys"), TEXT("Keys"));
		Keys->DisplayName = FReelText(TEXT("父亲手中的钥匙"), TEXT("The keys in Father's hand"));
		SpawnFigure(NAME_None, EReelFigure::Daughter, EReelPose::HugKid, O + FVector(196.f, -30.f, 0.f), 180.f);
		SpawnFigure(NAME_None, EReelFigure::Son, EReelPose::HugKid, O + FVector(190.f, 30.f, 0.f), 180.f);
		Item(SpawnCake(NAME_None, OnCabinet(O, -42.f)), TEXT("Cake"), TEXT("Cake"));
		AReelProp* Flowers = Item(SpawnFlowers(NAME_None, OnCabinet(O, -10.f, 4.f) + FVector(0.f, 0.f, 4.f)), TEXT("Flowers"), TEXT("Flowers"));
		Flowers->SetActorRotation(FRotator(0.f, 20.f, 85.f));
		Item(SpawnJar(NAME_None, OnCabinet(O, 40.f), false), TEXT("Jar"), TEXT("Jar"));
		Item(SpawnLid(NAME_None, OnCabinet(O, 61.f, -4.f)), TEXT("Lid"), TEXT("Lid"));
		break;
	}
	case 3: // 第四帧（修复后）：客厅门已开，钥匙已放进瓷壶，父亲正要盖上壶盖；姐姐把花递给弟弟
	{
		SpawnFigure(NAME_None, EReelFigure::Father, EReelPose::LidOverJar, O + CabinetLocal + FVector(40.f, -70.f, 0.f), 90.f, &R);
		Item(SpawnLid(NAME_None, R + FVector(0.f, 0.f, -4.f)), TEXT("Lid"), TEXT("Lid"));
		SpawnFigure(NAME_None, EReelFigure::Daughter, EReelPose::GiveFlower, O + FVector(170.f, 30.f, 0.f), -60.f, &R, &L);
		Item(SpawnCake(NAME_None, L + FVector(0.f, 0.f, -9.f)), TEXT("Cake"), TEXT("Cake"));
		Item(SpawnFlowers(NAME_None, R + FVector(0.f, 0.f, -2.f)), TEXT("Flowers"), TEXT("Flowers"));
		SpawnFigure(NAME_None, EReelFigure::Son, EReelPose::Reach, O + FVector(205.f, -40.f, 0.f), 120.f);
		Item(SpawnJar(NAME_None, OnCabinet(O, 40.f), false), TEXT("Jar"), TEXT("Jar"));
		break;
	}
	case 4: // 第五帧：一家人走进客厅。父亲手里没有钥匙，瓷壶盖上了，鞋柜里多了父亲的皮鞋
	{
		SpawnFigure(NAME_None, EReelFigure::Father, EReelPose::Walk, O + FVector(262.f, -150.f, 0.f), -90.f);
		SpawnFigure(NAME_None, EReelFigure::Daughter, EReelPose::WalkHold, O + FVector(222.f, -100.f, 0.f), -90.f, &R, &L);
		Item(SpawnCake(NAME_None, (R + L) * 0.5f + FVector(0.f, 0.f, -9.f)), TEXT("Cake"), TEXT("Cake"));
		SpawnFigure(NAME_None, EReelFigure::Son, EReelPose::HoldRight, O + FVector(305.f, -105.f, 0.f), -90.f, &R);
		Item(SpawnFlowers(NAME_None, R), TEXT("Flowers"), TEXT("Flowers"));
		AReelProp* Jar = Item(SpawnJar(NAME_None, OnCabinet(O, 40.f), true), TEXT("Jar"), TEXT("JarClosed"));
		AReelProp* Shoes = Item(SpawnShoes(NAME_None, O + CabinetLocal + FVector(28.f, -2.f, 44.f), true), TEXT("Shoes"), TEXT("Shoes"));
		Shoes->DisplayName = FReelText(TEXT("父亲的皮鞋"), TEXT("Father's leather shoes"));

		// 计算“鞋柜 + 瓷壶 + 皮鞋”在第五帧画面中的区域，作为裁剪目标
		FBox Box = Room.Cabinet->GetVisualBounds();
		Box += Jar->GetVisualBounds();
		Box += Shoes->GetVisualBounds();
		const FVector CamLoc = O + RecorderLocal;
		FRotator CamRot = (O + RecorderTarget - CamLoc).Rotation();
		CamRot.Roll = RecorderRoll;
		const FTransform CamT(CamRot, CamLoc);
		const float TanHalf = FMath::Tan(FMath::DegreesToRadians(RecorderFOV * 0.5f));
		const float Aspect = 16.f / 9.f;
		FBox2D Rect(ForceInit);
		for (int32 c = 0; c < 8; ++c)
		{
			const FVector Corner((c & 1) ? Box.Max.X : Box.Min.X, (c & 2) ? Box.Max.Y : Box.Min.Y, (c & 4) ? Box.Max.Z : Box.Min.Z);
			const FVector Local = CamT.InverseTransformPosition(Corner);
			if (Local.X > 1.f)
			{
				const float U = 0.5f + 0.5f * (Local.Y / Local.X) / TanHalf;
				const float V = 0.5f - 0.5f * (Local.Z / Local.X) * Aspect / TanHalf;
				Rect += FVector2D(U, V);
			}
		}
		Rect = Rect.ExpandBy(0.012f);
		Rect.Min.X = FMath::Clamp(Rect.Min.X, 0.0, 1.0);
		Rect.Min.Y = FMath::Clamp(Rect.Min.Y, 0.0, 1.0);
		Rect.Max.X = FMath::Clamp(Rect.Max.X, 0.0, 1.0);
		Rect.Max.Y = FMath::Clamp(Rect.Max.Y, 0.0, 1.0);
		CropNorm = Rect;
		UE_LOG(LogTemp, Display, TEXT("[Reel01] Frame5 crop region (normalized) = %s"), *CropNorm.ToString());
		break;
	}
	default:
		break;
	}
}

void AReelGameMode::SetupFrameCapture(int32 Index, const FVector& O)
{
	UTextureRenderTarget2D* RT = NewObject<UTextureRenderTarget2D>(this);
	RT->RenderTargetFormat = RTF_RGBA8;
	RT->ClearColor = FLinearColor::Black;
	RT->InitAutoFormat(960, 540);
	RT->UpdateResourceImmediate(true);
	FrameTargets.Add(RT);

	const FVector CamLoc = O + RecorderLocal;
	FRotator CamRot = (O + RecorderTarget - CamLoc).Rotation();
	CamRot.Roll = RecorderRoll;

	ASceneCapture2D* Capture = GetWorld()->SpawnActor<ASceneCapture2D>(ASceneCapture2D::StaticClass(), CamLoc, CamRot);
	USceneCaptureComponent2D* Comp = Capture->GetCaptureComponent2D();
	Comp->TextureTarget = RT;
	Comp->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
	Comp->FOVAngle = RecorderFOV;
	Comp->bCaptureEveryFrame = false;
	Comp->bCaptureOnMovement = false;
	Comp->bAlwaysPersistRenderingState = true;
	Comp->PostProcessBlendWeight = 1.f;
	FPostProcessSettings& PP = Comp->PostProcessSettings;
	PP.bOverride_ColorSaturation = true;
	PP.ColorSaturation = FVector4(0.55f, 0.55f, 0.55f, 1.f);
	PP.bOverride_ColorGain = true;
	PP.ColorGain = FVector4(1.10f, 1.0f, 0.82f, 1.f);
	PP.bOverride_VignetteIntensity = true;
	PP.VignetteIntensity = 0.7f;
	FrameCaptures.Add(Capture);

	FSlateBrush Brush;
	Brush.SetResourceObject(RT);
	Brush.ImageSize = FVector2D(960.f, 540.f);
	Brush.DrawAs = ESlateBrushDrawType::Image;
	FrameBrushes.Add(Brush);

	if (Index == 3)
	{
		for (int32 r = 0; r < GetTileRows(); ++r)
		{
			for (int32 c = 0; c < GetTileCols(); ++c)
			{
				FSlateBrush Tile = Brush;
				Tile.SetUVRegion(FBox2f(
					FVector2f(float(c) / GetTileCols(), float(r) / GetTileRows()),
					FVector2f(float(c + 1) / GetTileCols(), float(r + 1) / GetTileRows())));
				Frame4Tiles.Add(Tile);
			}
		}
	}
}
