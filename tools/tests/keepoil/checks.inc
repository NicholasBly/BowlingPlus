// Checks for tools/tests/keepoil (included after the live keep-oil decision cut from android/native/Game.cpp).
#include <cstdio>
static int gChecks = 0, gBad = 0;
static void Check(bool ok, const char *what) {
    gChecks++;
    if (!ok) gBad++;
    printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
}
static KeepIn In(bool on, bool practice, bool backup, bool keyChanged, bool shotEnded, bool reoil) {
    KeepIn k;
    k.on = on; k.practice = practice; k.haveBackup = backup; k.keyChanged = keyChanged; k.shotEnded = shotEnded; k.reoil = reoil;
    return k;
}
int main() {
    printf("Don't re-oil:\n");
    Check(KeepOilDecide(In(true, true, false, false, true, false)) == KEEP_SAVE, "the first shot with it on: the worn lane is kept (clean copy saved first)");
    Check(KeepOilDecide(In(true, true, true, false, true, false)) == KEEP_SAVE, "every later shot: kept again");
    Check(KeepOilDecide(In(true, true, true, false, false, false)) == KEEP_NONE, "between shots (a new game included): nothing changes, the game's reset puts the worn lane back");
    Check(KeepOilDecide(In(true, true, true, true, false, false)) == KEEP_RELEASE, "a different pattern picked: the old pattern's clean oil goes back");
    Check(KeepOilDecide(In(true, true, true, true, true, false)) == KEEP_RELEASE, "...even on the frame a shot ends");
    Check(KeepOilDecide(In(true, true, true, false, false, true)) == KEEP_REOIL, "Re-oil now: fresh oil");
    Check(KeepOilDecide(In(true, true, false, false, false, true)) == KEEP_REOIL, "Re-oil now with nothing kept yet: fresh oil anyway (this game's wear goes)");
    Check(KeepOilDecide(In(false, true, true, false, false, false)) == KEEP_RELEASE, "switched off: the clean oil goes back for the next game");
    Check(KeepOilDecide(In(false, true, false, false, true, false)) == KEEP_NONE, "off and nothing kept: nothing to do");
    Check(KeepOilDecide(In(true, false, true, false, false, false)) == KEEP_RELEASE, "keep_leave_practice_restores: leaving Practice puts the clean oil back at once");
    Check(KeepOilDecide(In(true, false, true, false, true, true)) == KEEP_RELEASE, "...whatever else is going on");
    Check(KeepOilDecide(In(true, false, false, false, true, false)) == KEEP_NONE, "outside Practice with nothing kept: never touches the oil");
    printf("the game's own oil push (displacement_percent):\n");
    Check(OwDispZero(true, true) && !OwDispZero(true, false) && !OwDispZero(false, true) && !OwDispZero(false, false),
          "set to 0 only with realistic oil on and in Practice (its replays included); the game's value otherwise");
    printf("the one writer of InventaryData.rpmFactor:\n");
    Check(OwGripWant(true, 1.5f, true, 0.9f) > 1.349f && OwGripWant(true, 1.5f, true, 0.9f) < 1.351f, "RPM boost grip x oily-ball grip");
    Check(OwGripWant(false, 1.5f, true, 0.9f) == 0.9f && OwGripWant(true, 1.5f, false, 0.9f) == 1.5f && OwGripWant(false, 2, false, 0.5f) == 1, "each only while it's active");
    printf("keep oil: %d/%d passed\n", gChecks - gBad, gChecks);
    return gBad ? 1 : 0;
}
