# Virtual Reality at Josemity Classics

Follow the split from the belay into the corner. At the roof, the wall on the left runs alongside the crack, about 1–2 m away. A much larger slab extends to the right. From the side you can see the offset between the two blocks at the lip. [Bob Gaines’s underside view](https://www.mountainproject.com/photo/106515916/tom-callahan-1983-photo-by-bob-gaines) · [Side view of the lip](https://www.mountainproject.com/photo/106305098/german-guy-sticking-the-hold-with-the-other-hand)

| The left wall and the two roof blocks | Looking out from a jam under the roof |
| --- | --- |
| ![The roof above the forested canyon](Screenshots/virtual-side.jpg) | ![A hand in the narrowing crack with the canyon beyond](Screenshots/virtual-jam.jpg) |

## From the references to the game

| Feature | What shaped the reconstruction | In the game |
| --- | --- | --- |
| Setting | Separate Reality sits above Wildcat Falls in the lower Merced canyon. Heinz Zak describes the exposure high above the river. [Mountain Project](https://www.mountainproject.com/route/105874590/separate-reality) · [Planetmountain interview](https://www.planetmountain.com/en/news/interviews/heinz-zak-solos-yosemites-separate-reality.html) | The player starts on a granite terrace with the camper off to one side. The outer lip hangs beyond the terrace, with the river about 200 m below and wooded spurs on the opposite wall. |
| Entry | The approach from above, sloping ledge and corner make the change of direction under the roof a distinct moment. [Ascent account](https://excessvertical.blogspot.com/2012/03/separate-reality.html) · [View back into the corner](https://www.mountainproject.com/photo/113850335/mat-stein-when-he-still-had-hair-on-separate-reality-in-1980) | The game starts after the approach. A projecting right flake and a recessed left wall enclose a stance where both feet can share weight. A few moves out, both feet lose contact. |
| Roof | The large, pale plane has relatively few interruptions. Light comes through the split. Siebe Vanhee describes good jams that become progressively smaller. [Underside photo](https://www.mountainproject.com/photo/106515916/tom-callahan-1983-photo-by-bob-gaines) · [Vanhee’s account](https://siebevanhee.blogspot.com/2011/06/from-roof-crack-to-mega-offwidth.html) | The same opening controls the visible banks, finger contact and cam lobes. It narrows from 56 mm at the turn to a 20–21 mm four-finger lock, then closes to 3.5 mm at the nose. A three-metre stretch opens through the cap. There are no added rows of holds under the slab. |
| Exit | The jams deteriorate at the point where the climber needs to reach around the lip. The feet swing and hook as the hands press down above the edge. [Exit photo](https://www.mountainproject.com/photo/111869872/aaron-livingston-reaching-for-the-lip-of-separate-reality) · [Derek Franz in Alpinist](https://alpinist.com/features/yosemite-dreams/) | Twist into the last lock before the crack pinches shut. Reach out and around the edge for the chalk on the projecting left block. In the simulated ascent, the gap between contacts is 78 cm and the pads catch about 2 cm of the jug. Once the head clears the edge, a pull brings the rim down to chest level for the mantle. The game infers foot support. It has no separate toe-hook input or scripted camera roll. |

| The last stretch of sealed crack | The chalked lip at hand scale |
| --- | --- |
| ![The offset blocks seen from below](Screenshots/virtual-crux.jpg) | ![Chalk on the shallow edge below the recess](Screenshots/virtual-jug.jpg) |

## Scale and limits

The route listing gives 50 feet overall and describes a 20-foot roof. The 5.11d grade is a guide reference. [Mountain Project](https://www.mountainproject.com/route/105874590/separate-reality) The game interprets those rounded distances as 9 m of height and 6 m of outward travel. The precise width changes, shape of the lip, anchor and landscape are original approximations for this game.

Franz remembers a slightly descending crack. [Alpinist](https://alpinist.com/features/yosemite-dreams/) The playable ceiling rises 12 cm over 6 m, just over one degree, so every height in the guide corresponds to a single point on the line. The scoring system measures outward movement under the roof separately. Burying a hand deeper in the same jam cannot earn the next section.

![View down from the lip to the Merced in the game](Screenshots/virtual-merced.jpg)

## Reproducing the checks

- `TradDadVR.Climbing.Routes.Holds` climbs from the base with alternating tracked poses, checks both feet on the stance and pulls against the ceiling before travelling out to the jug and mantling.
- `TradDadVR.Climbing.Protection.RouteRack` inserts cams overhead from the rack at three distances and checks the hanging draws.
- `TradDadVR.Climbing.Routes.Lines` rejects a shortcut from an early roof jam to the lip. `TradDadVR.Climbing.Rope.Summit` checks the walk to the anchor and the finishing clip.
- `.\Test-Climbing.ps1 -RouteShots` captures the approach, guide, crack, daylight opening, exit and canyon using the game renderer.
