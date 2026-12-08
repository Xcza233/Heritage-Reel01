// Reel 01 — 生日惊喜（v0.2）：知识锁、自由探索、五帧冻结历史、第四帧重构、裁剪 / 粘贴 / 归还、Archive 四分区、笔记、中英切换。
#include "ReelGameMode.h"

#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/GameViewportClient.h"
#include "Engine/PointLight.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "ReelCharacter.h"
#include "ReelHUD.h"
#include "ReelProp.h"
#include "TimerManager.h"

using ReelLoc::T;

const FName AReelGameMode::Id_Letter(TEXT("Letter"));
const FName AReelGameMode::Id_Reel(TEXT("Reel"));
const FName AReelGameMode::Id_Cabinet(TEXT("Cabinet"));
const FName AReelGameMode::Id_LivingDoor(TEXT("LivingDoor"));
const FName AReelGameMode::Id_FrontDoor(TEXT("FrontDoor"));
const FName AReelGameMode::Id_Jar(TEXT("Jar"));
const FName AReelGameMode::Id_JarOpen(TEXT("JarOpen"));
const FName AReelGameMode::Id_JarLid(TEXT("JarLid"));
const FName AReelGameMode::Id_RealKey(TEXT("RealKey"));
const FName AReelGameMode::Id_OverlayJar(TEXT("OverlayJar"));
const FName AReelGameMode::Id_OverlayShoes(TEXT("OverlayShoes"));
const FName AReelGameMode::Id_HistKeys(TEXT("HistKeys"));
const FName AReelGameMode::Id_HistJar(TEXT("HistJar"));
const FName AReelGameMode::Id_HistLid(TEXT("HistLid"));
const FName AReelGameMode::Id_Father(TEXT("Father"));
const FName AReelGameMode::Id_Daughter(TEXT("Daughter"));
const FName AReelGameMode::Id_Son(TEXT("Son"));
const FName AReelGameMode::Id_Cake(TEXT("Cake"));
const FName AReelGameMode::Id_Flowers(TEXT("Flowers"));

static const FVector HistoryStandLocal(390.f, 60.f, 92.f);

AReelGameMode::AReelGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = AReelCharacter::StaticClass();
	HUDClass = AReelHUD::StaticClass();
}

void AReelGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);

	bAutoTest = FParse::Param(FCommandLine::Get(), TEXT("ReelAutoTest")) || FParse::Param(FCommandLine::Get(), TEXT("ReelAutoTestNotes"));
	bAutoShots = FParse::Param(FCommandLine::Get(), TEXT("ReelShots"));
	SaveSlot = bAutoTest ? TEXT("Reel01_AutoTest") : TEXT("Reel01");

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ReelPlayerStart = GetWorld()->SpawnActor<APlayerStart>(APlayerStart::StaticClass(), PlayerStartLocation, FRotator(0.f, PlayerStartYaw, 0.f), Params);

	// 测试开关：模拟编辑器“从当前摄像机位置播放”，在房间外放一个 PlayerStartPIE
	if (FParse::Param(FCommandLine::Get(), TEXT("ReelSimulatePIEStart")))
	{
		if (UClass* PIEStartClass = FindObject<UClass>(nullptr, TEXT("/Script/Engine.PlayerStartPIE")))
		{
			GetWorld()->SpawnActor<AActor>(PIEStartClass, FVector(-600.f, 300.f, 400.f), FRotator(0.f, -30.f, 0.f), Params);
			UE_LOG(LogTemp, Display, TEXT("[Reel01] Simulated PlayerStartPIE spawned outside the room"));
		}
	}

	BuildClueDb();
	BuildWorld();
}

AActor* AReelGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	if (ReelPlayerStart && !FParse::Param(FCommandLine::Get(), TEXT("ReelNoStartFix")))
	{
		return ReelPlayerStart;
	}
	return Super::ChoosePlayerStart_Implementation(Player);
}

void AReelGameMode::StartPlay()
{
	Super::StartPlay();

	// 主自动化测试从干净的存档开始；笔记重启测试则读取上一次测试写下的存档
	if (bAutoTest && !FParse::Param(FCommandLine::Get(), TEXT("ReelAutoTestNotes")))
	{
		UGameplayStatics::DeleteGameInSlot(SaveSlot, 0);
	}
	LoadProgress();
	RefreshPresence();

	if (bAutoTest)
	{
		UE_LOG(LogTemp, Display, TEXT("[Reel01] AutoTest enabled (slot %s)"), *SaveSlot);
		if (FParse::Param(FCommandLine::Get(), TEXT("ReelAutoTestNotes")))
		{
			BuildNotesRestartTest();
		}
		else
		{
			BuildAutoTest();
		}
	}
}

void AReelGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SaveProgressNow();
	Super::EndPlay(EndPlayReason);
}

// ---------------------------------------------------------------------------
// 线索库（所有线索都是中英成对）
// ---------------------------------------------------------------------------

void AReelGameMode::BuildClueDb()
{
	auto Add = [this](const TCHAR* Id, const TCHAR* TitleZh, const TCHAR* TitleEn, const TCHAR* BodyZh, const TCHAR* BodyEn)
	{
		ClueDb.Add(Id, FReelClue{ FReelText(TitleZh, TitleEn), FReelText(BodyZh, BodyEn) });
	};
	Add(TEXT("Reel"), TEXT("陈旧的胶卷"), TEXT("Old film reel"),
		TEXT("陈旧的胶卷，似乎记载着玄关里发生过的事情。"),
		TEXT("An old film reel. It seems to have recorded something that once happened in this foyer."));
	Add(TEXT("Jar"), TEXT("青花瓷壶"), TEXT("Blue-and-white porcelain jar"),
		TEXT("来自遥远的东方国度的青花瓷壶，似乎可以用来存放一些物件。"),
		TEXT("A blue-and-white porcelain jar from a distant Eastern land. It looks like it could be used to keep small things."));
	Add(TEXT("Keys"), TEXT("钥匙"), TEXT("Keys"),
		TEXT("普通的钥匙，其中一把用来开大门，另一把则应该就是玄关门的钥匙了。"),
		TEXT("Ordinary keys. One opens the front door; the other must be the key to the inner foyer door."));
	Add(TEXT("Cake"), TEXT("生日蛋糕"), TEXT("Birthday cake"),
		TEXT("插着蜡烛的奶油蛋糕。今天是父亲的生日。"),
		TEXT("A cream cake with candles. Today is Father's birthday."));
	Add(TEXT("Flowers"), TEXT("花束"), TEXT("Bouquet"),
		TEXT("红、黄、粉、白的花扎成一束，是送给父亲的生日礼物。"),
		TEXT("Red, yellow, pink and white flowers tied into a bouquet: a birthday present for Father."));
	Add(TEXT("Lid"), TEXT("壶盖"), TEXT("Jar lid"),
		TEXT("青花瓷壶的盖子被取了下来，放在一旁。"),
		TEXT("The lid of the porcelain jar has been taken off and set aside."));
	Add(TEXT("JarClosed"), TEXT("盖好的青花瓷壶"), TEXT("The jar, lid on"),
		TEXT("青花瓷壶的盖子已经盖上了。"),
		TEXT("The lid of the porcelain jar is back on."));
	Add(TEXT("Shoes"), TEXT("父亲的皮鞋"), TEXT("Father's leather shoes"),
		TEXT("一双擦得发亮的黑色皮鞋，被整齐地放进了鞋柜。"),
		TEXT("A pair of polished black leather shoes, neatly put away in the shoe cabinet."));
}

// ---------------------------------------------------------------------------
// 工具
// ---------------------------------------------------------------------------

AReelProp* AReelGameMode::FindProp(FName Id) const
{
	if (const TWeakObjectPtr<AReelProp>* Found = PropById.Find(Id))
	{
		return Found->Get();
	}
	return nullptr;
}

AReelProp* AReelGameMode::GetFocus() const
{
	const AReelCharacter* Char = Cast<AReelCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	return Char ? Char->GetFocusProp() : nullptr;
}

void AReelGameMode::RefreshPresence()
{
	// 现实中的瓷壶：盖着 / 掀开（钥匙仍在 / 已取走）；历史覆盖期间被第五帧的历史状态替代
	auto SetEnabled = [this](FName Id, bool bOn) { if (AReelProp* P = FindProp(Id)) { P->bEnabled = bOn; } };
	SetEnabled(Id_Jar, !bOverlayActive && !bJarOpened);
	SetEnabled(Id_JarOpen, !bOverlayActive && bJarOpened);
	SetEnabled(Id_JarLid, !bOverlayActive && bJarOpened);
	SetEnabled(Id_RealKey, !bOverlayActive && bJarOpened && !bHasRealKey);
	SetEnabled(Id_OverlayJar, bOverlayActive);
	SetEnabled(Id_OverlayShoes, bOverlayActive);

	for (AReelProp* Prop : Props)
	{
		if (!Prop)
		{
			continue;
		}
		bool bLayerOk = true;
		if (Prop->Layer == EReelLayer::RealityOnly) { bLayerOk = !bReconstructing; }
		else if (Prop->Layer == EReelLayer::HistoryOnly) { bLayerOk = bReconstructing; }
		const bool bPresent = Prop->bEnabled && bLayerOk;
		if (Prop->IsPresent() != bPresent)
		{
			Prop->ApplyPresence(bPresent);
		}
	}
}

