Game and spells
===============

Both panels show the open Baud and Sorcery spellbook on startup. Either player
can cast any recognized spell to flip the book shut and begin the countdown.
Two players start each round at
100 health and 5 displayed mana. Maximum mana
is 10; regeneration is 0.5 per second. Internally, one displayed mana is 10 units.
The board and simulator count down 3-2-1 before every round, including replays
after draws and the first round of a new match. Casts are ignored during the
countdown. At zero health the round ends; after
two seconds either player can cast to start the next round. Matches are best
two out of three: the first player to win two rounds wins the match. Round wins
carry over while health, mana, spells, and status effects reset each round.
Simultaneous lethal hits draw and award no wins; replay the round. The result
and countdown screens show the score with your wins first. During play, the
same score sits between the two health bars. After a round, a gold spark travels
from the winning castle into its score. At 1.05 seconds the displayed point
increments and briefly enlarges on both panels. The losing castle briefly dims
and recovers intact. Draws leave the score unchanged. Match results keep the flag and gold celebration for
the winner and the collapsing castle and smoke for the loser. Only the match
winner gets the VICTORY title. After five seconds on the final result screen,
both panels return to the menu. The next cast starts a fresh match at 0-0.

| Spell | Gesture | Mana | Effect |
| --- | --- | ---: | --- |
| Fireball | V | 2 | Hits after 700 ms for 15 damage. |
| Lightning | Zigzag | 3.5 | Hits after 450 ms for 20 damage. Any health damage stuns casting for 2 seconds. Fully shielding the hit prevents stun. |
| Shield | Circle | 2 | Absorbs 25 damage, expires after 5 seconds, and cannot be stacked or refreshed while active. Excess damage reaches health. |
| Heal / Cleanse | Triangle | 3 | Removes poison immediately, then heals 5 health every 750 ms, four times. Health damage interrupts remaining healing. Recasting refreshes, not stacks, healing. |
| Poison | S | 3 | Arrives after 500 ms; deals 4 damage each second for 6 seconds. Shields absorb individual ticks but do not remove poison. |
| Meteor | Hourglass | 5 | A visible 3.5-second windup, then 40 damage. Shields absorb damage normally. |

Poison refreshes its remaining tick count without adding damage per
tick or postponing the next tick. Lightning refreshes the two-second stun; it
does not add durations. Stunned/otherwise rejected casts spend no mana. Attacks
already in flight still land while their caster is stunned. Healing cannot
revive a player. Damage-over-time stops when the round ends.

**Perfect gestures.** A gesture drawn very close to its template casts a
boosted spell: +10%, rounded half up, at the same mana cost. Fireball 17,
lightning 22, meteor 44, shield 28 absorption, heal 22 total (6, 6, 5, 5),
poison 26 total (5, 5, then 4 per tick). The wand decides: a match is "perfect"
when its recognizer distance is under a per-shape threshold in
`wand/src/shape.c`, set at about the closest 20% of the recorded gestures
(triangle 0.57, zigzag 0.54, circle 0.40, V 0.46; 19 of the 110 recordings
qualify). S and hourglass use a provisional 0.35 until real recordings exist.
The wand sets `BNS_SHAPE_PERFECT` (the top bit of the packet's shape byte); a
base without this change drops flagged packets, so flash both. A successful
perfect cast shows gold sparks and twinkling glints around the caster's castle
for 0.7 s (on both panels) and plays `sounds/perfect.wav`, a bright rising
chime over the spell's own sound (GAME_EVENT_PERFECT). Fizzled casts get neither.

The game advances impacts, status ticks, shield expiration, and regeneration
chronologically, independently of rendering speed. Expiration and existing
status pulses are processed before new impacts at the same timestamp. If all
eight effect slots are occupied, another attack is rejected without charging
mana; its impact is never accelerated to bypass its warning.

Display
-------

Each panel shows its owner's castle in front and the opponent's in the distance.
Health and mana remain at the top. Six spell icons run along the bottom, with
their gesture hints directly below. A blue gauge beside each icon shows its
cost, one pixel per half mana. Hints are white when affordable, red when
unavailable, and purple while stunned.

Poison, stun, and healing show icons with shrinking duration bars beside
the affected castle, plus colored particles around it. Shields show a cyan
dome and remaining absorption bar. Poison flies as a bubbling glob, splashes on impact, and leaves rising toxic mist.
Meteor has a pulsing ground ring, a diagonal fiery descent during the final
700 ms, and an expanding shockwave with debris. Both effects draw only their
visible pixels, without rectangular sprite backgrounds. New spell audio events reuse existing sound
assets; dedicated recordings can be substituted in audio/game_audio.c.

Controls and validation
-----------------------

Hold the wand button, draw, then release. Poison uses an upright **S**, starting
at its upper-right end and curving left, across the middle, then left again at
the bottom. Meteor uses an **hourglass outline**: top-left -> top-right ->
bottom-left -> bottom-right -> top-left, continuously without lifting/releasing.
Reversed traversal is also supported. Draw in a vertical plane in front of you.

S/hourglass currently use 36 **synthetic geometric templates**, generated by
`python3 esp/OLD-wand/tools/gen_geometric_templates.py`; they are not recordings.
The classifier requires a close fit and a margin over the original recorded
shapes. Synthetic variations and the 110 existing captured gestures are tested,
but this does not establish real-wand accuracy for the new shapes. A few actual
trial gestures are still needed to assess comfort and recognition; save examples
of failures if tuning is needed. Single straight lines no longer cast spells.

Flash updated wand, receiver, and base firmware together. Shape IDs 5 and 6 now
mean S and hourglass, replacing the provisional up/down gestures; packet framing
and the original four shape IDs are unchanged.

Simulator keys, in fireball/lightning/shield/heal/poison/meteor order:

- Player 1: `1 2 3 4 5 6`
- Player 2: `7 8 9 0 - =`
- Hold Shift for a perfect (boosted) cast: `! @ # $ % ^` and `& * ( ) _ +`

Run `just watch 2` for both views. `make -C sim test` includes combat regression
tests with address/undefined-behavior sanitizers and produces preview PNGs under
sim/out. `make -C esp/OLD-wand/test` verifies the 110 recorded original gestures and
synthetic S/hourglass strokes (size, proportion, tilt, reversal, speed and wobble),
plus rejection of the old straight-line gestures and tiny jitter.
