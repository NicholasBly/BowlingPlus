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
//  - Keep board: each ball has its own spot (as the game keeps one per ball, PositionSave): where the shoes stood on
//    the last frame before your finger went down (dragging) at START_POS, taken when you leave START_POS with that ball
//    (the throw; going to the rack too). 1.8.1's third device build had one spot for all balls and put a ball picked at
//    the rack (RunPsycsTest.ChooseBall: that ball's own spot, its own hook range) on the last ball's board, and the
//    hands, feet and ball were gone until the ball was picked again. Each time you're back at START_POS the
//    game has put the shoes somewhere: once they're at the start line and still, they go back on your spot (WAIT); then
//    for a while the game moving them again (with no finger down) is undone too (WATCH). The shoes are only moved
//    while they're showing.
//    Seamless (writeStart): RunPsycsTest.endThrought saves positionStart as the ball's spot
//    (PositionSave.AddSavedPosition(positionStart, player, ball, ballData)), and the game sets the shoes on that saved
//    spot itself next time (RunPsycsTest.ResetDragger, ChooseBall). positionStart is the shoes when your finger lifted
//    (DragManager.ReleaseBall), after the swipe had moved them: from the ball leaving your hand until the pins its x is
//    your spot, so the game saves your board and puts you there with nothing to move afterwards. The put back above
//    stays for whatever else moves the shoes (and does nothing when they're already there). The shoes moving while your
//    finger's down is you (FREE): where you leave them is the next spot. A whole lane over is a lane change: left be.
//  - Camera stays put: frozen from the moment the ball leaves your hand during the throw until the shot's over (any
//    location but THROWING / ON_PINDECK), the option's switched off, or the throw goes on far too long.
//    The shot over, the game plays its camera clip "toScreenBackwards" on RunPsycsTest._animation (from the pin view,
//    where the follow camera ends, back up the lane) and goes to the top screen in the same frame (Update_2). After a
//    frozen shot that's a jump to the pins and a trip back (seen at the end of a game, where no rack covers it), so it's
//    snapped to its end (snapBack), the way RunPsycsTest.ChangeBall does.
//  - Skip the pinsetter: RunPsycsTest.endThrought counts the pins (each pin's up direction), turns the location
//    ON_PINDECK and starts curTime2ShowMenu; Update_2 counts it down there before the next shot, and the game's tap
//    (tapToSkipPinspotterAnim) cuts it to 0.01 s. Once a shot, as soon as that countdown runs: the same as tapping.
#pragma once
#include <math.h>

enum {                          // GameParams._playerLocation (Game.mm's LOC_*, checked against them there)
    BP_SHOT_LOC_UPPER = 0, BP_SHOT_LOC_START = 3, BP_SHOT_LOC_THROW = 4, BP_SHOT_LOC_PINDECK = 5, BP_SHOT_LOC_REPLAYER = 6,
};
enum { BP_SHOT_FREE, BP_SHOT_WAIT, BP_SHOT_WATCH };   // keep board, during a stay at START_POS
enum {
    BP_SHOT_TIMEOUT = 2400,     // frames: a throw that never ends (the ball left the lane, a menu): free the camera
    BP_SHOT_STILL = 8,          // frames the shoes stay put (the game's done placing them) before they go back
    BP_SHOT_WAITMAX = 600,      // frames to wait for that
    BP_SHOT_WATCHMAX = 600,     // frames after putting them back during which the game moving them again is undone
    BP_SHOT_LINEWAIT = 240,     // frames to wait for the shoes to be back at the start line (then: wherever they are)
    BP_SHOT_BALLS = 16,         // balls with a spot kept (the oldest goes)
};

