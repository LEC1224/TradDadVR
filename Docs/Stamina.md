# Grip and stamina

The five marks on a cuff belong to that hand. Both cuffs show the same stamina bar above them. You can shake out a tired hand while the other supports you. To recover shared stamina on the wall, let your feet take the load.

## Resting on footholds

Pause for about 1.2 seconds with at least one hand on the rock. The game checks the ledges below you, allowing one foot a little higher than the other. A broad shelf or two smaller edges facing each other across a corner can support you. A soft pulse in the holding hand signals that your stamina is recovering.

You still need a hand for balance. Pulling on to the next hold ends the rest. Releasing both hands starts the usual fall countdown. On a standing belay ledge you can let go once the mantle finishes.

## Shaking out a tired hand

Release the rock, rope or gear. Let the arm hang by your waist and give the controller a few small shakes in any direction. Two quick reversals start the boost. Keep shaking until the longer pulse signals full grip. Raising the hand or squeezing ends the boost immediately. Holding still for 0.3 seconds also ends it.

A free hand recovers 10% of its grip per second at rest and 50% per second while shaking out. A perfect jug can restore up to 6% per second under load. Each hand recovers independently. Shaking has no effect on the shared stamina bar.

## What makes a move expensive

- **Bent arms.** The headset and controllers give an estimate of shoulder-to-wrist distance. A short reach costs more to hold than a long one. An extended overhead thumbs-down jam keeps its extra purchase. This approximates the [British Mountaineering Council's guidance on straight arms](https://services.thebmc.co.uk/media/files/Skills/FUNdamentals%20Docs/FUNdamentals%201%2C%202%20and%203%20-%20Guidance%20Notes.pdf#page=12).
- **Steep rock.** The game samples the wall around each catch over roughly 1.3 m. Inside a jam it follows the crack mouth. That keeps the lip of a good jug on an overhang from counting as a slab. In a [study of climbing positions and wall angles](https://link.springer.com/article/10.1007/s00421-025-06047-y), climbers transferred more load from the feet to the hands as the wall steepened.
- **Poor holds.** Shallow edges and poorly seated jams cost more every second. Sharing the load reduces the cost. [Vigouroux and colleagues](https://pubmed.ncbi.nlm.nih.gov/30326778/) observed lower power and fewer pull-ups on smaller holds. The game uses the existing contact quality score so depth, orientation and finger placement all matter.
- **Explosive movement.** Faster ascents can demand [more oxygen per minute](https://pubmed.ncbi.nlm.nih.gov/34560669/) while costing [less energy per metre](https://pubmed.ncbi.nlm.nih.gov/34160049/). In the game, a controlled pull pays for time under load. A fast pull also costs stamina per centimetre, ramping up between 75 and 185 cm/s. Moving a free hand, resetting tracking or pulling a controller below its grip's limit adds no burst cost.

## Fear and protection

The climber gets tense with height above the ground. Once the rope runs through a seated piece, the distance from its lower carabiner to the harness matters more. A good placement high on the wall can bring the climber back to calm. A weak placement leaves some tension even before the harness passes it. The next seated clip down provides more reassurance when it is close and has a good fit. Fixed belay draws have full confidence.

The game uses the same four grades as the placement flash. Loose, unthreaded and moving pieces give no protection. A higher grade changes the climber's fear response. Every seated and clipped piece can still catch a fall. Spending time on one hand while placing and clipping gear costs stamina as usual.

Fear builds gradually and subsides faster after clipping, resting on the rope or standing on a ledge. Stamina cost scales from 0.62 times the old cost when calm to 2.1 times at full fear. Rest recovery is unchanged. Before the first clip, fear grows from 35 cm to 3.95 m above the ground. With a fixed draw, it takes 5.6 m above the basket to reach maximum fear. These are game tuning values.

`AClimbingPawn::SetBoldness(Multiplier)` accepts finite values of 1 or higher. At 2, the climber tolerates twice the unprotected height and feels half as much doubt about marginal placements. Boldness survives level changes and respawns independently of stamina capacity.

## Game tuning

The starting capacity is 100 points. Paired corner edges restore three points per second and broad footholds restore four. A hands-free rest at the base or on a belay ledge restores six. Stepping onto a ledge preserves your remaining stamina. Releasing both hands in midair grants no stamina. Respawning and starting a new level refill the bar.

As the bar empties, weaker holds tire each arm faster and strong holds lose their recovery benefit. At zero stamina a fresh hand still has about 9.5 seconds on a perfect jug or 2.9 seconds on a poor hold with 20% purchase, assuming one hand carries the full load. Only the hand that loses its grip slips. These rates are gameplay choices.

`AClimbingPawn::SetMaxStamina(Points)` changes capacity while preserving the fraction remaining. Costs stay in points and the new maximum survives respawns and level changes for the lifetime of the pawn. Progression and saving are separate work.
