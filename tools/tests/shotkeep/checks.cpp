// Keep board and camera stays put (tools/tests/shotkeep/run.py): src/ShotKeep.h, driven the way the game (1.907,
// decompiled) goes through a shot. GameParams._playerLocation is START_POS (3) while you set up. Your finger going
// down on the ball (or the shoes) sets the static DragManager.dragging (OnBeginDrag), the swipe can move the shoes
// (OnDrag -> UpdateWithRange), and your finger lifting clears it (OnEndDrag -> ReleaseBall, only at START_POS), which
// for a throw is when the location turns THROWING (4); ON_PINDECK (5) at the pins, then the top screen or the ball
// return and START_POS again. The walk-up drifts the shoes too, and the game puts them at its own spot for the next
// shot (RunPsycsTest.ResetDragger: where your swipe crossed the start line), in one jump, before or after it's back at
// START_POS.
// 1.8.1's first device build waited for the walk-up (MoveUntilPosition.startMoving) and never saw a throw; the second
// kept the spot from the moment the location left START_POS, which is your finger lifting, after the swipe had moved
// the shoes, so it kept the game's spot.
#include <map>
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
    int freezes = 0, unfreezes = 0, sets = 0, saves = 0, savesInWait = 0;
    std::map<int, float> game;                                      // the game's own saved spots (PositionSave)
    void frames(int n) {
        for (int i = 0; i < n; i++) {
            bool waiting = st.stay == BP_SHOT_WAIT;
            BPShotOut o = BPShotStep(st, in);
            if (o.freeze) freezes++;
            if (o.unfreeze) unfreezes++;
            if (o.setX) { sets++; in.x = o.x; }                      // the game's set_Position takes it
            if (o.save) { saves++; game[in.ball] = o.saveX; if (waiting) savesInWait++; }   // AddSavedPosition
        }
    }
    // Pick a ball where the game puts the shoes on its own saved spot for it (or old, if it has none of ours).
    void pickSaved(int ball, float old) { auto it = game.find(ball); pick(ball, it != game.end() ? it->second : old); }
    void setup(float x) { in.loc = START; in.ballInHand = true; in.x = x; in.y = LINE; frames(30); }
    // Pick a ball at the rack (RunPsycsTest.ChooseBall, only from the ball return): the game puts the shoes at that
    // ball's own saved spot (ResetDragger, PositionSave is per ball), then you're at START_POS with it.
    void pick(int ball, float gameX) {
        in.loc = RETURNER; frames(30);
        in.ball = ball; in.x = gameX; in.y = LINE; frames(1);
        in.loc = START; frames(40);
    }
};

