// Keep board and camera stays put (tools/tests/shotkeep/run.py): src/ShotKeep.h, driven the way the game (1.907)
// goes through a shot. GameParams._playerLocation is START_POS (3) while you set up (the Quick bar shows), THROWING (4)
// from the moment your finger goes down (the Quick bar hides), ON_PINDECK (5) at the pins, then the top screen or the
// ball return and START_POS again. The shoes (DragManager) drift sideways on the walk-up, and the game puts them at its
// own spot for the next shot (RunPsycsTest.ResetDragger: where your swipe crossed the start line), in one jump,
// before or after it's back at START_POS. Your own dragging moves them a bit every frame or two.
// 1.8.1's first try waited for the walk-up (MoveUntilPosition.startMoving) and never saw a throw on a device; nothing
// here has a walk-up flag.
#include "ShotKeep.h"
#include <cmath>
#include <cstdio>

static int gChecks = 0, gBad = 0;
static void Check(bool ok, const char *what) {
    gChecks++;
    if (!ok) gBad++;
    printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
}

enum { UPPER = 0, RETURNER = 1, START = BP_SHOT_LOC_START, THROW = BP_SHOT_LOC_THROW, PINDECK = BP_SHOT_LOC_PINDECK,
       REPLAYER = BP_SHOT_LOC_REPLAYER };
static const float LINE = -1.2f;                                    // the start line's y

struct Sim {
    BPShotState st;
    BPShotIn in;
    int freezes = 0, unfreezes = 0, sets = 0;
    void frames(int n) {
        for (int i = 0; i < n; i++) {
            BPShotOut o = BPShotStep(st, in);
            if (o.freeze) freezes++;
            if (o.unfreeze) unfreezes++;
            if (o.setX) { sets++; in.x = o.x; }                      // the game's set_Position takes it
        }
    }
    void setup(float x) { in.loc = START; in.ballInHand = true; in.x = x; in.y = LINE; frames(30); }
};

// One throw from where the shoes are: finger down, the walk-up drifting by drift, let go, the pins, then the game
// puts the shoes at nextX: before it's back at START_POS, or (after) once it's there, coming from the foul line.
static void Throw(Sim &s, float drift, float nextX, bool after = false) {
    s.in.loc = THROW;                                               // finger down
    s.frames(20);
    for (int i = 0; i < 40; i++) { s.in.x += drift / 40; s.in.y += 0.03f; s.frames(1); }   // finger up: the walk-up
    s.in.ballInHand = false;                                        // let go at the foul line
    s.frames(60);
    s.in.loc = PINDECK;
    s.frames(60);
    s.in.loc = UPPER;
    if (!after) { s.in.x = nextX; s.in.y = LINE; }                  // ResetDragger
    s.frames(60);
    s.in.ballInHand = true;
    s.in.loc = START;
    if (after) { s.frames(10); s.in.x = nextX; s.in.y = LINE; }
    s.frames(40);
}

