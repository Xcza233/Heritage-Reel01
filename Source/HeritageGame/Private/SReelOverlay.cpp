#include "SReelOverlay.h"

#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "ReelCharacter.h"
#include "ReelGameMode.h"
#include "ReelProp.h"
#include "ReelText.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SMultiLineEditableTextBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"

using ReelLoc::T;

/** 只负责调用 SReelOverlay::PaintAll 的绘制层（不接收鼠标，点击会落到游戏视口上） */
class SReelPaintLayer : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SReelPaintLayer) {}
		SLATE_ARGUMENT(const SReelOverlay*, Owner)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs)
	{
		Owner = InArgs._Owner;
		SetVisibility(EVisibility::HitTestInvisible);
		ForceVolatile(true);
	}

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
	{
		return Owner ? Owner->PaintAll(AllottedGeometry, OutDrawElements, LayerId) : LayerId;
	}

	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(100.f, 100.f); }

private:
	const SReelOverlay* Owner = nullptr;
};

namespace
{
	/** 即时绘制助手：每次绘制使用新图层，保证顺序；坐标为本地（DPI 缩放后）单位。 */
	struct FReelPainter
	{
		const FGeometry& Geometry;
		FSlateWindowElementList& Out;
		int32& Layer;
		const FSlateBrush* White;
		TSharedRef<FSlateFontMeasure> Measurer;

		FReelPainter(const FGeometry& InGeometry, FSlateWindowElementList& InOut, int32& InLayer)
			: Geometry(InGeometry), Out(InOut), Layer(InLayer)
			, White(FCoreStyle::Get().GetBrush(TEXT("GenericWhiteBox")))
			, Measurer(FSlateApplication::Get().GetRenderer()->GetFontMeasureService())
		{
		}

		void Box(const FVector2D& Pos, const FVector2D& Size, const FLinearColor& Color)
		{
			if (Size.X <= 0.f || Size.Y <= 0.f) { return; }
			FSlateDrawElement::MakeBox(Out, ++Layer, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(Pos)), White, ESlateDrawEffect::None, Color);
		}
		void Rect(const FBox2D& R, const FLinearColor& Color) { Box(R.Min, R.GetSize(), Color); }
		void Image(const FBox2D& R, const FSlateBrush* Brush, const FLinearColor& Tint)
		{
			if (!Brush) { return; }
			FSlateDrawElement::MakeBox(Out, ++Layer, Geometry.ToPaintGeometry(R.GetSize(), FSlateLayoutTransform(R.Min)), Brush, ESlateDrawEffect::None, Tint);
		}
		void Frame(const FVector2D& Pos, const FVector2D& Size, float Th, const FLinearColor& Color)
		{
			Box(Pos, FVector2D(Size.X, Th), Color);
			Box(FVector2D(Pos.X, Pos.Y + Size.Y - Th), FVector2D(Size.X, Th), Color);
			Box(Pos, FVector2D(Th, Size.Y), Color);
			Box(FVector2D(Pos.X + Size.X - Th, Pos.Y), FVector2D(Th, Size.Y), Color);
		}
		void Brackets(const FBox2D& R, float Len, float Th, const FLinearColor& C)
		{
			const FVector2D A = R.Min, B = R.Max;
			Box(A, FVector2D(Len, Th), C); Box(A, FVector2D(Th, Len), C);
			Box(FVector2D(B.X - Len, A.Y), FVector2D(Len, Th), C); Box(FVector2D(B.X - Th, A.Y), FVector2D(Th, Len), C);
			Box(FVector2D(A.X, B.Y - Th), FVector2D(Len, Th), C); Box(FVector2D(A.X, B.Y - Len), FVector2D(Th, Len), C);
			Box(FVector2D(B.X - Len, B.Y - Th), FVector2D(Len, Th), C); Box(FVector2D(B.X - Th, B.Y - Len), FVector2D(Th, Len), C);
		}
		FVector2D Measure(const FString& Text, const FSlateFontInfo& Font) const
		{
			return FVector2D(Measurer->Measure(Text, Font));
		}
		float LineHeight(const FSlateFontInfo& Font) const
		{
			return FVector2D(Measurer->Measure(TEXT("测Ag"), Font)).Y * 1.12f;
		}
		void Text(const FVector2D& Pos, const FString& Text, const FSlateFontInfo& Font, const FLinearColor& Color)
		{
			if (Text.IsEmpty()) { return; }
			const FVector2D Size = Measure(Text, Font);
			FSlateDrawElement::MakeText(Out, ++Layer, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(Pos)), Text, Font, ESlateDrawEffect::None, Color);
		}
		void TextCentered(float CX, float Y, const FString& Text, const FSlateFontInfo& Font, const FLinearColor& Color)
		{
			this->Text(FVector2D(CX - Measure(Text, Font).X * 0.5f, Y), Text, Font, Color);
		}
		/** 方向三角形（用细条堆叠） */
		void Triangle(const FBox2D& R, bool bLeft, const FLinearColor& C)
		{
			const int32 N = 14;
			const FVector2D S = R.GetSize();
			for (int32 i = 0; i < N; ++i)
			{
				const float Tt = (i + 0.5f) / N;
				const float W = (1.f - FMath::Abs(Tt - 0.5f) * 2.f) * S.X * 0.55f;
				const float Y = R.Min.Y + S.Y * 0.2f + Tt * S.Y * 0.6f;
				const float X = bLeft ? (R.Min.X + S.X * 0.72f - W) : (R.Min.X + S.X * 0.28f);
				Box(FVector2D(X, Y), FVector2D(W, S.Y * 0.6f / N + 0.5f), C);
			}
		}
	};

	const FLinearColor Gold(1.0f, 0.80f, 0.20f);
	const FLinearColor Ink(0.93f, 0.91f, 0.87f);
	const FLinearColor Dim(0.62f, 0.60f, 0.57f);
	const FLinearColor PanelBg(0.f, 0.f, 0.f, 0.55f);
	const FLinearColor ArchiveBg(0.035f, 0.032f, 0.03f, 0.97f);
	const FLinearColor ArchivePanel(0.075f, 0.068f, 0.06f, 1.f);

	bool IsNoBreakStart(TCHAR Ch)
	{
		return FString(TEXT("，。、；：？！”」）》,.;:!?")).Contains(FString(1, &Ch));
	}
	bool IsCJK(TCHAR Ch)
	{
		return Ch >= 0x2E80;
	}
}

// ---------------------------------------------------------------------------
// 构造 / 笔记框 / 键盘焦点
// ---------------------------------------------------------------------------

