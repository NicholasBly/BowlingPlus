// Keep board and camera stays put (1.8.1; plain C++, shared by iOS, Android and tools/tests/shotkeep).
//
// From the game's code (decompiled, 1.907):
//  - GameParams._playerLocation is START_POS (3) while you set up your shot. Your finger going down on the ball (or the
//    shoes) sets the static DragManager.dragging (OnBeginDrag, which the Quick bar's hiding matches), the swipe can
//    move the shoes (OnDrag -> UpdateWithRange), and the finger lifting clears it (OnEndDrag -> ReleaseBall, which it
//    only calls at START_POS): for a throw, that's when the location turns THROWING (4). Then ON_PINDECK (5) at the
//    pins, the top screen or the ball return, and START_POS again for the next shot.
//  - Your shoes are DragManager's transform (DragManager.Position). The walk-up moves them forward AND sideways (a
//    throw aimed right drifts them right).
//  - For the next shot RunPsycsTest.ResetDragger puts them at x = positionStart.x (saved with PositionSave), which
//    DragManager.updateDragger keeps at the point where your swipe line crosses the start line, not where your shoes
//    stand: the further the swipe angles, the further off it is. So the next shot starts a board or more over.
//  - The follow camera (RunPsycsTest.moveCamera1 / practiceCamera) follows the ball once it's past a gate (yStart /
//    dontMove and goToNormal); Game.mm moves those gates out of reach to freeze it.
// (1.8.1's first device build waited for the walk-up, MoveUntilPosition.startMoving, which never showed; the second
// kept the spot from when the location left START_POS, which is your finger lifting, after the swipe had moved the
// shoes: the game's own spot. The spot is now from the last frame before your finger went down.)
//
// BPShotStep is one frame of both features, from what the game shows that frame.
//  - Keep board: the spot is where the shoes stood on the last frame before your finger went down (dragging) at
//    START_POS, taken when you leave START_POS (the throw; a ball switch too). Each time you're back at START_POS the
//    game has put the shoes somewhere: once they're at the start line and still, they go back on your spot (WAIT); then
//    for a while the game moving them again (with no finger down) is undone too (WATCH). The shoes moving while your
//    finger's down is you (FREE): where you leave them is the next spot. A whole lane over is a lane change: left be.
//  - Camera stays put: frozen from the moment the ball leaves your hand during the throw until the shot's over (any
//    location but THROWING / ON_PINDECK), the option's switched off, or the throw goes on far too long.
#pragma once
#include <math.h>

enum {                          // GameParams._playerLocation (Game.mm's LOC_*, checked against them there)
    BP_SHOT_LOC_START = 3, BP_SHOT_LOC_THROW = 4, BP_SHOT_LOC_PINDECK = 5, BP_SHOT_LOC_REPLAYER = 6,
};
enum { BP_SHOT_FREE, BP_SHOT_WAIT, BP_SHOT_WATCH };   // keep board, during a stay at START_POS
enum {
    BP_SHOT_TIMEOUT = 2400,     // frames: a throw that never ends (the ball left the lane, a menu): free the camera
    BP_SHOT_STILL = 8,          // frames the shoes stay put (the game's done placing them) before they go back
    BP_SHOT_WAITMAX = 600,      // frames to wait for that
    BP_SHOT_WATCHMAX = 600,     // frames after putting them back during which the game moving them again is undone
    BP_SHOT_LINEWAIT = 240,     // frames to wait for the shoes to be back at the start line (then: wherever they are)
};

struct BPShotIn {
    int loc = BP_SHOT_LOC_START;    // GameParams._playerLocation
    bool ballInHand = true;     // the ball's Rigidbody is kinematic
    bool dragging = false;      // DragManager.dragging (a finger's down on the ball or the shoes)
    bool havePos = true;        // the shoes could be read this frame
    float x = 0, y = 0;         // DragManager.Position (x across the lane, y along it)
    bool keepBoard = false, camStill = false;   // the settings (keep board: Practice only, Game.mm decides)
};
struct BPShotOut { bool freeze = false, unfreeze = false, setX = false; float x = 0; };
struct BPShotState {
    int prevLoc = -1;
    bool haveSpot = false;      // your spot: where the shoes stood when your finger last went down before leaving START_POS
    float spotX = 0, spotY = 0;
    bool haveIdle = false;      // this stay: where the shoes were on the last frame with no finger down
    float idleX = 0, idleY = 0;
    int stay = BP_SHOT_FREE, stayFrames = 0, wait = 0, watch = 0, still = 0;
    bool havePrev = false;
    float lastX = 0, lastY = 0;
    bool released = false, frozen = false;
    int frozenFrames = 0;
    int starts = 0, releases = 0, sets = 0, drops = 0, userMoves = 0;   // for Copy debug info
};