void AReelGameMode::ShowCaption(const FReelText& Text, float Duration)
{
	Caption = Text;
	CaptionTimeLeft = Duration;
}

void AReelGameMode::FadeThen(TFunction<void()> Action)
{
	PendingFadeAction = MoveTemp(Action);
	FadeState = EFade::Out;
}

void AReelGameMode::RunAfter(float Delay, TFunction<void()> Action)
{
	FTimerHandle Handle;
	GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, MoveTemp(Action)), Delay, false);
}

bool AReelGameMode::AddClue(FName ClueId)
{
	if (ClueId.IsNone() || Clues.Contains(ClueId))
	{
		return false;
	}
	Clues.Add(ClueId);
	return true;
}

void AReelGameMode::SetCursorMode(bool bShowCursor)
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC)
	{
		return;
	}
	PC->bShowMouseCursor = bShowCursor;
	if (bShowCursor)
	{
		FInputModeGameAndUI Mode;
		Mode.SetHideCursorDuringCapture(false);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways);
		PC->SetInputMode(Mode);
	}
	else
	{
		PC->SetInputMode(FInputModeGameOnly());
	}
}

FVector2D AReelGameMode::GetViewportPixelSize() const
{
	FVector2D Size(0.f, 0.f);
	if (UGameViewportClient* VC = GetWorld() ? GetWorld()->GetGameViewport() : nullptr)
	{
		VC->GetViewportSize(Size);
	}
	if (Size.X < 64.f || Size.Y < 64.f)
	{
		Size = FVector2D(1280.f, 720.f);
	}
	return Size;
}

FVector2D AReelGameMode::GetMousePixel() const
{
	if (DebugMouse.IsSet())
	{
		return DebugMouse.GetValue();
	}
	float X = -1.f, Y = -1.f;
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		PC->GetMousePosition(X, Y);
	}
	return FVector2D(X, Y);
}

const FSlateBrush* AReelGameMode::GetFrameBrush(int32 Index) const
{
	return FrameBrushes.IsValidIndex(Index) ? &FrameBrushes[Index] : nullptr;
}

FReelArchiveLayout AReelGameMode::ComputeArchiveLayout(const FVector2D& VP) const
{
	FReelArchiveLayout L;
	const float FrameW = FMath::Min(VP.X * 0.56f, VP.Y * 0.50f * 16.f / 9.f);
	const float FrameH = FrameW * 9.f / 16.f;
	const FVector2D C(VP.X * 0.5f, VP.Y * 0.42f);
	L.Frame = FBox2D(C - FVector2D(FrameW, FrameH) * 0.5f, C + FVector2D(FrameW, FrameH) * 0.5f);
	const float Gap = FrameW * 0.07f;
	L.LeftPeek = FBox2D(L.Frame.Min - FVector2D(FrameW + Gap, 0.f), L.Frame.Max - FVector2D(FrameW + Gap, 0.f));
	L.RightPeek = FBox2D(L.Frame.Min + FVector2D(FrameW + Gap, 0.f), L.Frame.Max + FVector2D(FrameW + Gap, 0.f));
	L.Strip = FBox2D(FVector2D(VP.X * 0.03f, L.Frame.Min.Y - FrameH * 0.13f), FVector2D(VP.X * 0.97f, L.Frame.Max.Y + FrameH * 0.13f));
	const FVector2D ArrowSize(FMath::Clamp(VP.X * 0.035f, 36.f, 70.f), FrameH * 0.32f);
	L.LeftArrow = FBox2D(FVector2D(L.Strip.Min.X + 10.f, C.Y - ArrowSize.Y * 0.5f), FVector2D(L.Strip.Min.X + 10.f + ArrowSize.X, C.Y + ArrowSize.Y * 0.5f));
	L.RightArrow = FBox2D(FVector2D(L.Strip.Max.X - 10.f - ArrowSize.X, C.Y - ArrowSize.Y * 0.5f), FVector2D(L.Strip.Max.X - 10.f, C.Y + ArrowSize.Y * 0.5f));
	const FVector2D FS = L.Frame.GetSize();
	L.CropRect = FBox2D(L.Frame.Min + CropNorm.Min * FS, L.Frame.Min + CropNorm.Max * FS);
	return L;
}

FReelArchiveShell AReelGameMode::ComputeArchiveShell(const FVector2D& VP) const
{
	FReelArchiveShell S;
	const float NavX0 = VP.X * 0.04f;
	const float NavX1 = VP.X * 0.21f;
	const float RowH = FMath::Clamp(VP.Y * 0.075f, 40.f, 72.f);
	float Y = VP.Y * 0.17f;
	for (int32 i = 0; i < 4; ++i)
	{
		S.Nav[i] = FBox2D(FVector2D(NavX0, Y), FVector2D(NavX1, Y + RowH));
		Y += RowH + VP.Y * 0.012f;
	}
	S.Content = FBox2D(FVector2D(VP.X * 0.24f, VP.Y * 0.15f), FVector2D(VP.X * 0.96f, VP.Y * 0.90f));
	const FVector2D CS = S.Content.GetSize();
	const FVector2D CardMin = S.Content.Min + FVector2D(CS.X * 0.04f, CS.Y * 0.14f);
	S.ReelCard = FBox2D(CardMin, CardMin + FVector2D(FMath::Min(CS.X * 0.62f, VP.Y * 0.9f), CS.Y * 0.30f));
	S.NotesBox = FBox2D(S.Content.Min + FVector2D(CS.X * 0.03f, CS.Y * 0.12f), S.Content.Max - FVector2D(CS.X * 0.03f, CS.Y * 0.04f));
	return S;
}

// ---------------------------------------------------------------------------
// 存档：笔记 + 语言
// ---------------------------------------------------------------------------

void AReelGameMode::LoadProgress()
{
	if (UGameplayStatics::DoesSaveGameExist(SaveSlot, 0))
	{
		if (UReelSaveGame* Save = Cast<UReelSaveGame>(UGameplayStatics::LoadGameFromSlot(SaveSlot, 0)))
		{
			Notes = Save->Notes;
			ReelLoc::SetEnglish(Save->bEnglish);
			++NotesRevision;
			UE_LOG(LogTemp, Display, TEXT("[Reel01] Loaded save %s: %d chars of notes, english=%d"), *SaveSlot, Notes.Len(), Save->bEnglish ? 1 : 0);
			return;
		}
	}
	ReelLoc::SetEnglish(false);
}

void AReelGameMode::SaveProgressNow()
{
	NotesSaveCountdown = -1.f;
	if (SaveSlot.IsEmpty())
	{
		return;
	}
	UReelSaveGame* Save = Cast<UReelSaveGame>(UGameplayStatics::CreateSaveGameObject(UReelSaveGame::StaticClass()));
	if (!Save)
	{
		return;
	}
	Save->Notes = Notes;
	Save->bEnglish = ReelLoc::IsEnglish();
	const bool bOk = UGameplayStatics::SaveGameToSlot(Save, SaveSlot, 0);
	UE_LOG(LogTemp, Display, TEXT("[Reel01] Saved %s (%d chars of notes) %s"), *SaveSlot, Notes.Len(), bOk ? TEXT("OK") : TEXT("FAILED"));
}

void AReelGameMode::SetNotesText(const FString& InText)
{
	// 多行文本框在 Windows 上以 \r\n 返回换行，统一保存为 \n
	const FString Text = InText.Replace(TEXT("\r\n"), TEXT("\n"));
	if (Text != Notes)
	{
		Notes = Text;
		NotesSaveCountdown = 0.8f;
	}
}

void AReelGameMode::ToggleLanguage()
{
	ReelLoc::SetEnglish(!ReelLoc::IsEnglish());
	UE_LOG(LogTemp, Display, TEXT("[Reel01] Language -> %s"), ReelLoc::IsEnglish() ? TEXT("English") : TEXT("Chinese"));
	SaveProgressNow();
}

// ---------------------------------------------------------------------------
// 状态查询
// ---------------------------------------------------------------------------

bool AReelGameMode::IsMovementBlocked() const
{
	return bOpening || IsModalOpen() || FadeState == EFade::Out;
}

bool AReelGameMode::IsFocusable(const AReelProp* Prop) const
{
	return Prop && Prop->IsPresent() && !Prop->bFigure && (Prop->bInteractable || Prop->bScanTarget);
}

