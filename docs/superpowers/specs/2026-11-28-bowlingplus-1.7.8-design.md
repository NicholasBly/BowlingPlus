# BowlingPlus 1.7.8 design

Built on 1.7.7 (`test`, `cf76c51`), which was tested on a device with no revisions. Written 2026-11-28.

## Why

The swipe-in LOFT panel has become the place people change things just before a throw. Make it a proper **Quick
bar** with the 1.7.7 oil actions on it, let people choose what's on it, and make the long menu easier to get around
before a release.

## What

1. **Quick bar** (was the LOFT panel / "Swipe in from the right"). The panel on the right edge while you hold the ball
   in Practice. Its buttons, each chosen in the menu (only things that work before a throw):
   - Loft slider (on), Ball stats (on), Backup ball (on): as before.
   - **Re-oil now** (on): fresh oil (1.7.7's `BFReoilNow`); the button flashes "DONE".
   - **Wipe ball** (on): wipes the ball in your hand (`BFWipeBall`), and shows how oily it is (0-100 %). Only shown
     while Realistic oil is on (there's no oil on the ball otherwise).
   - **Pick pins** (off): the pin picker for this shot only, starting from the pins standing now (what tapping the
     pin layout does).
   The bar shows only if at least one chosen button can show. "Tuck it away" (swipe in from the right) works as
   before. Settings: `loftHud` is the Quick bar's on/off (key kept), `loftSwipe` its tuck-away (key kept), new
   `quickItems` (bitmask, default Loft | Stats | Backup | Re-oil | Wipe). Which buttons show is one pure function both
   platforms use (`src/QuickBar.h`, `BPQuickShown(mask, oilReal)`), with its labels.
2. **Menu tabs**: Play (Practice fun, Quick bar, Game modes, Arsenal), Oil (Oil, Realistic oil), Look (Pins & display,
   Pin physics), Setup (Fixes, Menu button, Account & login, Backup, Help & diagnostics). A segmented bar under the
   status line; the last tab is remembered (`menuTab`). The (i) and search work as before; the search box lives in
   Play's Arsenal card.
3. **Housekeeping**: GitHub Actions steps on Node 24 (`actions/checkout@v5`, `actions/setup-java@v5`,
   `actions/upload-artifact@v5`, after checking those tags exist).

## Not changing

Everything 1.7.7 does on the lane; the Quick bar's look, place and hide-on-swipe behaviour; online play.

## Approaches considered

- Quick bar items: a fixed set vs. **chosen in the menu**. Chosen, as asked, from a list of things that work before a
  throw. Speed / RPM sliders were left out: they'd make the bar too tall to sit beside the game's own buttons.
- Choosing items: a multi-select sheet vs. **a switch per item in a Quick bar card**. Switches: the menu already
  works that way on both platforms, and it's one place to see what's on.
- Menu: a full rebuild vs. **tabs over the existing cards** (each card goes in a tab; the others hide). Tabs keep
  every card and setting as tested in 1.7.7 and only change how you get to them, the safe choice before a release.

## Calls made

- Re-oil now and Wipe ball are on by default; Pick pins is off (the pin layout tap already does it).
- Wipe hides while Realistic oil is off.
- The Quick bar card sits in the Play tab, after Practice fun.
