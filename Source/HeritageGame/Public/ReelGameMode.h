// Reel 01 — The Birthday Surprise / 生日惊喜（v0.2：知识锁 + 自由探索）
// 游戏模式：运行时生成场景、五帧胶卷（SceneCapture + 每帧一个可进入的冻结布景）、Archive 四分区、笔记存档、中英切换。
// 设计原则：答案从第一秒就存在（钥匙一直在现实的青花瓷壶里），玩家缺少的是知识，不是任务进度。
// HUD（SReelOverlay）只读取这里的状态进行绘制；所有按键由角色转发到 HandleKey。
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Styling/SlateBrush.h"
#include "ReelText.h"
#include "ReelGameMode.generated.h"

class AReelProp;
class APointLight;
class APostProcessVolume;
class APlayerStart;
class ASceneCapture2D;
class UTextureRenderTarget2D;
class UMaterialInterface;

/** Archive 外层分区 */
UENUM()
enum class EReelArchiveTab : uint8
{
	Clues,
	Map,
	Reels,
	Notes
};

/** 人物：父亲 / 女儿 / 儿子 */
enum class EReelFigure : uint8 { Father, Daughter, Son };

/** 人物姿势 */
enum class EReelPose : uint8
{
	Stand,
	HoldFront,     // 双手捧在胸前（蛋糕）
	HoldRight,     // 右手拿东西（花 / 钥匙）
	Surprise,      // 惊讶，双手抬起
	LeanHold,      // 前倾 + 捧着
	Jump,          // 跳起，双手举高
	Hug,           // 俯身张开双臂
	HugKid,        // 孩子向前抱
	LidOverJar,    // 右手持壶盖在壶口上方
	GiveFlower,    // 左手捧蛋糕，右手把花递出
	Reach,         // 伸手去接
	Walk,          // 走路
	WalkHold       // 走路并捧着东西
};

struct FReelClue
{
	FReelText Title;
	FReelText Body;
};

/** Archive 胶卷浏览器布局（视口像素坐标），HUD 绘制与鼠标点击共用 */
struct FReelArchiveLayout
{
	FBox2D Frame;
	FBox2D LeftPeek;
	FBox2D RightPeek;
	FBox2D Strip;
	FBox2D LeftArrow;
	FBox2D RightArrow;
	FBox2D CropRect;
};

/** Archive 外层布局（视口像素坐标） */
struct FReelArchiveShell
{
	FBox2D Nav[4];
	FBox2D Content;
	FBox2D ReelCard;
	FBox2D NotesBox;
};

