#!/bin/bash
# Emulator trial (.github/workflows/emulator.yml): runs inside the Android emulator job. Installs the patched game,
# starts it, plays tools/emu/scenario.txt (taps, swipes, waits, BowlingPlus's own commands), and prints into the job
# log what it shows: small screenshots (JPEG, base64, between "===== SHOT <label> BEGIN/END" lines; tools/emu/shots.py
# turns a saved log back into pictures), BowlingPlus's answers ("===== BP <cmd> BEGIN/END": Copy debug info and so on,
# through android/java/com/bowlingplus/TestBridge.java) and the game's logs.
# The game is arm64 only; the x86_64 Android 14 image runs it through its ARM translator, slowly.
#   bash tools/emu/run.sh path/to/BowlingPlus-emu.apk [minutes in all] [scenario file]
set -u
APK="$1"
MINUTES="${2:-16}"
SCENARIO="${3:-$(dirname "$0")/scenario.txt}"
AAPT=$(ls "$ANDROID_HOME"/build-tools/*/aapt 2>/dev/null | tail -1)
PKG=$("$AAPT" dump badging "$APK" | sed -n "s/^package: name='\([^']*\)'.*/\1/p")
echo "== the game: $PKG ($(du -h "$APK" | cut -f1))"
echo "== the emulator: Android $(adb shell getprop ro.build.version.release), ABIs $(adb shell getprop ro.product.cpu.abilist)," \
     "ARM translation: $(adb shell getprop ro.dalvik.vm.native.bridge), hardware $(adb shell getprop ro.hardware)"
adb root > /dev/null 2>&1 && sleep 3 && adb wait-for-device       # root: the game's saved data can be read (prefs)
echo "== root: $(adb shell id -u)"
echo "== installing"
if ! adb install -r -g "$APK"; then echo "== install failed"; exit 0; fi
adb logcat -G 16M > /dev/null 2>&1      # the game logs a lot: room for BowlingPlus's answers
adb logcat -c
read -r SW SH <<< "$(adb shell wm size | sed -n 's/.*: \([0-9]*\)x\([0-9]*\).*/\1 \2/p' | tail -1)"
echo "== screen ${SW}x${SH}"
START=$(date +%s)
END=$(( START + MINUTES * 60 ))
el() { echo "t+$(( $(date +%s) - START ))s"; }

# A screenshot, small, into the log. Coordinates in the scenario are in these pictures' terms (fit into 480x480).
shot() {
    adb exec-out screencap -p > /tmp/emu_shot.png 2>/dev/null || { echo "(no screenshot)"; return; }
    local box="${2:-480}"                                   # a bigger box for reading text (coordinates stay 480's)
    convert /tmp/emu_shot.png -resize "${box}x${box}" -quality 60 /tmp/emu_shot.jpg 2>/dev/null || { echo "(convert failed)"; return; }
    echo "===== SHOT $1 BEGIN"
    base64 -w 100 /tmp/emu_shot.jpg
    echo "===== SHOT $1 END"
}
px() { local k=$(( SH > SW ? SH : SW )); echo $(( $1 * k / 480 )); }
tap() { adb shell input tap "$(px "$1")" "$(px "$2")"; echo "== $(el) tapped ${3:-} ($1,$2)"; }
swipe() { adb shell input swipe "$(px "$1")" "$(px "$2")" "$(px "$3")" "$(px "$4")" "$5"; echo "== $(el) swiped ${6:-} ($1,$2)->($3,$4) ${5}ms"; }

# Wait for a line in the game's log (up to $2 seconds).
waitlog() {
    local until=$(( $(date +%s) + $2 ))
    while [ "$(date +%s)" -lt "$until" ]; do
        adb logcat -d -s Unity:V BowlingPlus:V | grep -q "$1" && { echo "== $(el) seen in the log: $1"; return 0; }
        sleep 3
    done
    echo "== $(el) not seen in the log within $2 s: $1"
    return 1
}

# One of BowlingPlus's commands (TestBridge): its answer in BPOUT (BPFRESH=0: no answer in time, BPOUT is the last one).
# Copy debug info gets 120 s: on the emulator's translated ARM code it can take over 40 s in the lane.
# An answer comes within a second or two, or never: now and then one request (or its answer) is lost, with the game running
# and the next request answered at once ("last answer not fresh": 4 or 5 checks of every long trial failed on it until
# 2.0.4; the cause isn't known, Android's foreground queue made no difference). So Copy debug info, which changes
# nothing, is asked again every 15 s.
BPWAIT=40
BPOUT=""
BPFRESH=0
BPID=0
bpsend() {                                                  # the request itself, under the id in BPID
    if [ -n "${2:-}" ]; then adb shell am broadcast -a com.bowlingplus.TEST -p "$PKG" --es cmd "$1" --es arg "'$2'" --es id "$BPID" > /dev/null
    else adb shell am broadcast -a com.bowlingplus.TEST -p "$PKG" --es cmd "$1" --es id "$BPID" > /dev/null; fi
}
bpcall() {
    local cmd="$1" arg="${2:-}" until
    BPID=$(( BPID + 1 ))                                    # each answer is marked with its own id
    bpsend "$cmd" "$arg"
    BPFRESH=0
    BPOUT=""
    BPWAIT=40; [ "$cmd" = debug ] && BPWAIT=${BPLONG:-120}
    [ "$cmd" = storeBalls ] && BPWAIT=200
    [ "$cmd" = importBall ] && BPWAIT=300
    [ "$cmd" = ballPreview ] && BPWAIT=120
    local sent answers
    sent=$(date +%s)
    until=$(( sent + BPWAIT ))
    while [ "$(date +%s)" -lt "$until" ]; do
        answers=$(adb logcat -d -v raw -s BowlingPlusTest:V | grep -E "^===== BPTEST $cmd $BPID (BEGIN|END)")
        case "$answers" in *END*) BPFRESH=1; break ;; esac
        if [ "$cmd" = debug ] && [ $(( $(date +%s) - sent )) -ge 15 ]; then
            echo "== $(el) no answer to $cmd $BPID ($([ -n "$answers" ] && echo "it began, its end is missing" || echo "nothing came")): asked again"
            bpsend "$cmd" "$arg"; sent=$(date +%s)
        fi
        sleep 2
    done
    [ "$BPFRESH" = 1 ] && BPOUT=$(adb logcat -d -v raw -s BowlingPlusTest:V | awk -v b="===== BPTEST $cmd $BPID BEGIN" -v e="===== BPTEST $cmd $BPID END" '
        $0 == b { on = 1; text = ""; next }
        $0 == e { on = 0; next }
        on { text = text $0 "\n" }
        END { printf "%s", text }')
}
# What the game's threads are doing (root: debuggerd), when a command got no answer: the Java main thread (it delivers
# the commands and the taps), BowlingPlus's worker (BowlingPlus-menu) and Unity's thread, first lines of each.
stacks() {
    local pid
    pid=$(adb shell pidof "$PKG" | tr -d '\r')
    [ -z "$pid" ] && { echo "== $(el) the game isn't running"; return; }
    echo "===== STACKS $1 BEGIN ($(el)) pid $pid, focus: $(adb shell dumpsys window 2>/dev/null | grep -m1 mCurrentFocus | tr -d '\r' | sed 's/.*u0 //')"
    adb shell debuggerd -j "$pid" 2>/dev/null | awk '
        /^"/ { show = ($0 ~ /^"main"|UnityMain|BowlingPlus-menu/); n = 0 }
        show && !/^  \| / && n < 30 { print; n++ }' | cut -c1-200 | head -100
    echo "===== STACKS $1 END"
}
# ...printed between ===== BP lines (the store's ball list left out).
bp() {
    bpcall "$@"
    [ "$BPFRESH" = 1 ] || stacks "$1"
    echo "===== BP $1 ${2:-} BEGIN ($(el))$([ "$BPFRESH" = 1 ] || echo " NO ANSWER in $BPWAIT s")"
    if [ -n "$BPOUT" ]; then printf '%s\n' "$BPOUT" | grep -v "^balls: "; else echo "(no answer)"; fi
    echo "===== BP $1 ${2:-} END"
}
# Wait for something in Copy debug info (up to $2 seconds).
waitbp() {
    local until=$(( $(date +%s) + $2 ))
    while [ "$(date +%s)" -lt "$until" ]; do
        bpcall debug
        [ "$BPFRESH" = 1 ] && printf '%s' "$BPOUT" | grep -q -- "$1" && { echo "== $(el) debug info has: $1"; return 0; }
        sleep 10
    done
    echo "== $(el) debug info didn't have within $2 s: $1 (last answer $([ "$BPFRESH" = 1 ] && echo fresh || echo "not fresh"))"
    printf '%s\n' "$BPOUT" | grep -E "custom balls:|rack presets:|release window:|^mode=|keep board" | cut -c1-400 | sed 's/^/   last: /'
    return 1
}
# The game's consent dialog (terms and privacy; Korean here): once it's in the log, "agree to all", "continue" and
# the English box's "Sign up" every 20 s until the lane is up (settled=1 in debug info), up to $1 seconds. Start-up time varies a lot here.
consent() {
    local until=$(( $(date +%s) + $1 )) seen=0
    while [ "$(date +%s)" -lt "$until" ]; do
        if [ "$seen" = 0 ] && adb logcat -d -s Unity:V | grep -q WaitGDRPCallback; then
            seen=1; echo "== $(el) the consent dialog is up"; sleep 8; shot consent
        fi
        if [ "$seen" = 1 ]; then
            tap 30 183 agree-to-all; sleep 3; tap 120 357 continue; sleep 5
            # then (seen from December 2026) an English "Terms and Privacy Policies" box: its Sign up, by the game's own button
            bpcall click "Sign up"; [ "$BPFRESH" = 1 ] && printf '%s' "$BPOUT" | grep -qi "clicked" && echo "== $(el) clicked Sign up"
        fi
        sleep 20
        # Started right as the emulator finished booting, the game once died a second in (no crash report): again.
        if [ -z "$(adb shell pidof "$PKG" | tr -d '\r')" ]; then
            echo "== $(el) the game isn't running"; seen=0; launch; continue
        fi
        BPLONG=40 bpcall debug
        [ "$BPFRESH" = 1 ] && printf '%s' "$BPOUT" | grep -q "settled=1" && { echo "== $(el) the lane is up"; return 0; }
    done
    echo "== $(el) no lane within $1 s"
    shot no-lane
    return 1
}
# The game's saved data (Unity's PlayerPrefs and the like: shared_prefs), long values cut (needs root).
prefs() {
    echo "===== PREFS $1 BEGIN ($(el))"
    adb shell "for f in /data/data/$PKG/shared_prefs/*.xml; do echo \"== \$f\"; cat \"\$f\"; echo; done" 2>&1 \
        | sed -E 's/(.{300}).*/\1 .../' | head -600
    echo "===== PREFS $1 END"
}
# Whole-number settings into the game's PlayerPrefs before it first starts (root): e.g. TutorialComplete=1.
seed() {
    local dir="/data/data/$PKG/shared_prefs" f uid
    f="$dir/$PKG.v2.playerprefs.xml"
    uid=$(adb shell stat -c %u "/data/data/$PKG" | tr -d '\r')
    { echo "<?xml version='1.0' encoding='utf-8' standalone='yes' ?>"; echo "<map>"
      for kv in "$@"; do echo "    <int name=\"${kv%%=*}\" value=\"${kv#*=}\" />"; done
      echo "</map>"; } > /tmp/emu_seed.xml
    adb shell am force-stop "$PKG"                          # nothing of the game's running holds its own copy
    adb shell mkdir -p "$dir"
    adb push /tmp/emu_seed.xml "$f" > /dev/null
    adb shell "chown $uid:$uid $dir $f; chmod 771 $dir; chmod 660 $f; restorecon -R $dir"
    echo "== seeded the game's prefs (owner $uid): $*"
    adb shell "ls -ln $f; grep -c 'int name' $f"
}
launch() {
    echo "== $(el) starting it"
    adb shell monkey -p "$PKG" -c android.intent.category.LAUNCHER 1 > /dev/null
}
# Waits up to $2 s for a button whose name or label matches $1 (grep: \| for or); BPOUT is the last list.
waitui() {
    local until=$(( $(date +%s) + $2 ))
    while [ "$(date +%s)" -lt "$until" ]; do
        bpcall ui
        [ "$BPFRESH" = 1 ] && printf '%s' "$BPOUT" | grep -q -- "$1" && { echo "== $(el) on screen: $1"; return 0; }
        sleep 5
    done
    echo "== $(el) not on screen within $2 s: $1"
    return 1
}
# Screenshots every $2 seconds for $1 seconds, noting if the game stopped.
watch() {
    local until=$(( $(date +%s) + $1 )) pid
    while [ "$(date +%s)" -lt "$until" ] && [ "$(date +%s)" -lt "$END" ]; do
        sleep "$2"
        pid=$(adb shell pidof "$PKG" | tr -d '\r')
        echo "----- $(el) pid=${pid:-none} $(adb shell dumpsys window 2>/dev/null | grep -m1 mCurrentFocus | tr -d '\r' | sed 's/.*u0 //')"
        shot "$(el | tr -d '+')"
    done
}

# Checks: what the trial expects, each one a line "===== CHECK ok|FAIL <what>", the failed ones also a GitHub warning
# on the run's page and all of them listed again at the end (the trial watches; these say what it found wrong).
CHECKS_OK=0
CHECKS_FAILED=()
check() {   # check <0 ok | 1 failed> <what>
    if [ "$1" = 0 ]; then CHECKS_OK=$(( CHECKS_OK + 1 )); echo "===== CHECK ok $2"
    else CHECKS_FAILED+=("$2"); echo "===== CHECK FAIL $2"; echo "::warning title=Emulator check failed::$2"; fi
}
# The game to the background (Home) for $1 seconds and back, as a player switching apps: the game pauses, and coming
# back (online) reconnects and refreshes what it has from its server.
background() {
    adb shell input keyevent KEYCODE_HOME
    echo "== $(el) the game in the background for $1 s"
    sleep "$1"
    adb shell monkey -p "$PKG" -c android.intent.category.LAUNCHER 1 > /dev/null
    echo "== $(el) back"
}
# A check that a line does NOT come into the game's log within $2 seconds (from now: lines already there don't count).
nolog() {
    local before after until
    before=$(adb logcat -d -s Unity:V BowlingPlus:V | grep -c -- "$1")
    until=$(( $(date +%s) + $2 ))
    while [ "$(date +%s)" -lt "$until" ]; do
        after=$(adb logcat -d -s Unity:V BowlingPlus:V | grep -c -- "$1")
        [ "$after" -gt "$before" ] && { check 1 "${3:-no '$1' in the log} (seen $(( after - before )) times)"; return 1; }
        sleep 3
    done
    check 0 "${3:-no '$1' in the log for $2 s}"
}

# One scenario step (its words in w).
step() {
    case "${w[0]}" in
        waitlog) waitlog "${w[1]}" "${w[2]}" ;;
        consent) consent "${w[1]}" ;;
        waitbp)  waitbp "${w[1]}" "${w[2]}" ;;
        sleep)   sleep "${w[1]}" ;;
        shot)    shot "${w[1]}" "${w[2]:-480}" ;;
        tap)     tap "${w[1]}" "${w[2]}" "${w[3]:-}" ;;
        swipe)   swipe "${w[1]}" "${w[2]}" "${w[3]}" "${w[4]}" "${w[5]}" "${w[6]:-}" ;;
        bp)      bp "${w[1]}" "${w[*]:2}" ;;                  # the rest of the line is the argument (labels have spaces)
        watch)   watch "${w[1]}" "${w[2]}" ;;
        prefs)   prefs "${w[1]}" ;;
        seed)    seed "${w[@]:1}" ;;
        launch)  launch ;;
        when)    # when <text> <step...>: the step only if the last BowlingPlus answer has the text (grep, no spaces)
                 if printf '%s' "$BPOUT" | grep -q -- "${w[1]}"; then echo "== $(el) ${w[1]}: ${w[*]:2}"; w=("${w[@]:2}"); step
                 else echo "== $(el) not ${w[1]}: skipped ${w[*]:2}"; fi ;;
        unless)  # unless <text> <step...>: the step only if the last BowlingPlus answer doesn't have the text
                 if printf '%s' "$BPOUT" | grep -q -- "${w[1]}"; then echo "== $(el) ${w[1]}: skipped ${w[*]:2}"
                 else echo "== $(el) not ${w[1]}: ${w[*]:2}"; w=("${w[@]:2}"); step; fi ;;
        waitui)  waitui "${w[1]}" "${w[2]}" ;;
        background) background "${w[1]}" ;;
        nolog)   nolog "${w[1]}" "${w[2]}" "${w[*]:3}" ;;
        expectbp) # expectbp <text> <s> <what...>: a check that Copy debug info has the text within <s> s (asked every 10 s)
                 if waitbp "${w[1]}" "${w[2]}"; then check 0 "${w[*]:3}"; else check 1 "${w[*]:3} (no '${w[1]}' in debug info within ${w[2]} s)"; fi ;;
        expect)  # expect <text> <what...>: a check that the last BowlingPlus answer has the text (grep, no spaces)
                 if printf '%s' "$BPOUT" | grep -q -- "${w[1]}"; then check 0 "${w[*]:2}"; else check 1 "${w[*]:2} (no '${w[1]}' in: $(printf '%s' "$BPOUT" | head -c 200))"; fi ;;
        *)       echo "== unknown scenario step: ${w[*]}" ;;
    esac
}
echo "== scenario: $SCENARIO (the game starts at its launch step)"
while IFS= read -r line <&3 || [ -n "$line" ]; do        # fd 3: adb reads stdin
    line="${line%%#*}"
    read -r -a w <<< "$line"
    [ "${#w[@]}" -eq 0 ] && continue
    [ "$(date +%s)" -ge "$END" ] && { echo "== $(el) out of time at: $line"; break; }
    step
