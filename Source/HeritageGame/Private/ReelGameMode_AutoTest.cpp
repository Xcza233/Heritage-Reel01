// Reel 01 v0.2 自动化验收测试（命令行 -ReelAutoTest，可加 -ReelShots 截图；-ReelAutoTestNotes 为“重启后笔记仍在”的第二段测试）
// 通过真实的 PlayerInput 注入游戏按键、真实的 Slate 事件向笔记框输入文字、真实的射线检测焦点，覆盖验收测试 A–J。
#include "ReelGameMode.h"

#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "HAL/PlatformMisc.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Paths.h"
#include "ReelCharacter.h"
#include "ReelProp.h"
#include "UnrealClient.h"

namespace
{
	const TCHAR* GExpectedNotes = TEXT("线索：钥匙会不会一直在瓷壶里？\nNote ABC 123 - father, jar, key.");

	void SlateType(const FString& Text)
	{
		for (const TCHAR Ch : Text)
		{
			if (Ch == TEXT('\n'))
			{
				const FKeyEvent Ev(EKeys::Enter, FModifierKeysState(), 0, false, 13, 13);
				FSlateApplication::Get().ProcessKeyDownEvent(Ev);
				FSlateApplication::Get().ProcessKeyCharEvent(FCharacterEvent(TEXT('\r'), FModifierKeysState(), 0, false));
				FSlateApplication::Get().ProcessKeyUpEvent(Ev);
			}
			else
			{
				FSlateApplication::Get().ProcessKeyCharEvent(FCharacterEvent(Ch, FModifierKeysState(), 0, false));
			}
		}
	}

	void SlateKey(const FKey& Key)
	{
		const uint32* KeyCode = nullptr;
		const uint32* CharCode = nullptr;
		FInputKeyManager::Get().GetCodesFromKey(Key, KeyCode, CharCode);
		const FKeyEvent Ev(Key, FModifierKeysState(), 0, false, CharCode ? *CharCode : 0, KeyCode ? *KeyCode : 0);
		FSlateApplication::Get().ProcessKeyDownEvent(Ev);
		FSlateApplication::Get().ProcessKeyUpEvent(Ev);
	}

	/** 在目标所在房间内找一个站位：胶囊体不与场景重叠、从眼睛到目标的射线首先命中目标（物品检测时穿过人物） */
	bool AimAtProp(UWorld* World, AReelCharacter* Char, AReelProp* Prop, bool bThroughFigures)
	{
		if (!World || !Char || !Prop || !Prop->IsPresent())
		{
			return false;
		}
		const FVector Target = Prop->GetVisualBounds().GetCenter();
		FVector O = FVector::ZeroVector;
		if (Target.Y > 2500.f)
		{
			const int32 Frame = FMath::Clamp(FMath::RoundToInt((Target.Y - 3200.f) / 1500.f), 0, 4);
			O = AReelGameMode::FrameOrigin(Frame);
		}
		const FCollisionShape Capsule = FCollisionShape::MakeCapsule(30.f, 90.f);
		for (int32 Pass = 0; Pass < 2; ++Pass)
		for (float Dist : { 110.f, 150.f, 190.f, 80.f, 60.f })
		{
			for (int32 a = 0; a < 36; ++a)
			{
				const float Ang = a * 10.f;
				const FVector Dir(FMath::Cos(FMath::DegreesToRadians(Ang)), FMath::Sin(FMath::DegreesToRadians(Ang)), 0.f);
				const FVector Stand(Target.X + Dir.X * Dist, Target.Y + Dir.Y * Dist, 92.f);
				const FVector Rel = Stand - O;
				const bool bInFoyer = Rel.X > 35.f && Rel.X < 530.f && Rel.Y > -190.f && Rel.Y < 190.f;
				const bool bInLiving = Rel.X > 110.f && Rel.X < 430.f && Rel.Y < -260.f && Rel.Y > -520.f;
				if (!bInFoyer && !(bInLiving && Pass == 1))
				{
					continue;
				}
				FCollisionQueryParams Params(SCENE_QUERY_STAT(ReelAutoAim), false, Char);
				if (World->OverlapBlockingTestByChannel(Stand, FQuat::Identity, ECC_Pawn, Capsule, Params))
				{
					continue;
				}
				const FVector Eye = Stand + FVector(0.f, 0.f, 64.f);
				if (FVector::Dist(Eye, Target) > Char->InteractDistance - 20.f)
				{
					continue;
				}
				AActor* HitActor = nullptr;
				for (int32 k = 0; k < 4; ++k)
				{
					FHitResult Hit;
					if (!World->LineTraceSingleByChannel(Hit, Eye, Target + (Target - Eye).GetSafeNormal() * 40.f, ECC_Visibility, Params))
					{
						break;
					}
					const AReelProp* HitProp = Cast<AReelProp>(Hit.GetActor());
					if (bThroughFigures && HitProp && HitProp->bFigure && HitProp != Prop)
					{
						Params.AddIgnoredActor(Hit.GetActor());
						continue;
					}
					HitActor = Hit.GetActor();
					break;
				}
				if (HitActor == Prop)
				{
					Char->TeleportTo(Stand, FRotator(0.f, (Target - Eye).Rotation().Yaw, 0.f), false, true);
					if (AController* C = Char->GetController())
					{
						C->SetControlRotation((Target - Eye).Rotation());
					}
					return true;
				}
			}
		}
		return false;
	}
}