float AReelGameMode::GetEyelidCover() const
{
	if (!bOpening && OpeningTime > 4.f)
	{
		return 0.f;
	}
	const float Tm = OpeningTime;
	auto Ease = [](float A) { return FMath::InterpEaseInOut(0.f, 1.f, FMath::Clamp(A, 0.f, 1.f), 2.f); };
	if (Tm < 0.8f) { return 1.f; }
	if (Tm < 1.6f) { return FMath::Lerp(1.f, 0.55f, Ease((Tm - 0.8f) / 0.8f)); }
	if (Tm < 1.9f) { return FMath::Lerp(0.55f, 1.f, Ease((Tm - 1.6f) / 0.3f)); }
	if (Tm < 2.1f) { return 1.f; }
	if (Tm < 3.5f) { return FMath::Lerp(1.f, 0.f, Ease((Tm - 2.1f) / 1.4f)); }
	return 0.f;
}

float AReelGameMode::GetBaseHintAlpha() const
{
	// 基础操作提示：前 25 秒完整显示，之后 4 秒内淡出
	return FMath::Clamp(1.f - (PlayTime - 25.f) / 4.f, 0.f, 1.f);
}

float AReelGameMode::GetObjectiveAlpha() const
{
	if (bOpening) { return 0.f; }
	return FMath::Clamp(PlayTime / 1.0f, 0.f, 1.f) * FMath::Clamp(1.f - (PlayTime - 14.f) / 3.f, 0.f, 1.f);
}

// ---------------------------------------------------------------------------
// Tick
// ---------------------------------------------------------------------------

void AReelGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	OpeningTime += DeltaSeconds;
	if (bOpening && OpeningTime > 3.6f)
	{
		bOpening = false;
		ShowCaption(TEXT("……你在一间安静的玄关里醒来。"), TEXT("...You wake up in a quiet foyer."), 4.f);
	}
	if (!bOpening)
	{
		PlayTime += DeltaSeconds;
	}

	// 黑屏过渡
	if (FadeState == EFade::Out)
	{
		FadeAlpha = FMath::Min(1.f, FadeAlpha + DeltaSeconds / 0.6f);
		if (FadeAlpha >= 1.f)
		{
			if (PendingFadeAction)
			{
				TFunction<void()> Action = MoveTemp(PendingFadeAction);
				PendingFadeAction = nullptr;
				Action();
			}
			FadeState = EFade::In;
		}
	}
	else if (FadeState == EFade::In)
	{
		FadeAlpha = FMath::Max(0.f, FadeAlpha - DeltaSeconds / 0.8f);
		if (FadeAlpha <= 0.f)
		{
			FadeState = EFade::None;
		}
	}

	if (CaptionTimeLeft > 0.f)
	{
		CaptionTimeLeft -= DeltaSeconds;
		if (CaptionTimeLeft <= 0.f)
		{
			Caption = FReelText();
		}
	}

	CropFlash = FMath::Max(0.f, CropFlash - DeltaSeconds * 1.5f);
	PasteFlash = FMath::Max(0.f, PasteFlash - DeltaSeconds * 1.2f);
	ReturnFlash = FMath::Max(0.f, ReturnFlash - DeltaSeconds * 0.8f);

	// 第四帧修复动画
	if (bRestoring)
	{
		RestoreProgress = FMath::Min(1.f, RestoreProgress + DeltaSeconds / 3.0f);
		if (RestoreProgress >= 1.f)
		{
			bRestoring = false;
			ShowCaption(TEXT("第四帧恢复了。"), TEXT("Frame 4 has been restored."), 4.f);
		}
	}

	// 裁剪模式下的鼠标悬停
	if (bArchiveOpen && bReelBrowser && bCropMode)
	{
		const FReelArchiveLayout Layout = ComputeArchiveLayout(GetViewportPixelSize());
		bCropHover = Layout.CropRect.IsInside(GetMousePixel());
	}
	else
	{
		bCropHover = false;
	}

	// 侦查摄影机（只有后处理与取景框，不再把所有线索高亮成黄色）
	ScanBlend = FMath::FInterpTo(ScanBlend, bScanning ? 1.f : 0.f, DeltaSeconds, 10.f);
	if (ScanVolume)
	{
		ScanVolume->BlendWeight = ScanBlend;
		// 冻结历史中使用摄影机也必须保持黑白（体积的优先级只在加入世界时排序，因此直接改饱和度）
		const float Sat = IsInHistory() ? 0.f : 0.7f;
		ScanVolume->Settings.ColorSaturation = FVector4(Sat, Sat, Sat, 1.f);
	}
	if (HistoryVolume) { HistoryVolume->BlendWeight = IsInHistory() ? 1.f : 0.f; }

	// 胶卷画面：开局预热若干帧（让自动曝光与光照稳定），之后保留最后一帧
	if (CaptureWarmup > 0.f)
	{
		CaptureWarmup -= DeltaSeconds;
		for (ASceneCapture2D* Capture : FrameCaptures)
		{
			if (Capture) { Capture->GetCaptureComponent2D()->CaptureScene(); }
		}
	}

	// 第一次走进客厅
	if (bDoorUnlocked && !bLivingVisited && !IsInHistory())
	{
		if (APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0))
		{
			if (Pawn->GetActorLocation().Y < -250.f && Pawn->GetActorLocation().Y > -600.f && Pawn->GetActorLocation().X > 0.f && Pawn->GetActorLocation().X < 560.f)
			{
				bLivingVisited = true;
				UE_LOG(LogTemp, Display, TEXT("[Reel01] Entered living room at %s"), *Pawn->GetActorLocation().ToString());
				ShowCaption(TEXT("客厅里很安静。很多年前，一家人就是在这里为父亲庆祝生日的。"),
					TEXT("The living room is quiet. Many years ago, the family celebrated Father's birthday right here."), 6.f);
			}
		}
	}

	// 笔记延迟保存
	if (NotesSaveCountdown > 0.f)
	{
		NotesSaveCountdown -= DeltaSeconds;
		if (NotesSaveCountdown <= 0.f)
		{
			SaveProgressNow();
		}
	}

	if (bAutoTest)
	{
		TickAutoTest(DeltaSeconds);
	}
}

// ---------------------------------------------------------------------------
// 输入
// ---------------------------------------------------------------------------

void AReelGameMode::HandleKey(const FKey& Key, bool bPressed)
{
	// 正在编辑笔记：所有按键都属于文字输入，只有 Esc 用来结束编辑
	if (bNotesEditing)
	{
		if (bPressed && Key == EKeys::Escape)
		{
			bRequestNotesUnfocus = true;
		}
		return;
	}

	if (Key == EKeys::Tab)
	{
		SetScanning(bPressed);
		return;
	}
	if (!bPressed)
	{
		return;
	}
	if (Key == EKeys::Tilde)
	{
		ToggleLanguage();
		return;
	}
	if (bOpening || FadeState == EFade::Out)
	{
		return;
	}

	const bool bBackKey = (Key == EKeys::Escape || Key == EKeys::BackSpace);

	if (bShowEndCard)
	{
		if (Key == EKeys::E || Key == EKeys::Enter || bBackKey)
		{
			bShowEndCard = false;
		}
		return;
	}
	if (bHelpOpen)
	{
		if (Key == EKeys::H || Key == EKeys::E || Key == EKeys::Enter || bBackKey)
		{
			bHelpOpen = false;
			if (!bArchiveOpen) { SetCursorMode(false); }
		}
		return;
	}
	if (bLetterOpen)
	{
		if (Key == EKeys::E || Key == EKeys::Enter || bBackKey)
		{
			bLetterOpen = false;
		}
		return;
	}
	if (Key == EKeys::H)
	{
		bHelpOpen = true;
		bScanning = false;
		return;
	}
	if (Key == EKeys::CapsLock || Key == EKeys::I)
	{
		if (bArchiveOpen) { CloseArchive(); }
		else { OpenArchive(); }
		return;
	}

	if (bArchiveOpen)
	{
		if (bBackKey) { OnBack(); return; }
		if (Key == EKeys::LeftMouseButton) { OnClick(); return; }
		if (bReelBrowser)
		{
			if (Key == EKeys::A || Key == EKeys::Left) { NavigateArchive(-1); }
			else if (Key == EKeys::D || Key == EKeys::Right) { NavigateArchive(1); }
			else if (Key == EKeys::X) { OnCropKey(); }
			else if (Key == EKeys::P) { OnPaste(nullptr); }
			else if (Key == EKeys::E || Key == EKeys::Enter) { OnArchiveConfirm(); }
			return;
		}
		if (Key == EKeys::One) { SetArchiveTab(EReelArchiveTab::Clues); }
		else if (Key == EKeys::Two) { SetArchiveTab(EReelArchiveTab::Map); }
		else if (Key == EKeys::Three) { SetArchiveTab(EReelArchiveTab::Reels); }
		else if (Key == EKeys::Four) { SetArchiveTab(EReelArchiveTab::Notes); }
		else if (Key == EKeys::W) { SetArchiveTab(static_cast<EReelArchiveTab>((static_cast<int32>(ArchiveTab) + 3) % 4)); }
		else if (Key == EKeys::S) { SetArchiveTab(static_cast<EReelArchiveTab>((static_cast<int32>(ArchiveTab) + 1) % 4)); }
		else if (Key == EKeys::MouseScrollUp || Key == EKeys::Up) { ClueScroll = FMath::Max(0.f, ClueScroll - 48.f); }
		else if (Key == EKeys::MouseScrollDown || Key == EKeys::Down) { ClueScroll += 48.f; }
		else if (Key == EKeys::E || Key == EKeys::Enter) { OnArchiveConfirm(); }
		return;
	}

	if (bBackKey)
	{
		OnBack();
		return;
	}

	AReelProp* Focus = GetFocus();
	if (Key == EKeys::E) { OnInteract(Focus); }
	else if (Key == EKeys::F) { OnUse(Focus); }
	else if (Key == EKeys::P) { OnPaste(Focus); }
	else if (Key == EKeys::X) { ShowCaption(TEXT("裁剪需要在 Archive 的胶卷画面中进行。"), TEXT("Cropping is done on a film frame inside the Archive."), 2.5f); }
}

