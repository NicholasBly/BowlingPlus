# Ball types (reactive, urethane, plastic) for realistic oil

`src/BallCovers.h` gives every ball in the game a cover type for the realistic oil model (`src/OilWear.h`). The game
doesn't store one: a ball has power, hook, length, RPM, condition, axis tilt and rotation (`mdl_Item_Ball`), and
those don't tell a urethane ball from a weak reactive one. The game's balls are real Storm, Roto Grip and 900 Global
products (Storm Products Inc. makes all three brands; Jason Belmonte is on Storm's staff), so each one takes its real
counterpart's cover.

Almost every ball in those lines is reactive resin (solid, pearl or hybrid). So the file lists the **urethane and
plastic lines**, plus the reactive lines whose names look like one of those, and everything else is reactive.

## Urethane

| Line | Cover (maker) | Source |
|---|---|---|
| Storm Pitch Black | Controll solid urethane | stormbowling.com (Pitch Black page, design intent PDF) |
| Storm Pitch Purple | Rev-Controll solid urethane | stormbowling.com (Pitch Purple design intent), bowlingthismonth.com review |
| Storm Pitch Blue | Controll Plus pearl urethane | bowwwl.com ball database |
| Storm Fast Pitch | Controll XL solid urethane | stormbowling.com (Fast Pitch design intent), bowlingthismonth.com review |
| Storm Fever Pitch | PWR+CTRL pearl urethane | bowlingthismonth.com (Pitch Purple review compares it) |
| Storm Mix (all colors, Blackout...) | U1S first-generation urethane | stormbowling.com (Mix pages), bowling.com |
| Storm IQ Tour 78/U | urethane | bowling.com coverstock guide |
| Roto Grip Rubicon UC3 | Tour-ethane pearl urethane | stormbowling.com, bowlingthismonth.com review |
| Roto Grip Bullseye | Trusty Pearl Urethane | bowwwl.com ball database |
| 900 Global Honey Badger Urethane | S20 solid urethane | bowlingball.com, bowlingthismonth.com review |
| 900 Global Zen U | urethane | bowlingthismonth.com (Honey Badger Urethane comparisons) |
| Hammer Purple Pearl Urethane, Purple Hammer, Black Widow Urethane | urethane | bowlersmart.com cover guide (not Storm brands; listed in case) |

## Plastic (polyester)

| Line | Cover (maker) | Source |
|---|---|---|
| Storm Ice / Ice Storm (all colors), Polar Ice | clear / hybrid polyester | stormbowling.com (Ice page), bowling.com, bowlingball.com |
| Storm Clear Storm | clear polyester | bowling.com |
| 900 Global Honey Badger Yellow Poly | polyester | stormbowling.com (900 Global page), bowling.com |
| 900 Global Onyx (Clear, Polyester) | polyester | stormbowling.com, bowling.com |
| Roto Grip Spare Tire, Clear Poly, Squad RG Clear Polyester, Retro RG Spare | polyester | bowwwl.com, bowlingball.com |
| Any "spare", "poly", "polyester", "plastic", "clear", "ice" ball, a "house ball" | polyester | (by name) |

## Reactive lines that look like something else

| Line | Cover | Why it's listed |
|---|---|---|
| Roto Grip Rubicon UC2 | eTrax pearl reactive | "UC" is Ultimate Concept, not urethane (stormbowling.com) |
| Roto Grip Rubicon | solid reactive | as above |
| 900 Global Honey Badger | reactive | its Urethane and Yellow Poly versions are not |
| Storm Match Up (Pearl, Hybrid, Solid, Black Pearl / BP) | Reactor pearl reactive (Black Pearl) | "Match Up BP" is the Black Pearl (Storm design intent PDF) |
| Storm Tropical Surge / Storm / Breeze | hybrid / pearl reactive | entry-level, but reactive |

## Checking the game's own list

The ball names come from the game's server (the shop), and the skin catalog in `Data/sharedassets0.assets` names
every ball's icon (`obj_ball_<name>`) and texture. To check them all against the table:

```
python3 tools/dev/balls/list_balls.py Payload/BowlingbyJasonBelmonte.app/Frameworks/UnityFramework.framework/Data/sharedassets0.assets
python3 tools/dev/balls/list_balls.py names.txt          # one name per line, e.g. from Copy debug info's "balls:" lines
```

It prints each ball with its type and how it was decided; anything marked "not listed: reactive" is worth a look
(add it to `kBPCoverLines` with a source here, and a line in `tools/tests/balls/checks.cpp`). In the app, the menu
lets you set the ball in your hand to another type if the table gets one wrong.