int main() {
    const float b37 = 0.43f, drifted = 0.47f;                       // board 37, a few boards further right
    {
        Sim s; s.in.keepBoard = true;
        s.setup(b37);
        s.in.loc = THROW; s.frames(1);
        Check(s.st.starts == 1 && s.st.haveSpot && fabsf(s.st.spotX - b37) < 1e-6f,
              "the moment your finger goes down (the Quick bar hides), the spot you're standing on is kept");
        s.frames(19);
        for (int i = 0; i < 40; i++) { s.in.x += 0.001f; s.in.y += 0.03f; s.frames(1); }
        Check(fabsf(s.st.spotX - b37) < 1e-6f, "...the walk-up drifting the shoes doesn't change it");
    }
    {
        Sim s; s.in.keepBoard = true;
        s.setup(b37);
        Throw(s, 0.04f, drifted);
        Check(s.sets == 1 && fabsf(s.in.x - b37) < 1e-6f, "keep board: the next shot starts on the board you started this one from");
        Check(s.freezes == 0 && s.unfreezes == 0, "camera option off: the camera's left alone");
        Throw(s, 0.04f, drifted);
        Throw(s, 0.04f, drifted);
        Check(s.sets == 3 && fabsf(s.in.x - b37) < 1e-6f, "...and every shot after (no creeping a board per throw)");
    }
    {
        Sim s; s.in.keepBoard = true;
        s.setup(b37);
        Throw(s, 0.04f, drifted, true);
        Check(fabsf(s.in.x - b37) < 1e-6f, "the game puts the shoes back only once you're at the start again: still your board");
    }
    {
        Sim s; s.in.keepBoard = true;
        s.setup(b37);
        Throw(s, 0.04f, drifted);
        s.frames(5); s.in.x = 0.10f; s.frames(40);                  // the game moves them again (in one jump)
        Check(fabsf(s.in.x - b37) < 1e-6f, "the game moving the shoes again a moment later: back on your board");
    }
    {
        Sim s; s.in.keepBoard = false;
        s.setup(b37);
        Throw(s, 0.04f, drifted);
        Check(s.sets == 0 && fabsf(s.in.x - drifted) < 1e-6f, "keep board off: the game's spot stays");
    }
    {
        Sim s; s.in.keepBoard = true;
        s.setup(b37);
        Throw(s, 0.04f, b37);
        Check(s.sets == 0, "the game already put you back on your board: nothing to do");
    }
    {
        Sim s; s.in.keepBoard = true;
        s.setup(b37);
        Throw(s, 0.04f, drifted);
        s.in.dragging = true;
        for (int i = 0; i < 26; i++) { s.in.x -= 0.005f; s.frames(1); }   // you drag to 0.30
        s.in.dragging = false;
        s.frames(200);
        Check(fabsf(s.in.x - 0.30f) < 1e-4f, "you drag the shoes (the game's dragging flag): your new spot stays");
        Throw(s, 0.04f, 0.34f);
        Check(fabsf(s.in.x - 0.30f) < 1e-4f, "...and the shot after starts there too");
    }
    {
        Sim s; s.in.keepBoard = true;
        s.setup(b37);
        Throw(s, 0.04f, drifted);
        for (int i = 0; i < 52; i++) { if (i % 2 == 0) s.in.x -= 0.005f; s.frames(1); }   // a drag, no flag, every other frame
        s.frames(200);
        Check(fabsf(s.in.x - 0.30f) < 1e-4f, "you drag the shoes and the flag doesn't show it: a finger's steady moves aren't undone");
        Throw(s, 0.04f, 0.34f);
        Check(fabsf(s.in.x - 0.30f) < 1e-4f, "...and the shot after starts there too");
    }
    {
        Sim s; s.in.keepBoard = true;
        s.setup(b37);                                               // no throw yet
        s.in.loc = RETURNER; s.frames(30);                          // a ball switch: the game re-places the shoes
        s.in.x = drifted; s.frames(10);
        s.in.loc = START; s.frames(40);
        Check(s.sets == 1 && fabsf(s.in.x - b37) < 1e-6f, "a ball switch moving the shoes: back on your board");
    }
    {
        Sim s; s.in.keepBoard = true;
        s.setup(b37);
        Throw(s, 0.04f, b37 + 1.6f);                                // the next lane over
        Check(s.sets == 0 && s.st.drops == 1, "the shoes moved a whole lane (a lane change): left alone");
        s.in.loc = RETURNER; s.frames(10); s.in.x = b37 + 1.7f; s.frames(10); s.in.loc = START; s.frames(40);
        Check(fabsf(s.in.x - (b37 + 1.6f)) < 1e-5f, "...and that lane's spot is the one kept from then on");
    }
    {
        Sim s; s.in.keepBoard = true; s.in.camStill = true;
        s.setup(b37);
        s.in.loc = THROW; s.frames(20);                             // finger down, then picked up again: no throw
        s.in.loc = START; s.frames(40);
        Check(s.sets == 0 && s.freezes == 0 && s.st.releases == 0, "finger down and back without throwing: nothing happens");
    }
    {
        Sim s; s.in.keepBoard = true;
        s.setup(b37);
        Throw(s, 0.04f, drifted);
        s.in.keepBoard = false;
        Throw(s, 0.04f, drifted);
        Check(s.sets == 1 && fabsf(s.in.x - drifted) < 1e-6f, "keep board switched off: the next shot's the game's again");
    }
    {
        Sim s; s.in.camStill = true;
        s.setup(b37);
        Check(s.freezes == 0, "camera: left alone while you set up");
        s.in.loc = THROW; s.frames(20);
        for (int i = 0; i < 40; i++) { s.in.y += 0.03f; s.frames(1); }
        Check(s.freezes == 0, "camera: not frozen before the ball leaves your hand (it comes to the line with you)");
        s.in.ballInHand = false; s.frames(1);
        Check(s.freezes == 1 && s.st.frozen && s.st.releases == 1, "camera: frozen the moment the ball leaves your hand");
        s.frames(200); s.in.loc = PINDECK; s.frames(200);
        Check(s.unfreezes == 0, "...for the whole roll and the pins");
        s.in.loc = UPPER; s.frames(1);
        Check(s.unfreezes == 1 && !s.st.frozen, "...and free again once the shot's over");
        s.in.ballInHand = true; s.in.loc = START; s.frames(30);
        Check(s.freezes == 1, "...not again until the next throw");
    }
    {
        Sim s; s.in.camStill = true;
        s.setup(b37);
        s.in.loc = THROW; s.frames(5); s.in.ballInHand = false; s.frames(2);
        s.in.camStill = false; s.frames(1);
        Check(s.unfreezes == 1 && !s.st.frozen, "switching the camera option off mid-roll frees it at once");
    }
    {
        Sim s; s.in.camStill = true;
        s.setup(b37);
        s.in.loc = THROW; s.frames(5); s.in.ballInHand = false; s.frames(2);
        s.in.loc = REPLAYER; s.frames(1);
        Check(s.unfreezes == 1 && !s.st.frozen, "the replayer opening mid-roll frees it");
    }
    {
        Sim s; s.in.camStill = true;
        s.setup(b37);
        s.in.loc = THROW; s.frames(5); s.in.ballInHand = false;
        s.frames(BP_SHOT_TIMEOUT + 50);                             // stuck in THROWING
        Check(s.unfreezes == 1 && s.freezes == 1 && !s.st.frozen, "a throw that never ends: after a while the camera's freed (and stays free)");
    }
    {
        Sim s; s.in.keepBoard = true;
        s.setup(b37);
        s.in.loc = THROW; s.frames(20);
        s.in.havePos = false;                                       // the shoes can't be read for a while
        s.in.ballInHand = false; s.frames(100); s.in.loc = UPPER; s.frames(50);
        s.in.havePos = true; s.in.x = drifted; s.in.loc = START; s.in.ballInHand = true; s.frames(40);
        Check(fabsf(s.in.x - b37) < 1e-6f, "frames where the shoes can't be read are skipped, the spot stays");
    }
    printf("shot keep: %d/%d passed\n", gChecks - gBad, gChecks);
    return gBad ? 1 : 0;
}
