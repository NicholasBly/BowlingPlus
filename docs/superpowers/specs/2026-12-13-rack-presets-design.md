# Rack presets, several custom balls at once, and drilling in the game's release window (2.0.1)

Status: design, waiting for approval. Research: `VERIFIED_NOTES.md` section 8 (the rack), research runs 49185076601,
49185860404, 49186271960 (the rack, the game's equip), 49196650637 (Unity methods kept), 49204244052 (the release
window, replays).

## Why

You keep different sets of balls for different jobs: all your in-game balls on one rack, all your custom balls on
another, a spare set, and so on. Today the rack holds whatever the game's Arsenal has on it, and only one custom ball
can be in your arsenal at a time. You want to flick between up to 10 racks instantly while standing at the rack, with a
bowling-styled dial. With several custom balls on the rack, drilling and RG / differential should be reachable from the
ball itself (the game's "Set up release" window), not only from the BowlingPlus menu.

## Goals

- Up to 10 rack presets, each up to 10 balls (game balls you own and custom balls), Practice only.
- Switching is instant: the rack fills at once, with no request to the game's server.
- An overlay at the rack: a name bar you swipe left / right, and the dial at the bottom right (the approved sketch: a
  ball seen from the grip side, its grip turning round ten pin-shaped notches, the current one lit).
- Several custom balls in your arsenal at once (as many as the preset holds), each with its own look, numbers,
  release settings and drill.
- Drill and RG / diff for a custom ball from inside the game's "Set up release" window; the BowlingPlus menu offers
  the same for every custom ball as a fallback.

## Non-goals

- Nothing outside Practice: presets don't touch the rack in other modes, and leaving Practice puts your own rack back.
- No server requests: BowlingPlus never calls the game's own equip (`ItemManager.EquipItem` / `PullOffItem`).
- No new physics. A preset only chooses which balls are on the rack.

## Anti-goals (a failure even if it works)

- The game's server or saved inventory ending up with a rack you didn't choose in the game's own Arsenal.
- A ball you own going missing from the Arsenal, or a custom ball staying in it after Practice.
- The overlay covering the game's own controls at the rack, or showing anywhere but the rack.

## What the game does (from the research)

- The rack is the owned balls with `mdl_Item.isEquip` (0x24) set. `InventaryData.InitBallsOnReturner(true)`
  rebuilds it from those, up to `InventoryHelper.GetAvailableRackspotSlotCount()` (the slots you've unlocked).
- The Arsenal's drag onto the rack calls `ItemManager.EquipItem(invId)`, a Photon request per ball. Setting `isEquip`
  and re-racking is local only.
- A custom ball today is one device-only store entry (900000 + its library id) plus one owned ball, its sheet and icon
  in the game's catalog (991000+), added on entering Practice and taken out on leaving (`CustomBalls.inc`, `CbLive`).
- The "Set up release" window is `ReleaseManager` (a `FloatinMenuWnd`): its own 3D ball (`Ball` 0x130 under
  `ballParent`), the tilt / RPM / rotation sliders, the Power / Length / Hook dots, `applyBtn` (0x158). The Arsenal's
  ball card (`CurrentBaLLInformationArsenal`) opens it with `_btnSetup` (a `UIButton`). A `UIButton` has
  `OnClick` (an `Action`, 0x78) and a `Text` label (0x28).
- Unity methods kept by the build: `Object.Instantiate`, `SetParent(Transform)`, `set_localPosition`, `Text.set_text`
  (to confirm), `RectTransform` corners (to confirm in the plan's research step).

## Approaches considered

1. **BowlingPlus sets the rack itself, Practice only (chosen by you).** `isEquip` flags and a re-rack; the game's own
   rack recorded on entering Practice and put back on leaving. Instant, offline, nothing sent anywhere; custom balls fit
   because they're Practice-only already.
2. The game's own equip request per ball. Remembered by the game and every mode, but one server request per ball per
   switch (not instant, needs a connection), and custom balls still Practice-only. Not chosen.

For the release window:

- **Chosen: the game's own button, copied.** BowlingPlus copies the window's own button (`applyBtn`) twice under the
  same parent, relabels them "Drill" and "RG / diff", and puts an invisible touch area of its own over each (the copies
  can't fire the game's Apply: the touch never reaches them). Looks and moves exactly like the game's window, shown only
  for a custom ball; one implementation for both platforms (shared code) plus a small touch area per platform.
- Considered: wiring the copies' `OnClick` to our code directly. Needs an IL2CPP delegate pointing at native code:
  possible but fragile across game updates. Kept as a later improvement.
- Fallback either way: every custom ball in the BowlingPlus menu's Your balls list gets Drill and RG / diff (today only
  the ball in use has them).

## The design

### Several custom balls live at once

- `CbLive` becomes a list (up to 10): each its own store entry, owned ball, sheet and icon, catalog ids
  (991000 + 2 x id, + 1), release settings, Real core entry, rack check and drill. Everything that looks at "our ball"
  (the store keep-alive, Real core, the look checks, the grip tick, the replay, debug info) goes over the list.
- Which custom balls are live: the active preset's; with no preset on, the ball in use, as today.
- The grip tick already decides by the sheet a renderer wears, so each ball keeps its own pin and thumb.
- The menu's **Use** on a custom ball: with no preset on, it's the ball in use as today; with a preset on, it adds
  the ball to that preset (my call: one place to change what's on the rack).

### Presets

- Stored in `BFDataDir()/balls/racks.json`: up to 10 `{ name, balls: [ { kind: "game" | "custom", id } ] }` plus the
  active one. Game balls by their owned `base_ide`, custom balls by library id. Pure logic in `src/RackPresets.h`
  (tests first): read / write, and the plan for a switch (which balls go on, which come off, which are missing or over
  the slot count).
- Position 0 on the dial is always **Your rack**: the game's own rack, as you left it in the Arsenal (my call: so
  there's always a way back).
- Switching (Practice, at the rack): the plan's game balls get `isEquip` on, your other owned balls off, the preset's
  custom balls go live, then one re-rack. A ball you no longer own is skipped; a preset bigger than your unlocked
  slots fills them in order and the bar says how many were left off.
- On entering Practice the game's own flags are recorded; on leaving they're put back (only on balls BowlingPlus
  changed), and the custom balls come out as today. If the game rebuilds its inventory (reconnect), the active preset
  is put on again (AGENTS.md rule 11).
- If you change the rack in the game's Arsenal while a preset is on, the bar shows "Your rack (changed)" and
  BowlingPlus stops enforcing the preset until you turn the dial (my call: your own change wins).

### Making presets

- BowlingPlus menu, Play tab, a new **Racks** section: the list of presets; **Save this rack as...** (takes what's on
  the rack now), **Edit** (a picker of your owned game balls and your custom balls, up to your slot count), rename,
  delete.

### The overlay at the rack

- Shown only in Practice at the rack (location 1) with at least one preset saved, and hidden whenever the BowlingPlus
  menu or one of its pop-ups is open (the oil tab's lesson).
- The name bar ("Rack 2 · Custom balls") across the rack, swipe or tap the arrows; the dial at the bottom right
  (tap: next; drag round: pick). Native on both platforms in the menu's look.

### Inside the game's release window

- When `ReleaseManager` shows a custom ball: two copies of its button, "Drill" and "RG / diff", and touch areas
  over them that open BowlingPlus's drill screen or RG panel for that ball. The window's own 3D ball gets the drill
  (pin and thumb) like every other renderer.
- If the window can't be found or changes shape after a game update, the copies aren't made and the menu's buttons
  still work.

## Testing

- `tools/tests/racks/`: presets JSON round trip, the switch plan (owned / missing / over the slot count / custom),
  restore after Practice.
- Emulator: save two presets, switch with the dial's button, check debug info's rack line (preset, balls on) and the
  rack picture; leave Practice and check the game's rack is back; the release window's copies photographed.
- Not checkable there: the ball in your hand (the trial's account has none) and replays.

## Left to the build

- Exact layout of the overlay and the copies in the release window; the debug info line's wording; the order of the
  menu's Racks section.