void SReelOverlay::Construct(const FArguments& InArgs)
{
	GameMode = InArgs._GameMode;
	PlayerController = InArgs._PlayerController;

	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot()
		[
			SAssignNew(PaintLayer, SReelPaintLayer).Owner(this)
		]
		+ SOverlay::Slot()
		.Padding(TAttribute<FMargin>::CreateSP(this, &SReelOverlay::GetNotesPadding))
		[
			SNew(SBox)
			.Visibility(TAttribute<EVisibility>::CreateSP(this, &SReelOverlay::GetNotesVisibility))
			[
				SAssignNew(NotesBox, SMultiLineEditableTextBox)
				.Font(FCoreStyle::GetDefaultFontStyle("Regular", 15))
				.AutoWrapText(true)
				.Padding(FMargin(14.f, 12.f))
				.BackgroundColor(FLinearColor(0.11f, 0.10f, 0.09f, 1.f))
				.ForegroundColor(FSlateColor(FLinearColor(0.93f, 0.91f, 0.87f)))
				.HintText_Lambda([]() { return FText::FromString(T(TEXT("在这里写下你的推理、疑问和发现……"), TEXT("Write down your reasoning, questions and discoveries here..."))); })
				.OnTextChanged_Lambda([this](const FText& NewText)
				{
					if (AReelGameMode* GM = GameMode.Get()) { GM->SetNotesText(NewText.ToString()); }
				})
				.OnTextCommitted_Lambda([this](const FText& NewText, ETextCommit::Type)
				{
					if (AReelGameMode* GM = GameMode.Get())
					{
						GM->SetNotesText(NewText.ToString());
						GM->SaveProgressNow();
					}
				})
			]
		]
	];
	SetVisibility(EVisibility::SelfHitTestInvisible);
}

EVisibility SReelOverlay::GetNotesVisibility() const
{
	const AReelGameMode* GM = GameMode.Get();
	const bool bShow = GM && GM->bArchiveOpen && !GM->bReelBrowser && GM->ArchiveTab == EReelArchiveTab::Notes && !GM->bHelpOpen;
	return bShow ? EVisibility::Visible : EVisibility::Collapsed;
}

FMargin SReelOverlay::GetNotesPadding() const
{
	const AReelGameMode* GM = GameMode.Get();
	if (!GM)
	{
		return FMargin(0.f);
	}
	const FVector2D VPpx = CachedLocalSize * CachedScale;
	const FReelArchiveShell Shell = GM->ComputeArchiveShell(VPpx);
	const FVector2D Min = Shell.NotesBox.Min / CachedScale;
	const FVector2D Max = Shell.NotesBox.Max / CachedScale;
	return FMargin(Min.X, Min.Y, FMath::Max(0.f, CachedLocalSize.X - Max.X), FMath::Max(0.f, CachedLocalSize.Y - Max.Y));
}

void SReelOverlay::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
	AReelGameMode* GM = GameMode.Get();
	if (!GM || !NotesBox.IsValid())
	{
		return;
	}
	CachedLocalSize = AllottedGeometry.GetLocalSize();
	CachedScale = FMath::Max(AllottedGeometry.Scale, 0.01f);

	// 存档加载 / 测试写入后，把笔记同步到输入框
	if (SeenNotesRevision != GM->NotesRevision)
	{
		SeenNotesRevision = GM->NotesRevision;
		NotesBox->SetText(FText::FromString(GM->Notes));
	}

	FSlateApplication& App = FSlateApplication::Get();
	const bool bVisible = GetNotesVisibility() == EVisibility::Visible;
	if (GM->bRequestNotesFocus)
	{
		GM->bRequestNotesFocus = false;
		if (bVisible)
		{
			App.SetKeyboardFocus(NotesBox, EFocusCause::SetDirectly);
		}
	}
	if (GM->bRequestNotesUnfocus || (!bVisible && NotesBox->HasKeyboardFocus()))
	{
		GM->bRequestNotesUnfocus = false;
		if (NotesBox->HasKeyboardFocus())
		{
			GM->SetNotesText(NotesBox->GetText().ToString());
			GM->SaveProgressNow();
			App.SetAllUserFocusToGameViewport();
		}
	}
	GM->bNotesEditing = bVisible && NotesBox->HasKeyboardFocus();
}

FReply SReelOverlay::OnPreviewKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	if (NotesBox.IsValid() && NotesBox->HasKeyboardFocus())
	{
		// 编辑笔记时：Esc 结束编辑（焦点回到游戏，Archive 仍然打开）；Tab 不做焦点导航
		if (InKeyEvent.GetKey() == EKeys::Escape)
		{
			if (AReelGameMode* GM = GameMode.Get())
			{
				GM->SetNotesText(NotesBox->GetText().ToString());
				GM->SaveProgressNow();
				GM->bNotesEditing = false;
			}
			FSlateApplication::Get().SetAllUserFocusToGameViewport();
			return FReply::Handled();
		}
		if (InKeyEvent.GetKey() == EKeys::Tab)
		{
			return FReply::Handled();
		}
	}
	return FReply::Unhandled();
}

// ---------------------------------------------------------------------------
// 自动换行
// ---------------------------------------------------------------------------

const TArray<FString>& SReelOverlay::Wrap(const FString& Text, const FSlateFontInfo& Font, float MaxWidth) const
{
	const FString Key = FString::Printf(TEXT("%.0f|%d|%s"), (float)Font.Size, FMath::RoundToInt(MaxWidth), *Text);
	if (const TArray<FString>* Found = WrapCache.Find(Key))
	{
		return *Found;
	}
	TSharedRef<FSlateFontMeasure> M = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	TArray<FString> Lines;
	TArray<FString> Paragraphs;
	Text.ParseIntoArray(Paragraphs, TEXT("\n"), false);
	for (const FString& Para : Paragraphs)
	{
		FString Line;
		for (int32 i = 0; i < Para.Len(); ++i)
		{
			const TCHAR Ch = Para[i];
			const FString Next = Line + Ch;
			if (!Line.IsEmpty() && M->Measure(Next, Font).X > MaxWidth && !IsNoBreakStart(Ch))
			{
				int32 SpaceIdx = INDEX_NONE;
				if (Ch != TEXT(' ') && !IsCJK(Ch) && Line.FindLastChar(TEXT(' '), SpaceIdx) && SpaceIdx > 0)
				{
					// 英文：在最后一个空格处断行，不拆开单词
					Lines.Add(Line.Left(SpaceIdx));
					Line = Line.Mid(SpaceIdx + 1) + Ch;
				}
				else
				{
					Lines.Add(Line);
					Line = (Ch == TEXT(' ')) ? FString() : FString(1, &Ch);
				}
			}
			else
			{
				Line = Next;
			}
		}
		Lines.Add(Line);
	}
	if (WrapCache.Num() > 160)
	{
		WrapCache.Reset();
	}
	return WrapCache.Add(Key, Lines);
}

// ---------------------------------------------------------------------------
// 绘制
// ---------------------------------------------------------------------------

