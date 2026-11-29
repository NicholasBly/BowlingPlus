// Keep board and camera stays put (1.8.1; plain C++, shared by iOS, Android and tools/tests/shotkeep).
//
// From the game's code (decompiled, 1.907):
//  - Your shoes are DragManager's transform (DragManager.Position). The moment your finger lifts, DragManager.ReleaseBall
//    starts MoveUntilPosition (startMoving != 0): the walk-up, which moves the shoes forward AND sideways (a throw aimed
//    right drifts them right).
//  - For the next shot RunPsycsTest.ResetDragger puts them at x = positionStart.x (saved with PositionSave), which
//    DragManager.updateDragger keeps at the point where your swipe line crosses the start line, not where your shoes
//    stand: the further the swipe angles, the further off it is. So the next shot starts a board or more over.
//  - The follow camera is RunPsycsTest.moveCamera1 (MoveWithBallAnimated): each frame UpdateCall samples its camera
//    animation along the lane once the ball's y (+ adjastment_y) is past yStart.
//
// BPShotStep is one frame of both features, from what the game shows that frame. Keep board: remember where the shoes
// stood until the walk-up began; once the next ball is in your hand, put them back on that board whenever the game has
// them elsewhere and they've been still for a moment (for a while after each throw; your own dragging ends that).
// Camera stays put: freeze the follow camera (Game.mm moves yStart out of reach) from the moment the ball leaves your
// hand until the next ball is in your hand.
#pragma once
#include <math.h>

enum { BP_SHOT_AIM, BP_SHOT_THROW };
enum {
    BP_SHOT_TIMEOUT = 2400,     // frames: a throw that never ends (the ball left the lane, a menu): give up, free the camera
    BP_SHOT_STILL = 15,         // frames the shoes must stay still before they're put back
    BP_SHOT_GUARD = 600,        // frames after a throw during which the game moving the shoes is undone
};

struct BPShotIn {
    bool walking = false;       // MoveUntilPosition.startMoving != 0
    bool ballInHand = true;     // the ball's Rigidbody is kinematic
    bool dragging = false;      // DragManager.dragging (you're moving the shoes)
    float x = 0, y = 0;         // DragManager.Position
    bool keepBoard = false, camStill = false;   // the settings (keep board: Practice only, Game.mm decides)
};
struct BPShotOut { bool freeze = false, unfreeze = false, setX = false; float x = 0; };
struct BPShotState {
    int phase = BP_SHOT_AIM;
    bool haveAim = false, haveSaved = false, released = false, frozen = false;
    float aimX = 0, savedX = 0, lastX = 0, lastY = 0;
    int frames = 0, guard = 0, still = 0;
};

inline BPShotOut BPShotStep(BPShotState &s, const BPShotIn &in) {
    BPShotOut o;
    const float tol = 5e-4f;                                     // well under a board (about 2.7 cm)
    if (s.frozen && !in.camStill) { o.unfreeze = true; s.frozen = false; }
    if (s.phase == BP_SHOT_AIM) {
        if (in.walking) {                                        // your finger lifted: the throw begins
            s.phase = BP_SHOT_THROW;
            s.savedX = s.haveAim ? s.aimX : in.x;
            s.haveSaved = true;
            s.released = false;
            s.frames = 0;
            s.guard = 0;
            return o;
        }
        s.aimX = in.x;
        s.haveAim = true;
        bool still = fabsf(in.x - s.lastX) < 1e-4f && fabsf(in.y - s.lastY) < 1e-4f;
        s.lastX = in.x;
        s.lastY = in.y;
        if (s.guard > 0) {
            s.guard--;
            if (in.dragging) s.guard = 0;                        // you're placing them yourself
            else if (in.keepBoard && s.haveSaved && fabsf(in.x - s.savedX) > tol) {
                s.still = still ? s.still + 1 : 0;
                if (s.still >= BP_SHOT_STILL) { o.setX = true; o.x = s.savedX; s.still = 0; }
            } else s.still = 0;
        }
        return o;
    }
    // BP_SHOT_THROW
    s.frames++;
    if (!in.ballInHand && !s.released) {                         // let go
        s.released = true;
        if (in.camStill && !s.frozen) { o.freeze = true; s.frozen = true; }
    }
    if (s.released && in.ballInHand && !in.walking) {           // the next ball is in your hand
        if (s.frozen) { o.unfreeze = true; s.frozen = false; }
        s.phase = BP_SHOT_AIM;
        s.guard = BP_SHOT_GUARD;
        s.still = 0;
        s.lastX = in.x;
        s.lastY = in.y;
    } else if (s.frames > BP_SHOT_TIMEOUT) {
        if (s.frozen) { o.unfreeze = true; s.frozen = false; }
        s.phase = BP_SHOT_AIM;
        s.haveAim = false;
        s.guard = 0;
    }
    return o;
}