UCLASS()
class HERITAGEGAME_API AReelGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AReelGameMode();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	/** 始终使用玄关自己的出生点，忽略编辑器 “从摄像机位置播放” 生成的 PlayerStartPIE */
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
	virtual bool ShouldSpawnAtStartSpot(AController* Player) override { return false; }
	virtual void StartPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// ---- 输入（角色转发） ----
	void HandleKey(const FKey& Key, bool bPressed);
	bool IsMovementBlocked() const;
	bool IsFocusable(const AReelProp* Prop) const;
	bool IsModalOpen() const { return bLetterOpen || bArchiveOpen || bHelpOpen || bShowEndCard; }

	// ---- HUD 读取 ----
	FString GetPromptText(const AReelProp* Focus) const;
	TArray<FString> GetStatusLines() const;
	TArray<FString> GetContextHints() const;
	TArray<FString> GetBaseHints() const;
	TArray<FString> GetHelpLines() const;
	FReelArchiveLayout ComputeArchiveLayout(const FVector2D& ViewportPx) const;
	FReelArchiveShell ComputeArchiveShell(const FVector2D& ViewportPx) const;
	FVector2D GetViewportPixelSize() const;
	FVector2D GetMousePixel() const;
	const FSlateBrush* GetFrameBrush(int32 Index) const;
	const TArray<FSlateBrush>& GetFrame4Tiles() const { return Frame4Tiles; }
	static int32 GetTileCols() { return 6; }
	static int32 GetTileRows() { return 4; }
	FString GetFrameDescription(int32 Index) const;
	FString GetFrameStatusText(int32 Index) const;
	FString GetArchiveHint() const;
	FString GetHistoryLabel() const;
	static FString GetTabName(EReelArchiveTab Tab);
	static FString GetLetterText();
	float GetEyelidCover() const;
	const FReelClue* FindClue(FName ClueId) const { return ClueDb.Find(ClueId); }
	AReelProp* GetFocus() const;
	float GetBaseHintAlpha() const;
	float GetObjectiveAlpha() const;

	// ---- 笔记（SReelOverlay 中的多行输入框读写） ----
	void SetNotesText(const FString& Text);
	void SaveProgressNow();
	bool bNotesEditing = false;          // 由 HUD 每帧写入：笔记输入框是否持有键盘焦点
	bool bRequestNotesFocus = false;     // HUD 消费：把键盘焦点给笔记输入框
	bool bRequestNotesUnfocus = false;   // HUD 消费：把键盘焦点还给游戏视口
	FString Notes;
	int32 NotesRevision = 0;             // 外部（加载 / 测试）修改笔记时递增，HUD 据此刷新输入框

	// ---- 状态（HUD 只读） ----
	bool bOpening = true;
	float PlayTime = 0.f;                // 睁眼后的游戏时间

	TArray<FName> Clues;                 // 按获得顺序
	bool bReelCollected = false;

	bool bLetterOpen = false;
	bool bHelpOpen = false;
	bool bArchiveOpen = false;
	EReelArchiveTab ArchiveTab = EReelArchiveTab::Clues;
	bool bReelBrowser = false;           // Archive 胶卷内层（五帧浏览器）
	int32 ArchiveFrame = 0;
	float ClueScroll = 0.f;              // 线索页滚动（像素）
	bool bCropMode = false;
	bool bCropHover = false;
	bool bScanning = false;
	bool bShowEndCard = false;

	// 冻结历史
	int32 HistoryFrame = -1;             // -1 = 现实；0..4 = 正在第几帧的冻结历史中
	bool IsInHistory() const { return HistoryFrame >= 0; }
	bool bReconstructing = false;        // 第四帧（缺失帧）历史重构：在玄关的历史层中进行
	int32 ReconStep = 0;                 // 0 未开始，1 已拿钥匙，2 已开门，3 已放入瓷壶（定格）
	bool bHoldingHistKeys = false;
	bool bFrame4Repaired = false;
	bool bRestoring = false;
	float RestoreProgress = 0.f;

	// 现实：知识锁
	bool bJarOpened = false;             // 现实瓷壶的壶盖已掀开
	bool bHasRealKey = false;            // 已取得现实中的钥匙（全局唯一，永不撤销）
	int32 RealKeyTakeCount = 0;          // 测试用：取得钥匙的次数（必须 <= 1）
	bool bDoorUnlocked = false;          // 客厅门已解锁（永不重新上锁）
	bool bLivingVisited = false;

	// 裁剪 / 粘贴 / 归还
	bool bHoldingFilm = false;
	bool bFrame5Cut = false;
	bool bOverlayActive = false;
	bool bFilmReturned = false;
	float ReturnFlash = 0.f;
	float CropFlash = 0.f;
	float PasteFlash = 0.f;

	/** 第五帧中“鞋柜 + 青花瓷壶 + 皮鞋”在画面中的归一化区域 */
	FBox2D CropNorm = FBox2D(FVector2D(0.6f, 0.4f), FVector2D(0.9f, 0.8f));

	FReelText Caption;
	float CaptionTimeLeft = 0.f;

	float FadeAlpha = 0.f;
	float ScanBlend = 0.f;
	float OpeningTime = 0.f;

	/** 自动化测试使用的虚拟鼠标位置（像素） */
	TOptional<FVector2D> DebugMouse;

	// 现实
	static const FName Id_Letter;
	static const FName Id_Reel;
	static const FName Id_Cabinet;
	static const FName Id_LivingDoor;
	static const FName Id_FrontDoor;
	static const FName Id_Jar;           // 现实瓷壶（盖着）
	static const FName Id_JarOpen;       // 现实瓷壶（掀开后）
	static const FName Id_JarLid;        // 掀开后放在一旁的壶盖
	static const FName Id_RealKey;       // 壶里的旧钥匙
	static const FName Id_OverlayJar;
	static const FName Id_OverlayShoes;
	// 第四帧重构（玄关历史层）
	static const FName Id_HistKeys;
	static const FName Id_HistJar;
	static const FName Id_HistLid;
	static const FName Id_Father;
	static const FName Id_Daughter;
	static const FName Id_Son;
	static const FName Id_Cake;
	static const FName Id_Flowers;

	/** 完整帧中的道具 ID，例如 FrameId(2, "Keys") = "F3_Keys" */
	static FName FrameId(int32 FrameIndex, const TCHAR* What);
	static FVector FrameOrigin(int32 Index);