void AReelGameMode::OnBack()
{
	if (bArchiveOpen)
	{
		if (bCropMode)
		{
			bCropMode = false;
			ShowCaption(TEXT("已退出裁剪模式。"), TEXT("Crop mode cancelled."), 2.f);
		}
		else if (bReelBrowser)
		{
			// 胶卷详细浏览 → 返回 Archive 胶卷收藏列表
			bReelBrowser = false;
		}
		else
		{
			CloseArchive();
		}
		return;
	}
	if (IsInHistory() && !(bReconstructing && ReconStep >= 3))
	{
		LeaveHistory(true);
	}
}

void AReelGameMode::SetScanning(bool bInScanning)
{
	if (bInScanning && IsMovementBlocked())
	{
		return;
	}
	bScanning = bInScanning;
}

// ---------------------------------------------------------------------------
// 扫描与交互（现实 / 冻结历史）
// ---------------------------------------------------------------------------

void AReelGameMode::ScanProp(AReelProp* Prop)
{
	const bool bNew = AddClue(Prop->ClueId);
	Prop->bScanned = true;
	const FReelClue* Clue = FindClue(Prop->ClueId);

	if (Prop->PropId == Id_Reel)
	{
		bReelCollected = true;
		Prop->bEnabled = false;
		RefreshPresence();
		ShowCaption(FReelText(
			FString::Printf(TEXT("获得线索：%s\n「Reel 01 — 生日惊喜」已加入 Archive 的已收集胶卷。"), *Clue->Body.Zh),
			FString::Printf(TEXT("New clue: %s\n\"Reel 01: The Birthday Surprise\" has been added to the Film Reels in your Archive."), *Clue->Body.En)), 6.f);
		return;
	}
	if (!Clue)
	{
		return;
	}
	if (bNew)
	{
		ShowCaption(FReelText(FString::Printf(TEXT("获得线索：%s"), *Clue->Body.Zh), FString::Printf(TEXT("New clue: %s"), *Clue->Body.En)), 6.f);
	}
	else
	{
		ShowCaption(FReelText(FString::Printf(TEXT("「%s」已经记录在 Archive 的线索中。"), *Clue->Title.Zh),
			FString::Printf(TEXT("\"%s\" is already recorded in your Archive."), *Clue->Title.En)), 3.f);
	}
}

void AReelGameMode::TakeRealKey(const FReelText& Message)
{
	if (bHasRealKey)
	{
		return;
	}
	bHasRealKey = true;
	++RealKeyTakeCount;
	RefreshPresence();
	UpdateHeldVisual();
	ShowCaption(Message, 4.5f);
	UE_LOG(LogTemp, Display, TEXT("[Reel01] Real key taken (count %d)"), RealKeyTakeCount);
}

void AReelGameMode::OnInteract(AReelProp* Focus)
{
	if (!Focus)
	{
		return;
	}
	if (bScanning && Focus->bScanTarget)
	{
		ScanProp(Focus);
		return;
	}
	const FName Id = Focus->PropId;

	// ---- 冻结历史中 ----
	if (IsInHistory())
	{
		if (Id == Id_LivingDoor)
		{
			ShowCaption(ReconStep >= 2 ? FReelText(TEXT("通往客厅的门开着。"), TEXT("The living-room door stands open."))
				: FReelText(TEXT("通往客厅的门锁着。"), TEXT("The living-room door is locked.")), 3.f);
		}
		else if (Id == Id_FrontDoor)
		{
			ShowCaption(TEXT("房子的大门。"), TEXT("The front door of the house."), 2.5f);
		}
		else
		{
			ShowCaption(FReelText(FString::Printf(TEXT("%s。时间停在了这一刻。"), *Focus->DisplayName.Zh),
				FString::Printf(TEXT("%s. Time has stopped at this moment."), *Focus->DisplayName.En)), 3.f);
		}
		return;
	}

	// ---- 现实 ----
	if (Id == Id_Letter)
	{
		bLetterOpen = true;
		bScanning = false;
	}
	else if (Id == Id_Reel)
	{
		ShowCaption(TEXT("一卷陈旧的胶卷。"), TEXT("An old film reel."), 3.f);
	}
	else if (Id == Id_Cabinet)
	{
		if (bOverlayActive) { ShowCaption(TEXT("鞋柜被第五帧的历史状态覆盖着，边缘在微微闪烁。"), TEXT("The cabinet is overlaid with its state from frame 5; its edges flicker faintly."), 3.5f); }
		else { ShowCaption(TEXT("一只老旧的鞋柜。"), TEXT("An old shoe cabinet."), 2.5f); }
	}
	else if (Id == Id_Jar)
	{
		bJarOpened = true;
		RefreshPresence();
		if (bHasRealKey)
		{
			ShowCaption(TEXT("你掀开壶盖。壶里空空的。"), TEXT("You lift the lid. The jar is empty."), 3.5f);
		}
		else
		{
			ShowCaption(TEXT("你掀开壶盖——壶里躺着一把旧钥匙。"), TEXT("You lift the lid. An old key lies inside the jar."), 4.f);
		}
	}
	else if (Id == Id_JarOpen || Id == Id_RealKey)
	{
		ShowCaption(bHasRealKey ? FReelText(TEXT("瓷壶里空空的。"), TEXT("The jar is empty."))
			: FReelText(TEXT("壶里躺着一把旧钥匙。"), TEXT("An old key lies inside the jar.")), 3.f);
	}
	else if (Id == Id_OverlayJar)
	{
		ShowCaption(bHasRealKey ? FReelText(TEXT("历史中的瓷壶。壶里已经空了。"), TEXT("The jar from history. It is empty now."))
			: FReelText(TEXT("历史中的瓷壶盖得严严实实。壶盖下面，静静躺着一把旧钥匙。"), TEXT("The jar from history, its lid firmly on. Beneath the lid lies an old key.")), 4.f);
	}
	else if (Id == Id_OverlayShoes)
	{
		ShowCaption(TEXT("父亲的皮鞋——来自第五帧的历史。"), TEXT("Father's leather shoes, carried over from frame 5."), 3.f);
	}
	else if (Id == Id_LivingDoor)
	{
		if (bDoorUnlocked)
		{
			if (PlayTime - LivingConfirmTime < 4.f)
			{
				EnterLivingLevel();
			}
			else
			{
				LivingConfirmTime = PlayTime;
				ShowCaption(TEXT("客厅门开着。再按一次 E 前往原有的 Heritage 客厅关卡。"), TEXT("The door is open. Press E again to go to the original Heritage living-room level."), 4.f);
			}
		}
		else if (bHasRealKey)
		{
			bDoorUnlocked = true;
			Focus->SetPivotYaw(-95.f, false);
			UpdateHeldVisual();
			ShowCaption(TEXT("咔哒。钥匙转动了，客厅门缓缓打开。"), TEXT("Click. The key turns, and the living-room door swings open."), 5.f);
			UE_LOG(LogTemp, Display, TEXT("[Reel01] Living-room door unlocked"));
		}
		else
		{
			ShowCaption(TEXT("客厅门锁着。"), TEXT("The living-room door is locked."), 2.5f);
		}
	}
	else if (Id == Id_FrontDoor)
	{
		ShowCaption(TEXT("房子的大门。现在它紧紧关着。"), TEXT("The front door of the house. It is shut tight."), 2.5f);
	}
	else
	{
		ShowCaption(Focus->DisplayName, 2.5f);
	}
}