// One throw from where the shoes are: finger down, the swipe moving the shoes by swipe, finger up (the throw), the
// walk-up drifting by drift, let go, the pins, then the game puts the shoes at nextX: before it's back at START_POS,
// or (after) once it's there, coming from the foul line.
static void Throw(Sim &s, float swipe, float drift, float nextX, bool after = false) {
    s.in.dragging = true;                                           // finger down
    for (int i = 0; i < 20; i++) { s.in.x += swipe / 20; s.frames(1); }
    s.in.dragging = false;                                          // finger up: ReleaseBall, the throw
    s.in.loc = THROW;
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

// The game's save and keep board's spot for a ball must not drift apart: the game puts the shoes on its own saved
// spot when you pick a ball (ResetDragger), and keep board putting them on another one a moment later is a jump you
// see (shoes and camera). The game saves only after a throw (endThrought); keep board learns your spot also when you
// move and go back to the rack without throwing, and puts the shoes back after a pick. So, settled at the start, the
// spot the shoes are on is saved into the game's save too (PositionSave.AddSavedPosition, as endThrought does).
static void SaveChecks() {
    const float b15 = 0.20f, b19 = 0.31f, b12 = 0.12f;
    {
        Sim s; s.in.keepBoard = true;
        s.game[7] = b19;                                            // the game's save for this ball: an old 19
        s.pick(7, b19); s.in.dragging = true; s.frames(3);          // you move to 15 (no throw)
        for (int i = 0; i < 20; i++) { s.in.x += (b15 - b19) / 20; s.frames(1); }
        s.in.dragging = false; s.frames(20);
        Check(s.game[7] > b15 - 1e-6f && s.game[7] < b15 + 1e-6f,
              "save: you move and stop (no throw): the game's own save for the ball is your new board");
        int sets = s.sets;
        s.pickSaved(7, b19);
        Check(s.sets == sets && fabsf(s.in.x - b15) < 1e-6f,
              "...so picking it again the game puts you on it itself: nothing moved after (no jump)");
    }
    {
        Sim s; s.in.keepBoard = true; s.in.ball = 0;
        s.setup(b15);                                               // ball 0 at 15 (keep board's spot)
        s.in.loc = RETURNER; s.frames(30);
        s.game[0] = b19;                                            // the game's save says 19 (from before)
        s.pickSaved(0, b19);
        Check(s.sets == 1 && fabsf(s.in.x - b15) < 1e-6f, "save: the game's save out of step: put back on 15 once");
        Check(s.savesInWait == 0, "...and the game's spot (19) is never saved while waiting to put the shoes back");
        Check(fabsf(s.game[0] - b15) < 1e-6f, "...then 15 is saved into the game's save");
        s.pickSaved(0, b19); s.pickSaved(0, b19);
        Check(s.sets == 1, "...so the next picks land on 15 straight away (the video: 19 then 15 every pick)");
    }
    {
        Sim s; s.in.keepBoard = true; s.in.ball = 0;
        s.setup(b15);
        int saves = s.saves;
        s.frames(300);
        Check(s.saves == saves, "save: standing still, it's saved once, not every frame");
        s.in.dragging = true; for (int i = 0; i < 10; i++) { s.in.x -= 0.008f; s.frames(1); }
        Check(s.saves == saves, "...nor while your finger's moving the shoes");
        s.in.dragging = false; s.frames(20);
        Check(s.saves == saves + 1 && fabsf(s.game[0] - s.in.x) < 1e-6f, "...and once more where you stop");
    }
    {
        Sim s; s.in.keepBoard = false; s.in.ball = 0;
        s.game[0] = b19;
        s.setup(b12); s.frames(40);
        Check(s.saves == 0 && fabsf(s.game[0] - b19) < 1e-6f, "save: keep board off: the game's save is left alone");
    }
    {
        Sim s; s.in.keepBoard = true; s.in.shown = false;
        s.setup(b12); s.frames(40);
        Check(s.saves == 0, "save: shoes not showing: nothing saved");
    }
}

int main() {
    SaveChecks();
    const float b37 = 0.43f, drifted = 0.47f;                       // board 37, a few boards further right
    {
        Sim s; s.in.keepBoard = true;
        s.setup(b37);
        s.in.dragging = true;                                       // finger down: the Quick bar hides
        for (int i = 0; i < 20; i++) { s.in.x += 0.001f; s.frames(1); }   // the swipe moves the shoes
        s.in.dragging = false; s.in.loc = THROW; s.frames(1);       // finger up: the throw
        Check(s.st.starts == 1 && s.st.haveSpot && fabsf(s.st.spotX - b37) < 1e-6f,
              "the spot is where you stood the moment your finger went down, though the swipe moved the shoes");
        for (int i = 0; i < 40; i++) { s.in.x += 0.001f; s.in.y += 0.03f; s.frames(1); }
        Check(fabsf(s.st.spotX - b37) < 1e-6f, "...the walk-up drifting them doesn't change it either");
    }
    {
        Sim s; s.in.keepBoard = true;
        s.setup(b37);
        Throw(s, 0.02f, 0.04f, drifted);
        Check(s.sets == 1 && fabsf(s.in.x - b37) < 1e-6f, "keep board: the next shot starts on the board you started this one from");
        Check(s.freezes == 0 && s.unfreezes == 0, "camera option off: the camera's left alone");
        Throw(s, 0.02f, 0.04f, drifted);
        Throw(s, 0.02f, 0.04f, drifted);
        Check(s.sets == 3 && fabsf(s.in.x - b37) < 1e-6f, "...and every shot after (no creeping a board per throw)");
    }
    {
        Sim s; s.in.keepBoard = true;
        s.setup(b37);
        Throw(s, 0.02f, 0.04f, drifted, true);
        Check(fabsf(s.in.x - b37) < 1e-6f, "the game puts the shoes back only once you're at the start again: still your board");
    }
    {
        Sim s; s.in.keepBoard = true;
        s.setup(b37);
        Throw(s, 0.02f, 0.04f, drifted);
        s.frames(5); s.in.x = 0.10f; s.frames(40);                  // the game moves them again (in one jump)
        Check(fabsf(s.in.x - b37) < 1e-6f, "the game moving the shoes again a moment later: back on your board");
    }
    {
        Sim s; s.in.keepBoard = false;
        s.setup(b37);
        Throw(s, 0.02f, 0.04f, drifted);
        Check(s.sets == 0 && fabsf(s.in.x - drifted) < 1e-6f, "keep board off: the game's spot stays");
    }
    {
        // Seamless: RunPsycsTest.endThrought saves positionStart as the ball's spot (PositionSave.AddSavedPosition), and
        // the game puts the shoes on that spot itself next time. So once the ball has left your hand, positionStart.x
        // is your spot, until the pins (endThrought has saved it by ON_PINDECK).
        Sim s; s.in.keepBoard = true;
        s.setup(b37);
        int writes = 0, early = 0, late = 0;
        float wrote = 0;
        auto run = [&](int n) {
            for (int i = 0; i < n; i++) {
                BPShotOut o = BPShotStep(s.st, s.in);
                if (o.writeStart) { writes++; wrote = o.startX; if (s.in.ballInHand) early++; if (s.in.loc != THROW) late++; }
            }
        };
        s.in.dragging = true; for (int i = 0; i < 20; i++) { s.in.x += 0.001f; run(1); }
        s.in.dragging = false; s.in.loc = THROW;
        for (int i = 0; i < 40; i++) { s.in.x += 0.001f; s.in.y += 0.03f; run(1); }
        Check(writes == 0, "seamless: the game's start spot isn't touched before the ball leaves your hand");
        s.in.ballInHand = false; run(60);
        Check(writes > 0 && early == 0 && fabsf(wrote - b37) < 1e-6f,
              "seamless: once it's rolling, the game's start spot is your board, for the game to save");
        int before = writes;
        s.in.loc = PINDECK; run(30); s.in.loc = UPPER; run(30);
        Check(writes == before && late == 0, "...and left alone from the pins on (the game has saved it)");
        s.in.x = b37; s.in.y = LINE; s.in.ballInHand = true; s.in.loc = START; run(40);
        Check(s.st.sets == 0, "...so when the game puts the shoes on its saved spot (yours), there's nothing to move");
    }
    {
        Sim s; s.in.keepBoard = false;
        s.setup(b37);
        int writes = 0;
        s.in.dragging = true; s.frames(5); s.in.dragging = false; s.in.loc = THROW; s.frames(5);
        s.in.ballInHand = false;
        for (int i = 0; i < 30; i++) if (BPShotStep(s.st, s.in).writeStart) writes++;
        Check(writes == 0, "seamless: keep board off (or not Practice): the game's start spot is left alone");
    }
    {
        Sim s; s.in.keepBoard = true;
        s.setup(b37);
        Throw(s, 0.02f, 0.04f, b37);
        Check(s.sets == 0, "the game already put you back on your board: nothing to do");
    }
    {
        Sim s; s.in.keepBoard = true;
        s.setup(b37);
        Throw(s, 0.02f, 0.04f, drifted);
        s.in.dragging = true;
        for (int i = 0; i < 26; i++) { s.in.x -= 0.005f; s.frames(1); }   // you drag the shoes to 0.30
        s.in.dragging = false;                                      // finger up, no throw: still START_POS
        s.frames(200);
        Check(fabsf(s.in.x - 0.30f) < 1e-4f, "you drag the shoes to a new board: they stay where you put them");
        Throw(s, 0.02f, 0.04f, 0.34f);
        Check(fabsf(s.in.x - 0.30f) < 1e-4f, "...and the shot after starts there too");
    }
    {
        Sim s; s.in.keepBoard = true;
        s.setup(b37);
        Throw(s, 0.02f, 0.04f, drifted);
        s.in.dragging = true; s.frames(5); s.in.dragging = false; s.frames(5);   // a tap on the ball, no throw
        s.in.x = 0.10f; s.frames(40);                               // then the game moves them (one jump)
        Check(fabsf(s.in.x - b37) < 1e-6f, "a tap that doesn't throw doesn't stop the game's moves being undone");
    }
    {
        Sim s; s.in.keepBoard = true;
        s.setup(b37);                                               // no throw yet
        s.pick(-1, drifted);                                        // the same ball again: the game re-places the shoes
        Check(s.sets == 1 && fabsf(s.in.x - b37) < 1e-6f, "picking the same ball again at the rack: back on your board");
    }
    {
        Sim s; s.in.keepBoard = true; s.in.ball = 1;
        s.setup(b37);
        Throw(s, 0.02f, 0.04f, drifted);                            // ball 1 from board 37
        Check(fabsf(s.in.x - b37) < 1e-6f, "balls: ball 1 back on its board");
        s.pick(2, 0.10f);                                           // ball 2: the game's own spot for it
        Check(s.sets == 1 && fabsf(s.in.x - 0.10f) < 1e-6f, "another ball: its own spot (the game's) stays, not ball 1's");
        Throw(s, 0.02f, 0.04f, 0.14f);                              // ball 2 from 0.10
        Check(fabsf(s.in.x - 0.10f) < 1e-6f, "...and once it's thrown, it keeps its own board");
        s.pick(1, drifted);                                         // back to ball 1, the game at its drifted spot
        Check(fabsf(s.in.x - b37) < 1e-6f, "back to ball 1: its board again");
        s.pick(2, 0.14f);
        Check(fabsf(s.in.x - 0.10f) < 1e-6f, "back to ball 2: its board again");
    }
    {
        Sim s; s.in.keepBoard = true; s.in.ball = 1;
        s.setup(b37);
        Throw(s, 0.02f, 0.04f, drifted);
        s.in.loc = RETURNER; s.frames(30);
        s.in.ball = -1; s.in.x = drifted; s.in.loc = START; s.frames(3);   // the ball in hand not known yet
        s.in.ball = 1; s.frames(40);
        Check(fabsf(s.in.x - b37) < 1e-6f, "the ball in your hand known only a moment after you're at the start: still its board");
    }
    {
        Sim s; s.in.keepBoard = true;
        s.setup(b37);
        Throw(s, 0.02f, 0.04f, drifted);
        s.in.shown = false;                                         // the shoes (hands, ball) aren't showing
        s.pick(-1, drifted);
        Check(s.sets == 1 && fabsf(s.in.x - drifted) < 1e-6f, "the shoes not showing: they're not moved");
        s.in.shown = true; s.frames(20);
        Check(s.sets == 2 && fabsf(s.in.x - b37) < 1e-6f, "...and once they show, back on your board");
    }
    {
        Sim s; s.in.keepBoard = true;
        s.setup(b37);
        Throw(s, 0.02f, 0.04f, b37 + 1.6f);                                // the next lane over
        Check(s.sets == 0 && s.st.drops == 1, "the shoes moved a whole lane (a lane change): left alone");
        s.in.loc = RETURNER; s.frames(10); s.in.x = b37 + 1.7f; s.frames(10); s.in.loc = START; s.frames(40);
        Check(fabsf(s.in.x - (b37 + 1.6f)) < 1e-5f, "...and that lane's spot is the one kept from then on");
    }
    {
        Sim s; s.in.keepBoard = true; s.in.camStill = true;
        s.setup(b37);
        s.in.dragging = true; s.frames(20); s.in.dragging = false;  // finger down and up without throwing
        s.frames(40);
        Check(s.sets == 0 && s.freezes == 0 && s.st.releases == 0 && s.st.starts == 0, "finger down and up without throwing: nothing happens");
    }
    {
        Sim s; s.in.keepBoard = true;
        s.setup(b37);
        Throw(s, 0.02f, 0.04f, drifted);
        s.in.keepBoard = false;
        Throw(s, 0.02f, 0.04f, drifted);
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
        // The end of a shot (RunPsycsTest.Update_2): the game plays its camera clip "toScreenBackwards" (from the pin view,
        // where the follow camera ends, back up the lane) and goes to the top screen in the same frame. After a frozen
        // shot that's a jump to the pins and a trip back (seen at the end of a game): snap it to its end, as ChangeBall does.
        Sim s; s.in.camStill = true;
        s.setup(b37);
        int snaps = 0;
        auto run = [&](int n) { for (int i = 0; i < n; i++) if (BPShotStep(s.st, s.in).snapBack) snaps++; };
        s.in.loc = THROW; run(5); s.in.ballInHand = false; run(50); s.in.loc = PINDECK; run(50);
        Check(snaps == 0, "camera: no snapping during the shot");
        Check(!BPHoldTripBack(s.st, s.in, 3.0f), "camera: the trip back isn't touched while the pinsetter countdown runs");
        Check(BPHoldTripBack(s.st, s.in, 0.04f) && BPHoldTripBack(s.st, s.in, 0.01f),
              "...but just before it ends (or a tap / skip has cut it to 0.01 s) it's started at its end, so the game's Play "
              "doesn't start it over from the pins");
        Check(BPHoldTripBack(s.st, s.in, -0.2f), "...and when the countdown's run out but the game's held up (a menu open, a "
              "finger down), until it moves on");
        s.in.loc = UPPER; run(1);
        Check(snaps == 1, "camera: the shot over (pins -> top screen): the game's trip back is snapped to its end");
        run(30); s.in.ballInHand = true; s.in.loc = START; run(10);
        Check(snaps == 1, "...once");
        s.in.camStill = false;
        s.in.loc = THROW; run(5); s.in.ballInHand = false; run(5); s.in.loc = PINDECK; run(5);
        Check(!BPHoldTripBack(s.st, s.in, 0.01f), "...and the option off: the trip back's left alone");
        s.in.loc = UPPER; run(2);
        Check(snaps == 1, "...not snapped either");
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
        s.in.dragging = true; s.frames(10); s.in.dragging = false; s.in.loc = THROW; s.frames(10);
        s.in.havePos = false;                                       // the shoes can't be read for a while
        s.in.ballInHand = false; s.frames(100); s.in.loc = UPPER; s.frames(50);
        s.in.havePos = true; s.in.x = drifted; s.in.loc = START; s.in.ballInHand = true; s.frames(40);
        Check(fabsf(s.in.x - b37) < 1e-6f, "frames where the shoes can't be read are skipped, the spot stays");
    }
    {
        // Skip the pinsetter (auto advance): RunPsycsTest.endThrought counts the pins, turns the location ON_PINDECK and
        // starts curTime2ShowMenu; the game's tap to skip cuts that to 0.01 s.
        Sim s; s.in.autoAdvance = true;
        s.setup(b37);
        int skips = 0;
        auto run = [&](int n) { for (int i = 0; i < n; i++) if (BPShotStep(s.st, s.in).skip) skips++; };
        s.in.dragging = true; run(5); s.in.dragging = false; s.in.loc = THROW; run(20);
        s.in.ballInHand = false; run(100);
        Check(skips == 0, "skip the pinsetter: nothing while the ball's rolling");
        s.in.loc = PINDECK; s.in.countdown = 0; run(1);
        Check(skips == 0, "...nor before the game's countdown has started");
        s.in.countdown = 3.0f; run(1);
        Check(skips == 1, "...skipped the moment the pins are counted and the countdown starts");
        s.in.countdown = 0.01f; run(30);
        Check(skips == 1, "...once a shot");
        s.in.loc = UPPER; s.in.countdown = 0; run(5); s.in.loc = START; s.in.ballInHand = true; run(5);
        s.in.dragging = true; run(5); s.in.dragging = false; s.in.loc = THROW; run(5); s.in.ballInHand = false; run(5);
        s.in.loc = PINDECK; s.in.countdown = 3.0f; run(2);
        Check(skips == 2 && s.st.autoSkips == 2, "...and again the next shot");
        s.in.autoAdvance = false; s.in.loc = UPPER; run(2); s.in.loc = PINDECK; run(2);
        Check(skips == 2, "...off: the pinsetter runs as the game has it");
    }
    // Replay sound: the game's replayer turns a replay's sound off on pause and on only from the start of a replay.
    Check(BPReplaySoundBack(REPLAYER, true, false), "replay sound: a replay playing again after a pause gets its sound back");
    Check(!BPReplaySoundBack(REPLAYER, false, false), "...not while it's paused (or being scrubbed)");
    Check(!BPReplaySoundBack(REPLAYER, true, true), "...nothing to do when it has its sound");
    Check(!BPReplaySoundBack(START, true, false) && !BPReplaySoundBack(PINDECK, true, false), "...only in the replayer");
    printf("shot keep: %d/%d passed\n", gChecks - gBad, gChecks);
    return gBad ? 1 : 0;
}
