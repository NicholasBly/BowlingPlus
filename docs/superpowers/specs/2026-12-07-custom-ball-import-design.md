# Custom ball import and Real core (1.8.2) — design

Research: `docs/BALL_IMPORT.md`, `VERIFIED_NOTES.md` 11c.

## Intent

Bring a real ball into the game from its maker's product page (the person's goal: Hammer Zero Mercy Solid and Zero
Mercy Tour), with the numbers the game's own developers would have given it, its real core, and its real look. Plus
a switch that gives every ball whose real specs are known its real core.

## Decisions (from the conversation)

- **Real core** is a setting (on / off, Practice only like all physics). On: every ball with known specs (imported
  balls, and the 107 store balls in `tools/dev/balls/real_balls.csv`) gets its real RG, differential and
  intermediate differential: the store entry's `RGmin` / `RGmax` while it's the ball in play, and the ball's
  inertia tensor gets the third (intermediate) axis the game never sets. Off: the game's 2.53 / 2.57 for every ball.
- **A device-only ball in the arsenal** if the game allows it (checked first in the emulator: a copy of a store entry
  under a new id, owned the way the game's own custom ball inventory owns one), present only in Practice and never
  saved to the server; otherwise a stand-in (an owned ball dressed as the imported one).
- **Texture**: the whole ball, built from the maker's photo. A one-colour ball (Zero Mercy Tour) is that colour all
  over with the logo once; a patterned ball (Zero Mercy pour) gets the logo cut out of the photo, the pattern for the
  whole ball from the logo-free picture (the back mirrored through the edge, so there's no seam), and the logo put
  back once on the front. The studio light is evened out.

## Approaches considered

- Import on the phone from a link (chosen): nothing copyrighted ships with BowlingPlus; the phone fetches the page and
  photo itself. Alternatives: a computer-side converter (needs a computer), built-in presets (would ship Hammer's photos).
- Arsenal: device-only ball (chosen if the spike passes) / stand-in (fallback) / a ball saved to the account (rejected:
  the server owns the inventory).

## The mapping (from the fit on the game's real balls)

- Hook = -12.44 - 1.321 urethane + 6.145 RG + 83.51 diff + 88.25 int_diff, to the nearest half, 1..10.
- Length = -17.49 + 0.7671 pearl + 0.8053 polished + 0.812 sheen + 0.2357 log2(grit/1000) + 9.266 RG, nearest half, 1..10.
- Power 7 (every ball since 2021). Grit column: polished -> 4000; otherwise the nearest of 500..4000 (log scale);
  "500/1500" is the last step. Cover type for realistic oil from the cover words.
- Specs: the 15 lb line (what the fit used), else the only one given. Asymmetric with no number given: 0.018 (the
  median of the game's asymmetric balls).
- Pages: Storm / Roto Grip / 900 Global (commercebuild HTML: `<strong>Label:</strong> value`), Brunswick-family
  Shopify stores (the address + `.json`: `body_html` "LABEL value" lines and the "16 lb - RG (x) DIFF (y) ASY (z)" table).

## Left to the builder

Menu wording, file layout under `BFDataDir()/balls/`, how the photo is decoded on each platform, the logo's
detection thresholds, and where on the ball the photo's front goes (checked against the emulator's screenshot).
