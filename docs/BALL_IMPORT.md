# Custom ball import: research notes

What was found while working out how to bring a real ball (from its maker's web page) into the game, with numbers
the game would have given it. The game's own facts (fields, formulas, constants, what its 284 store balls hold) are in
`VERIFIED_NOTES.md` section 11c; this file is about the makers' pages and how their numbers map onto the game.

## The balls asked for

**Zero Mercy (Solid) and Zero Mercy Tour are Hammer balls** (Brunswick), not Storm: `hammerbowling.com/products/zero-mercy-solid`
and `.../zero-mercy-tour`. So the import reads Hammer's store as well as Storm's.

| | Zero Mercy Solid | Zero Mercy Tour |
|---|---|---|
| Cover | HK22C² Solid (solid reactive) | C² Tour Edition (solid reactive) |
| Core | Super Offset (asymmetric) | Obsession Tour (asymmetric) |
| Box finish | 500/1500 Siaair Micro Pad | 500/1000 Siaair Micro Pad |
| 15 lb RG / diff / asym | 2.524 / 0.053 / 0.020 | 2.469 / 0.034 / 0.013 |
| 16 lb RG / diff / asym | 2.535 / 0.045 / 0.017 | 2.484 / 0.029 / 0.011 |
| Lane condition, reaction | heavy oil, "Xtreme hook" | medium to heavy oil, strong midlane and backend |
| Hammer's badge (cover + core + finish = total) | 12 + 8.25 + 9.25 = 29.5 | 10.75 + 7 + 9.5 = 27.25 |

## What the makers' pages give

- **Storm, Roto Grip, 900 Global** (one company, one site layout, commercebuild): the page's HTML has
  `<p><strong>Label:</strong> S_value</p>` lines: Line, Core, Weight Block (the core's name), Finish ("1000 Grit"),
  Durometer, Differential, Flare Potential, Radius of Gyration, Coverstock, Release Date, sometimes Symmetry.
  Addresses: `stormbowling.com/storm-<name>-bowling-ball`, `rotogrip.com/products/equipment/bowling-balls/<sku>-<name>`.
  No intermediate differential on the page even for asymmetric cores (the tech sheet PDF has it). The SKU is in
  `<meta itemprop="sku">`. Pictures: the "Ball Image" download (`.../Balls/Storm/<Name>/<NAME>_00000.png`, 900x900,
  one front view) and, for some balls, a 360-degree turntable of **30 frames** at
  `stormproducts.nyc3.cdn.digitaloceanspaces.com/product_pages/Balls/Sequencing/<SKU>/<SKU>_000NN.png` (the page's
  script tries frame 0 and keeps the plain picture when it's missing; Pitch Black BBMTUB and Phaze II BBMTZA have none).
- **Hammer and the other Brunswick brands** (Shopify): the product address with `.json` added gives the title,
  `body_html` (BALL SPECS: coverstock, cover type, core, finish, an RG / DIFF / ASY table per weight, lane condition,
  reaction) and the pictures: a 1600x1707 front photo with a cut-out background, the core, and a "performance badge"
  (cover, core and finish scores; a picture only).
- **bowlingthismonth.com** reviews (one page per ball, `bowling-ball-review/<brand>-<name>/`, found from its
  sitemap): cover name and type, box finish, core name and type, RG, diff, intermediate diff, the review's date, and
  for some balls bowler ratings (1-10 by oil and style). Its own hook / length numbers aren't on the public page.

## How the game turned the makers' numbers into its own

`tools/dev/balls/real_balls.csv`: the 107 store balls with a review found (Storm and Roto Grip, 2008-2025), their
game values and their published specs. `python3 tools/dev/balls/fit_balls.py fit` fits them (least squares):

- **Hook** follows the core: `-12.44 - 1.321 urethane + 6.145 RG + 83.51 diff + 88.25 int_diff`. Fits the game's
  values with R² 0.69; the leave-one-out error is 0.97 (on the game's 1-10 scale in half steps; the values themselves
  spread 1.60). Differential and asymmetry matter most (correlation +0.72 and +0.69); urethane balls get less.
- **Length** follows the surface: `-17.49 + 0.767 pearl + 0.805 polished + 0.812 sheen + 0.236 log2(grit/1000) + 9.266 RG`.
  Weaker: R² 0.35, leave-one-out error 1.04 against a spread of 1.20. Pearl and polished covers and a higher RG go
  longer. The game's own length values are the least consistent part (Ion Max 8, Gravity Evolve 4 for similar specs).
- **Power** doesn't follow the specs (R² 0.21 for the old balls); every ball since about 2021 has 7.
- **Grit**: from the box finish for a while (2021-2022: 2000 grit -> 2000 column, 3000 -> 3000, polished -> 4000),
  2000 for everything since.
- **The core numbers themselves** (RG, differential, asymmetry) are never put into the game's physics: every store
  ball has RG 2.53 / 2.57.

What the fit gives (15 lb specs, as the reviews list them):

| | Hook | Length | Closest store balls (hook / length) |
|---|---|---|---|
| Zero Mercy Solid | 9.26 -> **9.5** | 6.04 -> **6** | DNA 10 / 6.5, Ion Max 9 / 8, Super Nova 10 / 6.5 |
| Zero Mercy Tour | 6.71 -> **6.5** | 5.39 -> **5.5** | Ion Pro 6.5 / 5 |

## Pictures onto the ball

The game's ball sheet is 512x512; a ball uses one half (`LoadDLCContentTexture` offset (-0.504, 0) for the left,
(0, 0) for the right) as two hemisphere discs (azimuthal-equidistant, centres (0.752, 0.753) and (0.752, 0.245) in UV,
radius about 0.2467, poles on the mesh's x axis; mesh `bowling_ball`, 580 vertices, radius 0.108). A maker's photo
shows one side with the studio light baked in, so one picture can fill the front half; the back has to come from
the same picture (turned round) or from a turntable when there is one.

## Urethane, plastic, and pages without RG / differential

- The type (reactive / urethane / plastic, `BPBallCoverOf`): the page's cover first (urethane, polyester or plastic,
  then reactive / resin / hybrid), then the ball's name ("Urethane" or "Polyester" in it), then a vague "Pearl" or
  "Solid" cover means reactive, then the name table in `src/BallCovers.h`.
- Plastic balls get the game's spare-ball numbers, Hook 1 and Length 10 (its Ice Storm and Ice Storm BW), whatever
  their RG: the fit is from reactive and urethane balls, and a polyester ball goes straight. Urethane uses the fit's
  urethane term (the game's urethanes: Pitch Black 4 / 8, Pitch Purple 6.5 / 6, the Mix spare urethanes 1.5 / 9.5).
- A page without RG / differential (Columbia 300, Ebonite) imports with the game's own 2.530 / 0.040 (every store
  ball's RGmin / RGmax, `VERIFIED_NOTES.md` 11c), marked `rgAssumed`; the menu asks for the real numbers
  (`BFBallSetRg`, RG 2.3 to 2.9, differential 0 to 0.08). A page with no ball specs at all is still refused.
- Storm's spec table gives one weight's RG and differential, and says which ("Weight: 12" on !Q Tour 78/U, RG 2.65;
  "Weight: 16" on Pitch Black): the page is one weight's item (`priceItemno`, BBMVLL12) of the ball's
  (`virtualItemno`, BBMVLL). Its weight carousel (`compare-items.mjs`) POSTs the store's product search,
  `<site>/api/product_search` with `{"warehouseCodes":["STORM"],"itemCodes":["BBMVLL"],"page":0,"size":20}`, and reads
  each weight under `pages.content[0].product.variations.products[]` (`combinations` Weight; `customFieldValues`
  BCA8 RG, BCA9 differential, BCA10 PSA). The import does the same after reading the page (`BFBallParse`'s
  `weightsUrl` / `weightsBody`, then `BFBallWeights`, `BPStormWeightsApply`): the 15 lb ball (else 16, 14, ...), its
  PSA as the intermediate differential. No answer: the page's numbers, the weight kept (`specLb`), and under 14 lb the
  menu asks for the 15 lb ones (`BPBallAskRg`; +0.1 RG is about +0.6 hook and +0.9 length in the fit). Most of the
  game's balls' pages show the 16 lb ball (15 of 16 in the bars research), the fit's data; with the 15 lb numbers
  instead the fit matches the game as well (Hook mean error 0.41 -> 0.47, Length 1.00 -> 1.00: one ball's half point).
  Storm's "Tour-ethane" (Rubicon UC3) is urethane.
- Storm's rating bars (`ITEM_CLICKABLE_FILTERS` in the page: Flare Potential, Ball Shape, Hook Length, Oil Volume,
  Pattern Length, Lane Condition, lit segments 1 to 11) are not used. Checked against the game's own numbers for the
  16 store balls with both bars and specs (`tools/dev/balls/bars_research.py`, December 2026): the flare bar follows
  the game's Hook closely (r 0.91, Hook about 2.1 + 0.62 x flare segment), but no better than the fit from RG and
  differential (r 0.92; leave-one-out error 0.47 either way, 0.56 from the flare bar alone); for Length no bar helps
  (shape r 0.63, hook length 0.49, oil volume -0.24; the fit's leave-one-out error 1.03 grows with any of them).

## Tools

The texture pipeline and how to add a ready-made ball: `docs/BALL_LIBRARY.md` (`tools/dev/balls/ballkit.cpp`,
`fetch_ball.py`, `catalog.py`, `.github/workflows/balls.yml`).

- `tools/dev/balls/ball_specs.py` (in the Research workflow, `specs` in the request): finds each in-game ball's
  review and maker's page by name and prints only their spec lines. `fit_balls.py specs LOG` reads them back.
- `tools/dev/balls/image_peek.py` (`images` in the request): small copies of pictures in the log;
  `fit_balls.py images LOG DIR` cuts them out.
- `tools/dev/balls/ball_pages.py` (`pages`): a page's specs, pictures, downloads and Storm's turntable script.
- The emulator trial's `storeBalls`: every store ball's fields, the friction tables, the constants, the power table.