void AReelGameMode::OnUse(AReelProp* Focus)
{
	if (!Focus)
	{
		return;
	}
	const FName Id = Focus->PropId;

	// ---- 第四帧：历史重构（玩家的动作映射为父亲当年的动作） ----
	if (bReconstructing)
	{
		if (ReconStep >= 3)
		{
			return;
		}
		if (Id == Id_HistKeys && !bHoldingHistKeys)
		{
			Focus->bEnabled = false;
			if (AReelProp* Father = FindProp(Id_Father)) { Father->bEnabled = false; }
			RefreshPresence();
			bHoldingHistKeys = true;
			ReconStep = 1;
			UpdateHeldVisual();
			ShowCaption(TEXT("【历史重构】你接过了父亲的动作——父亲拿着钥匙。"), TEXT("[Reconstruction] You take over Father's movements. Father holds the keys."), 4.5f);
		}
		else if (Id == Id_LivingDoor)
		{
			if (bHoldingHistKeys && ReconStep == 1)
			{
				Focus->SetPivotYaw(-95.f, false);
				ReconStep = 2;
				ShowCaption(TEXT("【历史重构】父亲用钥匙打开了客厅门。"), TEXT("[Reconstruction] Father unlocks the living-room door."), 4.f);
			}
			else if (ReconStep < 1)
			{
				ShowCaption(TEXT("门锁着。"), TEXT("The door is locked."), 2.5f);
			}
		}
		else if (Id == Id_HistJar)
		{
			if (bHoldingHistKeys && ReconStep == 2)
			{
				bHoldingHistKeys = false;
				ReconStep = 3;
				UpdateHeldVisual();
				BuildReconstruction(true);
				ShowCaption(TEXT("【历史重构】父亲顺手把钥匙放进青花瓷壶，正要盖上壶盖；\n姐姐拿起蛋糕和花，准备把花递给弟弟——"),
					TEXT("[Reconstruction] Father drops the keys into the porcelain jar and is about to put the lid back on;\nthe sister picks up the cake and flowers, about to hand the flowers to her brother..."), 5.f);
				RunAfter(3.5f, [this]() { FadeThen([this]() { FinishReconstruction(); }); });
			}
			else
			{
				ShowCaption(TEXT("这一刻似乎还没有到来。"), TEXT("That moment does not seem to have come yet."), 2.5f);
			}
		}
		else
		{
			ShowCaption(TEXT("这样做不会改变什么。"), TEXT("Doing that would not change anything."), 2.f);
		}
		return;
	}

	// ---- 完整帧：只能观察，不能修改 ----
	if (IsInHistory())
	{
		ShowCaption(TEXT("这一帧的历史已经完整记录下来，无法改变。"), TEXT("This frame of history is already complete. It cannot be changed."), 3.f);
		return;
	}

	// ---- 现实 ----
	if ((Id == Id_RealKey || Id == Id_JarOpen) && bJarOpened && !bHasRealKey)
	{
		TakeRealKey(FReelText(TEXT("你从瓷壶里取出了一把旧钥匙。"), TEXT("You take an old key out of the jar.")));
	}
	else if (Id == Id_OverlayJar && !bHasRealKey)
	{
		// 历史覆盖只是同一只瓷壶的历史呈现：取到的仍是那唯一的一把钥匙
		TakeRealKey(FReelText(TEXT("你掀开历史中的壶盖，取出了那把旧钥匙——它一直都在这里。"), TEXT("You lift the lid of the jar from history and take the old key. It was here all along.")));
	}
	else if (Id == Id_Jar)
	{
		ShowCaption(TEXT("壶盖盖着。"), TEXT("The lid is on."), 2.f);
	}
	else
	{
		ShowCaption(TEXT("这里没有可以拿起的东西。"), TEXT("There is nothing here to pick up."), 2.f);
	}
}

void AReelGameMode::OnPaste(AReelProp* Focus)
{
	if (bArchiveOpen)
	{
		if (bCropMode || !bReelBrowser)
		{
			return;
		}
		if (bFrame5Cut)
		{
			if (ArchiveFrame == 4)
			{
				DoReturnFilm();
			}
			else
			{
				ShowCaption(TEXT("历史胶片应该归还到它被裁剪的那一帧。"), TEXT("The film should be returned to the frame it was cut from."), 3.f);
			}
		}
		return;
	}

	if (!bHoldingFilm)
	{
		ShowCaption(TEXT("你手里没有可以粘贴的胶片。"), TEXT("You have no film to paste."), 2.5f);
		return;
	}
	if (IsInHistory())
	{
		ShowCaption(TEXT("冻结历史中无法粘贴胶片。"), TEXT("Film cannot be pasted inside frozen history."), 2.5f);
		return;
	}
	const bool bMatches = Focus && (Focus->PropId == Id_Cabinet || Focus->PropId == Id_Jar || Focus->PropId == Id_JarOpen
		|| Focus->PropId == Id_JarLid || Focus->PropId == Id_RealKey);
	if (bMatches)
	{
		DoPaste();
	}
	else
	{
		ShowCaption(TEXT("这里和胶片里的画面对不上。"), TEXT("This place does not match the image on the film."), 2.5f);
	}
}

// ---------------------------------------------------------------------------
// Archive
// ---------------------------------------------------------------------------

void AReelGameMode::OpenArchive()
{
	if (bReconstructing && ReconStep >= 3)
	{
		return;
	}
	bScanning = false;
	bArchiveOpen = true;
	bCropMode = false;
	bReelBrowser = false;
	SetCursorMode(true);
	// 每次打开 Archive 都重新拍摄胶卷画面片刻（防止首次运行时着色器尚未编译完成导致画面缺失）
	CaptureWarmup = FMath::Max(CaptureWarmup, 0.6f);
}

void AReelGameMode::CloseArchive()
{
	bArchiveOpen = false;
	bCropMode = false;
	bReelBrowser = false;
	bRequestNotesUnfocus = true;
	if (NotesSaveCountdown > 0.f)
	{
		SaveProgressNow();
	}
	if (!bHelpOpen)
	{
		SetCursorMode(false);
	}
}

void AReelGameMode::SetArchiveTab(EReelArchiveTab Tab)
{
	if (ArchiveTab != Tab)
	{
		ArchiveTab = Tab;
		ClueScroll = 0.f;
		bRequestNotesUnfocus = true;
		if (NotesSaveCountdown > 0.f)
		{
			SaveProgressNow();
		}
	}
}

void AReelGameMode::OpenReelBrowser()
{
	if (!bReelCollected)
	{
		ShowCaption(TEXT("还没有收集到任何胶卷。"), TEXT("You have not collected any film reels yet."), 2.5f);
		return;
	}
	bReelBrowser = true;
	bCropMode = false;
	CaptureWarmup = FMath::Max(CaptureWarmup, 0.6f);
}

void AReelGameMode::OnArchiveConfirm()
{
	if (!bReelBrowser)
	{
		if (ArchiveTab == EReelArchiveTab::Reels) { OpenReelBrowser(); }
		else if (ArchiveTab == EReelArchiveTab::Notes) { bRequestNotesFocus = true; }
		return;
	}
	if (bCropMode)
	{
		return;
	}
	if (ArchiveFrame == 3 && bRestoring)
	{
		return;
	}
	if (IsInHistory() && HistoryFrame == ArchiveFrame && !(ArchiveFrame == 3 && !bFrame4Repaired && !bReconstructing))
	{
		CloseArchive();
		return;
	}
	EnterHistory(ArchiveFrame);
}

void AReelGameMode::NavigateArchive(int32 Delta)
{
	if (!bReelCollected || bCropMode)
	{
		return;
	}
	ArchiveFrame = FMath::Clamp(ArchiveFrame + Delta, 0, 4);
}

void AReelGameMode::OnClick()
{
	if (!bArchiveOpen)
	{
		return;
	}
	const FVector2D VP = GetViewportPixelSize();
	const FVector2D Mouse = GetMousePixel();
	if (!bReelBrowser)
	{
		const FReelArchiveShell Shell = ComputeArchiveShell(VP);
		for (int32 i = 0; i < 4; ++i)
		{
			if (Shell.Nav[i].IsInside(Mouse))
			{
				SetArchiveTab(static_cast<EReelArchiveTab>(i));
				return;
			}
		}
		if (ArchiveTab == EReelArchiveTab::Reels && bReelCollected && Shell.ReelCard.IsInside(Mouse))
		{
			OpenReelBrowser();
		}
		return;
	}
	const FReelArchiveLayout Layout = ComputeArchiveLayout(VP);
	if (bCropMode)
	{
		if (Layout.CropRect.IsInside(Mouse))
		{
			DoCrop();
		}
		else
		{
			ShowCaption(TEXT("这里没有可以带回现实的历史物体。"), TEXT("There is nothing here worth bringing back to reality."), 2.5f);
		}
		return;
	}
	if (Layout.LeftArrow.IsInside(Mouse) || Layout.LeftPeek.IsInside(Mouse)) { NavigateArchive(-1); }
	else if (Layout.RightArrow.IsInside(Mouse) || Layout.RightPeek.IsInside(Mouse)) { NavigateArchive(1); }
}

