#pragma once

#include "CoreMinimal.h"

class UAudioComponent;

namespace ClimbAudio
{
	/** Play once when a hand first takes weight. Quality runs from 0 to 1. */
	void Play(UObject* WorldContext, const FVector& Position, float Quality);

	struct FFall
	{
		void Update(UObject* WorldContext, double Speed, bool bImpact);
		void Stop();

	private:
		TWeakObjectPtr<UAudioComponent> Wind;
	};
}
