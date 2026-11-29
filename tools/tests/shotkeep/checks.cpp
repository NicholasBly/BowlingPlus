// Keep board and camera stays put (tools/tests/shotkeep/run.py): src/ShotKeep.h, driven the way the game (1.907,
// decompiled) moves things: the shoes (DragManager) stand still while you aim, walk forward and drift sideways from
// the moment your finger lifts (MoveUntilPosition), the ball leaves your hand at the foul line, the game puts the shoes
// at its own spot for the next shot (RunPsycsTest.ResetDragger, from where your swipe line crossed the start line),
// and the ball comes back to your hand.
#include "ShotKeep.h"
#include <cmath>
#include <cstdio>

static int gChecks = 0, gBad = 0;
static void Check(bool ok, const char *what) {
    gChecks++;
    if (!ok) gBad++;
    printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
}

struct Sim {
    BPShotState st;
    BPShotIn in;
    int freezes = 0, unfreezes = 0, sets = 0;
    float setX = 0;
    void frames(int n) {
        for (int i = 0; i < n; i++) {
            BPShotOut o = BPShotStep(st, in);
            if (o.freeze) freezes++;
            if (o.unfreeze) unfreezes++;
            if (o.setX) { sets++; setX = o.x; in.x = o.x; }        // the game's set_Position takes it
        }
    }
};

// One throw: aim at x for a while, walk drifting by drift, let go, roll, the game re-places the shoes at nextX, back.
static void Throw(Sim &s, float x, float drift, float nextX, bool dragAtTheEnd = false) {
    s.in.walking = false; s.in.ballInHand = true; s.in.x = x; s.in.y = -1.2f;
    s.frames(30);                                                   // aiming
    s.in.walking = true;
    for (int i = 0; i < 40; i++) { s.in.x += drift / 40; s.in.y += 0.03f; s.frames(1); }   // the walk-up
    s.in.ballInHand = false;                                        // let go at the foul line
    s.frames(5);
    s.in.walking = false;
    s.frames(60);                                                   // rolling
    s.in.x = nextX; s.in.y = -1.2f;                                 // ResetDragger
    s.frames(120);                                                  // pins, the pinsetter
    s.in.ballInHand = true;                                         // the next ball in your hand
    if (dragAtTheEnd) { s.in.dragging = true; s.in.x += 0.05f; s.frames(3); s.in.dragging = false; }
    s.frames(40);
}

int main() {
    const float b37 = 0.43f, drifted = 0.47f;                       // board 37, a few boards further right
    {
        Sim s; s.in.keepBoard = true; s.in.camStill = false;
        Throw(s, b37, 0.04f, drifted);
        Check(s.sets == 1 && fabsf(s.in.x - b37) < 1e-6f, "keep board: the next shot starts on the board you started this one from");
        Check(s.freezes == 0 && s.unfreezes == 0, "camera option off: the camera's left alone");
        Throw(s, s.in.x, 0.04f, drifted);
        Check(s.sets == 2 && fabsf(s.in.x - b37) < 1e-6f, "...and again (no creeping a board per throw)");
    }
    {
        Sim s; s.in.keepBoard = false;
        Throw(s, b37, 0.04f, drifted);
        Check(s.sets == 0 && fabsf(s.in.x - drifted) < 1e-6f, "keep board off: the game's spot stays");
    }
    {
        Sim s; s.in.keepBoard = true;
        Throw(s, b37, 0.04f, b37);
        Check(s.sets == 0, "the game already put you back on your board: nothing to do");
    }
    {
        Sim s; s.in.keepBoard = true;
        Throw(s, b37, 0.04f, drifted, true);
        Check(s.sets == 0 || fabsf(s.in.x - (drifted + 0.05f)) < 1e-6f, "you drag the shoes after the throw: your new spot wins");
    }
    {
        Sim s; s.in.keepBoard = true;
        Throw(s, b37, 0.04f, drifted);
        s.in.x = 0.10f; s.frames(20);                               // the game moves them again (a ball switch, its own
        Check(fabsf(s.in.x - b37) < 1e-6f, "the game moving the shoes again soon after: back on your board");   // saved spot)
    }
    {
        Sim s; s.in.camStill = true;
        s.in.walking = false; s.in.ballInHand = true; s.in.x = b37; s.frames(10);
        s.in.walking = true; s.frames(20);
        Check(s.freezes == 0, "camera: not frozen during the walk-up (it follows you to the line as usual)");
        s.in.ballInHand = false; s.frames(2);
        Check(s.freezes == 1 && s.st.frozen, "camera: frozen the moment the ball leaves your hand");
        s.in.walking = false; s.frames(200);
        Check(s.unfreezes == 0, "...for the whole roll");
        s.in.ballInHand = true; s.frames(2);
        Check(s.unfreezes == 1 && !s.st.frozen, "...and free again when the next ball is in your hand");
    }
    {
        Sim s; s.in.camStill = true;
        s.in.walking = true; s.frames(5); s.in.ballInHand = false; s.frames(2);
        s.in.camStill = false; s.frames(1);
        Check(s.unfreezes == 1 && !s.st.frozen, "switching the camera option off mid-throw frees it at once");
    }
    {
        Sim s; s.in.camStill = true; s.in.keepBoard = true;
        s.in.walking = true; s.frames(5); s.in.ballInHand = false; s.frames(2);
        s.in.walking = false;                                       // the walk-up ends at the line
        s.frames(BP_SHOT_TIMEOUT + 5);                              // the ball never comes back (left the lane)
        Check(s.unfreezes == 1 && !s.st.frozen && s.sets == 0 && s.st.phase == BP_SHOT_AIM, "a throw that never ends: after a while the camera's freed and nothing's moved");
    }
    printf("shot keep: %d/%d passed\n", gChecks - gBad, gChecks);
    return gBad ? 1 : 0;
}
