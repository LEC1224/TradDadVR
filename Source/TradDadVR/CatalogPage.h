#pragma once

#include "Protection.h"

// The right-hand leaf is drawn and hit-tested in 500 x 700 print coordinates.
namespace CatalogPage
{
constexpr int32 Rows = 6, Prev = Rows, Next = Rows+1, Close = Rows+2, Toggle = Rows+3;
constexpr float Start = 90.f, Height = 85.f, Footer = Start + Rows*Height;
constexpr int32 Nuts = Protection::NutCount;
constexpr int32 CamPage = 1 + (Nuts + Rows - 1) / Rows;
inline int32 Count()
{
	return CamPage + (Protection::Catalogue().Num() - Nuts + Rows - 1) / Rows;
}

inline int32 Item(int32 Page, int32 Row)
{
	if (Row<0 || Row>=Rows) return INDEX_NONE;
	if (!Page) return Row;
	if (Page<CamPage)
	{
		const int32 Nut = (Page-1)*Rows + Row;
		return Nut<Nuts ? 6+Nut : INDEX_NONE;
	}
	// The two smallest cams were added last. Present by size while
	// retaining the permanent model IDs used in saved racks.
	static const TArray<int32> Cams = []
	{
		TArray<int32> Ids;
		const auto Sizes = Protection::Catalogue();
		for (int32 I=Nuts; I<Sizes.Num(); ++I) Ids.Add(I);
		Ids.StableSort([Sizes](int32 A, int32 B){ return Sizes[A].Width < Sizes[B].Width; });
		return Ids;
	}();
	const int32 Rank = (Page-CamPage)*Rows + Row;
	return Cams.IsValidIndex(Rank) ? 6+Cams[Rank] : INDEX_NONE;
}

inline int32 Target(float X, float Y, bool bToggle)
{
	if (X<0.f || X>=500.f || Y<0.f || Y>=700.f) return INDEX_NONE;
	if (Y<Start) return X>=306.f && bToggle ? Toggle : INDEX_NONE;
	if (Y<Footer) return int32((Y-Start)/Height);
	return X<155.f ? Prev : X<345.f ? Close : Next;
}
}
