// Reel 01 HUD：即时模式绘制层（睁眼、提示、字幕、摄影机取景框、委托信、帮助、Archive 四分区、胶卷浏览器、裁剪、结束卡、黑屏）
// + 一个真正的 Slate 多行文本框（Archive · 自定义笔记，支持中文输入法、复制粘贴、换行）。
#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class AReelGameMode;
class APlayerController;
class SMultiLineEditableTextBox;
class SReelPaintLayer;
struct FSlateFontInfo;

class HERITAGEGAME_API SReelOverlay : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SReelOverlay) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AReelGameMode>, GameMode)
		SLATE_ARGUMENT(TWeakObjectPtr<APlayerController>, PlayerController)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;
	virtual FReply OnPreviewKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;

	/** 由绘制层调用 */
	int32 PaintAll(const FGeometry& AllottedGeometry, FSlateWindowElementList& OutDrawElements, int32 LayerId) const;

	/** 测试用：笔记输入框 */
	TSharedPtr<SMultiLineEditableTextBox> GetNotesBox() const { return NotesBox; }

private:
	TWeakObjectPtr<AReelGameMode> GameMode;
	TWeakObjectPtr<APlayerController> PlayerController;

	TSharedPtr<SReelPaintLayer> PaintLayer;
	TSharedPtr<SMultiLineEditableTextBox> NotesBox;
	int32 SeenNotesRevision = -1;
	bool bLastEnglish = false;

	/** 笔记框在本地坐标中的位置（由 Archive 布局计算） */
	FMargin GetNotesPadding() const;
	EVisibility GetNotesVisibility() const;
	FVector2D CachedLocalSize = FVector2D(1280.f, 720.f);
	float CachedScale = 1.f;

	/** 侦查摄影机对焦：当前对焦目标与对焦动画时间 */
	mutable TWeakObjectPtr<class AReelProp> LastScanFocus;
	mutable double ScanFocusSince = 0.0;

	/** 自动换行结果缓存（中文按字符换行，英文按单词换行） */
	mutable TMap<FString, TArray<FString>> WrapCache;
	const TArray<FString>& Wrap(const FString& Text, const FSlateFontInfo& Font, float MaxWidth) const;
};
