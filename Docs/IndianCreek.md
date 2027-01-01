# Indian Creek

The in-game crag brings seven lines from different parts of Indian Creek together on three sandstone buttresses. Start positions, pitch lengths, grades and anchors are game design choices. The linked route descriptions and topos provided the inspiration for each line.

## Reading the cliff

The climbable front spans 93.6 m. The outer two starts are 50.3 m apart. Dry Lightning begins at the foot of a fin, separated from Copper Wire’s alcove by a deep recess. The central buttress carries the five singles. The wide crack on its right ends at a notch beneath the taller east prow. Evening Star takes that prow.

The plan draws on the [Supercrack Buttress photographs](https://www.mountainproject.com/area/105716946/supercrack-buttress) and the long, squared returns in [Wilkinson Visual’s climbing photographs](https://www.wilkinsonvisual.com/outdoor-adventure-photography). The clean, bright scours against dark varnish in [Elevate Outdoors’ Indian Creek photographs](https://www.elevateoutdoorsguiding.com/indiancreek) informed the stone colours. Across the wash two distant needles rise from separate aprons, inspired by [the view of North Sixshooter](https://www.climbingolder.net/~stacy.bender/Indian_Creek.html).

## Lines

| From left to right | Game pitches | Reference | What carries over |
|---|---|---|---|
| Dry Lightning · 5.11- | 22 + 26 m | [Lightning Bolt Cracks, North Six Shooter](https://www.mountainproject.com/route/105717598/lightning-bolt-cracks) | The right-hand line leans and widens. Fingers give way to a fist-sized section in place of the squeeze. Above the first stance the slot narrows again, then opens to hands over a bulge. |
| Copper Wire · 5.12- | 18 m | [Middle Crack, Reservoir Wall](https://www.mountainproject.com/route/106017548/middle-crack) | A continuous finger-width seam on a clean panel that steepens and leans left near the top. |
| Thin Change · 5.11d | 24 m | [Coyne Crack, Supercrack Buttress](https://www.mountainproject.com/route/105717343/coyne-crack) | Nine metres of loose fingers lead to sustained thin hands on a gently rightward line. |
| Sundial · 5.10 | 30 m | [Incredible Hand Crack, Supercrack Buttress](https://www.mountainproject.com/route/105717367/incredible-hand-crack) | The left bank stands proud of the crack. Follow the corner left to a bulge projecting 1.17 m, then right above it. The banks stay close enough for hand jams. |
| Red Freight · 5.10 | 30 m | [Supercrack of the Desert, Supercrack Buttress](https://www.mountainproject.com/route/105717364/supercrack-of-the-desert-aka-luxury-liner) | A low flake and a step to the right precede a long section of wide hands interrupted by a short roof. |
| Cradle · 5.11 | 33 m | [The Big Baby, Battle of the Bulge Wall](https://www.mountainproject.com/route/105867934/the-big-baby) | Big hands below the low roof, fists above, then a long wide finish. The upper crack stays within reach of thumb-fist stacks in VR. |
| Evening Star · 5.13- | 24 + 30 m | [Six Star Crack](https://www.mountainproject.com/route/106623247/six-star-crack) | A shorter first pitch combines broken rock, two fixed draws and a steep step below the belay. The upper finger splitter widens to thin hands and narrows again at the exit. |

## Implementation

* `IndianCreek.cpp` describes the sandstone banks in centimetres. The station values specify height, lateral offset, aperture and depth. The same cross-sections drive visible lips, hand contact and gear fit. The small incomplete seam between Thin Change and Sundial has two constrictions that can catch wires away from the guide lines. Each entry in `Bays` gives the cross-section between two adjacent seams. `OffsetFace` shapes the near banks, including Red Freight’s diagonal flake and Cradle’s projecting right wall.
* `Tools/BuildWingate.py` builds the `M_Wingate` material from the existing `M_ElCap` graph. It projects fine grit and warped, inclined bedding over the red stone and the vertical varnish already present in the vertex colours. Run it with the Unreal Python commandlet after the other wall materials.
* `IndianCreekLandscape.cpp` builds the approach, dry wash, talus, scrub and surrounding mesas. The rear face uses the actual summit mesh so that the variable-height skyline closes against the back of the towers. The outlying buttresses sit outside the climbing surface. `IndianCreekTopo.cpp` projects the seven surveyed traces and the centre of the same skyline onto the guide page.
* `ClimbRoutes.cpp` reserves logbook IDs 30–36. The changeovers on Dry Lightning and Evening Star use separate inset ledges with a pair of bolts each. Every line ends on its own rim with a bolted finish.
* The climbing automation covers section scoring, contact sequences, placements from the rack on each pitch, lower and summit hardware, route starts and travel. With `-RouteShots` enabled, travel also records the guide, seven starts, two changeovers, fixed gear, a wide crack, Sundial’s bulge and the view across the wash.
