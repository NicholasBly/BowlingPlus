# Ball library: ready-made custom balls, and how to add one

The custom ball import turns a maker's product page into a ball in the game (Practice only). Some balls come out
better than others, so the plan is a growing list of **ready-made balls**: ones someone has run through the pipeline
below, looked at, and found good. The menu's "Ready-made balls" list shows them (`kBPReadyMade` in
`src/BallReadyMade.h`): Hammer Zero Mercy Solid and Tour, Motiv Venom Shock, Storm Lucid (December 2026).

**Nothing of the makers' ships with BowlingPlus.** The repo is public, so it keeps links and numbers only: when you
pick a ready-made ball, the phone fetches the pictures itself and builds the texture, with the same code the
pipeline runs. Most entries are "this link, checked, comes out right": the phone reads the page as any link. A ball
whose page the import can't read carries its own numbers and links to photos of its sides instead (Storm Lucid,
below).

## Find a ball (in the menu)

The menu's Find a ball lists every ball in `tools/dev/balls/ball_list.csv` that the game doesn't have, by maker,
with a box that narrows the list; a ball's name typed in the import box is searched the same way. The list is built
into the app as `src/BallCatalog.h` (names and links only) by `python3 tools/dev/balls/make_catalog.py`: run it
after changing `ball_list.csv` (the tests check it's current). Rows marked `ready-made` show a ✓, Storm-family balls
with 360 frames show 360°, rows marked `won't work` and balls the game has are left out.

## What the import does

1. **Reads the page** (`src/BallImport.h`): Storm, Roto Grip and 900 Global (their own site layout), Motiv's own site
   (`BPParseMotiv`: a spec table, the RG and max differential by weight, the first product photo that isn't the core's
   picture) and every Shopify store (Hammer and the other Brunswick brands: the product link + `.json`). Specs go to the game's numbers with the
   fit in `docs/BALL_IMPORT.md`.
2. **Refuses balls the game already has** (`BPBallInGame`): the player might not have them unlocked. It compares the
   page's ball with the game's store names (`src/BallStoreNames.h`, made by `tools/dev/balls/make_store_names.py`, plus
   the store as it loads on the phone): only for Storm, Roto Grip and 900 Global, whose balls are the game's; colour
   versions the store names by first letters count (Hustle Black/Red/Yellow = Hustle B/R/Y).
3. **Builds the texture** (`src/BallTexture.h`), the game's 512 sheet:
   - **Storm's 360-degree frames** when the ball has them (30 pictures, 12 degrees apart). The camera is close
     (about 5 ball radii) and roughly level; `BPTurntableFit` works out each ball's exact camera from its frames.
     The studio's light and reflections stay put while the ball turns, so each pixel's median over the 30 frames is
     taken out (`BPBallSheetFromTurntable`); the top and bottom, which the camera only sees edge-on, take the colour
     of the ball next to them. Measured on Ion Max Pearl and !Q Tour Sapphire (`VERIFIED_NOTES.md` 11c).
   - **One product photo** otherwise: the front from the photo, the back the same picture mirrored, the logo found
     and put on the front once: thin strokes (a median filter takes them away), or a bold mark (Motiv's solid snake and
     lettering: a strong colour far round the colour wheel from the cover's, gathered in the middle of the ball while
     the outer ring hardly has it); a one-colour ball is filled with its colour (a checked ball can keep a faint
     pattern that reads as one colour: `pattern` in `kBPReadyMade`, Venom Shock).
   - **Photos of its sides** for a ready-made ball that carries them (`BPBallSheetFromViews`): each photo's ball put
     round the sphere where its entry says (the outline in the photo, which side faces the camera), its light evened
     (a smooth fit of brightness against how squarely each place faces the camera), its reflections let go (bright
     and grey, or a small light far brighter than round it), then blended: broad colour from every photo that sees a
     place, fine pattern from the one that sees it best; the top and bottom carry on the pattern next to them, with
     the orange logos and pin painted out of what's carried. A pure white mark would be taken for a reflection.
4. **Shine from the finish** (`BPBallShine`): the game's ball shader (Legacy Reflective/Diffuse) reflects by the
   texture's alpha (times `_ReflectColor` 0.25). The game's own balls are all full (alpha 1), whatever their grit, so
   a sanded custom ball keeps most of it: 0.55 at 1000 grit plus 0.10 a doubling of grit (0.35 to 0.8), a pearl 0.12
   more, a urethane 0.05 less; polished 1, a "sheen" finish 0.93. Storm Lucid (4000-grit Abralon, a pearl) is 0.87.
   (2.0.1's first test build had 4000 grit at 0.55: Lucid looked dead, seen on a device.)

## The pipeline (`.github/workflows/balls.yml`)

Push `tools/dev/balls/request.json` to a branch and the "Ball textures" workflow runs:

```json
{
 "why": "what you're checking",
 "links": ["https://www.stormbowling.com/storm-ion-max-pearl-bowling-ball", "https://hammerbowling.com/products/zero-mercy-solid"],
 "log_frames": 0,
 "catalog": false
}
```

For each link it does what the phone does (`tools/dev/balls/fetch_ball.py`, using `tools/dev/balls/ballkit.cpp`, the
phone's own C++) and keeps every step. The makers' sites can't be reached from every machine, so the results also go
into the job log as pictures:

```
gh run view <id> --repo NicholasBly/BowlingPlus --log > balls.log
python3 tools/dev/balls/fit_balls.py images balls.log out/      # <ball>__contact.jpg, <ball>__camera.jpg
```

(`gh run download <id> -n ball-textures` gets everything, kept one day, where the artifact storage can be reached.)

- **contact.jpg**: the maker's photo, then the texture on the ball from 8 sides, the top and the bottom.
- **camera.jpg** (360 balls): each 5th frame as Storm shot it, next to the texture seen through the fitted camera.
  The logos and the pattern should sit in the same places.
- The JSON line per ball: specs, the game's numbers, how the texture was made, the fitted camera and
  `frames_apart` (how much the frames still disagree with it; under about 5 is good, a busy high-contrast cover
  like Ion Max Pearl about 7).
- `log_frames: 360` also puts every turntable frame in the log (to work on the turntable code on another machine:
  save them as `frame_NN.rgba` with `frames.txt` and run `ballkit build DIR` or `ballkit fit DIR` locally).
- `catalog: true` lists every ball on the makers' sites (`tools/dev/balls/catalog.py`) into the log: brand, name, link,
  whether the game has it, whether it has Storm's 360 frames. That's where `tools/dev/balls/ball_list.csv` comes from.

Build `ballkit` locally with `g++ -std=c++17 -O2 -Isrc src/Platform.cpp tools/dev/balls/ballkit.cpp -o ballkit`.

## Adding a ball (for a person or an AI agent)

1. Pick a ball from `tools/dev/balls/ball_list.csv` with `in_game` empty (the game doesn't have it). A ball with
   `turntable` = yes (Storm's 360 frames) gives the whole ball; a photo-only ball shows one side mirrored onto the back.
2. Put its link in `tools/dev/balls/request.json` (several at once is fine), push, and wait for "Ball textures".
3. Read the results (above) and check:
   - the import read the page (`ok`, name, brand, coverstock, finish, RG / differential) and the game numbers look
     sane (Hook and Length 1..10, `docs/BALL_IMPORT.md`);
   - in contact.jpg the ball looks like the maker's photo: colours, logo once and readable, no grey or white disc on
     the top or bottom, no smeared copies of the logo;
   - for 360 balls, in camera.jpg the logos and pattern line up with Storm's frames, and `frames_apart` is low;
   - a photo-only ball: the logo found once (not outlined twice), a one-colour ball not called a pattern.
4. If it's good: set its row in `ball_list.csv` to `ready-made` and run `make_catalog.py` (it then shows a ✓ in
   Find a ball); for the Ready-made list too, add it to `kBPReadyMade` in `src/BallReadyMade.h` (and the test of
   the list's order in `tools/tests/ballimport/checks.cpp`). Add a CHANGELOG line ("Not tested on a device" until someone has
   seen it on a phone). If it isn't: set the row to `won't work` with why (the pipeline's numbers and what looked
   wrong), so the next person doesn't redo it.
5. Run `python3 tools/codemap/gen.py` and `sh tools/tests/run_all.sh` before committing.

### A ball whose page can't be read (Storm Lucid)

Retired balls often have no maker's page, and a retailer's may not open for the phone (bowlingball.com answers apps
and scripts with a robot check). Such a ball can still be ready-made, with its own numbers and photos of its sides:

1. Its numbers from any page or the box (Lucid: bowlingball.com's spec table, the same as the 15 lb ball's box label
   in the seller's photos: RG 2.52, differential .050, mass bias .017), in `kBPReadyMade`'s `spec` (BPBallSpecJson's
   form; `specLb` 15). Check its game numbers with `ballkit readymade LINK`.
2. Photos of its sides, a quarter turn apart if you can, the logos level (Lucid: a seller's four on eBay at 1600
   pixels, `s-l1600.jpg`). Put them in the pipeline's log (`request.json` `"probe": [{"image": url}]`) and cut them
   out with `fit_balls.py images`.
3. For each photo: the ball's outline (centre as fractions of the photo's width and height, radius as a fraction of
   its width: a circle fitted to the ball's edge, its top three quarters, since the shadow is below), which side faces
   the camera (`yaw` 0, 90, 180, 270 in turn; `pitch` / `roll` if a photo is tipped), and any mark two photos both
   show, painted out of one of them (`erase`: Lucid's pin is in the second and fourth photos). Four photos of a
   marbled ball don't share enough of it to be lined up by their pattern (tried: SIFT matches don't agree), so the
   turns are set by hand, from the logos.
4. A fallback `photo` (a product photo): if the side photos stop loading (a listing's pictures can go), the ball is
   made from it the usual way.
5. Build it as the phone will (`ballkit build` on a folder with `views.json` and `view_NN.rgba`, or the pipeline with
   the link in `request.json`) and look: every logo once and level, the swirls on every side, no reflections, no
   double pin.

### A clear ball (Lane #1's Buzzsaw Crystal Bomb, 2.0.3)

A clear polyester shell round a blue diamond core, its yellow pin running from the core's top to the surface. The game
has no see-through ball and no core in its ball mesh, so `src/BallClear.h` adds both:

- **Its numbers** from bowwwl.com's database (the ball is discontinued): polyester, polished, Diamond core
  (symmetric), RG 2.665, differential 0.010 (15 lb), with `"clear": true` and `"pin"`: where its own pin is on its
  photo (the base frame: the photo's front (0, 0, -1), up (0, 1, 0); bowwwl.com's 490 px photo shows the pin 30 px
  above the middle: (0, 0.122, -0.9925)). A ball with a known pin starts drilled with that pin on the game's pin, the
  photo's top toward the finger holes, so BOMB (under the pin on the photo) lies toward the thumb, clear of the holes
  (`BPDrillDefaultFor`).
- **The shell**: straight from the photo (`BPClearSheetFromPhoto`: its front half from the photo as seen head on, the
  rest the photo's middle colour; the usual one-colour sheet painted LANE #1's bold letters out as cover, seen on a
  device), then `BPClearShell` keeps what `BPClearKey` calls logo (warmer than the cover, coloured, green well over
  blue: BOMB and LANE #1, made livelier; not a warm white highlight), opaque, within 58 degrees of the photo's front,
  and not the photo's own pin; the rest is glass: in the game a frosted grey-blue, 42 % opaque (a pale tint at 18 %,
  then 30 %, vanished against the lane on a device); the menu's pictures keep a light glass at 18 % (`menuGlass`, drawn
  on a dark backdrop). The sheet's alpha is then the shell's opacity, not its shine. In the game the ball's material goes on the game's own glass shader
  (`Reflective/Transparent/Diffuse`, else its other see-through ones: VERIFIED_NOTES.md), drawn after the solid things.
- **The core**: our own mesh (`BPClearGem`): a cut stone round the pin's axis, a flat table on the pin's side, a crown
  of 16 facets down to the girdle (0.70 of the ball's radius), a long point the other way, sized from the photos
  (about 0.9 of the ball long); and the pin's rod from the table to just under the shell. Both are children of each
  sphere renderer the ball is drawn with (as the thumb plug), opaque, coloured, turned to the ball's pin.
- **Its pictures** (the menu's spinning ball, the drill screen): `BPClearDrillRender` traces each pixel's ray through
  the shell into the core's facets.

`ballkit build` on a folder with its photo and its spec (`ballkit readymade LINK` > `spec.json`) writes `clear.png`:
the ball from 8 sides as the menu draws it. Another clear ball would need its own core shape (`BPClearLook` holds
the colours; the gem's shape is the Crystal Bomb's).

When the import itself needs fixing for a ball (a new site layout, a different turntable), change `src/BallImport.h`
or `src/BallTexture.h`, add a check under `tools/tests/` that fails first, and run the pipeline again on the balls in
the list that already worked, so they still do.

## Known limits

- Hammer's store answers 403 to the pipeline's machine and the emulator trial's (December 2026: a block on cloud
  machines; phones get the pages), so Hammer balls can't be checked there now.
- A single product photo's studio highlight is kept on a ball made from it, mirrored onto the back, except on a ball kept for its faint pattern (`BPBallLookFaint`: Venom Shock), where white light greyer than the cover is left out and only a coloured reflection might stay.
- A ball kept for its faint pattern has it wrapped all round (`BPBallPatternAround`): the sides show the photos' pattern turned a quarter, so the same swirls can be seen twice on the ball if you look for them.
- A ball whose page is read can carry photos of its front and back as well (`views` in `src/BallReadyMade.h`, yaw 0 and 180; Venom Shock's are bowling.com's): each half of the ball shows its own photo and logos (`BPBallLookFrontBack`). Both photos should be from one studio shoot (the same light and framing).

- A ball whose colours differ by ring (a top half one colour, the bottom another) comes out more even than it is
  from a 360 view: the light is taken out per ring.
- Photo-only balls show one side; the back is the front mirrored.
- Only Storm's turntable has been measured. Another maker's 360 view would need its frames added to the import and
  the camera fit checked with `ballkit fit`.

## ball_list.csv

`brand, name, link, in_game, turntable, status`: `in_game` is the store's name when the game has the ball (those
can't be imported), `turntable` yes / no for the Storm-family balls (empty: not checked or not a Storm-family site),
`status` one of `to map`, `ready-made`, `won't work` (with the reason after a colon).

## Racks (rack presets, 2.0.1)

The game's ball rack is your owned balls with `isEquip` set, as many as your unlocked slots
(`InventoryHelper.GetAvailableRackspotSlotCount`); the game's own way to change it (the Arsenal's drag) is a request to
its server per ball (`ItemManager.EquipItem`). BowlingPlus's racks are Practice only and never ask the server:

- `racks.json` (next to `balls.json`): up to 10 racks, each up to 10 balls, game balls by their owned id (`base_ide`)
  and custom balls by their library id (`src/RackPresets.h`, tested in `tools/tests/rackpresets`).
- Entering Practice, the game's own flags are recorded (and saved, so a crash in Practice can't leave them changed:
  the next start puts them back). A rack writes every owned ball's flag (its balls on, the rest off, up to your
  slots) and makes its custom balls the live ones (several at once, `CustomBalls.inc`'s `sCbLives`), then the rack
  is rebuilt (`InitBallsOnReturner`). Leaving Practice, or turning the dial to Your rack, puts the game's flags back
  on the balls still as BowlingPlus set them (`BPRackRestorePlan`): a change you made yourself in the Arsenal stays.
- The game rebuilding its inventory (it reconnects: new item objects) gets the rack again; your own change in the
  Arsenal stops it until the dial turns.
- The dial at the rack (iOS `src/RackDial.mm`, Android `RackDial.java`; off until the Quick bar's RACKS or the Racks
  card's switch turns it on) and the menu's Racks card use the `BFRack*` functions; Copy debug info's `rack presets:`
  line says what's on, what was put back and whether the dial shows (`overlay on`). Rack 1 is your own; new racks
  are named for their place on the dial.

The "Set up release" window (`ReleaseManager`, opened from the Arsenal's ball card) gets two copies of its own Apply
button for a custom ball, "Drill / grit" and "RG / diff" (`src/shared/ReleaseButtons.inc`); a tap on one opens
BowlingPlus's panel for that ball (the copies' own `Button` is off, so it can't Apply). If the copies can't be made or
aren't on screen, the platforms put their own two buttons just above Apply (`BFReleaseStateJson`). Copy debug info's
`release window:` line says whether it was found (and where), whether the copies were made and which ball it shows.

## Drilling (where the design sits under the finger holes)

The game draws its finger holes, thumb hole and pin dot as meshes of their own on every ball (`ball_holes`,
`ball_holes_thumbs`, `cut_holes`, `ball_pin1` / `ball_pin2`; `VERIFIED_NOTES.md`, the 3D ball's grip), at the same place
on every ball: the pin about 11 degrees from the middle of the finger holes on the thumb's side (pin down), the thumb
about 65 degrees from the pin. The game's own ball pictures paint no pin. So a custom ball's look decides where its
logo and its own pin land against the grip.

- `<id>_base.rgba` is the ball's sheet with its photo's front at (0, 0, -1) and up (0, 1, 0) (the OBJ frame of
  `BPBallDirAt`); the game's sheet is it turned by the ball's drill (`src/BallDrill.h`: where the photo's front and up
  go, where the pin is, whether there's a thumb hole). Import, your own picture and the website's picture again each
  write a new base and turn it.
- Every ball starts with its logo 50 degrees from the pin, just above the finger holes (away from the thumb), its top
  pointing away from the grip (`BPDrillDefault`); balls imported before drilling get that once (`CbDrillCheckLocked`).
- The drill screen (Drill, on the ball in use) shows the grip's side (fingers at the top, as a layout is drawn) and the
  other side. **Move: Ball**: a drag moves the design with the finger, a twist turns it round the pin. **Move: Pin**: a
  drag moves the pin dot instead (a ball's own pin isn't always under its logo), and **Pin down** / **Pin up** put it
  at the usual spots: pin down is the game's (`BPGripPin`), pin up 24 degrees from it, past the fingers.
- **Where the pin is sets the differential.** Storm modelled a 15 lb core of differential 0.051 drilled pin up (2 in pin
  buffer) at about 0.057 and pin down (4.5 in) at about 0.035, with the same pin-to-PAP and mass bias distances, and
  found the old "pin up goes longer" no longer holds with modern cores. Pin down (the game's spot) keeps the box's
  numbers, because the import's fit matches the box's numbers to the game's own balls, which are drawn pin down; pin
  up raises the differential by 0.057 / 0.051; a pin in between gets a share of that by how far past the fingers it
  sits (`BPDrillPinPast`: about -11 degrees at the game's spot, +13 at pin up), and a pin nearer the thumb than the
  game's keeps the box's (`BPBallLayoutSpec`). So Hook follows the differential through the fit (Zero Mercy Solid's
  kind of ball: about half a point between pin down and pin up) and Length stays.
- On every renderer wearing our ball's sheet (`CbGripTick`: in your hand, which replays play too, rolling, its mirror,
  `InventaryData`'s renderers, the rack, a replay's ghost copies; any of them gets the game's back for other balls) the game's pin meshes are turned from (0, 0, 1) to our pin. **No thumb hole** (two-handed
  bowlers): the game's sphere (`bowling_ball`) is whole, and its holes are cut by a mask drawn before it (`cut_holes`,
  queue 1999) over their insides (`ball_holes` 1998, the inserts). The phone can't read or edit those meshes (2.0.1's
  first build tried: none copied, and turning the thumb's insert off left a see-through hole, seen on a device). So a
  plug covers the thumb: our own mesh (`BPThumbPlug`: a 15-degree patch round the thumb at radius 0.1082, its UVs the
  sheet's own, cut where the sheet's two discs meet) with a copy of the ball's material at queue 1997, under the
  sphere's transform; the thumb's insert (`ball_holes_thumbs_one`, its rim at 0.1084) goes off only with the plug
  there. Holes don't change how the ball rolls (the game doesn't model them).
- **Surface (grit)** (the drill screen's Surface, `BPBallDrill::surface`, 2.0.1): the box finish, 500 to 4000 grit or
  polished, as a pro shop resurfaces a ball. `BPBallDrillSpec` gives the ball's spec that finish, and everything that
  reads the finish follows: Length (the fit's grit term, `0.2357 x log2(grit / 1000)`, and polish's `0.8053`), the
  game's friction column (`polishing` / `polishingC`, `BPGritColumn`: the game's own lane friction table has one
  column per grit, 500 to 4000, dry boards 0.573 down to 0.376 and oil 0.020 down to 0, so a rough ball grabs the dry
  sooner and keeps some grip in oil), the look's shine (`BPBallShine`) and, with Realistic oil, how fast it picks up
  and soaks oil and how much grip it loses when oily (`BPBallSmooth` into `ow::ParamsFor`: rough soaks more, polish
  sheds it). Hook doesn't change with grit (in the fit, the game's own balls don't). The research: Storm (lower grit =
  earlier friction; polish = a delayed, stronger response), the National Bowling Academy's test (one ball broke at
  board 7 polished, 9 at 1000 grit, 10 at 500, 12 at 360), the USBC's ball motion study (the coverstock, its surface
  and its oil absorption are the major factors). Low grit suits heavy oil, 2000 to 3000 medium, polish and 4000 light
  oil and dry lanes.
- Not done: the photo's own pin isn't found automatically (the player puts it there).
