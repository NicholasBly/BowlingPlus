# BowlingPlus 1.7.8 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** The Quick bar (the LOFT panel, renamed, with chosen buttons incl. Re-oil now and Wipe ball), menu tabs, and
Actions on Node 24.

**Architecture:** One pure header (`src/QuickBar.h`) decides which Quick bar buttons show and names them; iOS
(`src/OilUI.mm` `BFLoftHud`) and Android (`OilTab.java` `updateLoft`) draw them. Menu tabs hide/show the existing cards.

**Tech Stack:** C++17 header, Objective-C++ (UIKit), Java (Android views), GitHub Actions.

**Spec:** `docs/superpowers/specs/2026-11-28-bowlingplus-1.7.8-design.md`

## Global Constraints

- Same rules as 1.7.7 (`AGENTS.md`): a setting in four places; version 1.7.8 everywhere; `python3 tools/codemap/gen.py`
  then `sh tools/tests/run_all.sh` all `ok`; iOS (Theos) and Android Java compile.
- Setting keys kept: `loftHud` (Quick bar on/off), `loftSwipe` (tuck away). New: `quickItems` (int, default 31),
  `menuTab` (int 0-3).

## Review Focus

1. Someone upgrading from 1.7.7 (no `quickItems` saved) gets Loft, Stats, Backup, Re-oil and Wipe (test `qb_default`).
2. Every button switched off, or only Wipe chosen with Realistic oil off: no empty bar (test `qb_nothing_to_show`).
3. A saved `quickItems` with unknown bits (a newer version's) is masked, never crashes (test `qb_unknown_bits`).
4. A saved `menuTab` out of range opens Play (clamped in load, test in `tools/tests/config`).
5. Re-oil from the Quick bar on Android runs on the game thread (it only sets the atomic flag; no game access in Java).

---

### Task 1: `src/QuickBar.h` and the settings
- [ ] Tests `tools/tests/quickbar/run.py`: `qb_default` (BP_QB_DEFAULT = Loft|Stats|Backup|Reoil|Wipe), `qb_wipe_needs_oil`,
  `qb_nothing_to_show` (0 items -> 0), `qb_unknown_bits` (0xFFC0 | Loft -> Loft), labels; config check: `quickItems`,
  `menuTab` round-trip and clamp. Watch them fail.
- [ ] `BP_QB_LOFT 1, BP_QB_STATS 2, BP_QB_BACKUP 4, BP_QB_REOIL 8, BP_QB_WIPE 16, BP_QB_PINS 32`, `BP_QB_ALL 63`,
  `BP_QB_DEFAULT 31`; `int BPQuickShown(int mask, bool oilReal)`; `const char *BPQuickName(int bit)`.
- [ ] Settings in four places; defaults set in `BFLoadConfig`; clamp `quickItems &= 63`, `menuTab` 0-3. Pass.

### Task 2: iOS Quick bar
- [ ] `BFLoftHud`: slider block shown only with Loft; buttons for Stats, Backup, Re-oil (flash "DONE"), Wipe (shows
  `BFOilBallLevel()` %), Pins (`BFMenuShowPinPickerOneShot(BFStandingMask())`); hidden when `BPQuickShown` is 0.
- [ ] `float BFOilBallLevel(void)` (shared block, atomic, from the ball in hand) and `uint16_t BFStandingMask(void)`.
- [ ] Theos build.

### Task 3: Android Quick bar
- [ ] `OilTab.updateLoft`: same buttons; `N.call("quickShown")` (no game access) for the mask; Re-oil / Wipe via
  `N.call`; Pins via `N.call("standing")` (game thread) then `Menu.showPicker(a, mask, true)`; Wipe level from state.
- [ ] Java compile + host check.

### Task 4: Menu
- [ ] Quick bar card (Play tab): Quick bar on/off, Tuck it away, a switch per button. Rows renamed.
- [ ] Tabs: segmented control (iOS) / tab buttons (Android) under the status line; cards tagged by tab; `menuTab` kept.
- [ ] Theos build, Java compile.

### Task 5: Actions on Node 24
- [ ] `checkout@v5`, `setup-java@v5`, `upload-artifact@v5`; static checks pass.

### Task 6: Release
- [ ] Version 1.7.8, CHANGELOG, README, TEST_PLAN, CODEMAP; full suite; commit; merge; push `test`; watch the build.
