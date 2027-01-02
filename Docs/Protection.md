# How placements are graded

These grades describe the fit of a virtual piece in the game's granite. The game assumes solid, dry rock and one likely pull direction. The grade is independent of the rope simulation. It does not predict rock failure or holding force. A white flash is a game result and cannot establish the safety of a real placement.

## What the simulation measures

Both heads use the same changing crack profile as the crag and the climber's hands. During movement the game tests the head at short intervals, pushing it sideways only enough to clear rock. It never searches for a better position or angle. In free space the cam trigger has continuous travel from fully open to fully retracted.

On a miss, the held piece can skid along the face. The outermost corner of the nut or edge of a cam lobe determines where contact stops the inward movement. Sliding or turning the wrist changes that contact. The remaining push is tested through the mouth of the crack in the same frame. Once inside, the head still has to clear the walls and any constrictions.

Horizontal openings use the overlap between the shelf and the roof of a fold in the detailed rock mesh. The game interpolates the gap from the lip to the back at each sample along the seam. The hanging quickdraw pulls a horizontal piece outward over the lower lip. That changes which direction a nut needs to resist and how the game scores the angle of the stem.

As you ease the trigger, the first lobes to touch can push the axle sideways until the opposite wall resists. The push is limited to the travel released on the wire. The lobes then open independently against the rock. The stem keeps the depth, height and angle you chose. A tilted or uneven placement can still leave different amounts of travel on each lobe.

| Factor | Cam | Nut |
| --- | --- | --- |
| Size | The slot must admit the folded head and stop all four expanding lobes. The least retracted lobe limits expansion reserve. A very tight fit loses points for access. | Both walls must stop the tapered head. The solver tests how much smaller the opening becomes relative to the piece along the predicted pull. A sideways bend alone does not count. |
| Depth | Check the outside edges of the plates against the lip. | Check the shallowest part of the wedge, including when turned sideways. |
| Contact | Test both edges of each curved plate, compare the four stop positions and penalize uneven retraction. | Sample the ends and middle of the four actual faces at five heights. Both tapers count equally. Use the weaker side and penalize balancing diagonally on the bevels. |
| Orientation | Compare the stem with the estimated fall direction. | Compare the wire with the same direction and check that a pull that way encounters a constriction. |

## Why those factors matter

- **Size and travel.** The usable interval depends on the device. The [Metolius range chart](https://www.metoliusclimbing.com/pages/cam-range-chart) distinguishes the mechanical endpoints from usable ranges. [Black Diamond's laboratory testing](https://eu.blackdiamondequipment.com/blogs/stories/qc-lab-the-beauty-and-limitations-of-big-cams) found size-dependent effects of limited retraction and uneven loading. Near-full closure makes removal harder, so the game treats that differently from running out of expansion. The twelve virtual cams have overlapping ranges and a 13.75° spiral profile inspired by the [Wild Country Friend](https://www.wildcountry.com/en-us/friend-40-0000003005).
- **Depth and access.** The [British Mountaineering Council](https://services.thebmc.co.uk/climb-skills-how-to-build-a-belay) discusses engagement with the rock and balanced contact. [REI's placement guide](https://www.rei.com/learn/expert-advice/place-trad-gear.html) also describes the removal tradeoff. The simulation rewards clearing the weathered edge of the opening while keeping the stem or wire accessible.
- **Contact and stability.** [DMM's Wallnut design](https://us.dmmwales.com/products/wallnuts) uses two tapers and spaced contacts to resist disturbance. The game approximates contact with sampled patches. Its nuts can sit on either pair of faces. The [American Alpine Club on micro-cams](https://publications.americanalpineclub.org/articles/13201214432/Essentials-Micro-Cams) explains why small contact areas, little remaining travel and rotation are a problematic combination.
- **Load direction.** The [American Alpine Club's protection review](https://americanalpineclub.org/publications/accidents/know-the-ropes-protection/) distinguishes a narrowing that resists the expected pull from a parallel feature suitable for a cam. The game grades the piece before clipping and estimates a pull down and out from the local wall, about 22° out from vertical at the start of Lindhallen.

## Game tuning

Each factor ranges from zero to one. The weakest factor determines the flash. White starts at 0.85, green at 0.58, yellow at 0.30 and red covers the rest, including unsupported attempts. A piece can stay in a poor placement. Unsupported pieces fall out. They return to the harness unless dropped gear stays down in this save, in which case they return on completion, on rappelling to the ground or at the next attempt.

Holding odds in both Career and Sandbox use that same continuous score. In Sport Climber the chances are 50% at 0, 80% at 0.30 and 100% at 0.58. In Trad Dad they are 33%, 60% and 100%. The game interpolates between each pair. Custom sets both lower values. Boulder Bro in either mode, Classic Sandbox and the tutorial keep every seated placement secure. Green and white gear and fixed draws always hold.

A fall or a weighted rappel follows the strand from the harness and tests the first seated clip once at first positive tension. A failure adds the intervening length to the live lead and continues the drop. Each backup is checked only if it takes the load. A later fall after unloading the rope gets a new roll.

The failed piece stays undamaged on its quickdraw. The carabiner slides along the rope to the tie-in and carries no load. Gripping the hanging piece or sling unclips that copy for reuse or return to either gear loop.

The bevel is about 1.5 cm deep in the game. Depth credit increases through the first 3 cm for cams and 1.5–3 cm for nuts, depending on size. It decreases when the head is buried beyond 9 cm. A nut earns full size credit when the narrowing along the pull exceeds 4% of its width. Cam travel is measured as the fraction of span retracted. Expansion credit tops out at 53% retraction, the retrieval penalty begins at 87%, and differences above 10 percentage points between lobes begin to reduce contact credit. These values and colour boundaries are gameplay choices specific to this geometry.

## Size colours

Each hip loop sorts nuts and cams together by head width, smallest first. The in-hand picker steps through distinct sizes of the held type on either loop. Some colours recur on larger pieces. To return a loose nut or cam mid-climb, pull it clear of the crack and release at either hip. Green means the loop accepts the piece. Red means the loop is full and the piece will return to its original side. Re-racking a withdrawn, clipped piece removes its rope clip.

- **Nuts** — purple, green, silver, pale gold, dark blue, red, graphite, turquoise, gold, silver, mint green.
- **Cams** — orange, mint green, blue, silver, purple, green, red, yellow, blue, grey, violet, green.

## Try the four grades in Lindhallen

These are repeatable examples from the contact tests in the starting crack. Centre the head about 5 cm inside the opening and aim the cable down and about 25° out. Heights refer to the centre of the head above the ground. Small wrist movements can change the result.

| Piece | Height | What happens |
| --- | --- | --- |
| Red cam | 1.65 m | White. All four lobes bear evenly and have room to expand. |
| Larger gold nut | Release at 1.44 m | Green. The nut slides about 6 cm before the two sides bear on the narrowing. |
| Red cam | 1.82 m | Yellow. The wider opening leaves less expansion travel. |
| Red cam | 1.88 m | Red. The lobes still reach the walls, but they are almost fully open. |

Use the same cam at the three heights to isolate the effect of crack width. Then move it a few millimetres off centre at the first height to see the individual lobes stop at different angles.