void AReelGameMode::AutoFail(const FString& Why)
{
	UE_LOG(LogTemp, Error, TEXT("[Reel01] AutoTest FAILED at step %d (%s): %s"), AutoIndex,
		AutoSteps.IsValidIndex(AutoIndex) ? *AutoSteps[AutoIndex].Name : TEXT("?"), *Why);
	bAutoDone = true;
	FGenericPlatformMisc::RequestExit(false);
}

void AReelGameMode::AutoKey(const FKey& Key, EInputEvent Event)
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC || !PC->PlayerInput)
	{
		AutoFail(TEXT("no PlayerInput"));
		return;
	}
	if (Event == IE_MAX || Event == IE_Pressed)
	{
		PC->PlayerInput->InputKey(FInputKeyParams(Key, IE_Pressed, 1.0, false));
	}
	if (Event == IE_MAX || Event == IE_Released)
	{
		PC->PlayerInput->InputKey(FInputKeyParams(Key, IE_Released, 0.0, false));
	}
}

void AReelGameMode::AutoShot(const FString& Name)
{
	if (!bAutoShots)
	{
		return;
	}
	const FString File = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("ReelShots") /
		FString::Printf(TEXT("%02d_%s.png"), AutoShotIndex++, *Name));
	FScreenshotRequest::RequestScreenshot(File, true, false);
	UE_LOG(LogTemp, Display, TEXT("[Reel01] Screenshot %s"), *File);
}

bool AReelGameMode::AutoAimAt(FName Id)
{
	AReelProp* Prop = FindProp(Id);
	AReelCharacter* Char = Cast<AReelCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	return AimAtProp(GetWorld(), Char, Prop, true);
}

void AReelGameMode::TickAutoTest(float DeltaSeconds)
{
	if (bAutoDone || !AutoSteps.IsValidIndex(AutoIndex))
	{
		return;
	}
	AutoStepTime += DeltaSeconds;
	if (AutoSteps[AutoIndex].Run())
	{
		++AutoIndex;
		AutoStepTime = 0.f;
		if (!AutoSteps.IsValidIndex(AutoIndex) && !bAutoDone)
		{
			bAutoDone = true;
			UE_LOG(LogTemp, Display, TEXT("[Reel01] AutoTest PASSED: %d checks"), AutoChecks);
			FGenericPlatformMisc::RequestExit(false);
		}
	}
}

// ---------------------------------------------------------------------------
// 第二段：重启后检查笔记与语言是否保留
// ---------------------------------------------------------------------------

void AReelGameMode::BuildNotesRestartTest()
{
	AutoSteps.Reset();
	AutoIndex = 0;
	auto Add = [this](const FString& Name, TFunction<bool()> Run) { AutoSteps.Add({ Name, MoveTemp(Run) }); };
	auto Expect = [this, Add](const FString& What, TFunction<bool()> Cond)
	{
		Add(TEXT("Expect ") + What, [this, What, Cond]()
		{
			if (Cond()) { ++AutoChecks; UE_LOG(LogTemp, Display, TEXT("[Reel01] CHECK OK  %s"), *What); return true; }
			if (AutoStepTime > 2.0f) { AutoFail(TEXT("expectation not met: ") + What); }
			return false;
		});
	};
	Add(TEXT("Wait"), [this]() { return !bOpening && AutoStepTime > 0.5f; });
	Expect(TEXT("[G] notes survived a restart"), [this]() { return Notes == GExpectedNotes; });
	Expect(TEXT("[H] language choice survived a restart (English)"), [this]() { return ReelLoc::IsEnglish(); });
	Add(TEXT("Open notes"), [this]() { AutoKey(EKeys::CapsLock); AutoKey(EKeys::Four); return true; });
	Expect(TEXT("[G] notes page shows after restart"), [this]() { return bArchiveOpen && ArchiveTab == EReelArchiveTab::Notes; });
	Add(TEXT("Shot"), [this]() { if (AutoStepTime < 0.05f) { AutoShot(TEXT("notes_after_restart")); } return !bAutoShots || AutoStepTime > 0.8f; });
	Add(TEXT("Back to Chinese"), [this]() { AutoKey(EKeys::CapsLock); AutoKey(EKeys::Tilde); return true; });
	Expect(TEXT("language back to Chinese"), [this]() { return !ReelLoc::IsEnglish(); });
}

// ---------------------------------------------------------------------------
// 主测试：A–J
// ---------------------------------------------------------------------------