done 3< "$SCENARIO"
echo "== $(el) scenario done"
bp debug
echo "===== CHECKS: $CHECKS_OK ok, ${#CHECKS_FAILED[@]} failed"
for c in "${CHECKS_FAILED[@]}"; do echo "  FAIL $c"; done

echo "===== LOGCAT BEGIN"
adb logcat -d -v brief BowlingPlus:V BowlingPlusTest:I AndroidRuntime:E DEBUG:V libc:F ActivityManager:I \
    ActivityTaskManager:I WindowManager:W lowmemorykiller:V '*:S' \
    | grep -vE "Slow operation|Unable to start service|Unbind failed|crashed service com.google|BPTEST|^I/BowlingPlusTest.*: [^=l]" | tail -300
echo "===== LOGCAT END"
echo "===== UNITY BEGIN"
adb logcat -d -v brief Unity:V '*:S' | tail -200
echo "===== UNITY END"
echo "===== GAME WARNINGS BEGIN"
adb logcat -d -v brief '*:W' | grep -iE "bowling|wannaplay|il2cpp|ndk_trans" | grep -v "crashed service com.google" | tail -150
echo "===== GAME WARNINGS END"
echo "===== CRASHES BEGIN"
adb logcat -d -b crash | tail -150
echo "===== CRASHES END"
