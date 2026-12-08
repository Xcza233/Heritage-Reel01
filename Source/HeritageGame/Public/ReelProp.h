// Reel 01 白盒道具：由引擎基础形状拼装，运行时生成，无需 .uasset。
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ReelText.h"
#include "ReelProp.generated.h"

class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;

UENUM()
enum class EReelShape : uint8
{
	Box,
	Cylinder,
	Sphere
};

/** 道具所属的时间层 */
UENUM()
enum class EReelLayer : uint8
{
	Both,
	RealityOnly,
	HistoryOnly
};

UCLASS()
class HERITAGEGAME_API AReelProp : public AActor
{
	GENERATED_BODY()

public:
	AReelProp();

	virtual void Tick(float DeltaSeconds) override;

	/** 添加一个基础形状部件。SizeCm 为最终尺寸（厘米）。bOnPivot 为 true 时挂在可旋转的 Pivot 上（用于门）。 */
	UStaticMeshComponent* AddPart(EReelShape Shape, const FVector& RelLocation, const FVector& SizeCm,
		const FLinearColor& Color, const FRotator& RelRotation = FRotator::ZeroRotator, bool bOnPivot = false);

	/** 沿方向放置一段“肢体”：从 Start 出发，方向由 (Pitch, Yaw) 决定（Pitch=0 向下，90 向前），返回末端位置 */
	FVector AddLimb(const FVector& Start, float Pitch, float Yaw, float Length, float Thickness, const FLinearColor& Color);

	/** 让玩家可以穿过（仍可被射线检测到） */
	void IgnorePawnCollision();
	/** 完全关闭碰撞与阴影（用于手持物） */
	void MakeHeldVisual();

	void SetHighlighted(bool bInHighlighted);
	bool IsHighlighted() const { return bHighlighted; }

	/** 根据可见性设置显示/隐藏与碰撞 */
	void ApplyPresence(bool bPresent);
	bool IsPresent() const { return bIsPresent; }

	/** 门：设置目标开合角度（度） */
	void SetPivotYaw(float Yaw, bool bInstant);
	float GetPivotYaw() const { return CurrentYaw; }

	/** 历史覆盖的故障闪烁效果 */
	void SetGlitch(bool bInGlitch);

	/** 为某个部件设置贴图材质（用于手持胶片） */
	void SetPartTexture(UStaticMeshComponent* Part, UMaterialInterface* Material, class UTexture* Texture);

	/** 扫描标签/高亮框所用的世界包围盒 */
	FBox GetVisualBounds() const;
	FVector GetLabelLocation() const;

	/** 游戏逻辑 ID */
	FName PropId;

	/** 显示名（中 / 英） */
	FReelText DisplayName;

	/** 扫描后获得的线索 ID（为空表示没有线索） */
	FName ClueId;

	/** 人物（父亲 / 女儿 / 儿子）：永远不是扫描目标，焦点射线会穿过人物去找他们手里的物品 */
	bool bFigure = false;

	EReelLayer Layer = EReelLayer::Both;

	/** 被游戏逻辑启用（例如被拾取后为 false） */
	bool bEnabled = true;

	/** 可以按 E / F 交互 */
	bool bInteractable = false;
	/** 侦查摄影机的扫描目标（Tab 时黄色高亮，按 E 扫描） */
	bool bScanTarget = false;
	bool bScanned = false;

	UPROPERTY()
	TObjectPtr<USceneComponent> Root;

	UPROPERTY()
	TObjectPtr<USceneComponent> Pivot;

private:
	UPROPERTY()
	TObjectPtr<UStaticMesh> CubeMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> CylinderMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> SphereMesh;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> BaseMaterial;

	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> PartMaterials;

	TArray<FLinearColor> PartColors;

	void ApplyColors(const FLinearColor* Override);

	bool bHighlighted = false;
	bool bIsPresent = true;
	bool bGlitch = false;
	float GlitchClock = 0.f;
	int32 GlitchState = 0;
	float CurrentYaw = 0.f;
	float TargetYaw = 0.f;
};