void AReelGameMode::OnCropKey()
{
	if (bCropMode)
	{
		bCropMode = false;
		return;
	}
	if (!bFrame4Repaired || bRestoring)
	{
		ShowCaption(TEXT("胶卷还没有修复完整，现在无法裁剪。"), TEXT("The reel is not fully restored yet, so it cannot be cropped."), 3.f);
		return;
	}
	if (bFrame5Cut)
	{
		ShowCaption(TEXT("你已经裁剪过一份历史胶片了。先把它归还。"), TEXT("You have already cut a piece of film. Return it first."), 3.f);
		return;
	}
	if (ArchiveFrame != 4)
	{
		ShowCaption(TEXT("这一帧里没有可以带回现实的历史物体。"), TEXT("Nothing in this frame can be brought back to reality."), 3.f);
		return;
	}
	bCropMode = true;
	ShowCaption(TEXT("裁剪模式：移动鼠标选择历史物体，按左键裁剪。"), TEXT("Crop mode: move the mouse over a historical object and left-click to cut it out."), 4.f);
}

FString AReelGameMode::GetTabName(EReelArchiveTab Tab)
{
	switch (Tab)
	{
	case EReelArchiveTab::Clues: return T(TEXT("已收集线索"), TEXT("Clues"));
	case EReelArchiveTab::Map:   return T(TEXT("地图"), TEXT("Map"));
	case EReelArchiveTab::Reels: return T(TEXT("已收集胶卷"), TEXT("Film Reels"));
	default:                     return T(TEXT("自定义笔记"), TEXT("Notes"));
	}
}

FString AReelGameMode::GetFrameDescription(int32 Index) const
{
	switch (Index)
	{
	case 0: return T(TEXT("姐弟在玄关准备迎接父亲。"), TEXT("The sister and brother wait in the foyer to welcome Father."));
	case 1: return T(TEXT("父亲推开大门，回到了家。"), TEXT("Father opens the front door and comes home."));
	case 2: return T(TEXT("父亲和两个孩子拥抱在一起。"), TEXT("Father and the two children hug."));
	case 3: return bFrame4Repaired ? T(TEXT("父亲打开了客厅门，把钥匙留在了青花瓷壶里。"), TEXT("Father has opened the living-room door and left the keys in the porcelain jar."))
		: T(TEXT("这一帧的画面缺失了。"), TEXT("This frame is missing."));
	case 4: return T(TEXT("一家人走向客厅。"), TEXT("The family heads into the living room."));
	default: return FString();
	}
}

FString AReelGameMode::GetFrameStatusText(int32 Index) const
{
	if (Index == 3 && bRestoring)
	{
		return T(TEXT("正在修复……"), TEXT("Restoring..."));
	}
	if (Index == 4 && bFrame5Cut)
	{
		return T(TEXT("此处已被裁剪 · [P] 归还胶片"), TEXT("A piece has been cut out · [P] Return the film"));
	}
	return FString();
}

FString AReelGameMode::GetArchiveHint() const
{
	if (!bReelBrowser)
	{
		FString Hint = T(TEXT("[1-4] 或点击切换分类    [Esc] / CapsLock 关闭"), TEXT("[1-4] or click to switch sections    [Esc] / CapsLock Close"));
		if (ArchiveTab == EReelArchiveTab::Clues) { Hint += T(TEXT("    滚轮 / ↑↓ 滚动"), TEXT("    Wheel / Up-Down Scroll")); }
		if (ArchiveTab == EReelArchiveTab::Reels && bReelCollected) { Hint += T(TEXT("    [Enter] 打开胶卷"), TEXT("    [Enter] Open reel")); }
		if (ArchiveTab == EReelArchiveTab::Notes) { Hint += T(TEXT("    点击文本框开始书写，[Esc] 结束编辑"), TEXT("    Click the text box to write, [Esc] to stop editing")); }
		return Hint;
	}
	if (bCropMode)
	{
		return T(TEXT("裁剪模式：移动鼠标选择历史物体，左键确认    [X] / [Esc] 取消"), TEXT("Crop mode: hover a historical object, left-click to confirm    [X] / [Esc] Cancel"));
	}
	FString Hint = T(TEXT("A / D、← / → 或点击箭头切换帧    [Enter] 进入历史    [Esc] 返回胶卷列表    CapsLock 关闭"),
		TEXT("A / D, Left / Right or click the arrows    [Enter] Enter history    [Esc] Back to reels    CapsLock Close"));
	if (ArchiveFrame == 4 && bFrame4Repaired && !bRestoring && !bFrame5Cut) { Hint += T(TEXT("    [X] 裁剪"), TEXT("    [X] Crop")); }
	if (ArchiveFrame == 4 && bFrame5Cut) { Hint += T(TEXT("    [P] 归还胶片"), TEXT("    [P] Return film")); }
	return Hint;
}

FString AReelGameMode::GetHistoryLabel() const
{
	if (!IsInHistory())
	{
		return FString();
	}
	if (bReconstructing)
	{
		return T(TEXT("冻结历史 · Reel 01 · 第四帧（缺失）"), TEXT("Frozen history · Reel 01 · Frame 4 (missing)"));
	}
	return FString::Printf(TEXT("%s%d"), *T(TEXT("冻结历史 · Reel 01 · 第 "), TEXT("Frozen history · Reel 01 · Frame ")), HistoryFrame + 1)
		+ T(TEXT(" 帧"), TEXT(""));
}

// ---------------------------------------------------------------------------
// 冻结历史
// ---------------------------------------------------------------------------

void AReelGameMode::EnterHistory(int32 FrameIndex)
{
	if (!bReelCollected || FrameIndex < 0 || FrameIndex > 4)
	{
		return;
	}
	CloseArchive();
	FadeThen([this, FrameIndex]()
	{
		APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
		if (!IsInHistory() && Pawn)
		{
			RealityReturnLocation = Pawn->GetActorLocation();
			RealityReturnRotation = Pawn->GetController() ? Pawn->GetController()->GetControlRotation() : Pawn->GetActorRotation();
		}
		// 从另一帧切换过来：先清理上一帧（未完成的重构会重置）
		if (bReconstructing)
		{
			ResetReconstruction();
			bReconstructing = false;
		}
		HistoryFrame = FrameIndex;
		bScanning = false;
		bHoldingHistKeys = false;

		FVector Stand;
		if (FrameIndex == 3 && !bFrame4Repaired)
		{
			bReconstructing = true;
			ResetReconstruction();
			for (APointLight* Light : FoyerLights)
			{
				if (Light) { Light->GetLightComponent()->SetLightColor(FLinearColor(0.8f, 0.88f, 1.0f)); }
			}
			Stand = HistoryStandLocal;
			ShowCaption(TEXT("【冻结历史 · 第四帧】这一帧缺失了。时间停在了拥抱之后，所有人都一动不动。"),
				TEXT("[Frozen history · Frame 4] This frame is missing. Time has stopped right after the hug; no one moves."), 6.f);
		}
		else
		{
			Stand = FrameOrigin(FrameIndex) + HistoryStandLocal;
			ShowCaption(FReelText(
				FString::Printf(TEXT("【冻结历史 · 第%d帧】你可以观察和扫描这里的物品，但无法改变已经记录下来的历史。"), FrameIndex + 1),
				FString::Printf(TEXT("[Frozen history · Frame %d] You can look around and scan objects here, but you cannot change recorded history."), FrameIndex + 1)), 6.f);
		}
		RefreshPresence();
		if (Pawn)
		{
			Pawn->TeleportTo(Stand, FRotator(0.f, 180.f, 0.f), false, true);
			if (AController* C = Pawn->GetController()) { C->SetControlRotation(FRotator(-5.f, 180.f, 0.f)); }
		}
		UpdateHeldVisual();
		UE_LOG(LogTemp, Display, TEXT("[Reel01] Entered history frame %d (reconstruction=%d)"), FrameIndex + 1, bReconstructing ? 1 : 0);
	});
}

void AReelGameMode::ResetReconstruction()
{
	BuildReconstruction(false);
	ReconStep = 0;
	bHoldingHistKeys = false;
	if (AReelProp* Door = FindProp(Id_LivingDoor))
	{
		Door->SetPivotYaw(bReconstructing ? 0.f : (bDoorUnlocked ? -95.f : 0.f), true);
	}
}

