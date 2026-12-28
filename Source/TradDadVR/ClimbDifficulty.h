#pragma once
#include "CoreMinimal.h"

// Fixed for the lifetime of a career. Percentages are whole numbers in
// saves so the shop, refunds and the custom sliders always agree.
struct FClimbDifficulty
{
	enum class EMode : uint8 { BoulderBro, SportClimber, TradDad, Custom };
	EMode Mode = EMode::SportClimber;
	int32 Prices = 100, Training = 100;
	bool bHospital = true, bFatal = false, bDrop = false, bRip = true;
	int32 FeePerMetre = 4, FatalMetres = 15, Worst = 50, Yellow = 80;

	static FClimbDifficulty Preset(EMode Choice)
	{
		FClimbDifficulty D;
		D.Mode = Choice;
		if (Choice == EMode::BoulderBro)
		{
			D.Prices = 80;
			D.Training = 75;
			D.bHospital = D.bRip = false;
		}
		if (Choice == EMode::TradDad)
		{
			D.Prices = 110;
			D.Training = 125;
			D.bFatal = D.bDrop = true;
			D.Worst = 33;
			D.Yellow = 60;
		}
		return D;
	}

	static const TCHAR* Name(EMode Choice)
	{
		switch (Choice)
		{
		case EMode::BoulderBro: return TEXT("Boulder Bro");
		case EMode::SportClimber: return TEXT("Sport Climber");
		case EMode::TradDad: return TEXT("Trad Dad");
		default: return TEXT("Custom");
		}
	}

	bool Valid() const
	{
		if (Mode > EMode::Custom) return false;
		if (Mode != EMode::Custom) return *this == Preset(Mode);
		return Prices >= 50 && Prices <= 150 && Training >= 50 && Training <= 200 &&
			FeePerMetre >= 1 && FeePerMetre <= 20 && FatalMetres >= 1 && FatalMetres <= 50 &&
			Worst >= 0 && Worst <= Yellow && Yellow <= 100;
	}

	bool operator==(const FClimbDifficulty&) const = default;
	bool Fatal(double DropCm) const { return bFatal && DropCm >= 100. * FatalMetres; }
	int32 HospitalFee(double DropCm, int32 Cash) const
	{
		if (!bHospital || DropCm <= 0. || Cash <= 0) return 0;
		return FMath::Min(Cash, FMath::Max(1, FMath::RoundToInt(DropCm * FeePerMetre / 100.)));
	}
	friend FArchive& operator<<(FArchive& Ar, FClimbDifficulty& D)
	{
		Ar << D.Mode << D.Prices << D.Training << D.bHospital << D.bFatal << D.bDrop << D.bRip;
		return Ar << D.FeePerMetre << D.FatalMetres << D.Worst << D.Yellow;
	}
};
