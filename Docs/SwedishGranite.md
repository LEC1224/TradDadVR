# Swedish granite

The route surveys preserve the order of the lines, the climbing on each pitch and the positions of established protection. Adjacent banks can break apart, meet again or end against the side of another block. The bands contain both the main sheet and smaller plates with their own triangles.

## Field references

The route surveys are original. The following views guided the scale and direction of the fractures. The local recordings stay outside the project.

| Recording and elapsed time | What to look for | In the game |
|---|---|---|
| Hallinden Prismaster, 4 April, clip 0005 at 05:47 and 13:02 | A dark cross fracture under a block, then an offset split running beside a clean plane | The stepped shoulders and long, cleaner stretches on Prize Master |
| Hallinden Ettan, 16 April, clip 0010 at 06:57 and 15:38 | A wedge with open space beside both banks and a hand slot cut by a transverse joint | Tvåan’s two banks and the return around the block on Double Take |
| Tor Line Project, 27 May, clips 0023 at 00:28 and 0026 at 00:20 | A dark triangular left bank against a cleaner, pale block above the lip | The two cheeks at the exit from the Odin Line roof |
| Utby Till, 26 April, clip 0021 at 09:54 | A light projecting cheek beside a deep, shaded corner | The left wall of Hänsel |
| Aspen, 4 May, clips 0002 at 01:27 and 0003 at 09:18 | A thin horizontal lip on compact grey stone and a stepped stack of fractured plates | The flake edges and horizontal breaks at Groggyred |
| Hållsunga, 15 May, clip 0004 at 07:58 and 12:56 | Inclined overlapping plates and sharp ends where a diagonal meets a joint | Opposed facets, irregular mineral knobs and side pulls |

For views from the approach and the side, compare [Prismaster](https://www.mountainproject.com/route/106862559/prismaster), [Tor Line](https://www.mountainproject.com/route/107803301/tor-line), [Häller](https://www.hallerklattercamping.se/klattra/) and [Greggered](https://detvildagoteborg.se/aventyrsguiden/klattra/klattra-i-greggered/).

## Bohuslän

* **Birch Slab** is a fictional introductory wall. First Step skirts the left of a loose-looking plate. Switchback zigzags through its thin protection and crosses the bolted slab. The Silver Birch hand crack arcs to the right beside the oblique split. Double Take still steps between hand jams. Bell Mouth flares to fists. On the separate practice wall, First Step has its taught reaches, Silver Birch has a continuous jam progression and the last two lines retain their nut and cam placements.
* **Raven’s Edge** is also fictional. Updraft leads from a face start into hands. Pinion takes a different stepped line around the wedges on the right. Black Wing follows the overhanging rib through three wide sections. Split Feather keeps the winding wide line on the left. Needlepoint follows a thin seam beside broken edges.
* **Lindhallen** follows [Hallinden’s route order](https://thetopo.com/crags/hallinden-bohuslan/routelist) and the [guide to its cracks and corners](https://nicemd.github.io/Sverigeforaren/html/Hallinden.html). Retain the two staggered standing shelves on Prize Master and I Tredje Hand, Sideways to Hell’s roof and long ledges, and the two banks of Tvåan’s wide section. Extra facets stay clear of that section.
* **Håller** uses [Häller’s sectors and lines](https://thetopo.com/crags/haller/routelist) and the annotated panorama. Keep the arête and runouts on Dinaret, the low crux on Right Lite, Trampolin’s traverse, the roof on Odin Line, Online’s vertical start, leftward slab and steep offwidth finish, the flake on Alvedon and Canopy’s lower slab. The underside of Odin Line is reserved for its continuous hand crack and upward gear insertion. Above the stance the left face runs into the corner crack. On lower Alvedon the right face continues into the crack. Keep the exposed plane, buried jaw and placement axis aligned when moving either corner.

## Gothenburg

**Groggyred** draws on [Greggered’s Hyllan](https://thetopo.com/crags/greggered/routelist). The wall has a cooler grey matrix with angular mineral knots. The short inclined splits between routes change direction at the boundaries of individual plates. Keep the nut slots along the five lines, the stepped corner on Hänsel and the three large breaks on Två små grisar.

At Groggyred the five nut lines run through separate blocks. Pepparkaksbruset turns back over a stepped shelf. Fina Ankungen follows the leftward rib, Farmor crosses the broad middle slab, and the corner on Hänsel steps out twice. The long breaks on Två små grisar terminate to the west before reaching the central slab. Where the stone closes, the route continues across the exposed face to the next section of open seam.

## Editing

`BohusFractures.h` cuts sloping facets into the unrolled rock. Each slab has a toe, head, near and far edge, lean, dip and displacement. A negative displacement recesses the block. `CrossCut` forms an actual opening along an existing bed. In `Greggered.cpp`, the faces follow the two neighbouring surveys and `Mass` forms inclined blocks in between. Keep a straight approach to each nut waist when moving the banks.

`BirchSlab.cpp` uses coordinates in thousandths of the rim height. `Greggered.cpp`, `Haller.cpp` and the Hallinden and Raven wall builders have their own vertical mappings. Work in the unrolled sheet when changing a whole bed. Use centimetres in `SwedishGranite.cpp` for independent pieces projected onto a finished bed. Check the actual projected vertices when a piece sits on a steep rib or across an opening.

The physical edge depends on the angle and taper of the upper plane and how much space remains to curl the fingers. Changes to lighting normals do not change the measured gap. Verify a new opening with a tracked grip and a folded piece, then inspect the same position in the rendered wall.
