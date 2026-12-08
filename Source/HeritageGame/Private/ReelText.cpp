#include "ReelText.h"

namespace
{
	bool GReelEnglish = false;
}

bool ReelLoc::IsEnglish()
{
	return GReelEnglish;
}

void ReelLoc::SetEnglish(bool bEnglish)
{
	GReelEnglish = bEnglish;
}
