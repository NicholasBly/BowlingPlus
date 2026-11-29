#!/bin/bash
# Emulator trial (.github/workflows/emulator.yml): runs inside the Android emulator job. Installs the patched game
# (android/out/BowlingPlus.apk), starts it, and prints into the job log what it shows: small screenshots (JPEG, base64,
# between "===== SHOT <label> BEGIN/END" lines; tools/emu/shots.py turns a saved log back into pictures) and its logs.
# The game is arm64 only; the x86_64 Android 11 image runs it through its ARM translation, slowly.
#   bash tools/emu/run.sh path/to/BowlingPlus.apk [minutes to watch]
set -u
APK="$1"
MINUTES="${2:-8}"
AAPT=$(ls "$ANDROID_HOME"/build-tools/*/aapt 2>/dev/null | tail -1)
PKG=$("$AAPT" dump badging "$APK" | sed -n "s/^package: name='\([^']*\)'.*/\1/p")
echo "== the game: $PKG ($(du -h "$APK" | cut -f1))"
"$AAPT" dump badging "$APK" | grep -E "^(native-code|sdkVersion|targetSdkVersion|launchable-activity)" || true
echo "== the emulator: Android $(adb shell getprop ro.build.version.release), ABIs $(adb shell getprop ro.product.cpu.abilist)," \
     "ARM translation: $(adb shell getprop ro.dalvik.vm.native.bridge)"

echo "== installing"
if ! adb install -r -g "$APK"; then echo "== install failed"; exit 0; fi
adb logcat -c

# A screenshot, small, into the log.
shot() {
    adb exec-out screencap -p > /tmp/emu_shot.png 2>/dev/null || { echo "(no screenshot)"; return; }
    convert /tmp/emu_shot.png -resize 480x480 -quality 55 /tmp/emu_shot.jpg 2>/dev/null || { echo "(convert failed)"; return; }
    echo "===== SHOT $1 BEGIN"
    base64 -w 100 /tmp/emu_shot.jpg
    echo "===== SHOT $1 END"
}

# Tap at a spot in the screenshots' coordinates (they're scaled to fit 480x480, keeping the shape).
read -r SW SH <<< "$(adb shell wm size | sed -n 's/.*: \([0-9]*\)x\([0-9]*\).*/\1 \2/p' | tail -1)"
echo "== screen ${SW}x${SH}"
tap() {
    local k=$(( SH > SW ? SH : SW ))
    adb shell input tap $(( $1 * k / 480 )) $(( $2 * k / 480 ))
    echo "== tapped $3 ($1,$2)"
}
# Wait for a line in the game's log (up to $2 seconds).
waitlog() {
    local until=$(( $(date +%s) + $2 ))
    while [ "$(date +%s)" -lt "$until" ]; do
        adb logcat -d -s Unity:V BowlingPlus:V | grep -q "$1" && { echo "== seen in the log: $1"; return 0; }
        sleep 3
    done
    echo "== not seen in the log within $2 s: $1"
    return 1
}

echo "== starting it"
adb shell monkey -p "$PKG" -c android.intent.category.LAUNCHER 1 > /dev/null
start=$(date +%s)
# The game's consent dialog (terms and privacy): "agree to all" (the top checkbox), then "continue".
if waitlog "WaitGDRPCallback" 240; then
    sleep 8
    shot consent
    tap 30 183 "agree to all"
    sleep 3
    tap 120 357 "continue"
    sleep 5
    shot after_consent
fi
end=$(( start + MINUTES * 60 ))
relaunched=0
while [ "$(date +%s)" -lt "$end" ]; do
    sleep 15
    t=$(( $(date +%s) - start ))
    pid=$(adb shell pidof "$PKG" | tr -d '\r')
    focus=$(adb shell dumpsys window 2>/dev/null | grep -m1 mCurrentFocus | tr -d '\r')
    echo "----- t+${t}s pid=${pid:-none} ${focus}"
    adb logcat -d -s BowlingPlus:V Unity:V | tail -2
    shot "t${t}"
    if [ -z "$pid" ] && [ "$relaunched" = 0 ]; then        # it stopped: once more, to see if that's every time
        relaunched=1
        echo "== t+${t}s: not running; crash so far:"
        adb logcat -d -b crash | grep -E "Fatal signal|Abort message|>>> " | tail -4
        echo "== starting it again"
        adb shell monkey -p "$PKG" -c android.intent.category.LAUNCHER 1 > /dev/null
    fi
done

echo "===== LOGCAT BEGIN"
adb logcat -d -v brief BowlingPlus:V Unity:V AndroidRuntime:E DEBUG:V libc:F ActivityManager:I ActivityTaskManager:I \
    WindowManager:W lowmemorykiller:V libprocessgroup:I '*:S' | grep -vE "Slow operation|Unable to start service|Unbind failed" | tail -500
echo "===== LOGCAT END"
echo "===== GAME WARNINGS BEGIN"
adb logcat -d -v brief '*:W' | grep -iE "bowling|wannaplay|unity|il2cpp|translation|ndk_trans" | tail -200
echo "===== GAME WARNINGS END"
echo "===== CRASHES BEGIN"
adb logcat -d -b crash | tail -150
echo "===== CRASHES END"