inline BPShotOut BPShotStep(BPShotState &s, const BPShotIn &in) {
    BPShotOut o;
    const float tol = 5e-4f;                                     // well under a board (about 2.7 cm)
    const float line = 0.05f;                                    // "at the start line": this close to the spot's y
    const float lane = 0.8f;                                     // further than this: another lane, not a drift

    // ---- camera stays put
    bool throwing = in.loc == BP_SHOT_LOC_THROW || in.loc == BP_SHOT_LOC_PINDECK;
    bool letGo = throwing && !in.ballInHand && !s.released;
    if (letGo) { s.released = true; s.releases++; }
    if (!throwing) s.released = false;
    if (s.frozen && (!in.camStill || !throwing || ++s.frozenFrames > BP_SHOT_TIMEOUT)) { o.unfreeze = true; s.frozen = false; }
    else if (letGo && in.camStill) { o.freeze = true; s.frozen = true; s.frozenFrames = 0; }

    // ---- keep board
    bool atStart = in.loc == BP_SHOT_LOC_START;
    if (s.prevLoc == BP_SHOT_LOC_START && !atStart) {            // you left the start: your finger went down (or a ball switch)
        if (in.loc == BP_SHOT_LOC_THROW) s.starts++;
        if (s.haveIdle) { s.haveSpot = true; s.spotX = s.idleX; s.spotY = s.idleY; }
    }
    if (atStart && s.prevLoc != BP_SHOT_LOC_START) {             // back at the start: the game has placed the shoes
        s.stay = s.haveSpot && in.keepBoard ? BP_SHOT_WAIT : BP_SHOT_FREE;
        s.stayFrames = s.wait = s.watch = s.still = 0;
        s.havePrev = s.haveIdle = false;
    }
    s.prevLoc = in.loc;
    if (!atStart || !in.havePos) return o;

    s.stayFrames++;
    bool moved = s.havePrev && (fabsf(in.x - s.lastX) > tol || fabsf(in.y - s.lastY) > tol);
    s.havePrev = true;
    s.lastX = in.x;
    s.lastY = in.y;
    s.still = moved ? 0 : s.still + 1;
    bool atLine = fabsf(in.y - s.spotY) < line || s.stayFrames > BP_SHOT_LINEWAIT;
    if (s.stay != BP_SHOT_FREE) {
        if (!in.keepBoard) s.stay = BP_SHOT_FREE;
        else if (in.dragging && moved) { s.stay = BP_SHOT_FREE; s.userMoves++; }   // moved under your finger: yours
    }
    if (s.stay == BP_SHOT_WAIT) {
        s.wait++;
        if (atLine && s.still >= BP_SHOT_STILL) {
            float d = fabsf(in.x - s.spotX);
            if (d > lane) { s.stay = BP_SHOT_FREE; s.drops++; }  // another lane: that's your spot now
            else {
                if (d > tol) { o.setX = true; o.x = s.spotX; s.sets++; s.lastX = s.spotX; }
                s.stay = BP_SHOT_WATCH;
                s.watch = 0;
            }
        } else if (s.wait > BP_SHOT_WAITMAX) s.stay = BP_SHOT_FREE;
    } else if (s.stay == BP_SHOT_WATCH) {
        if (moved) { s.stay = BP_SHOT_WAIT; s.wait = 0; }        // moved again, no finger down: the game
        else if (++s.watch > BP_SHOT_WATCHMAX) s.stay = BP_SHOT_FREE;
    }
    if (!in.dragging && s.stay != BP_SHOT_WAIT) { s.haveIdle = true; s.idleX = s.lastX; s.idleY = s.lastY; }
    return o;
}
