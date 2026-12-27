# Trad Dad VR game structure

Trad Dad VR is a single-player traditional climbing game for Steam Frame. Choose a save, walk around a converted camper van, pick a crag, rack nuts and cams, then climb by moving your hands. The player reads the rock, decides where to place protection and weighs the effort of stopping to clip against the fear of climbing farther above the last piece.

**Start with the object the player sees.** The van, hands, books, rock and gear are built in C++ at runtime in one Unreal map. An empty-looking `L_Main` in the editor is expected. Search [Source/TradDadVR](Source/TradDadVR) for the builder and interaction code, then [Tools](Tools) for the material or texture generator. Bare C++ filenames below refer to that source directory.

[Van and books](#van-and-books) · [Routes and terrain](#routes-and-terrain) · [Hands and movement](#hands-and-movement) · [Gear and rope](#gear-and-rope) · [Career and saves](#career-and-saves) · [Runtime](#runtime) · [Art and sound](#art-and-sound) · [Development and testing](#development-and-testing) · [Steam Frame](#steam-frame)

## Van and books

### “Retexture the fingerboard”

The **fingerboard**, **finger board** or **hangboard** is the wooden board with two rows of pockets above the van’s sliding side door. The training board in the gym is a separate upgrade panel.

1. **Find the prop.** [VanInterior.cpp](Source/TradDadVR/VanInterior.cpp) builds the backing, face, lips, pockets and screws in `FCamper::Fingerboard()`. `FVanMenu::BuildVan` calls `Room.Fingerboard()` and batches it into the cabin mesh. There is no separate fingerboard asset.
2. **Scope the finish.** For just the board, use local `Wood(...)` tints or add surface detail inside `Fingerboard()`. `Cedar`, `Pine` and `Edge` also colour the cabin. [VanMesh.h](Source/TradDadVR/VanMesh.h) tags wood, fabric and cane with vertex alpha. [FVanMesh::Finish](Source/TradDadVR/VanMesh.cpp) sets grain UVs and lighting. [BuildCamper.py](Tools/BuildCamper.py) packs wood, fabric and cane into the red, green and blue channels of `T_Camper`. Changing that tile or `M_Camper` affects other furniture, the gym and the mat. See [material rebuilds](#art-and-sound).
3. **Keep the interaction aligned.** [FVanMenu::Update](Source/TradDadVR/VanMenu.cpp) checks `ETarget::Board` in van-local space near `(9, 84, 191)` cm. In Career, a grip or trigger opens `EPlayScene::Gym`. Sandbox still draws the prop. For XP buttons or gym scenery, edit [TrainingGym.cpp](Source/TradDadVR/TrainingGym.cpp), particularly `Training::SBoard`, `FTrainingGym::Update` and `Training::BuildRoom`.
4. **Verify the right view.** Run `.\Test-Climbing.ps1 -VanShots`. Inspect `SideDoor.png` and compare the surrounding trim with `VanInterior.png`. The side view crops the top, so check an upward close-up for the whole board. `TrainingGym.png` shows the destination. For behaviour run `TradDadVR.Climbing.VanControls` and `TradDadVR.Climbing.Career.Gym`.

### Other things in the van

| Player’s words | Where to work |
| --- | --- |
| Main menu, switch game, original save | [SaveMenu.cpp](Source/TradDadVR/SaveMenu.cpp) draws the scrollable list. `AClimbingPawn::HandleSaves` and `SelectClimber` switch profiles. Use the menu control in the cabin with books closed to reopen the list. |
| Van, camper, cabin, sliding door, lights | [VanInterior.cpp](Source/TradDadVR/VanInterior.cpp) assembles the shell. `VanCab.cpp` has the dash and swivel seats, `VanGalley.cpp` the kitchen and `VanBunk.cpp` the bed and drapes. [VanMenu.h](Source/TradDadVR/VanMenu.h) has `Site`, prop positions and `Destinations`. |
| Bookshelf, topos, destination books | `FVanMenu::Update` lifts the nearest cover on a fresh grip or trigger press. Only that book opens. Its right page offers the map and **Visit crag**, or El Cap’s start and resume choices. `FVanMenu::RefreshGuides` in [RouteBook.cpp](Source/TradDadVR/RouteBook.cpp) prints the route lists. |
| Guidebook, route guide, pick a line, Continue | At the **crag**, `FRouteBook` in [RouteBook.cpp](Source/TradDadVR/RouteBook.cpp) owns the stand, route diagram, row selection and resume choices. `AClimbingPawn::HandleGuide` starts travel. `Camp.Guide` in the **van** is Climbing 101. |
| Climbing 101, lesson, ghost hands, blue rings | Counter book by the mug → `ETarget::Tutorial` → Yes → `BirchTutorial`. [ClimbTutorial.cpp](Source/TradDadVR/ClimbTutorial.cpp) demonstrates racking, placements, clipping and holds from real game state. `Practice` in `ClimbCrack.cpp` replaces Birch’s central seam. The lesson has its own empty practice rack and earns no route tick. |
| Gear catalog, shop, returns, product pictures | Counter book by the kettle. [CatalogPage.h](Source/TradDadVR/CatalogPage.h) maps page coordinates to items. `VanMenu.cpp` handles actions, `FVanMenu::PrintCatalog` in `RouteBook.cpp` draws pages and `Career.cpp` handles money. Sandbox can browse. See [catalog art](#art-and-sound). |
| Harness on the chair, rope on the peg | [VanGear.cpp](Source/TradDadVR/VanGear.cpp) builds `RestingHarness` and `HangRope`. The harness opens `Table` outside. Selecting the sliding door there saves the **standard rack**. The wearable belt and live rope have [their own geometry](#gear-and-rope). |
| Pause, progress, return to van, floating labels | [ClimbMenu.cpp](Source/TradDadVR/ClimbMenu.cpp) and `AClimbingPawn::HandleMenu` handle the in-climb panel. [CampLabel.cpp](Source/TradDadVR/CampLabel.cpp) handles world prompts, including completion messages. |

**VR menu controls.** [FrameOpenXR.cpp](Source/FrameOpenXR/FrameOpenXR.cpp) mirrors the Touch actions into Valve’s native Frame profile, mapping Menu to the right controller. [MenuBrush.cpp](Source/TradDadVR/MenuBrush.cpp) intersects either controller’s aim ray with the pause, save and gym panels. The grip anchors the pole. Only the shaft telescopes. [BuildMenuBrush.py](Tools/BuildMenuBrush.py) generates the overlay material that keeps the brush visible at the wall. Keep the right stick Y axis available for rappelling. Check both brush reaches with `.\Test-Climbing.ps1 -VanShots` and the input tests in [MenuBrushTests.cpp](Source/TradDadVR/MenuBrushTests.cpp).

**Book controls.** [TopoBook.cpp](Source/TradDadVR/TopoBook.cpp) shares `FBookHand::Read` and `FTopoBook::Aim` across the van books and crag guide. A palm picks up a cover. The extended index tip selects printed controls or the floating X. `FClimbingHand::PointingTip` uses the same finger dimensions as the mirrored `EClimbGrip::Point` pose in [ClimbingHand.cpp](Source/TradDadVR/ClimbingHand.cpp). `Lift` and `Animate` move each book between its home and reading positions. A different pickup, the X, Menu or moving both hands away returns it. Check `TradDadVR.Climbing.Books`, `VanControls`, `ElCapitan.Topo` and `RouteBook` when changing reach or selection.

**Changing a book or menu.** These are Slate widgets drawn on `UWidgetComponent` surfaces. `FTopoBook::Print` updates a page, and `Draw` handles visibility. Keep text, highlights and hit testing in the same coordinates. A page is 500 × 700 pixels and 17 cm wide before the book’s transform scales it. Test the corners, both hands and the first trigger release after opening.

## Routes and terrain

A **crag** is a destination. A **route** or **line** is a named climb in its guide. A **seam** is a physical crack, including branches without names. A **pitch** ends at a belay or the summit. A **section** is a smaller scoring interval. A **tick** in the book is a recorded ascent.

| Van book | Routes in guide order | Landmarks and source |
| --- | --- | --- |
| Hallinden | Tangoläraren, Prismaster, Highway to Hell, Ettan, I Andra Hand | Bohuslän Main Wall. Prismaster leans left into a shallow corner. Highway is the central line with ledges at 10, 25 and 45 m. Ettan has twin fist cracks around blocks and a face crux. Ettan and I Andra Hand start on the rising terrace. See [Hallinden.cpp](Source/TradDadVR/Hallinden.cpp). |
| Birch Slab | First Step, Switchback, Silver Birch, Double Take, Bell Mouth | Short practice crag. `FRoute::IsBeginner` flags First Step, Switchback and Double Take. The tutorial is a distinct variant. |
| Raven’s Edge | Split Feather, Updraft, Black Wing, Pinion, Needlepoint | Darker overhanging ridge above the inlet. Search `RavensEdge`, `Edge[]` and `Raven[]` in [ClimbCrack.cpp](Source/TradDadVR/ClimbCrack.cpp). |
| Häller | Minaret, Rätt Lätt, Trampoline, Tor Line, Offline, Mallorol, Canapé | [Haller.cpp](Source/TradDadVR/Haller.cpp) defines the eight seams, shelf under Minaret, ledges, overhangs and stone colour. Seam 3 is an unlisted broken rib. [HallerLandscape.cpp](Source/TradDadVR/HallerLandscape.cpp) builds the field, forest and rear ridge. |
| El Capitan, El Cap, Yosemite | The Nose, Free Rider | Two 900 m faces, one guide. `ElCapitan` loads The Nose, `Freerider` loads Free Rider. Great Roof is the rightward undercling traverse on Nose pitch 16. Freeblast slabs, Monster Offwidth, Boulder Problem and Enduro Corner are on Free Rider. |

**Route data and scoring.** [ClimbRoutes.cpp](Source/TradDadVR/ClimbRoutes.cpp) defines `ClimbRoutes::For`, `FRoute` data and `FAttempt`. Keep the guide row index, physical `Seam` and permanent `Id` distinct. Ettan’s `Partner` lets both cracks count. In [ClimbingPawn.cpp](Source/TradDadVR/ClimbingPawn.cpp), `StartRoute` places feet, rope feed and gear mat. `TrackRoute` passes catches, completed belays and the mantle landing to the attempt. The selected attempt determines credit, even when the player drifts to a different line.

- On the four smaller crags, catch a hold in each successive section of at most 5 m, then mantle on line. `OnLine` checks which route is closest within 100 cm laterally. Walking across the top cannot change the result. Sandbox also allows untracked exploration.
- [ClimbLedges.h](Source/TradDadVR/ClimbLedges.h) defines standing stations. Highway’s three changeovers refresh gear. I Andra Hand, Tor Line and Canapé require a changeover at 20, 22 and 20 m respectively. Use `MiddleStation()` for the index, `MiddleHeight()` for world Z and `FirstPitch()` for the rise. The checkpoint lasts for the attempt. El Cap requires all 19 intermediate belays in order and saves the high point separately for each face.
- [ElCap.h](Source/TradDadVR/ElCap.h) names the 20 pitches and their shared elevations. C++ pitch indices start at zero. The book and `-ElCapPitch` start at one. `ElCapRoute.cpp` defines paths, moves and traverses. `ElCapStone.cpp` shapes slabs, lips and roofs. [ElCapStream.cpp](Source/TradDadVR/ElCapStream.cpp) keeps five nearby detailed slices, a persistent summit and distant pitch meshes. `ElCapMassif.cpp`, `ElCapSummit.cpp` and `YosemiteValley.cpp` build the flanks, summit and valley.

Häller uses permanent route IDs 17–23. Append new routes without reordering saved IDs. Its two standing recesses share a mesh row at different world heights. `Haller::Joint` maps the row to each cliff section and `Haller::SetPoint` builds both the rock and the crack lips. `Haller::RoofSlot` turns Tor Line’s jam and gear frame up into the first-pitch roof. The slot and the mesh share both corners, 128 cm apart with 12 cm of rise. `ClimbBolts.cpp` places the running draws on Canapé. The van, route guide and chalk use the same seven named lines.

**Shape and contact.** World distances are centimetres. Facing the wall, +X goes into rock, +Y goes right, +Z goes up. `FClimbCrack::Height` is rim elevation. `FRoute::Height()` subtracts `BaseZ`. Use `FRoute::Point` for height above a route start and `FClimbCrack::Point` for world elevation on an upright seam. For horizontal joints use `FClimbCrack::Frame()` to work in slot coordinates.

| Change | Start here |
| --- | --- |
| Chalked name and grade at the start | [RouteChalk.cpp](Source/TradDadVR/RouteChalk.cpp) → `ChalkSite` and `BuildChalk` fit the lettering to the fine triangles. [BakeChalk.py](Tools/BakeChalk.py) reads `ClimbRoutes.cpp` and indexes the atlas by `Id`. For a new name, grade or route, check glyphs, count and atlas capacity, then bake and run `BuildChalk.py`. |
| Width, taper, flare, constriction, thin gear seam | [ClimbCrack.cpp](Source/TradDadVR/ClimbCrack.cpp) → `All`, `Exposure`, `MouthX`, `Section`. Hands, gear and rock use the same opening at insertion depth. Hairlines can take nuts where fingers cannot fit. |
| Wall, shelves, horizontal cracks, thin spikes | [ClimbingCrag.cpp](Source/TradDadVR/ClimbingCrag.cpp) → `BuildLevel`, `Crag::Wall`, `WallPoint`, `Shelf`. `CragWall.h` defines sampling. `RockWeather.cpp` smooths folds before `IndexFace` and `IndexSplits` build contact data. `FClimbBand::Surface` uses fine section 0 even when a coarser view is visible. |
| Off-route crimps and pale slopers | [CragScatter.cpp](Source/TradDadVR/CragScatter.cpp) generates subtle recovery holds clear of named lines. `bOffRoute` lets a hanging climber brace and swing without earning section credit. `WallMaterials.py` fades these chips into distant rock. |
| Approach, footpath, walking surface, trees, farms | [CragWalk.cpp](Source/TradDadVR/CragWalk.cpp) indexes triangles and obstacles. `CragLandscape.cpp` builds the Swedish surroundings, `ClimbForest.cpp` the vegetation and `BohusFarm.cpp` the buildings. `BakeValley.py` generates `BohusSites.inl` with the field map. See [lighting and approach shadows](Docs/Lighting.md). |

**Adding a route.** Give it a new permanent ID. Check the approach, guide diagram, Career lock, belays, summit walk and finish clip. Both `BakeChalk.py` and `ClimbRoutesTests.cpp` check the route count. Run `TradDadVR.Climbing.Routes`, `TradDadVR.Climbing.Protection.RouteRack` and `TradDadVR.Climbing.Rope.Summit`. Inspect the start and lettering in `RouteChalk.png` or add a view for the new line.

## Hands and movement

Players should be able to climb what they can see and reach. A jam can start anywhere the hand fits. Keep assistance local to the wrist and fingers during entry, then anchor the loaded hand at the measured contact. Preserve free movement between lines, including where a crack closes and the player needs a face hold.

| Term or symptom | Code and behaviour |
| --- | --- |
| Wrist alignment, floating hands, recenter | `FClimbTracking` in [ClimbingPawn.cpp](Source/TradDadVR/ClimbingPawn.cpp) calibrates the headset and both controllers. `FClimbInput::FromController` in [ClimbMotion.cpp](Source/TradDadVR/ClimbMotion.cpp) maps grip and palm poses. Left is index 0, right is 1. `Motion.Origin + Sample.Palm` gives world position after calibration. Preserve mirrored thumb directions and the grip-pose fallback. |
| Jug, crimp, sidepull, gaston, undercling, sloper | [ClimbingCrag.cpp](Source/TradDadVR/ClimbingCrag.cpp) → `ProbeFace` and `SeatFaceGrip` test reachable edges. A deep jug and a shallow crimp can both be `EClimbGrip::Ledge` with different purchase. A gaston pushes outward. An undercling needs an underside. `SloperQuality` checks palm support and wrist angle. |
| Finger lock, hand jam, fist, thumb-fist stack | [ClimbJam.cpp](Source/TradDadVR/ClimbJam.cpp) → `MeasureSlot` and `JamQuality` measure fit, insertion and purchase. `FClimbAnchor::UpdateFingerLock` in `ClimbMotion.cpp` measures twist and wrist drop. [ClimbingHand.cpp](Source/TradDadVR/ClimbingHand.cpp) checks `HasOpposition` against both banks and shapes the skin. `FingerIK.cpp` solves the digits. A preview can show insertion before a jam bears weight. |
| Reach, handoff, pull, harness drift | [ClimbMotion.cpp](Source/TradDadVR/ClimbMotion.cpp) → `BeginPull` caps the planted hand’s pull. Leave the free controller’s reach intact. `Step` gates new catches and pulling on facing the local rock. `FollowHead` slows belt rotation when looking down. |
| Walking, snap turns | `FClimbTracking::Drive` in [ClimbingPawn.cpp](Source/TradDadVR/ClimbingPawn.cpp) applies the left stick’s response curve at up to 225 cm/s on open ground and 67.5 cm/s on ledges. `FVanMenu::Walk` slows movement inside the cabin. Each right-stick flick turns 30° around the eyes. |
| Pump, shake out, grip bars, stamina, resting | `GripStrength` is per hand, shown as five cuff marks. `FClimbShakeOut` speeds that hand’s recovery. The bar above is shared `Stamina`. See `UpdateGrip`, `UpdateEffort` and [stamina notes](Docs/Stamina.md). `CheckFeet` and `FootSupport` can give a rest while holding on. A standing ledge allows hands-free rest. |
| Runout, exposure, tunnel vision, fear | A runout is climbing above the last useful clip. `FClimbRope::Confidence` uses the highest seated clip and nearby backup. `UpdateFear` drives `Fear` and `Panic`, `UpdateEffort` applies costs, and Career adds grip stress from exposure. `MoveRig` drives `M_Fear`. |
| Vertigo, edge warning, dolly zoom | `LedgeOverhang` in `ClimbingCrag.cpp` measures belay ledges. `EdgeOverhang` in `CragWalk.cpp` handles the summit and raised terrace. `UpdateEdgeWarning` feeds `MPC_Ledge` through `MoveRig`. The scenery recedes and loses colour. The printed crag guide and its prompt use `M_TopoPrint` to match the binding and mat. Run `BuildEdgeWarning.py -BookOnly` to refresh it and compare `TopoRest.png` with `TopoVertigo.png` from `-RouteShots`. Keep headset projection, tracking and collision unchanged. |
| Mantle, top-out, fall, wall push | `BeginMantle` and `Mantle` lift the body over a lip. `Step` handles the grace period, a bare-palm push and sideways swing on a loaded rope. `Fall` handles an unprotected drop. A rope catch turns the rig toward the wall once in `FClimbTracking::Climb`. |

## Gear and rope

| Player’s words | Where to work |
| --- | --- |
| Rack, loops, belt, size picker | [ProtectionRack.h](Source/TradDadVR/ProtectionRack.h) defines `FLoadout`, `FRack`, `FPiece` and hand state. [ProtectionRack.cpp](Source/TradDadVR/ProtectionRack.cpp) owns pickup and placement. `ProtectionPicker.cpp` browses available sizes of the same type. `ProtectionMesh.cpp` draws the wearable belt, hardware and previews. Either hip takes either type, sorted by width. |
| Rope mat, gear tray, pile, racking rock | [GearMat.cpp](Source/TradDadVR/GearMat.cpp) handles the van table, approach boulder, route-start rock, cloth and `RackAtMat`. `AClimbingPawn::SurveyStarts` stores the stance and `FGearMat::AtStart` transform for each line on the loaded face. Guide travel and `FollowStart` share `PlaceGear`. A walk-up moves the loose coil, pile and `FRouteBook::SetStand` without changing the attempt. `MoveTo` settles the same pile on the new slab. [GearPile.cpp](Source/TradDadVR/GearPile.cpp) scatters, settles and animates loose pieces when one is lifted or dropped. |
| Pro, cam, nut, bomber, placement flash | [Protection.cpp](Source/TradDadVR/Protection.cpp) owns `Catalogue()`, head geometry, `MoveHeld`, `OpenCam`, `Slide` and `Evaluate`. Cams retract with the trigger. Nuts slide into constrictions. `FFit::Grade` uses the weakest of size, depth, contact and alignment. White means perfect or bomber, green good, yellow okay, red bad. See [placement model](Docs/Protection.md). |
| Draw, lower biner, gate, basket, bumping | [Quickdraw.cpp](Source/TradDadVR/Quickdraw.cpp) seats the hanging links against rock. `FQuickdraw::Gate` and `Basket` locate the clip target. `FClimbRope::Accessible` checks clearance. Bumping moves an already clipped piece. The strand stays threaded, but only seated clips can catch. Even a seated red placement can catch in this game. |
| Single bolt, hanger, two-bolt belay | [ClimbBolts.cpp](Source/TradDadVR/ClimbBolts.cpp) places single fixed draws for running protection. [ClimbBelay.cpp](Source/TradDadVR/ClimbBelay.cpp) builds the shared hangers and paired stations. `BuildBelay.py` weathers the steel. Clipping both station draws starts the next pitch, retrieves gear and leaves the outgoing draw clipped. `Rope.Belay` tracks the current physical station. `Attempt.Belay` tracks credited progress. |
| Summit anchor, finish clip, return to base | [SummitBelay.cpp](Source/TradDadVR/SummitBelay.cpp) → `BuildFinishes` puts one slung master carabiner above each finish. The mantle settles the score. Clipping sets `Rope.FinishIndex`. `AClimbingPawn::AdvanceSummitFade` drives `SummitFade` on the stereo mask `M_Fear` so the Frame can fade without mobile HDR. The view darkens over 0.45 s, stays black for 0.10 s on each side of placement, then clears over 0.55 s. Saved belays persist. Desktop `R` remains a test reset. |
| Bight, slack, clip, belayer, haul up | [ClimbRope.cpp](Source/TradDadVR/ClimbRope.cpp) owns hand pickup, feed, `Clips`, `AnchorClip` and `StartPitch`. A bight is a loop pulled up to clip. The strand passes between all four fingers and the thumb. Pulling down while hanging takes in rope. The highest seated draw can differ from the last thing clipped. |
| Rope bounce, clipping through rock, fall arrest | [RopePhysics.cpp](Source/TradDadVR/RopePhysics.cpp) simulates spans between guides. `RockFront` and `RopeIntrusion` query cached rock. [RopeLoad.cpp](Source/TradDadVR/RopeLoad.cpp) moves the climber under tension. `bLoaded` can begin before `bHanging`. `RopeTime.h` controls substeps. Check the visible interpolated links too. |
| Figure eight, knot, sheath, ATC | [RopeMesh.cpp](Source/TradDadVR/RopeMesh.cpp) builds the double figure eight and moving strand. Move the teal device from the rear loop to the front belay loop to replace the knot with threaded rope. `BrakeStrand` draws the free end to local ground without changing Career rope length or adding simulated particles. On El Cap it uses the rock grid for the first 20 m and a coarse survey outline below. |
| Rappel speed, braking | [RappelDevice.cpp](Source/TradDadVR/RappelDevice.cpp) → `Drive` and `Payout` control descent up to 2.7 m/s with right stick down or desktop NumPad 3. Grabbing rope overrides descent. Trace input through `FClimbRope::Read` and descent through `Advance`. |
| Leg support, free hanging under a roof | [RopeLoad.cpp](Source/TradDadVR/RopeLoad.cpp) → `RappelStance` eases the climber about a metre off reachable rock. Below an overhang the ATC settles beneath the first contact above it. `LoadContact` supplies the bend for the loaded path and the visible strand. Check `Rope.Rappel`, `Rope.RappelRoof` and `Rope.BrakeStrand`. |

Keep three numbers distinct. A **catalogue ID** identifies one size, e.g. gold nut 8 or red cam 15 in the lesson. The shop reserves the first six items for upgrades, so a piece’s shop index is its catalogue ID plus six. A **loadout index** identifies one physical copy, including duplicates. A **clip ID** refers to that copy or a separate range for stations (`FixedDraw`) and single bolts (`BoltDraw`). Sorting a loop or recycling a visible bolt mesh must preserve those identities.

## Career and saves

- **Career** starts with a 20 m rope, one of each nut and five spaces per hip. **Sandbox** has unlimited stock, 80 m and 13 spaces per hip. [Career.cpp](Source/TradDadVR/Career.cpp) → `Pitch` and `Lock` check the longest pitch and owned cam count. This is a route eligibility check. `LeadLength` in the rope simulation is a different quantity.
- **XP and cash** follow different rules. `AClimbingPawn::Tick` grants XP for time off the ground and distinct good or perfect placements. `TrackRoute` and `FCareer::Award` pay only the improvement over the best finish. Blue **GO** means a finish with falls, red **redpoint** a clean retry and gold **onsight** a clean first try. `EarnedXP()` includes points spent on training. `XP` is the balance.
- **Training** goes through `FCareer::Train`. `FVanMenu::Enter` applies Strength to `GripDuration` and Boldness to fear tolerance. `SetMaxStamina` controls a separate capacity. Tiers and level costs live in [Career.h](Source/TradDadVR/Career.h).
- **Prices and refunds** use `FCareer::Price` and `Refund` in `Career.cpp`. Protection prices follow width rank within each type. Saves now store `SpentXP` and `LegacyOwned` after the belay flags. When only the CRC follows those flags, `Serialize` reconstructs spending at the original training costs and marks existing stock for the original flat refunds. Newer duplicates are refunded first.
- **Standard rack** is the saved default. `FVanMenu::LoadClimber` and `FRackSave` in `VanMenu.cpp` handle it. `Gear.Loadout` is the current kit. A guide jump preserves local racking changes. Only the van door writes those changes back to the standard rack.

[FClimberSave](Source/TradDadVR/SaveMenu.h) gives each new game a permanent ID. `FSaveMenu::Discover` scans `Saved/SaveGames`, including the original unprefixed files. `SelectClimber` flushes pending writes before switching. Career uses alternating `Career1A` and `Career1B` records plus `CareerRack`. Sandbox uses `StandardRack`, `FLogbook` for `RouteTicks` and the El Cap helpers in `ClimbingPawn.cpp` for `ElCapitan` and `FreeRider`. Career stores both belays and fall flags in `FCareer`.

**Save compatibility matters when adding content.** Preserve permanent route IDs, catalogue IDs and station order. `Tried`, the logbook mask and `Best[32]` have room for 32 route IDs. `FCareer::Serialize` writes one count per catalogue entry with no stored array length. Adding a size requires an old-save reader or migration, even if appended. Test an old save, a damaged newest copy and a switch between independent saves using disposable test IDs. See [CareerTests.cpp](Source/TradDadVR/CareerTests.cpp).

## Runtime

[TradDadVR.uproject](TradDadVR.uproject) uses Unreal Engine 5.9, OpenXR, Enhanced Input and Procedural Mesh Component. [DefaultEngine.ini](Config/DefaultEngine.ini) selects `/Game/Maps/L_Main` and [AClimbingGameMode](Source/TradDadVR/ClimbingGameMode.cpp). `StartPlay` spawns `AClimbingCrag` and sets up the sky, sun, haze and fill. [AClimbingPawn](Source/TradDadVR/ClimbingPawn.h) owns the player systems. `BeginPlay` sets up tracking, hands, gear, rope, books and the cabin. Normal play opens the save list. Automation starts in the default Sandbox.

**Travel** uses `EPlayScene` in `VanMenu.h`. `Cabin`, `Table`, `Gym` and `Crag` share the map. `EClimbLevel` in `ClimbCrack.h` selects the rock. Trace `PendingScene` or `PendingRoute` through `StartTransition` → `PlacePlayer` → `FVanMenu::Enter` or `StartRoute`. Check what resets on a fall, mantle, route jump, return to van and profile change before adding state.

**When an input does two things**, follow [AClimbingPawn::Tick](Source/TradDadVR/ClimbingPawn.cpp) in order.

1. Fades, pause, tracking, saves, the open guide and van interactions can consume input before climbing. `ReadDesktop` and VR poses both produce `FClimbInput[2]`.
2. `Gear.Read` and `Rope.Read` reserve hands before `Tracking.Climb` calls `Motion.Step`. Respect `bUsingGear`, `bWaitForRelease` and stick centring. An empty hand can use grip or trigger for rock. A placed piece blocks a jam in the same spot. Gripping it lets the player move it. The trigger retracts a held cam’s lobes.
3. `Gear.Update` then `Rope.Update` resolve contacts and clips from the moved rig. Progress, tutorial, sound, visuals and haptics consume the results. `MoveRig` updates wall detail, shader parameters and the actor transform. `PoseHand` updates the visible hand.

[DefaultInput.ini](Config/DefaultInput.ini) registers `IMC_Climb` and `IMC_Menu`. [BuildProtection.py](Tools/BuildProtection.py) also edits climbing bindings and requires `-AllowCommandletRendering`. [MakeMenuInputs.py](Tools/MakeMenuInputs.py) rebuilds menu bindings. Check shared axes, both hands, keyboard equivalents and `FClimbControls::Detect` prompts together. [DefaultGame.ini](Config/DefaultGame.ini) always cooks `/Game/Input`.

## Art and sound

Aim for believable, stylized rock and a lived-in camper. Preserve legible contact surfaces, irregular cracks and the view around corners. Compare at arm’s length and across the valley. Inspect small head movements for shimmer and repeated patterns.

`/Game/` maps to [Content/](Content). Maps and `.uasset` files use Git LFS. Playing a checkout uses the imported assets. To trace a material, search for its `/Game/Materials/` path in the actor constructors and follow it into `Initialize`. For art changes, run the relevant `Bake*.py` with regular Python and its dependencies, then the matching `Build*.py` inside Unreal’s Python commandlet. Some builders generate their own inputs or modify an existing graph. Check the script before rebuilding. Keep source changes and the intended imported assets together. Leave intermediates in `Saved/`.

| Asset or effect | Generator and dependencies |
| --- | --- |
| Granite, weathering, palm shadows | `BakeGranite.py` → `BuildGranite.py` for `T_Granite` and `M_Granite`. `M_Hallinden` and `M_ElCap` have separate builders sharing [WallMaterials.py](Tools/WallMaterials.py). Keep `ShadePalms` and shader decoding aligned, including El Cap’s 64 cm intervals. Check full precision on moving views of Raven’s Edge. |
| Trees, ground, fields, sky | [Docs/Lighting.md](Docs/Lighting.md) has the bake order and PowerShell commandlet setup. `BuildForestFloor.py` and `BuildValley.py` both modify `M_Stone`. Re-export approach shadows when terrain, trees or sunlight move. Keep primitive data slot 0 aligned with `CragOf`. |
| Van, hardware, rope and ledge effect | `BuildCamper.py`, `BuildProtection.py`, `BuildBelay.py` and `BuildRope.py` cover `M_Camper`, `M_Protection`, `M_GearPreview`, `M_Belay` and `M_Rope`. `BuildCamper.py` clears the graph. After rebuilding it, run [BuildEdgeWarning.py](Tools/BuildEdgeWarning.py) with `-GearOnly` to restore the shared ledge displacement. Check the mat, gear and rope together from a ledge. |
| Catalog art | [GearPrints.cpp](Source/TradDadVR/GearPrints.cpp) renders the same models offline. Run `.\Test-Climbing.ps1 -Filter TradDadVR.Art.Catalog` then `BuildGearCatalog.py` to import `Saved/T_GearCatalog.png`. The 5×5 atlas is full with rope, harness, 11 nuts and 12 cams. Check `RouteBook.cpp` tile selection when expanding it. |
| Skin, chalk on hands, cuff, dark peripheral mask | `BuildHands.py` updates `T_HandDetail` and `M_Hands`. `BuildFear.py` creates the stereo mask `M_Fear`. Check both eyes. |
| Breathing, wind, falling, grab quality, clip clicks | [ClimbAudio.cpp](Source/TradDadVR/ClimbAudio.cpp) mixes clips and procedural cues. `FRack::Sounds` carries contact and gate events. `Clip` and `RopeClip` are distinct. [BuildClimbAudio.py](Tools/BuildClimbAudio.py) uses local source takes and FFmpeg to import sound waves into `Content/Audio`. A volume or timing adjustment may only need the mixer. |

## Development and testing

### Recommended workflow for agents and developers

1. Read [AGENTS.md](AGENTS.md), check `git status -sb` and `git worktree list`, then find the player’s action in [README.md](README.md). Preserve unrelated edits and avoid competing for a build directory or the headset.
2. Search the player’s term, then the symbol across files. Try `rg -n 'Fingerboard|ETarget::Board|M_Camper' Source Tools`. Trace the visible object, the input target and the state change separately. For an appearance request, keep the target and gameplay intact.
3. Reproduce the issue at a specific save mode, scene, route, height and hand. Capture the old view or write a failing test. Make the smallest coherent change and check a neighbouring case, such as a second prop sharing the material or a hand already holding gear.
4. Run the focused check, then the climbing suite for gameplay changes. Compare matching camera views for art. Report what passed, what you inspected and what still needs headset confirmation. Update this guide when names, ownership or workflows change, and the README when player controls or rules change.

### Coding practices

- **Keep rules with their owner.** Let `AClimbingPawn` coordinate. Put a new fit rule in `Protection.cpp` and let the preview, scoring and tests consume the same result. Name units and coordinate spaces at boundaries. Include the headers you use and keep file-local helpers in distinct namespaces to avoid Unreal unity build collisions.
- **Make motion reproducible.** Use elapsed seconds, bounded substeps for physics and locally seeded `FRandomStream` for procedural detail. Test more than one frame rate. For input, cover either hand, holding through a transition, release, loss of tracking and recovery.
- **Respect object lifetimes.** Keep owned UObject references in reflected `UPROPERTY` fields such as the pawn’s `TObjectPtr` members. Validate weak component references. Follow `ElCapStream.cpp` for worker jobs that take immutable inputs and upload on the game thread. `FClimbContact::CrossOwner` keeps a held joint alive across tile recycling.
- **Protect frame time.** Reuse buffers, restrict contact searches to nearby geometry and redraw pages when their content changes. [FClimbMesh::Upload](Source/TradDadVR/ClimbMesh.h) checks index order as well as vertex count before updating in place. See `MeshUpdateTests.cpp`. Measure a change in the same scene before and after.

### Local checks

Use PowerShell at the repo root. [Setup](README.md#set-up-the-project) needs UE 5.9, Visual Studio 2022 with Game development with C++ and Git LFS. Set `UE_5_9_ROOT` for a custom engine location. Run `git lfs pull` if [Play.cmd](Play.cmd) reports incomplete assets.

| Goal | Command or check |
| --- | --- |
| Compile, play with keyboard, stream PC VR | `.\Play.cmd build`, `.\Play.cmd desktop` or `.\Play.cmd` respectively. See [desktop controls](README.md#desktop-testing). |
| Test one behaviour | `.\Test-Climbing.ps1 -Filter TradDadVR.Climbing.VanControls`. Replace the filter with a test or prefix, e.g. `TradDadVR.Climbing.Rope`. Search for the registered string under `Source`. Tests also live inside gameplay files behind `WITH_DEV_AUTOMATION_TESTS`. |
| Run the core suite | `.\Test-Climbing.ps1` builds the editor and runs `TradDadVR.Climbing` headless with OpenXR disabled. Use `-SkipBuild` only with current binaries. Logs go to `Saved/Automation`. For long tests, `-Isolated` copies the project before loading DLLs. See [runner options](Test-Climbing.ps1). |
| Check visuals offscreen | Run `.\Test-Climbing.ps1 -VanShots` or `.\Test-Climbing.ps1 -RouteShots`. Open the PNGs in the printed directory. Extend `ClimbTests.cpp` or `RouteTravelTests.cpp` if the camera misses the change. |
| Check terrain or endurance | Use `-Filter TradDadVR.Survey.Rock` for thin folds or `-Filter TradDadVR.Endurance` for both El Cap ascents and gear. Replay the Great Roof with `.\Test-Climbing.ps1 -ElCapReplayHz 45 -ElCapPitch 16 -Unpaced`. |
| Investigate a stall | `.\Test-Climbing.ps1 -Isolated -SoakCycles 2 -ProfileCPU` records `Climb_` scopes for Unreal Insights. Run `-ProfileMemory` separately for allocations. `-Filter TradDadVR.Performance` measures CPU work and `-Render -Filter TradDadVR.Rendering` counts desktop draws and primitives. Measure stereo frame time on the Frame. |

For new tests, start with [ClimbTests.cpp](Source/TradDadVR/ClimbTests.cpp) for controller sequences, `RackTestKit.h` and `GearTestPlacement.h` for gear or `ElCapTestRoutes.h` for long climbs. Assert the player-visible result and the state that must survive a reset.

### Steam Frame

The standalone game is an ARM64 Android APK launched by Steam through Lepton. [FrameOpenXR.cpp](Source/FrameOpenXR/FrameOpenXR.cpp) drains GPU work before session teardown. [FrameVolume.cpp](Source/FrameOpenXR/FrameVolume.cpp) bridges [VolumeReceiver.java](Build/Android/src/com/epicgames/unreal/VolumeReceiver.java) to the game thread. Check mobile forward rendering, LDR, multiview and [2× MSAA](Config/Android/AndroidEngine.ini) together when diagnosing a frozen view with working tracking.

For a user test build, follow [AGENTS.md](AGENTS.md#steam-frame-testing) and the [device setup](README.md#run-on-steam-frame-without-a-pc). `.\Build-Frame.ps1` runs tests, packages to `Saved/Frame/Android_ASTC` and verifies the APK. With `$frameHost` set to the paired address, `.\Install-Frame.ps1 -DevkitHost $frameHost -Launch` ends the matching climb, verifies Steam registration and SHA-256, then checks for a fresh load of `/Game/Maps/L_Main`. Respect requests to preserve a climb or install without launching.

For a crash, collect `.\Get-FrameReport.ps1 -DevkitHost $frameHost` before relaunching. [FrameSession.py](Tools/FrameSession.py) handles session checks. Test those offline with `python -B -m unittest discover -s Tools -p test_frame_session.py`.