void AReelGameMode::LeaveHistory(bool bReturnToBrowser)
{
	const int32 FromFrame = HistoryFrame;
	FadeThen([this, bReturnToBrowser, FromFrame]()
	{
		if (bReconstructing)
		{
			// 未完成的重构不会保留：下次进入时从头开始，不会卡关
			bReconstructing = false;
			ResetReconstruction();
		}
		for (APointLight* Light : FoyerLights)
		{
			if (Light) { Light->GetLightComponent()->SetLightColor(FLinearColor(1.f, 0.84f, 0.66f)); }
		}
		if (AReelProp* Door = FindProp(Id_LivingDoor)) { Door->SetPivotYaw(bDoorUnlocked ? -95.f : 0.f, true); }
		HistoryFrame = -1;
		bHoldingHistKeys = false;
		bScanning = false;
		RefreshPresence();
		if (APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0))
		{
			Pawn->TeleportTo(RealityReturnLocation, FRotator(0.f, RealityReturnRotation.Yaw, 0.f), false, true);
			if (AController* C = Pawn->GetController()) { C->SetControlRotation(RealityReturnRotation); }
		}
		UpdateHeldVisual();
		UE_LOG(LogTemp, Display, TEXT("[Reel01] Left history frame %d"), FromFrame + 1);
		if (bReturnToBrowser)
		{
			OpenArchive();
			ArchiveTab = EReelArchiveTab::Reels;
			bReelBrowser = true;
			ArchiveFrame = FMath::Clamp(FromFrame, 0, 4);
		}
	});
}

void AReelGameMode::FinishReconstruction()
{
	// 第四帧完成：回到现实，在 Archive 中以碎片拼合的方式恢复第四帧
	bReconstructing = false;
	HistoryFrame = -1;
	ReconStep = 0;
	bHoldingHistKeys = false;
	BuildReconstruction(false);
	for (APointLight* Light : FoyerLights)
	{
		if (Light) { Light->GetLightComponent()->SetLightColor(FLinearColor(1.f, 0.84f, 0.66f)); }
	}
	if (AReelProp* Door = FindProp(Id_LivingDoor)) { Door->SetPivotYaw(bDoorUnlocked ? -95.f : 0.f, true); }
	RefreshPresence();
	if (APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		Pawn->TeleportTo(RealityReturnLocation, FRotator(0.f, RealityReturnRotation.Yaw, 0.f), false, true);
		if (AController* C = Pawn->GetController()) { C->SetControlRotation(RealityReturnRotation); }
	}
	UpdateHeldVisual();

	bFrame4Repaired = true;
	bRestoring = true;
	RestoreProgress = 0.f;
	OpenArchive();
	ArchiveTab = EReelArchiveTab::Reels;
	bReelBrowser = true;
	ArchiveFrame = 3;
	ShowCaption(TEXT("历史重构完成：第四帧记录下了父亲当时的举动。"), TEXT("Reconstruction complete: frame 4 now records what Father did that day."), 4.f);
	UE_LOG(LogTemp, Display, TEXT("[Reel01] Frame 4 reconstructed"));
}

// ---------------------------------------------------------------------------
// 裁剪 / 粘贴 / 归还
// ---------------------------------------------------------------------------

void AReelGameMode::DoCrop()
{
	bCropMode = false;
	bFrame5Cut = true;
	bHoldingFilm = true;
	CropFlash = 1.f;
	ShowCaption(TEXT("咔嚓——你从第五帧裁下了“鞋柜与青花瓷壶”的历史状态，获得了一份历史胶片副本。"),
		TEXT("Snip. You cut the historical state of the shoe cabinet and jar out of frame 5 and now hold a copy of the film."), 5.f);
	RunAfter(1.6f, [this]()
	{
		if (bArchiveOpen)
		{
			CloseArchive();
		}
		UpdateHeldVisual();
	});
}

void AReelGameMode::DoPaste()
{
	bHoldingFilm = false;
	bOverlayActive = true;
	PasteFlash = 1.f;
	RefreshPresence();
	UpdateHeldVisual();
	for (FName Id : { Id_OverlayJar, Id_OverlayShoes })
	{
		if (AReelProp* P = FindProp(Id))
		{
			P->SetGlitch(true);
		}
	}
	ShowCaption(TEXT("历史胶片覆盖了现实：鞋柜回到了第五帧的样子——青花瓷壶盖着盖子，父亲的皮鞋放在鞋柜里。"),
		TEXT("The film overlays reality: the cabinet returns to how it looked in frame 5, the jar's lid on and Father's shoes on the shelf."), 6.f);
}

void AReelGameMode::DoReturnFilm()
{
	bFrame5Cut = false;
	bHoldingFilm = false;
	ReturnFlash = 1.f;
	bOverlayActive = false;
	for (FName Id : { Id_OverlayJar, Id_OverlayShoes })
	{
		if (AReelProp* P = FindProp(Id))
		{
			P->SetGlitch(false);
		}
	}
	RefreshPresence();
	UpdateHeldVisual();
	ShowCaption(TEXT("胶片归还到第五帧，画面恢复完整。现实中的历史覆盖随之消失。"), TEXT("The film is back in frame 5 and the image is whole again. The overlay in reality fades away."), 5.f);
	if (!bFilmReturned)
	{
		bFilmReturned = true;
		RunAfter(2.0f, [this]()
		{
			if (bArchiveOpen)
			{
				CloseArchive();
			}
			bShowEndCard = true;
		});
	}
}

void AReelGameMode::EnterLivingLevel()
{
	SaveProgressNow();
	FadeThen([this]()
	{
		UGameplayStatics::OpenLevel(this, FName(TEXT("/Game/L_Heritage_Livingroom_Blockout_v01")));
	});
}

// ---------------------------------------------------------------------------
// 手持物（第一人称视角下可见）
// ---------------------------------------------------------------------------

void AReelGameMode::UpdateHeldVisual()
{
	if (HeldVisual)
	{
		Props.Remove(HeldVisual);
		HeldVisual->Destroy();
		HeldVisual = nullptr;
	}
	AReelCharacter* Char = Cast<AReelCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Char)
	{
		return;
	}
	enum class EShow : uint8 { None, HistKeys, Film, Key };
	EShow Show = EShow::None;
	if (IsInHistory()) { Show = bHoldingHistKeys ? EShow::HistKeys : EShow::None; }
	else if (bHoldingFilm) { Show = EShow::Film; }
	else if (bHasRealKey && !bDoorUnlocked) { Show = EShow::Key; }
	if (Show == EShow::None)
	{
		return;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AReelProp* P = GetWorld()->SpawnActor<AReelProp>(AReelProp::StaticClass(), FTransform::Identity, Params);
	if (Show == EShow::Film)
	{
		// 一小段胶片：黑色片基 + 齿孔 + 画面（第五帧的影像）；朝向镜头的一面是本地 +X
		P->AddPart(EReelShape::Box, FVector(0.f, 0.f, 0.f), FVector(0.3f, 14.f, 9.6f), FLinearColor(0.03f, 0.03f, 0.035f));
		for (int32 i = 0; i < 6; ++i)
		{
			const float Y = -5.8f + i * 2.3f;
			P->AddPart(EReelShape::Box, FVector(0.2f, Y, 4.05f), FVector(0.2f, 1.0f, 0.8f), FLinearColor(0.75f, 0.72f, 0.65f));
			P->AddPart(EReelShape::Box, FVector(0.2f, Y, -4.05f), FVector(0.2f, 1.0f, 0.8f), FLinearColor(0.75f, 0.72f, 0.65f));
		}
		UStaticMeshComponent* Panel = P->AddPart(EReelShape::Box, FVector(0.2f, 0.f, 0.f), FVector(0.15f, 12.4f, 6.9f), FLinearColor(0.75f, 0.6f, 0.4f));
		if (FrameTargets.IsValidIndex(4))
		{
			P->SetPartTexture(Panel, TextureMaterial, FrameTargets[4]);
		}
		P->AttachToComponent(Char->Camera, FAttachmentTransformRules::KeepRelativeTransform);
		P->SetActorRelativeLocation(FVector(40.f, 12.f, -10.f));
		P->SetActorRelativeRotation(FRotator(-6.f, 200.f, 4.f));
	}
	else
	{
		// 钥匙
		P->AddPart(EReelShape::Cylinder, FVector::ZeroVector, FVector(2.6f, 2.6f, 0.5f), FLinearColor(0.85f, 0.65f, 0.22f), FRotator(90.f, 0.f, 0.f));
		P->AddPart(EReelShape::Box, FVector(0.f, 0.f, -3.2f), FVector(0.5f, 0.9f, 4.4f), FLinearColor(0.85f, 0.65f, 0.22f));
		P->AddPart(EReelShape::Box, FVector(0.f, 0.7f, -4.6f), FVector(0.5f, 0.8f, 0.8f), FLinearColor(0.85f, 0.65f, 0.22f));
		if (Show == EShow::HistKeys)
		{
			P->AddPart(EReelShape::Box, FVector(0.f, 1.3f, -2.8f), FVector(0.5f, 0.9f, 4.0f), FLinearColor(0.75f, 0.75f, 0.78f));
		}
		P->AttachToComponent(Char->Camera, FAttachmentTransformRules::KeepRelativeTransform);
		P->SetActorRelativeLocation(FVector(36.f, 12.f, -9.f));
		P->SetActorRelativeRotation(FRotator(0.f, 70.f, 25.f));
	}
	P->MakeHeldVisual();
	HeldVisual = P;
}