private:
	// ---- 场景（ReelGameMode_Scene.cpp） ----
	struct FRoomRefs
	{
		AReelProp* Cabinet = nullptr;
		AReelProp* LivingDoor = nullptr;
		AReelProp* FrontDoor = nullptr;
	};

	void BuildWorld();
	void BuildClueDb();
	FRoomRefs BuildRoom(const FVector& O, bool bFrontOpen, bool bLivingOpen, bool bGameplay);
	void BuildFrames();
	void BuildFrameContent(int32 Index, const FVector& O, FRoomRefs& Room);
	void SetupFrameCapture(int32 Index, const FVector& O);
	void BuildReconstruction(bool bFinalPose);

	AReelProp* SpawnProp(FName Id, const FReelText& Name, const FVector& Location, const FRotator& Rotation = FRotator::ZeroRotator);
	AReelProp* SpawnBlock(const FVector& Center, const FVector& Size, const FLinearColor& Color);
	APointLight* SpawnLight(const FVector& Location, float Lumens, const FLinearColor& Color, float Radius, bool bTrack);

	/** 返回右手 / 左手世界坐标 */
	AReelProp* SpawnFigure(FName Id, EReelFigure Who, EReelPose Pose, const FVector& Feet, float Yaw, FVector* OutRightHand = nullptr, FVector* OutLeftHand = nullptr);
	AReelProp* SpawnCake(FName Id, const FVector& Base);
	AReelProp* SpawnFlowers(FName Id, const FVector& Base);
	AReelProp* SpawnKeyring(FName Id, const FVector& At);
	AReelProp* SpawnSingleKey(FName Id, const FVector& At);
	AReelProp* SpawnJar(FName Id, const FVector& Base, bool bLidOn);
	AReelProp* SpawnLid(FName Id, const FVector& Base);
	AReelProp* SpawnShoes(FName Id, const FVector& Base, bool bLeather);
	void DestroyProp(FName Id);

	void UpdateHeldVisual();

	// ---- 流程 ----
	void ShowCaption(const FReelText& Text, float Duration = 4.5f);
	void ShowCaption(const TCHAR* Zh, const TCHAR* En, float Duration = 4.5f) { ShowCaption(FReelText(Zh, En), Duration); }
	void FadeThen(TFunction<void()> Action);
	void RunAfter(float Delay, TFunction<void()> Action);
	void RefreshPresence();
	AReelProp* FindProp(FName Id) const;
	void SetCursorMode(bool bShowCursor);
	bool AddClue(FName ClueId);
	void ToggleLanguage();
	void LoadProgress();

	void OnInteract(AReelProp* Focus);
	void OnUse(AReelProp* Focus);
	void OnPaste(AReelProp* Focus);
	void OnCropKey();
	void OnClick();
	void OnBack();
	void OnArchiveConfirm();
	void SetScanning(bool bInScanning);
	void OpenArchive();
	void CloseArchive();
	void SetArchiveTab(EReelArchiveTab Tab);
	void OpenReelBrowser();
	void NavigateArchive(int32 Delta);
	void ScanProp(AReelProp* Prop);
	void TakeRealKey(const FReelText& Message);

	void EnterHistory(int32 FrameIndex);
	void LeaveHistory(bool bReturnToBrowser);
	void ResetReconstruction();
	void FinishReconstruction();
	void DoCrop();
	void DoPaste();
	void DoReturnFilm();
	void EnterLivingLevel();

	UPROPERTY()
	TArray<TObjectPtr<AReelProp>> Props;

	UPROPERTY()
	TArray<TObjectPtr<APointLight>> FoyerLights;

	UPROPERTY()
	TObjectPtr<APostProcessVolume> BaseVolume;

	UPROPERTY()
	TObjectPtr<APostProcessVolume> ScanVolume;

	UPROPERTY()
	TObjectPtr<APostProcessVolume> HistoryVolume;

	UPROPERTY()
	TObjectPtr<APlayerStart> ReelPlayerStart;

	UPROPERTY()
	TArray<TObjectPtr<UTextureRenderTarget2D>> FrameTargets;

	UPROPERTY()
	TArray<TObjectPtr<ASceneCapture2D>> FrameCaptures;

	UPROPERTY()
	TObjectPtr<AReelProp> HeldVisual;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> TextureMaterial;

	TArray<FSlateBrush> FrameBrushes;
	TArray<FSlateBrush> Frame4Tiles;
	float CaptureWarmup = 3.0f;

	TMap<FName, TWeakObjectPtr<AReelProp>> PropById;
	TMap<FName, FReelClue> ClueDb;

	enum class EFade : uint8 { None, Out, In };
	EFade FadeState = EFade::None;
	TFunction<void()> PendingFadeAction;

	FVector PlayerStartLocation = FVector(250.f, 60.f, 100.f);
	float PlayerStartYaw = -90.f;

	/** 进入历史前在现实中的位置（离开历史时回到这里） */
	FVector RealityReturnLocation = FVector::ZeroVector;
	FRotator RealityReturnRotation = FRotator::ZeroRotator;

	float LivingConfirmTime = -100.f;
	float NotesSaveCountdown = -1.f;
	FString SaveSlot;

	// ---- 自动化测试（ReelGameMode_AutoTest.cpp，命令行 -ReelAutoTest / -ReelAutoTestNotes） ----
	void BuildAutoTest();
	void BuildNotesRestartTest();
	void TickAutoTest(float DeltaSeconds);
	void AutoKey(const FKey& Key, EInputEvent Event = IE_MAX);
	bool AutoAimAt(FName Id);
	void AutoShot(const FString& Name);
	void AutoFail(const FString& Why);

	struct FAutoStep
	{
		FString Name;
		TFunction<bool()> Run;   // 返回 true 进入下一步；false 表示下一帧继续等待
	};
	TArray<FAutoStep> AutoSteps;
	int32 AutoIndex = 0;
	float AutoStepTime = 0.f;
	bool bAutoTest = false;
	bool bAutoShots = false;
	bool bAutoDone = false;
	int32 AutoShotIndex = 0;
	int32 AutoChecks = 0;
	TSet<FName> AutoHeldKeys;
};