void AReelGameMode::BuildAutoTest()
{
	AutoSteps.Reset();
	AutoIndex = 0;

	auto Add = [this](const FString& Name, TFunction<bool()> Run) { AutoSteps.Add({ Name, MoveTemp(Run) }); };
	auto Wait = [Add, this](float Seconds) { Add(FString::Printf(TEXT("Wait %.1fs"), Seconds), [this, Seconds]() { return AutoStepTime >= Seconds; }); };
	auto Key = [this, Add](const FKey& K, EInputEvent Ev = IE_MAX)
	{
		Add(FString::Printf(TEXT("Key %s"), *K.ToString()), [this, K, Ev]() { AutoKey(K, Ev); return true; });
	};
	auto Expect = [this, Add](const FString& What, TFunction<bool()> Cond)
	{
		Add(TEXT("Expect ") + What, [this, What, Cond]()
		{
			if (Cond())
			{
				++AutoChecks;
				UE_LOG(LogTemp, Display, TEXT("[Reel01] CHECK OK  %s"), *What);
				return true;
			}
			if (AutoStepTime > 1.0f)
			{
				AutoFail(TEXT("expectation not met: ") + What);
			}
			return false;
		});
	};
	auto WaitUntil = [this, Add](const FString& What, float Timeout, TFunction<bool()> Cond)
	{
		Add(TEXT("WaitUntil ") + What, [this, What, Timeout, Cond]()
		{
			if (Cond())
			{
				++AutoChecks;
				UE_LOG(LogTemp, Display, TEXT("[Reel01] CHECK OK  %s"), *What);
				return true;
			}
			if (AutoStepTime > Timeout) { AutoFail(TEXT("timed out: ") + What); }
			return false;
		});
	};
	auto Aim = [this, Add, Expect](FName Id)
	{
		Add(TEXT("Aim ") + Id.ToString(), [this, Id]()
		{
			if (!AutoAimAt(Id)) { AutoFail(TEXT("cannot find a line of sight to ") + Id.ToString()); }
			return true;
		});
		Add(TEXT("Settle"), [this]() { return AutoStepTime > 0.3f; });
		Expect(TEXT("focus on ") + Id.ToString(), [this, Id]() { AReelProp* F = GetFocus(); return F && F->PropId == Id; });
	};
	auto Shot = [this, Add](const FString& Name)
	{
		TSharedRef<bool> bTaken = MakeShared<bool>(false);
		Add(TEXT("Shot ") + Name, [this, Name, bTaken]()
		{
			if (!bAutoShots) { return true; }
			if (!*bTaken) { *bTaken = true; AutoShot(Name); }
			return AutoStepTime > 0.6f;
		});
	};
	auto MouseAt = [this, Add](TFunction<FVector2D()> Where)
	{
		Add(TEXT("Mouse"), [this, Where]() { DebugMouse = Where(); return true; });
	};
	auto Teleport = [this, Add](const FVector& Where, float Yaw)
	{
		Add(TEXT("Teleport"), [this, Where, Yaw]()
		{
			if (APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0))
			{
				Pawn->TeleportTo(Where, FRotator(0.f, Yaw, 0.f), false, true);
				if (AController* C = Pawn->GetController()) { C->SetControlRotation(FRotator(0.f, Yaw, 0.f)); }
			}
			return true;
		});
	};
	auto PawnLoc = [this]() { APawn* P = UGameplayStatics::GetPlayerPawn(this, 0); return P ? P->GetActorLocation() : FVector::ZeroVector; };
	auto InFrameRoom = [this, PawnLoc](int32 Frame)
	{
		const FVector Rel = PawnLoc() - FrameOrigin(Frame);
		return Rel.X > 0.f && Rel.X < 560.f && Rel.Y > -220.f && Rel.Y < 220.f;
	};
	// 打开 Archive → 胶卷 → Reel 01 浏览器 → 切到指定帧
	auto OpenBrowserAt = [this, Key, Expect, Add](int32 Frame)
	{
		Add(TEXT("Open archive"), [this]() { if (!bArchiveOpen) { AutoKey(EKeys::CapsLock); } return true; });
		Key(EKeys::Three);
		Add(TEXT("Open reel"), [this]() { if (!bReelBrowser) { AutoKey(EKeys::Enter); } return true; });
		Add(TEXT("Go to frame"), [this, Frame]()
		{
			for (int32 i = 0; i < 5; ++i) { AutoKey(EKeys::A); }
			for (int32 i = 0; i < Frame; ++i) { AutoKey(EKeys::D); }
			return true;
		});
		Expect(FString::Printf(TEXT("reel browser on frame %d"), Frame + 1), [this, Frame]() { return bArchiveOpen && bReelBrowser && ArchiveFrame == Frame; });
	};
	auto MovePawnCheck = [this, Add, PawnLoc](const FString& What)
	{
		TSharedRef<FVector> Start = MakeShared<FVector>();
		Add(TEXT("Move start"), [this, Start, PawnLoc]() { *Start = PawnLoc(); AutoKey(EKeys::W, IE_Pressed); return true; });
		Add(TEXT("Move hold"), [this]() { return AutoStepTime > 0.5f; });
		Add(TEXT("Move check ") + What, [this, Start, PawnLoc, What]()
		{
			AutoKey(EKeys::W, IE_Released);
			const float D = FVector::Dist2D(*Start, PawnLoc());
			if (D > 15.f) { ++AutoChecks; UE_LOG(LogTemp, Display, TEXT("[Reel01] CHECK OK  %s (moved %.0f cm)"), *What, D); return true; }
			AutoFail(FString::Printf(TEXT("%s: pawn did not move (%.1f cm)"), *What, D));
			return true;
		});
	};

	// ================= 开场 =================
	Expect(TEXT("pawn spawned inside foyer"), [this]()
	{
		APawn* P = UGameplayStatics::GetPlayerPawn(this, 0);
		return P && FMath::Abs(P->GetActorLocation().X - PlayerStartLocation.X) < 5.f && FMath::Abs(P->GetActorLocation().Y - PlayerStartLocation.Y) < 5.f;
	});
	Wait(1.0f);
	Shot(TEXT("opening_eyelids"));
	WaitUntil(TEXT("eyes open"), 6.f, [this]() { return !bOpening; });
	Wait(1.0f);
	Expect(TEXT("default language is Chinese"), [this]() { return !ReelLoc::IsEnglish(); });
	Expect(TEXT("short objective shown, no task checklist"), [this]() { return GetObjectiveAlpha() > 0.5f && GetBaseHints().Num() == 5; });
	Shot(TEXT("start_view_hints"));

	// ================= A：知识锁速通（不读信、不扫描、不进历史） =================
	Aim(Id_LivingDoor);
	Key(EKeys::E);
	Expect(TEXT("[A] door is locked without the key"), [this]() { return !bDoorUnlocked; });
	Aim(Id_Jar);
	Expect(TEXT("[A] jar exists from the first second"), [this]() { AReelProp* J = FindProp(Id_Jar); return J && J->IsPresent(); });
	Key(EKeys::E);
	Expect(TEXT("[A] lifting the lid reveals the key"), [this]() { AReelProp* K = FindProp(Id_RealKey); return bJarOpened && K && K->IsPresent(); });
	Shot(TEXT("A_jar_open_key_inside"));
	Aim(Id_RealKey);
	Key(EKeys::F);
	Expect(TEXT("[A] key taken directly"), [this]() { return bHasRealKey && RealKeyTakeCount == 1; });
	Aim(Id_JarOpen);
	Key(EKeys::F);
	Expect(TEXT("[A] jar is empty now, still exactly one key"), [this]() { return RealKeyTakeCount == 1; });
	Aim(Id_LivingDoor);
	Key(EKeys::E);
	Expect(TEXT("[A] door opened with the key, nothing else required"), [this]() { return bDoorUnlocked && !bReelCollected && Clues.Num() == 0 && !bFrame4Repaired; });
	Wait(1.5f);
	Shot(TEXT("A_door_open_speedrun"));
	Teleport(FVector(260.f, -340.f, 92.f), -90.f);
	WaitUntil(TEXT("[A] walked into the living room"), 2.f, [this]() { return bLivingVisited; });
	Shot(TEXT("A_living_room"));
	Teleport(PlayerStartLocation, 90.f);
	Wait(0.3f);

	// ================= B：传统探索（不被固定教程顺序锁住） =================
	Aim(Id_Letter);
	Key(EKeys::E);
	Expect(TEXT("[B] letter opens"), [this]() { return bLetterOpen; });
	Shot(TEXT("B_letter_zh"));
	Key(EKeys::E);
	Expect(TEXT("[B] letter closes"), [this]() { return !bLetterOpen; });
	Aim(Id_Reel);
	Key(EKeys::E);
	Expect(TEXT("[B] E without the camera does not collect the reel"), [this]() { return !bReelCollected; });
	Key(EKeys::Tab, IE_Pressed);
	Wait(0.4f);
	Shot(TEXT("B_camera_focus_reel"));
	Key(EKeys::E);
	Key(EKeys::Tab, IE_Released);
	Expect(TEXT("[B] reel scanned into the Archive"), [this]() { return bReelCollected && Clues.Contains(FName(TEXT("Reel"))); });
	Aim(Id_JarOpen);
	Key(EKeys::Tab, IE_Pressed);
	Wait(0.3f);
	Key(EKeys::E);
	Expect(TEXT("[B] jar scanned"), [this]() { return Clues.Contains(FName(TEXT("Jar"))) && Clues.Num() == 2; });
	Key(EKeys::E);
	Key(EKeys::E);
	Key(EKeys::Tab, IE_Released);
	Expect(TEXT("[B] rescanning adds no duplicate, scanning changes no state"), [this]() { return Clues.Num() == 2 && bJarOpened && bHasRealKey && bDoorUnlocked; });

	// ================= F：Archive 四分区与关闭规则 =================
	Key(EKeys::CapsLock);
	Expect(TEXT("[F] CapsLock opens the Archive on Clues"), [this]() { return bArchiveOpen && !bReelBrowser && ArchiveTab == EReelArchiveTab::Clues; });
	Shot(TEXT("F_archive_clues_zh"));
	Key(EKeys::Two);
	Expect(TEXT("[F] Map tab"), [this]() { return ArchiveTab == EReelArchiveTab::Map; });
	Shot(TEXT("F_archive_map_zh"));
	Key(EKeys::Three);
	Expect(TEXT("[F] Film Reels tab"), [this]() { return ArchiveTab == EReelArchiveTab::Reels && !bReelBrowser; });
	Shot(TEXT("F_archive_reels_zh"));
	Key(EKeys::Four);
	Expect(TEXT("[F] Notes tab"), [this]() { return ArchiveTab == EReelArchiveTab::Notes; });
	Key(EKeys::One);
	Expect(TEXT("[F] back to Clues"), [this]() { return ArchiveTab == EReelArchiveTab::Clues; });
	Key(EKeys::Escape);
	Expect(TEXT("[F] Esc closes the Archive main page"), [this]() { return !bArchiveOpen && !IsMovementBlocked(); });
	MovePawnCheck(TEXT("[F] movement works after closing"));
	Key(EKeys::CapsLock);
	Key(EKeys::Three);
	Key(EKeys::Enter);
	Expect(TEXT("[F] Enter opens Reel 01 (inner browser)"), [this]() { return bArchiveOpen && bReelBrowser; });
	Shot(TEXT("F_reel_browser_frame1_zh"));
	Key(EKeys::Escape);
	Expect(TEXT("[F] Esc in the browser goes back to the reel list"), [this]() { return bArchiveOpen && !bReelBrowser && ArchiveTab == EReelArchiveTab::Reels; });
	Key(EKeys::Enter);
	Key(EKeys::CapsLock);
	Expect(TEXT("[F] CapsLock in the browser closes the whole Archive"), [this]() { return !bArchiveOpen && !bReelBrowser; });
	Key(EKeys::CapsLock);
	Expect(TEXT("[F] reopening starts on the main page"), [this]() { return bArchiveOpen && !bReelBrowser; });
	MouseAt([this]() { return ComputeArchiveShell(GetViewportPixelSize()).Nav[2].GetCenter(); });
	Key(EKeys::LeftMouseButton);
	Expect(TEXT("[F] clicking the nav selects Film Reels"), [this]() { return ArchiveTab == EReelArchiveTab::Reels; });
	MouseAt([this]() { return ComputeArchiveShell(GetViewportPixelSize()).ReelCard.GetCenter(); });
	Key(EKeys::LeftMouseButton);
	Expect(TEXT("[F] clicking Reel 01 opens the browser"), [this]() { return bReelBrowser; });
	Add(TEXT("Clear mouse"), [this]() { DebugMouse.Reset(); return true; });
	Key(EKeys::CapsLock);
	Expect(TEXT("[F] closed"), [this]() { return !bArchiveOpen; });

	// ================= C / D：完整帧 1、2、3、5 可进入、可移动、可扫描、不可修改 =================
	const TCHAR* ScanItem[5] = { TEXT("Cake"), TEXT("Flowers"), TEXT("Keys"), nullptr, TEXT("Shoes") };
	for (int32 Frame : { 0, 1, 2, 4 })
	{
		OpenBrowserAt(Frame);
		Key(EKeys::Enter);
		WaitUntil(FString::Printf(TEXT("[C] entered frame %d"), Frame + 1), 3.f, [this, Frame, InFrameRoom]() { return HistoryFrame == Frame && !bReconstructing && InFrameRoom(Frame) && FadeAlpha < 0.5f; });
		Shot(FString::Printf(TEXT("C_frame%d_history"), Frame + 1));
		MovePawnCheck(FString::Printf(TEXT("[C] free movement in frame %d"), Frame + 1));
		const FName ItemId = FrameId(Frame, ScanItem[Frame]);
		const int32 CluesBefore = -1;
		Aim(ItemId);
		Key(EKeys::Tab, IE_Pressed);
		Wait(0.35f);
		if (Frame == 2) { Shot(TEXT("D_camera_focus_keys_in_father_hand")); }
		Key(EKeys::E);
		Key(EKeys::Tab, IE_Released);
		Expect(FString::Printf(TEXT("[C] scanned %s in frame %d"), ScanItem[Frame], Frame + 1), [this, ItemId]()
		{
			AReelProp* P = FindProp(ItemId);
			return P && P->bScanned && Clues.Contains(P->ClueId);
		});
		Key(EKeys::F);
		Expect(FString::Printf(TEXT("[C] F cannot take or move history in frame %d"), Frame + 1), [this, ItemId]()
		{
			AReelProp* P = FindProp(ItemId);
			return P && P->IsPresent() && P->bEnabled && !bHoldingHistKeys && HistoryFrame >= 0;
		});
		if (Frame == 1)
		{
			// D：人物不是扫描目标——对准父亲本人时没有焦点，按 E 不新增线索
			Add(TEXT("Aim father figure"), [this]()
			{
				AReelProp* Father = nullptr;
				for (AReelProp* P : Props)
				{
					if (P && P->bFigure && P->DisplayName.En == TEXT("Father") && (P->GetActorLocation() - FrameOrigin(1)).Size() < 800.f) { Father = P; }
				}
				AReelCharacter* Char = Cast<AReelCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
				if (!AimAtProp(GetWorld(), Char, Father, false)) { AutoFail(TEXT("cannot aim at the father figure")); }
				return true;
			});
			Wait(0.3f);
			Key(EKeys::Tab, IE_Pressed);
			Wait(0.3f);
			Shot(TEXT("D_camera_on_father_no_focus"));
			TSharedRef<int32> Count = MakeShared<int32>(0);
			Add(TEXT("Count clues"), [this, Count]() { *Count = Clues.Num(); AutoKey(EKeys::E); return true; });
			Key(EKeys::Tab, IE_Released);
			Expect(TEXT("[D] the father is not a scan target"), [this, Count]()
			{
				AReelProp* F = GetFocus();
				return (!F || !F->bFigure) && Clues.Num() == *Count && !Clues.Contains(FName(TEXT("Father")));
			});
		}
		// 在历史中打开 Archive
		Key(EKeys::CapsLock);
		Expect(FString::Printf(TEXT("[C] Archive opens inside frame %d"), Frame + 1), [this, Frame]() { return bArchiveOpen && HistoryFrame == Frame; });
		Key(EKeys::CapsLock);
		Expect(TEXT("[C] Archive closes, still in history"), [this, Frame]() { return !bArchiveOpen && HistoryFrame == Frame && !IsMovementBlocked(); });
		Key(EKeys::BackSpace);
		WaitUntil(FString::Printf(TEXT("[C] left frame %d back to the reel browser"), Frame + 1), 3.f, [this]() { return !IsInHistory() && bArchiveOpen && bReelBrowser && FadeAlpha < 0.5f; });
		Key(EKeys::CapsLock);
		(void)CluesBefore;
	}
	Expect(TEXT("[C] history visits did not touch the real key or door"), [this]() { return bHasRealKey && bDoorUnlocked && RealKeyTakeCount == 1; });

	// ================= E：第四帧历史重构（含错误顺序与中途退出重置） =================
	OpenBrowserAt(3);
	Shot(TEXT("E_frame4_missing"));
	Key(EKeys::Enter);
	WaitUntil(TEXT("[E] entered missing frame 4"), 3.f, [this]() { return bReconstructing && HistoryFrame == 3 && FadeAlpha < 0.5f; });
	Shot(TEXT("E_reconstruction_start"));
	Aim(Id_HistJar);
	Key(EKeys::F);
	Expect(TEXT("[E] wrong order (jar first) does nothing"), [this]() { return ReconStep == 0 && !bHoldingHistKeys; });
	Aim(Id_HistKeys);
	Key(EKeys::F);
	Expect(TEXT("[E] took the keys from Father's hand"), [this]() { return ReconStep == 1 && bHoldingHistKeys; });
	Key(EKeys::BackSpace);
	WaitUntil(TEXT("[E] left mid-reconstruction"), 3.f, [this]() { return !IsInHistory() && bArchiveOpen && bReelBrowser && ArchiveFrame == 3 && FadeAlpha < 0.5f; });
	Key(EKeys::Enter);
	WaitUntil(TEXT("[E] re-entered, reconstruction was reset (no soft-lock)"), 3.f, [this]()
	{
		AReelProp* K = FindProp(Id_HistKeys);
		return bReconstructing && ReconStep == 0 && !bHoldingHistKeys && K && K->IsPresent() && FadeAlpha < 0.5f;
	});
	Aim(Id_HistKeys);
	Key(EKeys::F);
	Aim(Id_HistJar);
	Key(EKeys::F);
	Expect(TEXT("[E] putting the keys away before opening the door is refused"), [this]() { return ReconStep == 1 && bHoldingHistKeys; });
	Aim(Id_LivingDoor);
	Key(EKeys::F);
	Expect(TEXT("[E] Father opens the living-room door"), [this]() { return ReconStep == 2; });
	Wait(1.2f);
	Aim(Id_HistJar);
	Key(EKeys::F);
	Expect(TEXT("[E] keys placed in the jar, frame freezes"), [this]() { return ReconStep == 3; });
	Shot(TEXT("E_reconstruction_freeze"));
	WaitUntil(TEXT("[E] frame 4 repaired, back in the Archive"), 8.f, [this]() { return bFrame4Repaired && bArchiveOpen && bReelBrowser && ArchiveFrame == 3 && !IsInHistory(); });
	Wait(1.2f);
	Shot(TEXT("E_frame4_restoring"));
	WaitUntil(TEXT("[E] restore animation finished"), 5.f, [this]() { return !bRestoring; });
	Shot(TEXT("E_frame4_restored"));
	Expect(TEXT("[I] reconstruction did not relock the door"), [this]()
	{
		AReelProp* Door = FindProp(Id_LivingDoor);
		return bDoorUnlocked && Door && Door->GetPivotYaw() < -80.f && bHasRealKey;
	});
	Key(EKeys::Enter);
	WaitUntil(TEXT("[C] repaired frame 4 is an ordinary, complete frame"), 3.f, [this, InFrameRoom]() { return HistoryFrame == 3 && !bReconstructing && InFrameRoom(3) && FadeAlpha < 0.5f; });
	Shot(TEXT("C_frame4_complete"));
	Key(EKeys::BackSpace);
	WaitUntil(TEXT("left frame 4"), 3.f, [this]() { return !IsInHistory() && bArchiveOpen && FadeAlpha < 0.5f; });

	// ================= 裁剪 / 粘贴 / 归还（I：解谜成果持久） =================
	Key(EKeys::D);
	Expect(TEXT("frame 5"), [this]() { return ArchiveFrame == 4; });
	Key(EKeys::X);
	Expect(TEXT("crop mode"), [this]() { return bCropMode; });
	MouseAt([this]() { const FReelArchiveLayout Lay = ComputeArchiveLayout(GetViewportPixelSize()); return FVector2D(Lay.Frame.Max.X - 20.f, Lay.Frame.Min.Y + 20.f); });
	Key(EKeys::LeftMouseButton);
	Expect(TEXT("clicking outside the region does not crop"), [this]() { return !bFrame5Cut && bCropMode; });
	MouseAt([this]() { return ComputeArchiveLayout(GetViewportPixelSize()).CropRect.GetCenter(); });
	Wait(0.3f);
	Expect(TEXT("crop hover"), [this]() { return bCropHover; });
	Shot(TEXT("I_crop_hover"));
	Key(EKeys::LeftMouseButton);
	Expect(TEXT("frame 5 cut, holding the film copy"), [this]() { return bFrame5Cut && bHoldingFilm; });
	Shot(TEXT("I_crop_hole"));
	Add(TEXT("Clear mouse"), [this]() { DebugMouse.Reset(); return true; });
	WaitUntil(TEXT("Archive closes after cropping"), 3.f, [this]() { return !bArchiveOpen; });
	Shot(TEXT("I_holding_film"));
	Aim(Id_LivingDoor);
	Key(EKeys::P);
	Expect(TEXT("pasting onto the door does nothing"), [this]() { return !bOverlayActive && bHoldingFilm; });
	Aim(Id_Cabinet);
	Key(EKeys::P);
	Expect(TEXT("[I] film pasted onto the cabinet"), [this]() { return bOverlayActive && !bHoldingFilm; });
	Wait(0.6f);
	Shot(TEXT("I_overlay_glitch"));
	Aim(Id_OverlayJar);
	Key(EKeys::F);
	Key(EKeys::E);
	Expect(TEXT("[I] the overlay jar cannot hand out a second key"), [this]() { return RealKeyTakeCount == 1 && bHasRealKey; });
	OpenBrowserAt(4);
	Key(EKeys::P);
	Expect(TEXT("[I] film returned: overlay gone, key and open door kept"), [this]()
	{
		AReelProp* Door = FindProp(Id_LivingDoor);
		return !bFrame5Cut && !bOverlayActive && bHasRealKey && bDoorUnlocked && Door && Door->GetPivotYaw() < -80.f && RealKeyTakeCount == 1;
	});
	WaitUntil(TEXT("end card"), 4.f, [this]() { return bShowEndCard; });
	Shot(TEXT("I_end_card"));
	Key(EKeys::E);
	Expect(TEXT("end card closed"), [this]() { return !bShowEndCard && !IsMovementBlocked(); });

	// ================= G：笔记（真实 Slate 文字输入、快捷键隔离、切页 / 关闭后保留、存档） =================
	Key(EKeys::CapsLock);
	Key(EKeys::Four);
	Key(EKeys::Enter);
	WaitUntil(TEXT("[G] notes box has keyboard focus"), 2.f, [this]() { return bNotesEditing; });
	Add(TEXT("Type notes"), [this]() { SlateType(GExpectedNotes); return true; });
	Expect(TEXT("[G] Chinese + English + newline typed into the notes"), [this]() { return Notes == GExpectedNotes; });
	TSharedRef<FVector> NotesPawn = MakeShared<FVector>();
	Add(TEXT("Shortcut keys while typing"), [this, NotesPawn, PawnLoc]()
	{
		*NotesPawn = PawnLoc();
		SlateKey(EKeys::Tilde);
		SlateKey(EKeys::CapsLock);
		SlateKey(EKeys::H);
		SlateKey(EKeys::One);
		return true;
	});
	Expect(TEXT("[G] ~ / CapsLock / H / 1 while typing do not trigger game shortcuts"), [this, NotesPawn, PawnLoc]()
	{
		return bArchiveOpen && ArchiveTab == EReelArchiveTab::Notes && !bHelpOpen && !ReelLoc::IsEnglish() && bNotesEditing && FVector::Dist(*NotesPawn, PawnLoc()) < 1.f;
	});
	Shot(TEXT("G_notes_editing"));
	Add(TEXT("Esc via Slate"), [this]() { SlateKey(EKeys::Escape); return true; });
	Expect(TEXT("[G] Esc ends editing but keeps the Archive open"), [this]() { return !bNotesEditing && bArchiveOpen && ArchiveTab == EReelArchiveTab::Notes; });
	Expect(TEXT("[G] notes unchanged by the shortcut keys"), [this]() { return Notes.StartsWith(GExpectedNotes); });
	Add(TEXT("Normalize notes"), [this]() { Notes = GExpectedNotes; ++NotesRevision; SaveProgressNow(); return true; });
	Key(EKeys::One);
	Key(EKeys::Four);
	Expect(TEXT("[G] notes kept after switching pages"), [this]() { return Notes == GExpectedNotes; });
	Key(EKeys::CapsLock);
	Key(EKeys::CapsLock);
	Key(EKeys::Four);
	Expect(TEXT("[G] notes kept after closing and reopening"), [this]() { return bArchiveOpen && Notes == GExpectedNotes; });
	Expect(TEXT("[G] notes written to the save file"), [this]()
	{
		const UReelSaveGame* Save = Cast<UReelSaveGame>(UGameplayStatics::LoadGameFromSlot(SaveSlot, 0));
		return Save && Save->Notes == GExpectedNotes;
	});
	Shot(TEXT("G_notes_saved"));
	Key(EKeys::CapsLock);

	// ================= H：中英实时切换（现实 / 历史 / Archive / 胶卷浏览器 / 信 / 帮助） =================
	Aim(Id_Cabinet);
	Key(EKeys::Tilde);
	Expect(TEXT("[H] ~ switches to English"), [this]() { return ReelLoc::IsEnglish(); });
	Expect(TEXT("[H] world prompt is English immediately"), [this]() { return GetPromptText(GetFocus()).StartsWith(TEXT("[E] Inspect")); });
	Shot(TEXT("H_world_en"));
	Key(EKeys::CapsLock);
	Expect(TEXT("[H] archive tab names in English"), [this]() { return GetTabName(EReelArchiveTab::Clues) == TEXT("Clues"); });
	Shot(TEXT("H_archive_clues_en"));
	Key(EKeys::Three);
	Shot(TEXT("H_archive_reels_en"));
	Key(EKeys::Four);
	Shot(TEXT("H_archive_notes_en"));
	Key(EKeys::Three);
	Key(EKeys::Enter);
	Shot(TEXT("H_browser_en"));
	Key(EKeys::Tilde);
	Expect(TEXT("[H] switching inside the open browser keeps the UI state"), [this]() { return !ReelLoc::IsEnglish() && bArchiveOpen && bReelBrowser && GetArchiveHint().Contains(TEXT("切换帧")); });
	Shot(TEXT("H_browser_back_to_zh"));
	Key(EKeys::Tilde);
	Add(TEXT("Go to frame 2"), [this]() { for (int32 i = 0; i < 5; ++i) { AutoKey(EKeys::A); } AutoKey(EKeys::D); return true; });
	Key(EKeys::Enter);
	WaitUntil(TEXT("[H] entered frame 2 in English"), 3.f, [this]() { return HistoryFrame == 1 && FadeAlpha < 0.5f; });
	Aim(FrameId(1, TEXT("Cake")));
	Shot(TEXT("H_history_en"));
	Key(EKeys::Tilde);
	Expect(TEXT("[H] switching inside history"), [this]() { return !ReelLoc::IsEnglish() && GetHistoryLabel().Contains(TEXT("冻结历史")) && HistoryFrame == 1; });
	Key(EKeys::Tilde);
	Key(EKeys::BackSpace);
	WaitUntil(TEXT("left frame 2"), 3.f, [this]() { return !IsInHistory() && FadeAlpha < 0.5f; });
	Key(EKeys::CapsLock);
	Aim(Id_Letter);
	Key(EKeys::E);
	Shot(TEXT("H_letter_en"));
	Key(EKeys::E);
	Key(EKeys::H);
	Expect(TEXT("[H] help opens"), [this]() { return bHelpOpen && IsMovementBlocked(); });
	Shot(TEXT("H_help_en"));
	Key(EKeys::H);
	Expect(TEXT("[H] help closes"), [this]() { return !bHelpOpen && !IsMovementBlocked(); });

	// ================= J：异常操作 =================
	Add(TEXT("Spam CapsLock / ~ / H / Esc"), [this]()
	{
		for (int32 i = 0; i < 7; ++i) { AutoKey(EKeys::CapsLock); }
		for (int32 i = 0; i < 4; ++i) { AutoKey(EKeys::Tilde); }
		AutoKey(EKeys::Escape);
		AutoKey(EKeys::Escape);
		AutoKey(EKeys::H);
		AutoKey(EKeys::H);
		AutoKey(EKeys::Escape);
		return true;
	});
	Expect(TEXT("[J] UI state consistent after spamming"), [this]() { return !bArchiveOpen && !bHelpOpen && ReelLoc::IsEnglish() && !IsMovementBlocked(); });
	Aim(Id_JarOpen);
	TSharedRef<int32> ClueCount = MakeShared<int32>(0);
	Add(TEXT("Spam scan"), [this, ClueCount]()
	{
		*ClueCount = Clues.Num();
		AutoKey(EKeys::Tab, IE_Pressed);
		for (int32 i = 0; i < 6; ++i) { AutoKey(EKeys::E); AutoKey(EKeys::F); }
		AutoKey(EKeys::Tab, IE_Released);
		return true;
	});
	Expect(TEXT("[J] repeated scans / pickups change nothing"), [this, ClueCount]() { return RealKeyTakeCount == 1 && Clues.Num() == *ClueCount && bJarOpened; });
	for (int32 Round = 0; Round < 3; ++Round)
	{
		OpenBrowserAt(2);
		Key(EKeys::Enter);
		WaitUntil(TEXT("[J] enter history again"), 3.f, [this]() { return HistoryFrame == 2 && FadeAlpha < 0.5f; });
		Key(EKeys::BackSpace);
		WaitUntil(TEXT("[J] leave history again"), 3.f, [this]() { return !IsInHistory() && FadeAlpha < 0.5f; });
		Key(EKeys::CapsLock);
	}
	Add(TEXT("Esc in reality / X / P with nothing"), [this]() { AutoKey(EKeys::Escape); AutoKey(EKeys::X); AutoKey(EKeys::P); AutoKey(EKeys::F); return true; });
	Expect(TEXT("[J] still free to play, nothing undone"), [this]()
	{
		return !IsModalOpen() && !IsInHistory() && !IsMovementBlocked() && bHasRealKey && bDoorUnlocked && RealKeyTakeCount == 1 && bFrame4Repaired && bFilmReturned;
	});
	MovePawnCheck(TEXT("[J] movement after everything"));
	Add(TEXT("Save language for the restart test"), [this]() { SaveProgressNow(); return true; });
	Expect(TEXT("save holds English + notes"), [this]()
	{
		const UReelSaveGame* Save = Cast<UReelSaveGame>(UGameplayStatics::LoadGameFromSlot(SaveSlot, 0));
		return Save && Save->bEnglish && Save->Notes == GExpectedNotes;
	});
}
