# Yosemite rock and climbing

The Snout and Slow Rider share twenty belay heights over 900 m. The lines keep their own cracks, traverses and side walls. Their pitch numbers are game numbers. The [Huber brothers’ Nose topo](https://m.huberbuam.de/files/hb/content/topos/HB-Topo-Yosemite-Nose.pdf#page=2) and [Free Rider topo](https://the.huberbuam.de/files/hb/content/topos/HB-Topo-Yosemite-Free-Rider.pdf#page=2) give the sequence of major features. The game groups the real pitches, and the two downclimbs on Slow Rider still gain height.

| Landmark | How it plays |
| --- | --- |
| The Snout, pitches 2, 13 and 18 | The two faces of a dihedral meet at a thin seam with occasional wider pods. The steeper bank changes sides on Changing Corners. [Lynn Hill demonstrates opposing pressure on the two faces](https://www.google.com/maps/about/behind-the-scenes/streetview/treks/yosemite/). |
| The Snout, pitches 9–10 | Enter the space behind Texas Flake from the right. Follow the main wall with the projecting blade behind you. The space behind Boot Flake is much narrower. [Scott Ghiz’s pitch notes](https://www.terragalleria.com/mountain/info/yosemite/nose_ghiz.html) describe the chimney and the next flake. |
| The Snout, pitches 16–17 | Traverse right on the broken underclings beneath the Great Roof. Above it, the slender Pancake Flake projects from the left bank. [Google’s Yosemite traverse](https://www.google.com/maps/about/behind-the-scenes/streetview/treks/yosemite/) shows how the thin roof changes into a larger hand crack. |
| Slow Rider, pitches 1–4 | Twin splitters, a roof, reclining panels of shallow crystal edges with fixed draws, then the narrow Half Dollar return. [The Freerider profile](https://www.nationalgeographic.com/magazine/article/alex-honnold-made-ultimate-climb-el-capitan-without-rope) shows the lower slabs in relation to Heart Ledges. |
| Slow Rider, pitches 8–10 | Hollow Flake and the Ear each enclose roughly half a metre of usable space. The Monster stays a sustained wide crack. [Barbara Zangerl’s ascent report](https://publications.americanalpineclub.org/articles/13201217317/Flashing-Free-Rider) describes the distinct demands of the flake, chimney and offwidth. |
| Slow Rider, pitches 14–15 and 19 | A steep right bank rises beside the thin Enduro seam. Two short hand-width openings above the sealed face on Upper Enduro give a chance to shake out. The final chimney is a deep, open cleft with two steep returns. |
| Josemity Classics, Virtual Reality | Broken plates on the approach fade out below the stance. The six-metre roof keeps its clean underside, visible split, hand jams, final four-finger lock and reach left to the poor chalked jug. See the [route references and adaptation](VirtualReality.md). |

## Geometry and verification

The separation, thickness, pitch heights and other dimensions here are original game approximations. In `ElCapRoute.cpp` the outer seam moves with its bank so that the crack, cam contacts and visible blade coincide. `ElCapStone.cpp` folds a continuous section over itself. The detailed wall and distant view both follow the return. The fingers can find purchase on irregular edges, and the stance test samples the actual shoe planes.

`AClimbingCrag::FlakeGap` measures the air interval between a back-facing triangle on the blade and the next front-facing surface. Inside that interval the eyes, palm traces and rope use the wall behind the blade. The headset has 21 cm of clearance on both sides. A braced climber can rest inside a large flake or stem between opposing shoe patches. Feet remain inferred from head and controller movement.

Run `TradDadVR.Climbing.ElCapitan.Wall` for the passage widths, rope, corner and cleft probes. `TradDadVR.Survey.Rock` checks the entire streamed mesh for exposed thin folds. `TradDadVR.Endurance` exercises both full ascents and the gear range. Inspect `TexasFlake`, `BehindTexas`, `PancakeFlake`, `ChangingCorners`, `HollowFlake`, `TheEar`, `EnduroCorner` and `FinalChimney` alongside the existing roof and slab captures from `-RouteShots`.