struct BPShotIn {
    int loc = BP_SHOT_LOC_START;    // GameParams._playerLocation
    bool ballInHand = true;     // the ball's Rigidbody is kinematic
    bool dragging = false;      // DragManager.dragging (a finger's down on the ball or the shoes)
    bool havePos = true;        // the shoes could be read this frame
    bool shown = true;          // the shoes' GameObject is showing (with your hands and the ball)
    int ball = -1;              // the ball in your hand (its item id; -1 not known)
    float x = 0, y = 0;         // DragManager.Position (x across the lane, y along it)
    bool keepBoard = false, camStill = false;   // the settings (keep board: Practice only, Game.mm decides)
    bool autoAdvance = false;   // the setting: skip the pinsetter
    float countdown = 0;        // RunPsycsTest.curTime2ShowMenu
};
struct BPShotOut {
    bool freeze = false, unfreeze = false, setX = false, skip = false, snapBack = false;
    float x = 0;
    bool writeStart = false;    // keep board, seamless: RunPsycsTest.positionStart.x = startX (the game saves it)
    float startX = 0;    bool save = false;          // keep board: the shoes' spot (x = saveX) into the game's own save for the ball in your
    float saveX = 0;            //   hand (PositionSave.AddSavedPosition), so the game puts you there itself next time
};
struct BPShotSpot { int ball; float x, y; };
struct BPShotState {
    int prevLoc = -1;
    BPShotSpot spots[BP_SHOT_BALLS];   // each ball's spot: where the shoes stood when your finger last went down
    int nSpots = 0;
    int stayBall = -1;          // the ball in your hand at START_POS
    bool haveSpot = false;      // this stay's: the spot of the ball in your hand
    float spotX = 0, spotY = 0;
    bool touched = false;       // this stay: you've moved the shoes yourself
    bool haveIdle = false;      // this stay: where the shoes were on the last frame with no finger down
    float idleX = 0, idleY = 0;
    int stay = BP_SHOT_FREE, stayFrames = 0, wait = 0, watch = 0, still = 0;
    bool havePrev = false;
    float lastX = 0, lastY = 0;
    bool released = false, frozen = false, skipped = false, shotFrozen = false;
    int frozenFrames = 0, autoSkips = 0, snaps = 0;
    bool saved = false;         // this stay: the spot saved into the game's save (savedBall, savedX)
    int savedBall = -1;
    float savedX = 0;
    int starts = 0, releases = 0, sets = 0, drops = 0, userMoves = 0, saves = 0;   // for Copy debug info
};

inline int BPShotFind(const BPShotState &s, int ball) {
    for (int i = 0; i < s.nSpots; i++) if (s.spots[i].ball == ball) return i;
    return -1;
}
inline void BPShotKeep(BPShotState &s, int ball, float x, float y) {
    int i = BPShotFind(s, ball);
    if (i < 0) {
        if (s.nSpots == BP_SHOT_BALLS) { for (int j = 1; j < s.nSpots; j++) s.spots[j - 1] = s.spots[j]; s.nSpots--; }
        i = s.nSpots++;
    }
    s.spots[i] = { ball, x, y };
}

