# Ball library: ready-made custom balls, and how to add one

The custom ball import turns a maker's product page into a ball in the game (Practice only). Some balls come out
better than others, so the plan is a growing list of **ready-made balls**: ones someone has run through the pipeline
below, looked at, and found good. Today the menu shows them as one-tap buttons (`kCbPresets` in
`src/shared/CustomBalls.inc`); the next step is a picker by brand once the list is long enough.

**Nothing of the makers' ships with BowlingPlus.** The repo is public, so it keeps links and numbers only: when you
tap a ready-made ball, the phone fetches the maker's own page and pictures and builds the texture itself, with the
same code the pipeline runs. A ready-made entry is "this link, checked, comes out right".

## Find a ball (in the menu)

The menu's Find a ball lists every ball in `tools/dev/balls/ball_list.csv` that the game doesn't have, by maker,
with a box that narrows the list; a ball's name typed in the import box is searched the same way. The list is built
into the app as `src/BallCatalog.h` (names and links only) by `python3 tools/dev/balls/make_catalog.py`: run it
after changing `ball_list.csv` (the tests check it's current). Rows marked `ready-made` show a ✓, Storm-family balls
with 360 frames show 360°, rows marked `won't work` and balls the game has are left out.

## What the import does

1. **Reads the page** (`src/BallImport.h`): Storm, Roto Grip and 900 Global (their own site layout) and every Shopify
   store (Hammer and the other Brunswick brands: the product link + `.json`). Specs go to the game's numbers with the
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
     (thin strokes) and put on the front once; a one-colour ball is filled with its colour.
4. **Shine from the finish** (`BPBallShine`): the game's ball shader (Legacy Reflective/Diffuse) reflects by the
   texture's alpha. Polished = the game's own balls (full); sanded less, finer sanding a bit more.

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
   Find a ball); for a one-tap button too, add `{ "Brand Name", "link" }` to `kCbPresets`. Add a CHANGELOG line ("Not tested on a device" until someone has
   seen it on a phone). If it isn't: set the row to `won't work` with why (the pipeline's numbers and what looked
   wrong), so the next person doesn't redo it.
5. Run `python3 tools/codemap/gen.py` and `sh tools/tests/run_all.sh` before committing.

When the import itself needs fixing for a ball (a new site layout, a different turntable), change `src/BallImport.h`
or `src/BallTexture.h`, add a check under `tools/tests/` that fails first, and run the pipeline again on the balls in
the list that already worked, so they still do.

## Known limits

- A ball whose colours differ by ring (a top half one colour, the bottom another) comes out more even than it is
  from a 360 view: the light is taken out per ring.
- Photo-only balls show one side; the back is the front mirrored.
- Only Storm's turntable has been measured. Another maker's 360 view would need its frames added to the import and
  the camera fit checked with `ballkit fit`.

## ball_list.csv

`brand, name, link, in_game, turntable, status`: `in_game` is the store's name when the game has the ball (those
can't be imported), `turntable` yes / no for the Storm-family balls (empty: not checked or not a Storm-family site),
`status` one of `to map`, `ready-made`, `won't work` (with the reason after a colon).