// ---------------------------------------------------------------------------
// HUD 文本（全部按当前语言实时生成）
// ---------------------------------------------------------------------------

FString AReelGameMode::GetPromptText(const AReelProp* Focus) const
{
	if (!Focus)
	{
		return FString();
	}
	const FName Id = Focus->PropId;
	const FString Name = Focus->DisplayName.Get();
	const FString Inspect = T(TEXT("[E] 调查 "), TEXT("[E] Inspect ")) + Name;

	if (bScanning && Focus->bScanTarget)
	{
		return Focus->bScanned ? T(TEXT("[E] 扫描（已记录）"), TEXT("[E] Scan (recorded)")) : T(TEXT("[E] 扫描"), TEXT("[E] Scan"));
	}

	if (bReconstructing)
	{
		if (Id == Id_HistKeys && !bHoldingHistKeys) { return T(TEXT("[F] 拿起 "), TEXT("[F] Pick up ")) + Name; }
		if (Id == Id_LivingDoor && bHoldingHistKeys && ReconStep == 1) { return T(TEXT("[F] 用钥匙开门"), TEXT("[F] Unlock the door")); }
		if (Id == Id_HistJar && bHoldingHistKeys) { return T(TEXT("[F] 放下钥匙"), TEXT("[F] Put down the keys")); }
		return Inspect;
	}
	if (IsInHistory())
	{
		return Inspect;
	}

	if (Id == Id_Letter) { return T(TEXT("[E] 阅读委托信"), TEXT("[E] Read the letter")); }
	if (bHoldingFilm && (Id == Id_Cabinet || Id == Id_Jar || Id == Id_JarOpen || Id == Id_JarLid || Id == Id_RealKey))
	{
		return T(TEXT("[P] 粘贴历史胶片"), TEXT("[P] Paste the film"));
	}
	if ((Id == Id_JarOpen || Id == Id_RealKey) && !bHasRealKey) { return T(TEXT("[F] 拿起 旧钥匙"), TEXT("[F] Pick up the old key")); }
	if (Id == Id_OverlayJar && !bHasRealKey) { return T(TEXT("[E] 调查  [F] 拿起"), TEXT("[E] Inspect  [F] Pick up")); }
	if (Id == Id_LivingDoor)
	{
		if (bDoorUnlocked) { return T(TEXT("[E] 前往客厅（原有关卡）"), TEXT("[E] Go to the living room (original level)")); }
		if (bHasRealKey) { return T(TEXT("[E] 用钥匙开门"), TEXT("[E] Unlock with the key")); }
	}
	return Inspect;
}

TArray<FString> AReelGameMode::GetStatusLines() const
{
	TArray<FString> Lines;
	if (IsInHistory())
	{
		if (bHoldingHistKeys) { Lines.Add(T(TEXT("手持：父亲的钥匙串"), TEXT("Holding: Father's keys"))); }
		return Lines;
	}
	if (bHoldingFilm) { Lines.Add(T(TEXT("手持：历史胶片副本"), TEXT("Holding: copy of the film"))); }
	if (bHasRealKey) { Lines.Add(T(TEXT("持有：旧钥匙"), TEXT("Carrying: old key"))); }
	if (bOverlayActive) { Lines.Add(T(TEXT("历史覆盖中：鞋柜（第五帧）"), TEXT("History overlay: shoe cabinet (frame 5)"))); }
	return Lines;
}

TArray<FString> AReelGameMode::GetBaseHints() const
{
	return {
		T(TEXT("WASD — 移动"), TEXT("WASD — Move")),
		T(TEXT("鼠标 — 观察"), TEXT("Mouse — Look")),
		T(TEXT("Tab — 摄影机"), TEXT("Tab — Camera")),
		T(TEXT("E — 交互"), TEXT("E — Interact")),
		T(TEXT("CapsLock — Archive"), TEXT("CapsLock — Archive")),
	};
}

TArray<FString> AReelGameMode::GetContextHints() const
{
	TArray<FString> Hints;
	if (bScanning) { Hints.Add(T(TEXT("[E] 扫描对焦的物品"), TEXT("[E] Scan the focused object"))); }
	if (IsInHistory()) { Hints.Add(T(TEXT("[Esc] / [Backspace] 离开历史"), TEXT("[Esc] / [Backspace] Leave history"))); }
	if (!IsInHistory() && bHoldingFilm) { Hints.Add(T(TEXT("[P] 粘贴"), TEXT("[P] Paste"))); }
	return Hints;
}

TArray<FString> AReelGameMode::GetHelpLines() const
{
	return {
		T(TEXT("WASD — 移动"), TEXT("WASD — Move")),
		T(TEXT("鼠标 — 观察"), TEXT("Mouse — Look around")),
		T(TEXT("长按 Tab — 侦查摄影机；对焦到物品时按 E 扫描"), TEXT("Hold Tab — Investigation camera; press E to scan a focused object")),
		T(TEXT("E — 调查 / 交互 / 阅读"), TEXT("E — Inspect / interact / read")),
		T(TEXT("F — 拿起或放下可以操作的物品"), TEXT("F — Pick up or put down objects that can be handled")),
		T(TEXT("CapsLock — 打开 / 关闭 Archive（线索、地图、胶卷、笔记）"), TEXT("CapsLock — Open / close the Archive (clues, map, reels, notes)")),
		T(TEXT("Archive 胶卷中：A / D 切换帧，Enter 进入历史，Esc 返回列表"), TEXT("In a reel: A / D switch frames, Enter enters history, Esc goes back")),
		T(TEXT("X — 在胶卷中进入裁剪模式；鼠标左键确认"), TEXT("X — Crop mode on a film frame; left-click to confirm")),
		T(TEXT("P — 粘贴历史胶片 / 在被裁剪的帧上归还胶片"), TEXT("P — Paste a piece of film / return it on the frame it came from")),
		T(TEXT("Esc / Backspace — 关闭界面，或离开冻结历史"), TEXT("Esc / Backspace — Close a window, or leave frozen history")),
		T(TEXT("H — 帮助    ~ — 切换中文 / English"), TEXT("H — Help    ~ — Switch English / Chinese")),
	};
}

FString AReelGameMode::GetLetterText()
{
	if (ReelLoc::IsEnglish())
	{
		return TEXT(
			"Dear Investigator,\n"
			"\n"
			"I am sorry that my health does not allow me to come back here in person to help with your investigation.\n"
			"\n"
			"Too many secrets of this old house have been buried by the shifting sands of time. I am past fifty now, and time is slowly wearing away my memories of this place as well.\n"
			"\n"
			"So I hope you can help me unravel the mysteries buried deep in this house, and find the traces my family once left here.\n"
			"\n"
			"You can use the \"investigation camera\" you carry to find key objects in the rooms. They will surely help your discoveries.\n"
			"\n"
			"Also, if you find film reels in the house, they should give you useful information. After so many years the film is bound to be damaged, but I know you are an expert in film restoration. Please restore it using the clues you find and your own re-enactment.\n"
			"\n"
			"Once a reel has been restored, you can cut out any part of it and paste it onto the matching place in reality. I believe you will make a surprising discovery.\n"
			"\n"
			"Thank you again.\n"
			"\n"
			"Best regards,\n"
			"Alisa");
	}
	return TEXT(
		"尊敬的调查员，\n"
		"\n"
		"由于我的身体原因，没办法亲自回到这里为您的调查提供帮助，深感抱歉。\n"
		"\n"
		"关于这栋古宅，有太多秘密被时间的流沙淹没，而如今我已年过半百，时间也同样在一点一点侵蚀掉我对这里的记忆。\n"
		"\n"
		"所以，希望你能帮我解开深埋在这栋房子里的谜团，并找到我家人们曾经存在过的痕迹。\n"
		"\n"
		"您可以使用您随身携带的“侦查摄影机”，在房间里找到关键物品，这些物件一定对您的发觉有所帮助。\n"
		"\n"
		"此外，如果您在房间内找到了胶卷，应该也能为您提供有用的信息。这么多年过去，胶卷难免破损，但我知道您精通胶卷修复术，还请您务必通过搜索到的线索，以及自己的亲身演绎，完成对胶卷的修复。\n"
		"\n"
		"您可以在一段胶卷修复完成后，把任意一部分裁剪下来，贴到现实中对应的位置，想必您会有惊奇的发现。\n"
		"\n"
		"再次表达感谢。\n"
		"\n"
		"祝好\n"
		"Alisa");
}
