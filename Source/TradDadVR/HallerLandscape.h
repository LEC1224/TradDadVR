#pragma once

#include "CoreMinimal.h"

struct FClimbBand;
struct FCragWalk;
struct FProcMeshSection;
namespace Crag { struct FSurface; }

namespace Haller::Valley
{
// The flat yard lies under the west shoulder. All local distances in cm.
inline const FVector Yard(-4840., -8090., -486.);

float Apron(float X, float Y);
FLinearColor Pasture(float X, float Y, float Grove, FLinearColor Cover);
FVector Buttress(float Y, float Front, float Crest, float T, float Depth, float& Shade, float& Moss);
void BackLedge(Crag::FSurface& Hills, const FClimbBand& Summit);
void Talus(Crag::FSurface& Hills);
void PlantLedges(FProcMeshSection& Woods, Crag::FSurface& Hills, int32 Width, int32 FaceRows);
void Farmyard(Crag::FSurface& Terrain, FProcMeshSection& Woods, FCragWalk& Walk);
}