int32 SReelOverlay::PaintAll(const FGeometry& AllottedGeometry, FSlateWindowElementList& OutDrawElements, int32 LayerId) const
{
	AReelGameMode* GM = GameMode.Get();
	APlayerController* PC = PlayerController.Get();
	if (!GM || !PC)
	{
		return LayerId;
	}

	int32 Layer = LayerId;
	FReelPainter P(AllottedGeometry, OutDrawElements, Layer);
	const FVector2D L = AllottedGeometry.GetLocalSize();
	const float Scale = FMath::Max(AllottedGeometry.Scale, 0.01f);
	const double Time = FPlatformTime::Seconds();
	const bool bEn = ReelLoc::IsEnglish();

	const FSlateFontInfo FontTiny = FCoreStyle::GetDefaultFontStyle("Regular", 10);
	const FSlateFontInfo FontSmall = FCoreStyle::GetDefaultFontStyle("Regular", 11);
	const FSlateFontInfo FontBody = FCoreStyle::GetDefaultFontStyle("Regular", 14);
	const FSlateFontInfo FontMid = FCoreStyle::GetDefaultFontStyle("Bold", 15);
	const FSlateFontInfo FontLarge = FCoreStyle::GetDefaultFontStyle("Bold", 26);

	const bool bModal = GM->IsModalOpen();
	AReelCharacter* Char = Cast<AReelCharacter>(PC->GetPawn());
	AReelProp* Focus = Char ? Char->GetFocusProp() : nullptr;

	// ================= 冻结历史：胶片边框、齿孔、划痕 =================
	if (GM->IsInHistory() && !GM->bArchiveOpen)
	{
		const float Bar = 40.f;
		P.Box(FVector2D(0, 0), FVector2D(L.X, Bar), FLinearColor(0, 0, 0, 0.93f));
		P.Box(FVector2D(0, L.Y - Bar), FVector2D(L.X, Bar), FLinearColor(0, 0, 0, 0.93f));
		for (float X = 10.f; X < L.X; X += 40.f)
		{
			P.Box(FVector2D(X, 12.f), FVector2D(18.f, 14.f), FLinearColor(0.85f, 0.85f, 0.85f, 0.28f));
			P.Box(FVector2D(X, L.Y - 26.f), FVector2D(18.f, 14.f), FLinearColor(0.85f, 0.85f, 0.85f, 0.28f));
		}
		FRandomStream R(int32(Time * 12.0));
		for (int32 i = 0; i < 3; ++i)
		{
			P.Box(FVector2D(R.FRandRange(0.f, L.X), Bar), FVector2D(1.f, L.Y - Bar * 2.f), FLinearColor(1, 1, 1, R.FRandRange(0.04f, 0.12f)));
		}
		const FString Label = GM->GetHistoryLabel();
		P.Text(FVector2D(L.X - P.Measure(Label, FontSmall).X - 24.f, L.Y - Bar - 26.f), Label, FontSmall, FLinearColor(1, 1, 1, 0.6f));
	}

	// ================= 侦查摄影机：取景框 + 对焦框（只框住当前对准的物品） =================
	if (GM->ScanBlend > 0.02f && !bModal)
	{
		const float A = GM->ScanBlend;
		const FLinearColor W(1, 1, 1, 0.7f * A);
		const float Inset = 48.f;
		const float Off = GM->IsInHistory() ? 30.f : 0.f;
		P.Brackets(FBox2D(FVector2D(Inset, Inset + Off), FVector2D(L.X - Inset, L.Y - Inset - Off)), 46.f, 3.f, W);
		if (FMath::Fmod(Time, 1.0) < 0.6) { P.Box(FVector2D(Inset + 18.f, Inset + 24.f + Off), FVector2D(10.f, 10.f), FLinearColor(0.9f, 0.15f, 0.1f, A)); }
		P.Text(FVector2D(Inset + 36.f, Inset + 18.f + Off), T(TEXT("侦查摄影机"), TEXT("Investigation camera")), FontMid, W);

		AReelProp* ScanFocus = (Focus && Focus->bScanTarget) ? Focus : nullptr;
		if (ScanFocus != LastScanFocus.Get())
		{
			LastScanFocus = ScanFocus;
			ScanFocusSince = Time;
		}
		if (ScanFocus)
		{
			const FBox WB = ScanFocus->GetVisualBounds();
			FBox2D SR(ForceInit);
			bool bAny = false;
			for (int32 c = 0; c < 8; ++c)
			{
				const FVector Corner((c & 1) ? WB.Max.X : WB.Min.X, (c & 2) ? WB.Max.Y : WB.Min.Y, (c & 4) ? WB.Max.Z : WB.Min.Z);
				FVector2D S;
				if (PC->ProjectWorldLocationToScreen(Corner, S, true))
				{
					SR += S / Scale;
					bAny = true;
				}
			}
			if (bAny && SR.GetSize().X < L.X * 0.9f)
			{
				// 对焦动画：框从外向内收拢，0.25 秒后锁定
				const float K = FMath::Clamp(float(Time - ScanFocusSince) / 0.25f, 0.f, 1.f);
				const float Expand = FMath::Lerp(28.f, 6.f, FMath::InterpEaseOut(0.f, 1.f, K, 2.f));
				const FBox2D Box = SR.ExpandBy(Expand);
				const FLinearColor C = ScanFocus->bScanned ? FLinearColor(1, 1, 1, 0.45f * A) : FLinearColor(0.9f, 0.97f, 1.f, 0.9f * A);
				P.Brackets(Box, FMath::Min(12.f, Box.GetSize().X * 0.35f), 2.f, C);
				if (K >= 1.f)
				{
					const FString FocusTag = ScanFocus->bScanned ? T(TEXT("已记录"), TEXT("Recorded")) : T(TEXT("对焦"), TEXT("In focus"));
					P.Text(FVector2D(Box.Max.X + 6.f, Box.Min.Y), FocusTag, FontTiny, C);
				}
			}
		}
	}
	else
	{
		LastScanFocus = nullptr;
	}

	// ================= 准星与交互提示（屏幕中心偏下） =================
	if (!bModal && !GM->bOpening)
	{
		const FVector2D C = L * 0.5f;
		const float D = Focus ? 7.f : 4.f;
		P.Box(C - FVector2D(D, D) * 0.5f, FVector2D(D, D), Focus ? FLinearColor(1.f, 0.93f, 0.75f, 0.95f) : FLinearColor(1, 1, 1, 0.7f));
		const FString Prompt = GM->GetPromptText(Focus);
		if (!Prompt.IsEmpty())
		{
			const FVector2D Size = P.Measure(Prompt, FontMid);
			const FVector2D Pos(C.X - Size.X * 0.5f, C.Y + L.Y * 0.12f);
			P.Box(Pos - FVector2D(14.f, 7.f), Size + FVector2D(28.f, 14.f), PanelBg);
			P.Text(Pos, Prompt, FontMid, Ink);
		}
	}

	// ================= 初始目标（左上角，短暂显示后淡出） =================
	const float ObjA = GM->GetObjectiveAlpha();
	if (ObjA > 0.01f && !bModal && !GM->IsInHistory() && GM->ScanBlend < 0.1f)
	{
		P.Text(FVector2D(24.f, 22.f), T(TEXT("目标"), TEXT("Objective")), FontSmall, FLinearColor(Gold.R, Gold.G, Gold.B, 0.8f * ObjA));
		P.Text(FVector2D(24.f, 40.f), T(TEXT("探索这栋古宅。"), TEXT("Explore this old house.")), FontMid, FLinearColor(Ink.R, Ink.G, Ink.B, 0.9f * ObjA));
	}

	// ================= 持有物（右下角） =================
	if (!bModal)
	{
		float Y = L.Y - (GM->IsInHistory() ? 80.f : 44.f);
		for (const FString& Line : GM->GetStatusLines())
		{
			const FVector2D Size = P.Measure(Line, FontBody);
			const FVector2D Pos(L.X - Size.X - 36.f, Y - Size.Y);
			P.Box(Pos - FVector2D(10.f, 5.f), Size + FVector2D(20.f, 10.f), PanelBg);
			const bool bOverlayLine = Line.StartsWith(TEXT("历史覆盖")) || Line.StartsWith(TEXT("History overlay"));
			P.Text(Pos, Line, FontBody, bOverlayLine ? FLinearColor(0.6f, 0.85f, 1.f) : Ink);
			Y -= Size.Y + 16.f;
		}
	}

	// ================= 左下角：低视觉权重的操作提示 =================
	if (!GM->bOpening)
	{
		const bool bCam = GM->ScanBlend > 0.1f && !bModal;
		const float HX = bCam ? 66.f : 20.f;   // 摄影机取景框打开时，提示移到取景框内侧，避免与边角重叠
		const float Bottom = (GM->IsInHistory() && !GM->bArchiveOpen) ? (bCam ? 66.f : 48.f) : (bCam ? 56.f : 14.f);
		const float LH = P.LineHeight(FontSmall);
		float Y = L.Y - Bottom - LH;
		// 最底行：帮助与语言切换（始终显示）
		const FString LangLine = T(TEXT("[H] 帮助    [~] English"), TEXT("[H] Help    [~] 中文"));
		P.Text(FVector2D(HX, Y), LangLine, FontSmall, FLinearColor(1, 1, 1, 0.42f));
		Y -= LH + 4.f;
		if (!bModal)
		{
			TArray<FString> Ctx = GM->GetContextHints();
			for (int32 i = Ctx.Num() - 1; i >= 0; --i)
			{
				P.Text(FVector2D(HX, Y), Ctx[i], FontSmall, FLinearColor(1.f, 0.95f, 0.85f, 0.75f));
				Y -= LH;
			}
			const float BaseA = bCam ? 0.f : GM->GetBaseHintAlpha();
			if (BaseA > 0.01f)
			{
				TArray<FString> Base = GM->GetBaseHints();
				for (int32 i = Base.Num() - 1; i >= 0; --i)
				{
					P.Text(FVector2D(HX, Y), Base[i], FontSmall, FLinearColor(1, 1, 1, 0.5f * BaseA));
					Y -= LH;
				}
			}
		}
	}

	// ================= Archive =================
	if (GM->bArchiveOpen)
	{
		P.Box(FVector2D::ZeroVector, L, ArchiveBg);
		const FVector2D VPpx = L * Scale;
		auto ToLocal = [Scale](const FBox2D& B) { return FBox2D(B.Min / Scale, B.Max / Scale); };
		const FVector2D MouseLocal = GM->GetMousePixel() / Scale;

		if (!GM->bReelBrowser)
		{
			// ---------- 外层：四分区 ----------
			const FReelArchiveShell Shell = GM->ComputeArchiveShell(VPpx);
			P.Text(FVector2D(L.X * 0.04f, L.Y * 0.05f), TEXT("ARCHIVE"), FontLarge, Gold);
			for (int32 i = 0; i < 4; ++i)
			{
				const FBox2D R = ToLocal(Shell.Nav[i]);
				const bool bSel = static_cast<int32>(GM->ArchiveTab) == i;
				const bool bHover = R.IsInside(MouseLocal);
				P.Rect(R, bSel ? FLinearColor(0.16f, 0.13f, 0.08f, 1.f) : FLinearColor(0.07f, 0.065f, 0.06f, bHover ? 1.f : 0.85f));
				if (bSel) { P.Box(R.Min, FVector2D(4.f, R.GetSize().Y), Gold); }
				const FString Name = FString::Printf(TEXT("%d  %s"), i + 1, *AReelGameMode::GetTabName(static_cast<EReelArchiveTab>(i)));
				P.Text(FVector2D(R.Min.X + 16.f, R.GetCenter().Y - P.Measure(Name, FontMid).Y * 0.5f), Name, FontMid, bSel ? Gold : (bHover ? Ink : Dim));
			}

			const FBox2D CR = ToLocal(Shell.Content);
			P.Rect(CR, ArchivePanel);
			const FString TabTitle = AReelGameMode::GetTabName(GM->ArchiveTab);
			P.Text(CR.Min + FVector2D(24.f, 18.f), TabTitle, FontLarge, Ink);

			switch (GM->ArchiveTab)
			{
			case EReelArchiveTab::Clues:
			{
				const float Top = CR.Min.Y + 84.f;
				const float BottomY = CR.Max.Y - 16.f;
				const float TextW = CR.GetSize().X - 64.f;
				P.Text(FVector2D(CR.Max.X - 24.f - P.Measure(FString::Printf(TEXT("%d"), GM->Clues.Num()), FontMid).X, CR.Min.Y + 26.f),
					FString::Printf(TEXT("%d"), GM->Clues.Num()), FontMid, Gold);
				if (GM->Clues.Num() == 0)
				{
					P.Text(FVector2D(CR.Min.X + 24.f, Top), T(TEXT("还没有收集到线索。按住 Tab 使用侦查摄影机，对焦物品后按 E 扫描。"),
						TEXT("No clues yet. Hold Tab to use the investigation camera, focus on an object and press E to scan it.")), FontBody, Dim);
					break;
				}
				// 先计算总高度，限制滚动范围
				float Total = 0.f;
				for (const FName& Id : GM->Clues)
				{
					if (const FReelClue* Clue = GM->FindClue(Id))
					{
						Total += P.LineHeight(FontMid) + Wrap(Clue->Body.Get(), FontBody, TextW).Num() * P.LineHeight(FontBody) + 16.f;
					}
				}
				const float MaxScroll = FMath::Max(0.f, Total - (BottomY - Top));
				const float Scroll = FMath::Clamp(GM->ClueScroll, 0.f, MaxScroll);
				GM->ClueScroll = Scroll;
				float Y = Top - Scroll;
				int32 Index = 0;
				auto Visible = [&](float LineY, float H) { return LineY >= Top - 2.f && LineY + H <= BottomY + 2.f; };
				for (const FName& Id : GM->Clues)
				{
					const FReelClue* Clue = GM->FindClue(Id);
					if (!Clue) { continue; }
					++Index;
					if (Visible(Y, P.LineHeight(FontMid)))
					{
						P.Box(FVector2D(CR.Min.X + 24.f, Y + 7.f), FVector2D(7.f, 7.f), Gold);
						P.Text(FVector2D(CR.Min.X + 40.f, Y), FString::Printf(TEXT("%02d  %s"), Index, *Clue->Title.Get()), FontMid, Gold);
					}
					Y += P.LineHeight(FontMid);
					for (const FString& Line : Wrap(Clue->Body.Get(), FontBody, TextW))
					{
						if (Visible(Y, P.LineHeight(FontBody)))
						{
							P.Text(FVector2D(CR.Min.X + 40.f, Y), Line, FontBody, Ink);
						}
						Y += P.LineHeight(FontBody);
					}
					Y += 16.f;
				}
				if (MaxScroll > 0.f)
				{
					// 滚动条
					const float TrackH = BottomY - Top;
					const float ThumbH = FMath::Max(30.f, TrackH * TrackH / Total);
					const float ThumbY = Top + (TrackH - ThumbH) * (Scroll / MaxScroll);
					P.Box(FVector2D(CR.Max.X - 12.f, Top), FVector2D(4.f, TrackH), FLinearColor(1, 1, 1, 0.08f));
					P.Box(FVector2D(CR.Max.X - 12.f, ThumbY), FVector2D(4.f, ThumbH), FLinearColor(1, 1, 1, 0.35f));
				}
				break;
			}
			case EReelArchiveTab::Map:
			{
				const FVector2D C = CR.GetCenter();
				P.Frame(FVector2D(C.X - 160.f, C.Y - 90.f), FVector2D(320.f, 160.f), 1.f, FLinearColor(1, 1, 1, 0.15f));
				P.TextCentered(C.X, C.Y - 20.f, T(TEXT("地图功能尚未完成。"), TEXT("The map is not available yet.")), FontMid, Dim);
				break;
			}
			case EReelArchiveTab::Reels:
			{
				if (!GM->bReelCollected)
				{
					P.Text(FVector2D(CR.Min.X + 24.f, CR.Min.Y + 80.f), T(TEXT("尚未收集任何胶卷。"), TEXT("You have not collected any film reels yet.")), FontBody, Dim);
					break;
				}
				const FBox2D Card = ToLocal(Shell.ReelCard);
				const bool bHover = Card.IsInside(MouseLocal);
				P.Rect(Card, bHover ? FLinearColor(0.15f, 0.13f, 0.10f, 1.f) : FLinearColor(0.11f, 0.10f, 0.085f, 1.f));
				P.Frame(Card.Min, Card.GetSize(), bHover ? 2.f : 1.f, bHover ? Gold : FLinearColor(0.85f, 0.75f, 0.55f, 0.5f));
				const float ThumbH = Card.GetSize().Y - 24.f;
				const FBox2D Thumb(Card.Min + FVector2D(12.f, 12.f), Card.Min + FVector2D(12.f + ThumbH * 16.f / 9.f, 12.f + ThumbH));
				P.Rect(Thumb.ExpandBy(3.f), FLinearColor(0, 0, 0, 1));
				P.Image(Thumb, GM->GetFrameBrush(0), FLinearColor(1, 1, 1, 1));
				const float TX = Thumb.Max.X + 18.f;
				P.Text(FVector2D(TX, Card.Min.Y + 16.f), TEXT("Reel 01"), FontLarge, Gold);
				P.Text(FVector2D(TX, Card.Min.Y + 58.f), T(TEXT("生日惊喜"), TEXT("The Birthday Surprise")), FontMid, Ink);
				const FString State = GM->bFrame4Repaired ? T(TEXT("5 帧 · 已修复"), TEXT("5 frames · restored")) : T(TEXT("5 帧 · 第四帧缺失"), TEXT("5 frames · frame 4 missing"));
				P.Text(FVector2D(TX, Card.Min.Y + 86.f), State, FontBody, Dim);
				P.Text(FVector2D(TX, Card.Max.Y - 30.f), T(TEXT("[Enter] / 点击打开"), TEXT("[Enter] / click to open")), FontSmall, Dim);
				break;
			}
			case EReelArchiveTab::Notes:
			{
				P.Text(FVector2D(CR.Max.X - 24.f - P.Measure(T(TEXT("自动保存"), TEXT("Auto-saved")), FontSmall).X, CR.Min.Y + 30.f),
					T(TEXT("自动保存"), TEXT("Auto-saved")), FontSmall, Dim);
				const FBox2D NB = ToLocal(Shell.NotesBox);
				P.Frame(NB.Min - FVector2D(2.f, 2.f), NB.GetSize() + FVector2D(4.f, 4.f), 1.f, GM->bNotesEditing ? Gold : FLinearColor(1, 1, 1, 0.2f));
				const FString Count = FString::Printf(TEXT("%d %s"), GM->Notes.Len(), *T(TEXT("字"), TEXT("chars")));
				P.Text(FVector2D(NB.Max.X - P.Measure(Count, FontTiny).X, NB.Max.Y + 4.f), Count, FontTiny, Dim);
				if (GM->bNotesEditing)
				{
					P.Text(FVector2D(NB.Min.X, NB.Max.Y + 4.f), T(TEXT("正在编辑 · [Esc] 结束编辑"), TEXT("Editing · [Esc] to stop")), FontTiny, Gold);
				}
				break;
			}
			}
			P.TextCentered(L.X * 0.5f, L.Y - 30.f, GM->GetArchiveHint(), FontSmall, Dim);
		}
		else
		{
			// ---------- 内层：Reel 01 五帧浏览器 ----------
			const FReelArchiveLayout LayoutPx = GM->ComputeArchiveLayout(VPpx);
			const FBox2D FrameR = ToLocal(LayoutPx.Frame);
			const FBox2D LeftR = ToLocal(LayoutPx.LeftPeek);
			const FBox2D RightR = ToLocal(LayoutPx.RightPeek);
			const FBox2D StripR = ToLocal(LayoutPx.Strip);
			const FBox2D CropR = ToLocal(LayoutPx.CropRect);

			P.TextCentered(L.X * 0.5f, 16.f, TEXT("Reel 01"), FontLarge, Gold);
			P.TextCentered(L.X * 0.5f, 56.f, T(TEXT("生日惊喜（The Birthday Surprise）"), TEXT("The Birthday Surprise")), FontBody, Dim);

			P.Rect(StripR, FLinearColor(0.07f, 0.055f, 0.045f));
			const float HoleH = (StripR.GetSize().Y - FrameR.GetSize().Y) * 0.5f;
			for (float X = StripR.Min.X + 8.f; X < StripR.Max.X - 16.f; X += 28.f)
			{
				P.Box(FVector2D(X, StripR.Min.Y + HoleH * 0.3f), FVector2D(14.f, HoleH * 0.4f), FLinearColor(0.75f, 0.72f, 0.65f, 0.85f));
				P.Box(FVector2D(X, StripR.Max.Y - HoleH * 0.7f), FVector2D(14.f, HoleH * 0.4f), FLinearColor(0.75f, 0.72f, 0.65f, 0.85f));
			}

			auto DrawFrame = [&](int32 Index, const FBox2D& R, bool bCenter)
			{
				if (Index < 0 || Index > 4) { return; }
				const float Alpha = bCenter ? 1.f : 0.45f;
				const FVector2D S = R.GetSize();
				P.Rect(R, FLinearColor(0.f, 0.f, 0.f, 1.f));

				const bool bMissing = (Index == 3 && !GM->bFrame4Repaired);
				const bool bRestoringNow = (Index == 3 && GM->bRestoring);
				if (bMissing)
				{
					FRandomStream Rand(int32(Time * 20.0) + Index);
					P.Rect(R, FLinearColor(0.06f, 0.06f, 0.06f, Alpha));
					for (int32 n = 0; n < 160; ++n)
					{
						const FVector2D NP(R.Min.X + Rand.FRand() * (S.X - 8.f), R.Min.Y + Rand.FRand() * (S.Y - 3.f));
						P.Box(NP, FVector2D(Rand.FRandRange(2.f, 9.f), 2.f), FLinearColor(0.7f, 0.7f, 0.7f, Rand.FRandRange(0.1f, 0.5f) * Alpha));
					}
					for (int32 k = 0; k < 12; ++k)
					{
						const float Tt = k / 12.f;
						P.Box(FVector2D(R.Min.X + S.X * (0.55f + 0.25f * Tt), R.Min.Y + S.Y * Tt), FVector2D(S.X * 0.04f, S.Y / 12.f), FLinearColor(0.02f, 0.015f, 0.01f, Alpha));
					}
					if (bCenter)
					{
						P.TextCentered(R.GetCenter().X, R.GetCenter().Y - 34.f, T(TEXT("画面缺失"), TEXT("Frame missing")), FontLarge, FLinearColor(0.95f, 0.35f, 0.3f));
					}
				}
				else if (bRestoringNow)
				{
					const TArray<FSlateBrush>& Tiles = GM->GetFrame4Tiles();
					const int32 Cols = AReelGameMode::GetTileCols();
					const int32 Rows = AReelGameMode::GetTileRows();
					P.Rect(R, FLinearColor(0.05f, 0.05f, 0.05f, Alpha));
					for (int32 t = 0; t < Tiles.Num(); ++t)
					{
						const int32 c = t % Cols, r = t / Cols;
						FRandomStream Rand(t * 7 + 3);
						const float Delay = Rand.FRandRange(0.f, 0.45f);
						const float K = FMath::Clamp((GM->RestoreProgress - Delay) / 0.5f, 0.f, 1.f);
						const float E = FMath::InterpEaseOut(0.f, 1.f, K, 3.f);
						const FVector2D TileSize(S.X / Cols, S.Y / Rows);
						const FVector2D Final(R.Min.X + c * TileSize.X, R.Min.Y + r * TileSize.Y);
						const FVector2D Start = Final + FVector2D(Rand.FRandRange(-1.f, 1.f) * S.X * 0.5f, Rand.FRandRange(-1.f, 1.f) * S.Y * 0.6f);
						const FVector2D Pos = FMath::Lerp(Start, Final, E);
						P.Image(FBox2D(Pos, Pos + TileSize), &Tiles[t], FLinearColor(1, 1, 1, K * Alpha));
					}
				}
				else
				{
					P.Image(R, GM->GetFrameBrush(Index), FLinearColor(1, 1, 1, Alpha));
				}

				if (!bMissing)
				{
					FRandomStream Rand(Index * 31 + int32(Time * 8.0));
					for (int32 k = 0; k < 2; ++k)
					{
						P.Box(FVector2D(R.Min.X + Rand.FRand() * S.X, R.Min.Y), FVector2D(1.f, S.Y), FLinearColor(1, 1, 1, 0.08f * Alpha));
					}
				}

				// 第五帧的裁剪空缺
				if (Index == 4 && GM->bFrame5Cut)
				{
					const FBox2D Hole(R.Min + GM->CropNorm.Min * S, R.Min + GM->CropNorm.Max * S);
					const FLinearColor HoleC(0.07f, 0.055f, 0.045f, 1.f);
					P.Rect(Hole, HoleC);
					FRandomStream Rand(77);
					const FVector2D HS = Hole.GetSize();
					for (int32 k = 0; k < 14; ++k)
					{
						const float Tt = k / 13.f;
						const float J = Rand.FRandRange(2.f, 7.f);
						P.Box(FVector2D(Hole.Min.X + HS.X * Tt - 3.f, Hole.Min.Y - J * 0.5f), FVector2D(HS.X / 13.f + 2.f, J), HoleC);
						P.Box(FVector2D(Hole.Min.X + HS.X * Tt - 3.f, Hole.Max.Y - J * 0.5f), FVector2D(HS.X / 13.f + 2.f, J), HoleC);
						P.Box(FVector2D(Hole.Min.X - J * 0.5f, Hole.Min.Y + HS.Y * Tt - 3.f), FVector2D(J, HS.Y / 13.f + 2.f), HoleC);
						P.Box(FVector2D(Hole.Max.X - J * 0.5f, Hole.Min.Y + HS.Y * Tt - 3.f), FVector2D(J, HS.Y / 13.f + 2.f), HoleC);
					}
					if (bCenter)
					{
						P.TextCentered(Hole.GetCenter().X, Hole.GetCenter().Y - 9.f, T(TEXT("（已裁剪）"), TEXT("(cut out)")), FontSmall, Dim);
					}
				}
				if (Index == 4 && GM->ReturnFlash > 0.f)
				{
					const FBox2D Hole(R.Min + GM->CropNorm.Min * S, R.Min + GM->CropNorm.Max * S);
					P.Rect(Hole, FLinearColor(1.f, 0.95f, 0.8f, GM->ReturnFlash * 0.8f));
				}

				const FString Num = FString::Printf(TEXT("%02d"), Index + 1);
				P.Box(R.Min + FVector2D(8.f, 8.f), FVector2D(40.f, 26.f), FLinearColor(0, 0, 0, 0.6f * Alpha));
				P.Text(R.Min + FVector2D(14.f, 10.f), Num, FontMid, FLinearColor(Gold.R, Gold.G, Gold.B, Alpha));
				if (bCenter)
				{
					P.Frame(R.Min - FVector2D(3.f, 3.f), S + FVector2D(6.f, 6.f), 2.f, FLinearColor(0.85f, 0.75f, 0.55f, 0.8f));
				}
			};

			DrawFrame(GM->ArchiveFrame - 1, LeftR, false);
			DrawFrame(GM->ArchiveFrame + 1, RightR, false);
			DrawFrame(GM->ArchiveFrame, FrameR, true);

			// 两侧只露出相邻帧的一部分
			P.Box(FVector2D(0.f, StripR.Min.Y - 2.f), FVector2D(StripR.Min.X, StripR.GetSize().Y + 4.f), ArchiveBg);
			P.Box(FVector2D(StripR.Max.X, StripR.Min.Y - 2.f), FVector2D(L.X - StripR.Max.X, StripR.GetSize().Y + 4.f), ArchiveBg);

			// 裁剪模式
			if (GM->bCropMode && GM->ArchiveFrame == 4)
			{
				const FLinearColor Shade(0.f, 0.f, 0.f, 0.35f);
				P.Box(FrameR.Min, FVector2D(FrameR.GetSize().X, CropR.Min.Y - FrameR.Min.Y), Shade);
				P.Box(FVector2D(FrameR.Min.X, CropR.Max.Y), FVector2D(FrameR.GetSize().X, FrameR.Max.Y - CropR.Max.Y), Shade);
				P.Box(FVector2D(FrameR.Min.X, CropR.Min.Y), FVector2D(CropR.Min.X - FrameR.Min.X, CropR.GetSize().Y), Shade);
				P.Box(FVector2D(CropR.Max.X, CropR.Min.Y), FVector2D(FrameR.Max.X - CropR.Max.X, CropR.GetSize().Y), Shade);
				// 可裁剪区域始终以虚线标出；鼠标悬停时变为高亮的黄色选框
				for (float X = CropR.Min.X; X < CropR.Max.X; X += 12.f)
				{
					P.Box(FVector2D(X, CropR.Min.Y), FVector2D(6.f, 1.5f), FLinearColor(1, 1, 1, 0.45f));
					P.Box(FVector2D(X, CropR.Max.Y - 1.5f), FVector2D(6.f, 1.5f), FLinearColor(1, 1, 1, 0.45f));
				}
				if (GM->bCropHover)
				{
					const float Pulse = 0.75f + 0.25f * FMath::Sin(Time * 8.0);
					P.Frame(CropR.Min, CropR.GetSize(), 3.f, FLinearColor(1.f, 0.85f, 0.f, Pulse));
					P.Brackets(CropR.ExpandBy(6.f), 16.f, 3.f, FLinearColor(1.f, 0.85f, 0.f, Pulse));
					P.TextCentered(CropR.GetCenter().X, CropR.Min.Y - 26.f, T(TEXT("鞋柜与青花瓷壶的历史状态 · 左键裁剪"), TEXT("Historical state of the cabinet and jar · left-click to cut")), FontMid, FLinearColor(1.f, 0.85f, 0.f));
				}
				P.TextCentered(FrameR.GetCenter().X, StripR.Max.Y + 8.f, T(TEXT("裁剪模式"), TEXT("Crop mode")), FontMid, FLinearColor(1.f, 0.85f, 0.f));
			}
			if (GM->CropFlash > 0.f && GM->ArchiveFrame == 4)
			{
				P.Rect(CropR, FLinearColor(1.f, 1.f, 1.f, GM->CropFlash * 0.85f));
			}

			// 箭头
			const FBox2D LA = ToLocal(LayoutPx.LeftArrow);
			const FBox2D RA = ToLocal(LayoutPx.RightArrow);
			if (GM->ArchiveFrame > 0)
			{
				P.Rect(LA, FLinearColor(0, 0, 0, LA.IsInside(MouseLocal) ? 0.85f : 0.6f));
				P.Triangle(LA, true, LA.IsInside(MouseLocal) ? Gold : Ink);
			}
			if (GM->ArchiveFrame < 4)
			{
				P.Rect(RA, FLinearColor(0, 0, 0, RA.IsInside(MouseLocal) ? 0.85f : 0.6f));
				P.Triangle(RA, false, RA.IsInside(MouseLocal) ? Gold : Ink);
			}

			// 帧序号、描述与状态
			float InfoY = StripR.Max.Y + 8.f;
			if (!GM->bCropMode)
			{
				const FString Counter = bEn ? FString::Printf(TEXT("Frame %d of 5"), GM->ArchiveFrame + 1) : FString::Printf(TEXT("第 %d 帧 / 共 5 帧"), GM->ArchiveFrame + 1);
				P.TextCentered(FrameR.GetCenter().X, InfoY, Counter, FontBody, Dim);
				InfoY += 24.f;
				P.TextCentered(FrameR.GetCenter().X, InfoY, GM->GetFrameDescription(GM->ArchiveFrame), FontMid, Ink);
				InfoY += 28.f;
			}
			const FString Status = GM->GetFrameStatusText(GM->ArchiveFrame);
			if (!Status.IsEmpty())
			{
				P.TextCentered(FrameR.GetCenter().X, InfoY, Status, FontMid, Gold);
			}
			if (GM->IsInHistory())
			{
				P.TextCentered(L.X * 0.5f, L.Y - 56.f, GM->GetHistoryLabel(), FontSmall, FLinearColor(0.7f, 0.82f, 1.f, 0.9f));
			}
			P.TextCentered(L.X * 0.5f, L.Y - 30.f, GM->GetArchiveHint(), FontSmall, Dim);
		}
	}

	// ================= 委托信 =================
	if (GM->bLetterOpen)
	{
		P.Box(FVector2D::ZeroVector, L, FLinearColor(0.f, 0.f, 0.f, 0.65f));
		const FString Letter = AReelGameMode::GetLetterText();
		const float PanelW = FMath::Min(L.X * 0.66f, 860.f);
		FSlateFontInfo Font = FontBody;
		const TArray<FString>* Lines = nullptr;
		for (int32 Size : { 15, 14, 13, 12, 11, 10, 9 })
		{
			Font = FCoreStyle::GetDefaultFontStyle("Regular", Size);
			Lines = &Wrap(Letter, Font, PanelW - 100.f);
			if (Lines->Num() * P.LineHeight(Font) + 120.f < L.Y - 40.f) { break; }
		}
		const float LH = P.LineHeight(Font);
		const FVector2D PanelSize(PanelW, Lines->Num() * LH + 110.f);
		const FVector2D Pos = (L - PanelSize) * 0.5f;
		P.Box(Pos + FVector2D(8.f, 8.f), PanelSize, FLinearColor(0.f, 0.f, 0.f, 0.4f));
		P.Box(Pos, PanelSize, FLinearColor(0.93f, 0.89f, 0.78f));
		P.Frame(Pos + FVector2D(12.f, 12.f), PanelSize - FVector2D(24.f, 24.f), 1.f, FLinearColor(0.55f, 0.45f, 0.32f));
		float Y = Pos.Y + 44.f;
		for (int32 i = 0; i < Lines->Num(); ++i)
		{
			const FString& Line = (*Lines)[i];
			const bool bSign = (i >= Lines->Num() - 2);
			const float X = bSign ? Pos.X + PanelW - 50.f - P.Measure(Line, Font).X : Pos.X + 50.f;
			P.Text(FVector2D(X, Y), Line, Font, FLinearColor(0.18f, 0.13f, 0.09f));
			Y += LH;
		}
		P.TextCentered(L.X * 0.5f, Pos.Y + PanelSize.Y - 32.f, T(TEXT("[E] 收起信件"), TEXT("[E] Put the letter away")), FontSmall, FLinearColor(0.4f, 0.32f, 0.22f));
	}

	// ================= 字幕 =================
	const FString CaptionText = GM->Caption.Get();
	if (!CaptionText.IsEmpty() && !GM->bHelpOpen && !GM->bLetterOpen)
	{
		const float Alpha = FMath::Clamp(GM->CaptionTimeLeft / 0.5f, 0.f, 1.f);
		const TArray<FString>& Lines = Wrap(CaptionText, FontMid, FMath::Min(L.X * 0.7f, 900.f));
		const float LH = P.LineHeight(FontMid);
		float W = 0.f;
		for (const FString& Line : Lines) { W = FMath::Max(W, P.Measure(Line, FontMid).X); }
		const float H = Lines.Num() * LH;
		const float Bottom = GM->bArchiveOpen ? 96.f : (GM->IsInHistory() ? 110.f : 80.f);
		const FVector2D Pos(L.X * 0.5f - W * 0.5f, L.Y - Bottom - H);
		P.Box(Pos - FVector2D(18.f, 9.f), FVector2D(W, H) + FVector2D(36.f, 18.f), FLinearColor(0.f, 0.f, 0.f, 0.72f * Alpha));
		float Y = Pos.Y;
		for (const FString& Line : Lines)
		{
			P.TextCentered(L.X * 0.5f, Y, Line, FontMid, FLinearColor(1.f, 0.97f, 0.9f, Alpha));
			Y += LH;
		}
	}

	// ================= 帮助 =================
	if (GM->bHelpOpen)
	{
		P.Box(FVector2D::ZeroVector, L, FLinearColor(0.f, 0.f, 0.f, 0.72f));
		const TArray<FString> Lines = GM->GetHelpLines();
		const float LH = P.LineHeight(FontBody) + 6.f;
		const FVector2D Size(FMath::Min(L.X * 0.7f, 820.f), Lines.Num() * LH + 130.f);
		const FVector2D Pos = (L - Size) * 0.5f;
		P.Box(Pos, Size, FLinearColor(0.08f, 0.07f, 0.06f, 0.97f));
		P.Frame(Pos, Size, 1.5f, FLinearColor(0.85f, 0.75f, 0.55f, 0.7f));
		P.Text(Pos + FVector2D(36.f, 24.f), T(TEXT("操作帮助"), TEXT("Controls")), FontLarge, Gold);
		float Y = Pos.Y + 80.f;
		for (const FString& Line : Lines)
		{
			P.Text(FVector2D(Pos.X + 40.f, Y), Line, FontBody, Ink);
			Y += LH;
		}
		P.TextCentered(L.X * 0.5f, Pos.Y + Size.Y - 34.f, T(TEXT("[H] / [Esc] 关闭"), TEXT("[H] / [Esc] Close")), FontSmall, Dim);
	}

	// ================= 粘贴闪光 =================
	if (GM->PasteFlash > 0.f)
	{
		P.Box(FVector2D::ZeroVector, L, FLinearColor(0.7f, 0.85f, 1.f, GM->PasteFlash * 0.45f));
		FRandomStream R(int32(Time * 30.0));
		for (int32 i = 0; i < 10; ++i)
		{
			P.Box(FVector2D(0.f, R.FRand() * L.Y), FVector2D(L.X, R.FRandRange(2.f, 10.f)), FLinearColor(1, 1, 1, GM->PasteFlash * 0.3f));
		}
	}

	// ================= 结束卡 =================
	if (GM->bShowEndCard)
	{
		P.Box(FVector2D::ZeroVector, L, FLinearColor(0.f, 0.f, 0.f, 0.72f));
		const FVector2D Size(FMath::Min(720.f, L.X * 0.8f), 250.f);
		const FVector2D Pos = (L - Size) * 0.5f;
		P.Box(Pos, Size, FLinearColor(0.08f, 0.07f, 0.06f, 0.96f));
		P.Frame(Pos, Size, 2.f, Gold);
		P.TextCentered(L.X * 0.5f, Pos.Y + 40.f, T(TEXT("Reel 01 修复完成"), TEXT("Reel 01 Restored")), FontLarge, Gold);
		P.TextCentered(L.X * 0.5f, Pos.Y + 104.f, T(TEXT("你已经恢复了一段被时间遗忘的记忆。"), TEXT("You have recovered a memory that time had forgotten.")), FontMid, Ink);
		P.TextCentered(L.X * 0.5f, Pos.Y + 140.f, TEXT("The Birthday Surprise · 生日惊喜"), FontBody, Dim);
		P.TextCentered(L.X * 0.5f, Pos.Y + Size.Y - 44.f, T(TEXT("[E] 继续"), TEXT("[E] Continue")), FontSmall, Dim);
	}

	// ================= 睁眼（上下眼睑） =================
	const float Cover = GM->GetEyelidCover();
	if (Cover > 0.001f)
	{
		const float Half = L.Y * 0.5f * Cover;
		const int32 Strips = 48;
		const float StripW = L.X / Strips;
		for (int32 i = 0; i < Strips; ++i)
		{
			const float U = (i + 0.5f) / Strips * 2.f - 1.f;
			const float Extra = L.Y * 0.22f * FMath::Min(1.f, Cover * 1.5f) * U * U;
			const float H = FMath::Min(L.Y * 0.5f, Half + Extra);
			P.Box(FVector2D(i * StripW, 0.f), FVector2D(StripW + 1.f, H), FLinearColor(0.f, 0.f, 0.f, 1.f));
			P.Box(FVector2D(i * StripW, L.Y - H), FVector2D(StripW + 1.f, H), FLinearColor(0.f, 0.f, 0.f, 1.f));
		}
		if (Cover >= 0.999f)
		{
			P.Box(FVector2D::ZeroVector, L, FLinearColor::Black);
		}
	}

	// ================= 黑屏渐变（最上层） =================
	if (GM->FadeAlpha > 0.001f)
	{
		P.Box(FVector2D::ZeroVector, L, FLinearColor(0.f, 0.f, 0.f, GM->FadeAlpha));
	}

	return Layer;
}
