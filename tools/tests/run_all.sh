#!/bin/sh
# Every BowlingPlus check that runs without a phone (TEST_PLAN.md, part 1): the same list GitHub Actions runs
# (.github/workflows/checks.yml). Needs python3 and g++; javac/java for the Android half of the menu button check.
# Usage (from the repo root):  sh tools/tests/run_all.sh
# With THEOS set (Theos + an iPhoneOS SDK, see VERIFIED_NOTES.md section 10) it also compiles the iOS tweak.
cd "$(dirname "$0")/../.." || exit 1
fail=0
summary=""
run() {
    name="$1"; shift
    echo ""
    echo "== $name"
    if "$@"; then summary="$summary
  ok    $name"; else summary="$summary
  FAIL  $name"; fail=1; fi
}
run "static: shared code, settings, version, workflows, Python" python3 tools/tests/static_checks.py
run "Android native: compile + link on the host (stub headers)" sh tools/dev/host_check.sh
run "iOS: no function used before its declaration" python3 tools/dev/ios_order_scan.py
run "settings store (never saved over before they load)" python3 tools/tests/config/run.py
run "typed RPM (parser and label)" python3 tools/tests/spin/run.py
run "realistic oil model (lane wear, ball oil, grip)" python3 tools/tests/oil/run.py
run "ball types (reactive / urethane / plastic)" python3 tools/tests/balls/run.py
run "custom ball import (pages, the spec-to-game mapping, real cores)" python3 tools/tests/ballimport/run.py
run "custom ball texture (the logo once, one colour or a pattern, the sheet)" python3 tools/tests/balltex/run.py
run "a clear ball (its core, its shell, its picture; the Crystal Bomb)" python3 tools/tests/ballclear/run.py
run "rack presets (the switch, what goes back)" python3 tools/tests/rackpresets/run.py
run "window looks (after a tap, whatever the caller's cadence)" python3 tools/tests/lookdue/run.py
run "don't re-oil, the oil push, the grip owner (live decisions)" python3 tools/tests/keepoil/run.py
run "oil rings picture + PNG writer" python3 tools/tests/rings/run.py
run "Match Up BP skin (the drawn look-alike)" python3 tools/tests/bptex/run.py
run "Quick bar (which buttons show)" python3 tools/tests/quickbar/run.py
run "Tick time (debug info's per-frame cost)" python3 tools/tests/ticktime/run.py
run "Diff viewer (the menu read, changes placed)" python3 tools/tests/diffview/run.py
run "trajectory line and replay notch (look, width, the move)" python3 tools/tests/traj/run.py
run "keep board and camera stays put (the throw, the next shot)" python3 tools/tests/shotkeep/run.py
run "emulator trial: the ARM hints made NOPs (tools/emu/nop_hints.py)" python3 tools/emu/nop_hints.py --selftest
run "pin turns (pinsim)" python3 tools/dev/pinsim/run.py
run "soft pin hits (which pins are kept awake)" python3 tools/tests/pinwake/run.py
run "obstacle racks (a new layout only for a new rack)" python3 tools/tests/rack/run.py
run "barstools (bounce, never through, into the gutter)" python3 tools/tests/stools/run.py
run "loft and landing" python3 tools/tests/ball/run.py
run "menu button spot (iOS + Android)" python3 tools/tests/button/run.py
run "code map is current (CODEMAP.md)" python3 tools/codemap/gen.py --check
if [ -n "$THEOS" ] && [ -d "$THEOS" ]; then run "iOS: Theos build (THEOS set)" sh -c 'make -s FINALPACKAGE=1 >/tmp/bp_ios_build.log 2>&1 || { tail -30 /tmp/bp_ios_build.log; exit 1; }'; fi
find tools -name __pycache__ -type d -prune -exec rm -rf {} + 2>/dev/null
echo ""
echo "== summary$summary"
exit $fail
