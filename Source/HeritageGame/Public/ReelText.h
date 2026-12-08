// Reel 01 本地化：集中管理当前语言（中文 / English），所有游戏文本都以“中英成对”的形式提供，
// 在绘制时按当前语言取值，因此切换语言后已打开的界面会立即更新。玩家笔记不经过这里，保持原文。
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "ReelText.generated.h"

namespace ReelLoc
{
	HERITAGEGAME_API bool IsEnglish();
	HERITAGEGAME_API void SetEnglish(bool bEnglish);

	/** 按当前语言选择文本 */
	inline FString T(const TCHAR* Zh, const TCHAR* En) { return IsEnglish() ? FString(En) : FString(Zh); }
}

/** 一段中英成对的文本 */
struct FReelText
{
	FString Zh;
	FString En;

	FReelText() = default;
	FReelText(const TCHAR* InZh, const TCHAR* InEn) : Zh(InZh), En(InEn) {}
	FReelText(const FString& InZh, const FString& InEn) : Zh(InZh), En(InEn) {}

	FString Get() const { return ReelLoc::IsEnglish() ? En : Zh; }
	bool IsEmpty() const { return Zh.IsEmpty() && En.IsEmpty(); }
	bool operator==(const FReelText& Other) const { return Zh == Other.Zh && En == Other.En; }
};

/** 存档：玩家笔记与语言选择 */
UCLASS()
class HERITAGEGAME_API UReelSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	FString Notes;

	UPROPERTY()
	bool bEnglish = false;

	UPROPERTY()
	int32 Version = 1;
};
