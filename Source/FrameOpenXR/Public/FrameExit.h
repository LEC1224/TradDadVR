#pragma once

#include "CoreTypes.h"

namespace FrameOpenXR
{
	// Let OpenXR finish the session and drain GPU work before Unreal exits.
	FRAMEOPENXR_API bool RequestExit(const TCHAR* Source);
}
