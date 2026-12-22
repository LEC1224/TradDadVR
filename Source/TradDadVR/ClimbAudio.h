#pragma once

#include "CoreMinimal.h"

namespace ClimbAudio
{
	/** Play once when a hand first takes weight. Quality runs from 0 to 1. */
	void Play(UObject* WorldContext, const FVector& Position, float Quality);
}