// At START_POS with a ball: its spot, and waiting to put the shoes on it.
inline void BPShotBegin(BPShotState &s, const BPShotIn &in) {
    int i = BPShotFind(s, in.ball);
    s.stayBall = in.ball;
    s.haveSpot = i >= 0;
    if (i >= 0) { s.spotX = s.spots[i].x; s.spotY = s.spots[i].y; }
    s.stay = s.haveSpot && in.keepBoard ? BP_SHOT_WAIT : BP_SHOT_FREE;
    s.wait = s.watch = s.still = 0;
    s.haveIdle = s.touched = false;
    s.saved = false;            // saved into the game's save once each stay (another oil pattern has its own there)
}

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
    else if (letGo && in.camStill) { o.freeze = true; s.frozen = true; s.frozenFrames = 0; s.shotFrozen = true; }
    if (letGo && !in.camStill) s.shotFrozen = false;
    if (s.shotFrozen && s.prevLoc == BP_SHOT_LOC_PINDECK && in.loc == BP_SHOT_LOC_UPPER) {   // the game's trip back
        s.shotFrozen = false;
        if (in.camStill) { o.snapBack = true; s.snaps++; }
    }

    // ---- skip the pinsetter
    if (in.loc != BP_SHOT_LOC_PINDECK) s.skipped = false;
    else if (in.autoAdvance && !s.skipped && in.countdown > 0.02f) { o.skip = true; s.skipped = true; s.autoSkips++; }

    // ---- keep board
    bool atStart = in.loc == BP_SHOT_LOC_START;
    if (s.prevLoc == BP_SHOT_LOC_START && !atStart) {            // you left the start: your finger went down (or the rack)
        if (in.loc == BP_SHOT_LOC_THROW) s.starts++;
        if (s.haveIdle) {
            BPShotKeep(s, s.stayBall, s.idleX, s.idleY);
            s.haveSpot = true; s.spotX = s.idleX; s.spotY = s.idleY;
        }
    }
    if (atStart && s.prevLoc != BP_SHOT_LOC_START) {             // back at the start: the game has placed the shoes
        BPShotBegin(s, in);                                      // for the ball in your hand: its own spot
        s.stayFrames = 0;
        s.havePrev = false;
    }
    s.prevLoc = in.loc;
    if (in.keepBoard && in.loc == BP_SHOT_LOC_THROW && s.released && s.haveSpot) {   // seamless: for the game to save
        o.writeStart = true;
        o.startX = s.spotX;
    }
    if (!atStart || !in.havePos) return o;

    s.stayFrames++;
    bool moved = s.havePrev && (fabsf(in.x - s.lastX) > tol || fabsf(in.y - s.lastY) > tol);
    s.havePrev = true;
    s.lastX = in.x;
    s.lastY = in.y;
    s.still = moved ? 0 : s.still + 1;
    bool finger = in.dragging && moved;                          // the shoes moved under your finger: yours
    bool atLine = fabsf(in.y - s.spotY) < line || s.stayFrames > BP_SHOT_LINEWAIT;
    if (in.ball != s.stayBall) {                                 // the ball in your hand known only now (or changed): its spot
        if (!finger && (s.stay == BP_SHOT_WAIT || (s.stay == BP_SHOT_FREE && !s.haveSpot && !s.touched))) BPShotBegin(s, in);
        else { s.stayBall = in.ball; s.stay = BP_SHOT_FREE; s.haveIdle = false; }
    }
    if (s.stay != BP_SHOT_FREE) {
        if (!in.keepBoard) s.stay = BP_SHOT_FREE;
        else if (finger) { s.stay = BP_SHOT_FREE; s.userMoves++; }
    }
    if (finger) s.touched = true;
    if (s.stay == BP_SHOT_WAIT) {
        s.wait++;
        if (atLine && s.still >= BP_SHOT_STILL && in.shown) {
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
    // Settled where you'll stand (not waiting to put the shoes back, no finger down, still): that spot into the game's
    // own save for the ball, once per stay and again whenever it changes, so the game's save and this stay in step.
    // Not on the frame the shoes are being put back: in.x is still where the game had them.
    if (in.keepBoard && in.shown && in.ball >= 0 && !in.dragging && !o.setX && s.stay != BP_SHOT_WAIT &&
        s.still >= BP_SHOT_STILL &&
        (!s.saved || s.savedBall != in.ball || fabsf(s.savedX - in.x) > tol)) {
        o.save = true; o.saveX = in.x;
        s.saved = true; s.savedBall = in.ball; s.savedX = in.x; s.saves++;
    }
    return o;
}

// The camera's trip back after a frozen shot, before the game plays it. Snapping it at its end after the game's Play
// (snapBack) still showed a frame or two at the pins: the game's Update_2 plays it and the frame is drawn before the
// next ShotKeepTick. A clip that's already playing isn't started over by Animation.Play, so just before the countdown
// ends (a tap or a skip cuts it to 0.01 s) the clip is started at its end: the game's Play then finishes it there.
// The countdown can go below 0 while the game waits (a menu open, a finger down): held on until it moves on.
inline bool BPHoldTripBack(const BPShotState &s, const BPShotIn &in, float countdownNow) {
    return s.shotFrozen && in.camStill && in.loc == BP_SHOT_LOC_PINDECK && countdownNow <= 0.05f;
}

// Replay sound (1.8.1, a fix for the game). From its code: pausing a replay in the replayer
// (ReplayerInterfaceManager.play_pause) turns that replay's ReplayManager.playSound off, and only starting a replay from
// the beginning (switchReplay) turns it on again, so a replay played on after a pause (or after scrubbing back) is
// silent. True: it's playing in the replayer without its sound, so turn it back on.
inline bool BPReplaySoundBack(int loc, bool playing, bool soundOn) {
    return loc == BP_SHOT_LOC_REPLAYER && playing && !soundOn;
}
