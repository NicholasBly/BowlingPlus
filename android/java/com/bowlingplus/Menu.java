package com.bowlingplus;

import android.app.Activity;
import android.content.Context;
import android.graphics.Color;
import android.graphics.Typeface;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.inputmethod.EditorInfo;
import android.widget.Button;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.SeekBar;
import android.widget.Switch;
import android.widget.TextView;

import org.json.JSONObject;

import java.util.ArrayList;
import java.util.List;

// The shake menu (Menu.mm). Plain Android views over the game. One card per topic (collapsible), rows with a
// switch; descriptions stay hidden until you tap a row's title or the (i) in the header. The pin picker and
// the Skip tutorial button live here too.
public final class Menu {
    static FrameLayout overlay;
    static Activity act;
    static final List<TextView> helpLabels = new ArrayList<>();
    static final String[] TABS = { "Play", "Oil", "Look", "Setup" };
    static final int[] QB_BITS = { 1, 2, 4, 8, 16, 32 };   // BP_QB_* (src/QuickBar.h)
    static final String[] QB_NAMES = { "Loft slider", "Ball stats", "Left / right hand", "Re-oil now", "Wipe ball", "Pick pins" };
    static final java.util.ArrayList<View> tabCards = new java.util.ArrayList<>();
    static final java.util.ArrayList<Integer> tabCardTabs = new java.util.ArrayList<>();
    static final java.util.ArrayList<Button> tabButtons = new java.util.ArrayList<>();
    static final java.util.ArrayList<Switch> quickSwitches = new java.util.ArrayList<>();
    static TextView oilBallLabel;   // 1.7.7 realistic oil: the ball in your hand and its type
    static Button oilWearButton;
    static EditText ballField;
    static TextView ballStatus;
    static LinearLayout ballList, ballPicRow, rackList;
    static org.json.JSONArray racks = new org.json.JSONArray();   // rackList's presets (BFRackListJson)
    static TextView ballRackLabel, ballDetails;
    static BallSpin ballSpin;
    static android.widget.FrameLayout ballSpinHolder;
    static TextView statusLabel, ballLabel, arsenalLabel, fpsLabel, oilLabel, autoLabel, pinImageLabel, bgLabel, speedLabel, spinLabel, pinFricLabel, pinPhysStats;
    static SeekBar pinFricSlider, loftSlider;
    static TextView loftLabel, rampsLabel;
    static Button arsSortButton;
    static Switch spareSwitch, autoSwitch;
    static Button resumeButton, updateButton, skipButton;
    static SeekBar speedSlider, spinSlider;
    static EditText searchField;
    static Button helpButton, oilColorButton;
    static SeekBar trajAlphaSlider, trajWidthSlider, trajLengthSlider;   // 1.7.9 trajectory line
    static TextView trajAlphaLabel, trajWidthLabel, trajLengthLabel;
    static final java.util.ArrayList<View> trajSwatches = new java.util.ArrayList<>();
    static final java.util.ArrayList<Integer> trajRgb = new java.util.ArrayList<>();
    static String updateUrl;
    static final android.os.Handler refresh = new android.os.Handler(android.os.Looper.getMainLooper());

    private Menu() {}

    static boolean visible() { return overlay != null && overlay.getParent() != null; }

    public static void toggle(Activity a) {
        if (pickerVisible()) return;              // finish picking pins first
        if (visible()) hide();
        else show(a);
    }

    static void show(Activity a) {
        act = a;
        FrameLayout root = UiKit.content(a);
        if (root == null) return;
        overlay = build(a);
        root.addView(overlay);
        MenuButton.refresh();                      // hide the floating button while the menu itself is open
        N.call("menuVisible", "1");
        BP.poke();                                 // so state() reflects the latest game data
        syncAll();
        tickRefresh();
        refresh.removeCallbacksAndMessages(null);
        refresh.postDelayed(refreshRunner, 500);
    }

    static void hide() {
        if (overlay == null) return;
        FrameLayout root = UiKit.content(act);
        if (root != null) root.removeView(overlay);
        overlay = null;
        refresh.removeCallbacksAndMessages(null);
        N.call("menuVisible", "0");
        MenuButton.refresh();                       // bring the floating button back, if it's turned on
    }

    static Runnable refreshRunner = new Runnable() {
        public void run() { if (visible()) { BP.poke(); tickRefresh(); refresh.postDelayed(this, 500); } }
    };

    // tickRefresh() used to call N.call("state") directly - a round-trip to the game's thread, up to 1.5 s -
    // right on the Android main thread, every 500 ms while the menu is open. That's what made scrolling the
    // menu feel laggy: every redraw competed with a call that could block the whole UI thread. Now the native
    // call runs on its own thread and only the (cheap) "apply it to the views" step touches the UI thread.
    static final java.util.concurrent.atomic.AtomicBoolean stateFetchInFlight = new java.util.concurrent.atomic.AtomicBoolean(false);
    // one long-lived worker for the menu's calls into the game (instead of a new thread every 500 ms)
    static final java.util.concurrent.ExecutorService IO = java.util.concurrent.Executors.newSingleThreadExecutor(r -> {
        Thread t = new Thread(r, "BowlingPlus-menu"); t.setDaemon(true); return t;
    });

    // ---- building ----
    static FrameLayout build(final Activity a) {
        Context c = a;
        FrameLayout ov = UiKit.overlay(a, Menu::hide);
        LinearLayout stack = UiKit.row(c, false);
        helpLabels.clear();

        // header: the title in the middle ("Plus" in glowing cyan), the (i) and close on the right, the version line and a
        // short cyan bar under it
        LinearLayout header = UiKit.row(c, true);
        TextView title = UiKit.label(c, "", 24, Color.WHITE, true);
        android.text.SpannableStringBuilder tt = new android.text.SpannableStringBuilder("\uD83C\uDFB3 BowlingPlus");
        tt.setSpan(new android.text.style.ForegroundColorSpan(UiKit.ACCENT), tt.length() - 4, tt.length(), 0);
        title.setText(tt);
        title.setShadowLayer(UiKit.dp(c, 6), 0, 0, UiKit.accent(0.45f));
        title.setGravity(Gravity.CENTER);
        title.setMaxLines(1);
        if (android.os.Build.VERSION.SDK_INT >= 26) title.setAutoSizeTextTypeUniformWithConfiguration(14, 24, 1, android.util.TypedValue.COMPLEX_UNIT_SP);
        helpButton = UiKit.button(c, "\u24D8", false, true);      // (i) on the left, close on the right: the title in the middle
        helpButton.setPadding(0, 0, 0, 0);
        helpButton.setOnClickListener(v -> toggleHelp());
        header.addView(helpButton, UiKit.lp(UiKit.dp(c, 34), UiKit.dp(c, 34)));
        LinearLayout.LayoutParams ttl = new LinearLayout.LayoutParams(0, UiKit.dp(c, 40));
        ttl.weight = 1;
        ttl.leftMargin = ttl.rightMargin = UiKit.dp(c, 4);
        header.addView(title, ttl);
        Button close = UiKit.button(c, "\u2715", false, true);
        close.setTypeface(Typeface.DEFAULT_BOLD);        // (Poppins has no \u2715)
        close.setPadding(0, 0, 0, 0);
        close.setBackground(UiKit.round(UiKit.dim(0.1f), 17, c));
        close.setTextColor(Color.WHITE);
        close.setOnClickListener(v -> hide());
        header.addView(close, UiKit.lp(UiKit.dp(c, 34), UiKit.dp(c, 34)));
        stack.addView(header);
        TextView ver = UiKit.label(c, "v" + BF.VERSION + " \u00B7 Shake again or tap outside to close", 12, UiKit.dim(0.6f), false);
        ver.setGravity(Gravity.CENTER);
        stack.addView(ver, mt(c, 2));
        View bar = new View(c);
        bar.setBackground(UiKit.round(UiKit.ACCENT_DEEP, 1.5f, c));
        LinearLayout.LayoutParams blp = UiKit.lp(UiKit.dp(c, 56), UiKit.dp(c, 3));
        blp.gravity = Gravity.CENTER_HORIZONTAL;
        blp.topMargin = UiKit.dp(c, 8);
        stack.addView(bar, blp);

        statusLabel = UiKit.label(c, "", 13, UiKit.ACCENT, true);
        stack.addView(statusLabel);
        resumeButton = UiKit.button(c, "Turn BowlingPlus back on", true, false);
        resumeButton.setOnClickListener(v -> { N.call("exitSafe"); BP.poke(); tickRefresh(); });
        stack.addView(resumeButton, mt(c, 8));

        // ---- tabs (1.7.8): Play, Oil, Look, Setup; each card belongs to one (card(tab, view)), the others hide
        tabCards.clear(); tabCardTabs.clear(); tabButtons.clear();
        LinearLayout tabRow = UiKit.row(c, true);          // plain words; the open one is cyan with a cyan line under it
        for (int t = 0; t < TABS.length; t++) {
            final int ft = t;
            Button b = UiKit.button(c, TABS[t], false, false);
            b.setPadding(0, 0, 0, 0);
            b.setTextSize(14);
            b.setOnClickListener(v -> { Config.set("menuTab", (double) ft); showTab(ft); });
            tabButtons.add(b);
            LinearLayout.LayoutParams tl = new LinearLayout.LayoutParams(0, UiKit.dp(c, 40));
            tl.weight = 1;
            tabRow.addView(b, tl);
        }
        stack.addView(tabRow, mt(c, 10));

        // ---- Arsenal search
        LinearLayout searchRow = UiKit.row(c, true);
        searchField = UiKit.field(c, "Ball name");
        searchRow.addView(searchField, UiKit.lpWeight(1));
        Button go = UiKit.button(c, "Search", true, true);
        Button clear = UiKit.button(c, "Clear", false, true);
        go.setOnClickListener(v -> { N.call("arsenal", searchField.getText().toString()); hide(); });
        clear.setOnClickListener(v -> { searchField.setText(""); N.call("arsenal", ""); tickRefresh(); });
        searchRow.addView(go, mlH(c, 8)); searchRow.addView(clear, mlH(c, 8));
        searchField.setOnEditorActionListener((tv, actionId, ev) -> {
            if (actionId == EditorInfo.IME_ACTION_SEARCH || actionId == EditorInfo.IME_ACTION_DONE) { go.performClick(); return true; }
            return false;
        });
        arsenalLabel = UiKit.label(c, "", 12, UiKit.dim(0.55f), false);
        LinearLayout searchCell = UiKit.row(c, false);
        searchCell.addView(searchRow);
        searchCell.addView(arsenalLabel, mt(c, 8));
        arsSortButton = UiKit.button(c, "", false, true);
        arsSortButton.setOnClickListener(v -> pickArsenalOrder(a));
        syncArsSortButton();
        stack.addView(card(0, group(c, "\uD83D\uDD0E", "Arsenal", "search", true, new View[]{ cell(c, searchCell),
                cell(c, rowView(c, "Arsenal order", "The arsenal will be sorted by name or stat (power, hook, length, RPM, condition), high to low or low to high. Works with the search too.", arsSortButton)),
                cell(c, rowView(c, "Hide ball stats", "Hides the ball's stats: the style name and the axis tilt, axis rotation and RPM arcs on the ball in your hand, and the stat arcs on the balls in the ball rack. The STATS button under the LOFT slider turns this on and off too. Looks only.", toggle(c, "hideBallStats", null))) })));

        // ---- Custom balls (1.8.2): one slot in your arsenal; the library holds the balls you've imported
        ballField = UiKit.field(c, "Ball name or web link");
        ballField.setInputType(android.text.InputType.TYPE_CLASS_TEXT | android.text.InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);
        Button importBtn = UiKit.button(c, "Import", true, true);
        importBtn.setOnClickListener(v -> importBall(ballField.getText().toString().trim()));
        LinearLayout importRow = UiKit.row(c, true);
        importRow.addView(ballField, UiKit.lpWeight(1));
        importRow.addView(importBtn, mlH(c, 8));
        Button findBall = UiKit.button(c, "\uD83D\uDD0E  Find a ball\u2026", false, true);
        findBall.setOnClickListener(v -> findBall(a));
        LinearLayout findRow = UiKit.row(c, true);
        findRow.addView(findBall);
        // Ready-made balls (checked, come out right): a list of them, the same kind as Find a ball's
        Button readyMade = UiKit.button(c, "Ready-made balls \u25BE", false, true);
        readyMade.setOnClickListener(v -> readyMade(a));
        findRow.addView(readyMade, mlH(c, 6));
        ballStatus = UiKit.label(c, "Find a ball by its maker, type its name, or paste the link to its page on its maker's site (Storm, Roto Grip, 900 Global, Hammer, Brunswick, DV8, Radical, Track, Ebonite, Motiv...). BowlingPlus reads its spec sheet, works out the Hook, Length and grit the game would give it, and makes its look from the photo (or Storm's 360\u00B0 view). The ball you pick takes one slot in your arsenal in Practice only, kept on this phone, never on the game's server.", 12, UiKit.dim(0.55f), false);
        ballRackLabel = UiKit.label(c, "", 12, UiKit.ACCENT, true);
        ballSpin = new BallSpin(c);
        ballSpinHolder = new android.widget.FrameLayout(c);
        ballSpinHolder.addView(ballSpin, new android.widget.FrameLayout.LayoutParams(UiKit.dp(c, 170), UiKit.dp(c, 170), Gravity.CENTER));
        ballDetails = UiKit.label(c, "", 12, UiKit.dim(0.7f), false);
        ballPicRow = UiKit.row(c, false);   // the ball in use's buttons: two rows of two, then a hint (in one row they squeezed, the hint a word a line)
        ballList = UiKit.row(c, false);
        LinearLayout ballCell = UiKit.row(c, false);
        ballCell.addView(importRow);
        ballCell.addView(findRow, mt(c, 6));
        ballCell.addView(ballStatus, mt(c, 8));
        ballCell.addView(ballRackLabel, mt(c, 6));
        ballCell.addView(ballSpinHolder, mt(c, 6));
        ballCell.addView(ballDetails, mt(c, 4));
        ballCell.addView(ballPicRow, mt(c, 6));
        ballCell.addView(ballList, mt(c, 10));
        stack.addView(card(0, group(c, "\uD83C\uDFB3", "Custom balls", "customBalls", true, new View[]{ cell(c, ballCell),
                cell(c, rowView(c, "Real core", "Every ball whose real specs BowlingPlus knows (your custom balls and 107 of the game's Storm and Roto Grip balls) rolls with its real RG, differential and, for an asymmetric core, its intermediate differential. The game itself gives every ball the same core (RG 2.53, differential 0.04). Practice only.", toggle(c, "realCore", null))) })));
        refreshBallList();

        // ---- Racks (2.0.1): sets of balls to swap onto the rack in Practice (src/shared/RackPresets.inc)
        rackList = UiKit.row(c, false);
        stack.addView(card(0, group(c, "\uD83D\uDD04", "Racks", "racks", true, new View[]{ cell(c, rackList) })));
        refreshRacks();

        // ---- Practice fun
        speedLabel = UiKit.label(c, "", 16, UiKit.ACCENT, true);
        speedSlider = slider(c, (int) ((BF.MAX_SPEED - 1) * 10));   // 1.0..5.0 step 0.1
        speedSlider.setOnSeekBarChangeListener(sliderListener(() -> {
            Config.set("speed", 1.0 + speedSlider.getProgress() / 10.0);
            updateSpeedLabels();
        }));
        View speedCell = sliderCell(c, "Ball speed", speedLabel, speedSlider, "Multiplies the ball's speed right after you let go of it. 1x to 5x.",
                () -> { Config.set("speed", 1.0); speedSlider.setProgress(0); updateSpeedLabels(); });

        spinLabel = UiKit.label(c, "", 16, UiKit.ACCENT, true);
        spinSlider = slider(c, (int) ((BF.MAX_SPIN - 0.5) * 2));    // 0.5..17 step 0.5 (typed values can sit between)
        spinLabel.setOnClickListener(v -> typeSpin(c));             // tap the number to type an exact rpm
        spinSlider.setOnSeekBarChangeListener(sliderListener(() -> {
            Config.set("spin", 0.5 + spinSlider.getProgress() / 2.0);
            updateSpeedLabels();
        }));
        View spinCell = sliderCell(c, "Ball spin (RPM)", spinLabel, spinSlider,
                "Multiplies your throw's spin right after release (the game caps it near 600 rpm). Tap the number to type the rpm you want a full-spin throw to have (100 to 10,200; 300 is a slow stroker, 450 a typical tweener), or a multiplier like 1.5x. 17x takes a 600 rpm throw to about 10,000. More revs also add grip on the lane, so the ball hooks more; fewer revs, less. Very fast spin can look slow or backwards on screen (like car wheels in videos).",
                () -> { Config.set("spin", 1.0); spinSlider.setProgress(1); updateSpeedLabels(); });

        loftLabel = UiKit.label(c, "", 16, UiKit.ACCENT, true);
        loftSlider = slider(c, BF.MAX_LOFT * 2);                       // 0..16 ft step 0.5
        loftSlider.setOnSeekBarChangeListener(sliderListener(() -> {
            Config.set("loftFt", loftSlider.getProgress() / 2.0);
            updateLoftLabel();
        }));
        View loftCell = sliderCell(c, "Loft", loftLabel, loftSlider,
                "Throws the ball out over the lane: it comes down this many feet past where it leaves your hand. Off is the game's own release. While you hold the ball, the LOFT slider on the right of the screen sets it too (double-tap it for Off). Kept until you change it.",
                () -> { Config.set("loftFt", 0.0); loftSlider.setProgress(0); updateLoftLabel(); });
        loftSlider.setProgress((int) Math.round(Config.d("loftFt", 0) * 2));
        updateLoftLabel();
        View loftHudCell = cell(c, rowView(c, "Quick bar", "A bar on the right edge of the screen while you hold the ball in Practice, with the buttons you pick below: the LOFT slider, ball stats on or off, left or right hand, Re-oil now (fresh oil), Wipe ball (shows how oily your ball is; with Realistic oil) and Pick pins (for this shot). It hides the moment you start a throw, like the game's own buttons.", toggle(c, "loftHud", null)));
        View loftSwipeCell = cell(c, rowView(c, "Tuck it away", "Keeps the quick bar slotted at the right edge: swipe in from the right edge, or tap the grip, to bring it out, and swipe it back to the right (or tap \u00BB) to put it away. It also goes away when you throw.", toggle(c, "loftSwipe", null)));
        handSwitch = UiKit.sw(c, lastState != null && lastState.optInt("leftHand", -1) == 1);   // the game's own setting
        handSwitch.setOnCheckedChangeListener((bv, on) -> { if (!handSyncing) IO.execute(() -> N.call("leftHand", on ? "1" : "0")); });
        View backupCell = cell(c, rowView(c, "Left-handed", "The game's own left or right hand, the same switch as in its Settings: switch hands to throw the ball the other way (a backup ball). The game saves it, so it stays until you change it here, on the Quick bar's HAND button, or in the game's settings.", handSwitch));
        spareSwitch = toggle(c, "spare", null);
        autoSwitch = toggle(c, "auto", () -> tickRefresh());
        autoLabel = UiKit.label(c, "", 12, UiKit.ACCENT, true);
        View spareCell = cell(c, rowView(c, "Spare shooting mode",
                "Pick which pins stand at the start of every frame. Tip: you don't need this on to pick pins for one shot. Tap the pin layout (top right while holding your ball, or the little screen under the ball return in the overhead view) and the pin picker opens just for that shot. Scores in this mode are just for fun.",
                spareSwitch));
        LinearLayout autoStack = UiKit.row(c, false);
        autoStack.addView(rowView(c, "Auto-rack", "Sets up the same pins every frame without asking. Tip: pick your pins once and tap Auto in the pin picker.", autoSwitch));
        autoStack.addView(autoLabel, mt(c, 6));
        stack.addView(card(0, group(c, "\uD83C\uDFAF", "Practice fun", "fun", true, new View[]{ speedCell, spinCell, loftCell, backupCell, spareCell, cell(c, autoStack) })));
        // ---- Your shot (1.8.1)
        stack.addView(card(0, group(c, "\uD83D\uDC5F", "Your shot", "shot", true, new View[]{
                cell(c, rowView(c, "Keep my board", "Practice: Records and saves your board position at the starting location of the last shot, instead of at the foul line, preventing board drift over multiple shots.", toggle(c, "keepBoard", null))),
                cell(c, rowView(c, "Camera stays at the line", "When you let go, the camera stays where it is (behind the foul line) instead of following the ball down the lane.", toggle(c, "camStill", null))),
                cell(c, rowView(c, "Skip the pinsetter", "Skips the pinsetter animation after throwing a shot, bringing you right back to the ball return.", toggle(c, "autoAdvance", null))) })));

        // ---- Quick bar (1.7.8; the LOFT panel up to 1.7.7): a switch per button (src/QuickBar.h BP_QB_*)
        LinearLayout qbStack = UiKit.row(c, false);
        qbStack.addView(UiKit.label(c, "ON THE BAR (THINGS THAT WORK BEFORE A THROW)", 11, UiKit.dim(0.5f), true));
        quickSwitches.clear();
        for (int i = 0; i < QB_BITS.length; i++) {
            final int bit = QB_BITS[i];
            final Switch sw = UiKit.sw(c, (Config.i("quickItems", 31) & bit) != 0);
            sw.setOnCheckedChangeListener((bv, on) -> {
                int m = Config.i("quickItems", 31);
                Config.set("quickItems", (double) (on ? (m | bit) : (m & ~bit)));
            });
            sw.setTag(bit);
            quickSwitches.add(sw);
            qbStack.addView(rowView(c, QB_NAMES[i], null, sw), mt(c, 6));
        }
        stack.addView(card(0, group(c, "\u26A1\uFE0F", "Quick bar", "quickbar", true, new View[]{ loftHudCell, loftSwipeCell, cell(c, qbStack) })));

        // ---- Oil
        oilColorButton = UiKit.button(c, "", false, true);
        oilColorButton.setLayoutParams(UiKit.lp(UiKit.dp(c, 44), UiKit.dp(c, 30)));
        oilColorButton.setOnClickListener(v -> { hide(); Oil.showColorPicker(act); });
        oilLabel = UiKit.label(c, "", 12, UiKit.ACCENT, true);
        LinearLayout libStack = UiKit.row(c, false);
        Button libBtn = UiKit.button(c, "\uD83D\uDEE2  Custom oil patterns", false, false);
        libBtn.setOnClickListener(v -> { hide(); Oil.showLibrary(act); });
        libStack.addView(libBtn);
        libStack.addView(oilLabel, mt(c, 8));
        stack.addView(card(1, group(c, "\uD83D\uDEE2", "Oil (practice)", "oil", true, new View[]{
                cell(c, rowView(c, "Oil color", "Pick the color the lane shows oil in, or keep the game's.", oilColorButton)),
                cell(c, rowView(c, "Show oil thickness", "Stronger shading by oil thickness (darker = more oil) instead of the game's look. Looks only, the ball feels the same.", toggle(c, "oilThick2", null))),
                cell(c, rowView(c, "Show oil breakdown", "Redraws the lane oil after every shot so you can watch it break down over the game.", toggle(c, "oilBreak", null))),
                cell(c, rowView(c, "Fix oil display side", "Shows breakdown and carrydown on the side of the lane your ball actually went (the game's own display has them mirrored).", toggle(c, "oilMirror", null))),
                cell(c, libStack) })));

        // ---- Realistic oil (1.7.7)
        oilBallLabel = UiKit.label(c, "", 12, UiKit.ACCENT, true);
        oilWearButton = UiKit.button(c, "Real", false, true);
        oilWearButton.setOnClickListener(v -> pickWear(c));
        Button coverBtn = UiKit.button(c, "Change", false, true);
        coverBtn.setOnClickListener(v -> pickCover(c));
        Button reoilBtn = UiKit.button(c, "Re-oil now", false, true);
        reoilBtn.setOnClickListener(v -> { N.call("reoil", ""); UiKit.toast(act, "Fresh oil on the lane"); });
        Button wipeBtn = UiKit.button(c, "Wipe", false, true);
        wipeBtn.setOnClickListener(v -> { N.call("wipe", ""); UiKit.toast(act, "Ball wiped"); });
        LinearLayout ballStack = UiKit.row(c, false);
        ballStack.addView(rowView(c, "Ball type", "Each ball is reactive, urethane or plastic, like the real ball it's based on (BowlingPlus looked them up). Reactive soaks up the most oil, so the track dries fastest; urethane takes less and carries more down the lane; plastic barely takes any and pushes what it takes down the lane. Tap to change the ball in your hand.", coverBtn));
        ballStack.addView(oilBallLabel, mt(c, 6));
        stack.addView(card(1, group(c, "\uD83D\uDCA7", "Realistic oil (practice)", "oilReal", true, new View[]{
                cell(c, rowView(c, "Realistic oil", "Your ball wears the oil like a real one: it picks oil up where it rolls and soaks it in, so over 3-4 games the track dries into your ball's curve (watch it with Show oil breakdown or Show oil thickness), and it carries oil down past the pattern. How fast depends on the ball's type (below), your speed (slower takes more) and your revs (more takes more, the RPM setting included). The game's own oil push is off while it's on. Practice only.", toggle(c, "oilReal", () -> tickRefresh()))),
                cell(c, rowView(c, "Wear speed", "Real is the real thing (3-4 games to see the track dry). Faster is 2x, Fastest 4x, to see it in one game.", oilWearButton)),
                cell(c, ballStack),
                cell(c, rowView(c, "Don't re-oil", "A new game keeps the lane as you left it, worn track and all, for as long as you like: even after closing the app. Fresh oil only when you pick a different pattern or tap Re-oil now. With invisible oil, the hidden pattern stays too. Practice only.", toggle(c, "keepOil", null))),
                cell(c, rowView(c, "Re-oil the lane", "Fresh oil now, for the pattern on the lane.", reoilBtn)),
                cell(c, rowView(c, "Oil rings on the ball", "The oil your ball picks up stays on it in rings that follow its spin and flare, like the stripes on a real ball when it comes back, and an oily ball slides a little more until the oil soaks in or you wipe it. Needs Realistic oil.", toggle(c, "oilRings", null))),
                cell(c, rowView(c, "Wipe the ball", "Wipes the oil off the ball in your hand, like a towel.", wipeBtn)),
                cell(c, rowView(c, "Wipe after every throw", "Your ball comes back clean every time.", toggle(c, "wipeAuto", null))) })));

        // ---- Game modes (1.7.2)
        stack.addView(card(0, group(c, "\uD83C\uDFB2", "Game modes", "modes", true, new View[]{
                cell(c, rowView(c, "Invisible oil", "Hides the oil and plays a random unlocked game pattern each game. Read the lane like the real thing.", toggle(c, "oilInvis", () -> tickRefresh()))),
                cell(c, rowView(c, "9-pin no-tap", "9 or more on a full rack counts as a strike: when the first ball leaves one pin, BowlingPlus knocks it over before the game counts, so the game scores its own strike and moves to the next frame. Practice only.", toggle(c, "noTap9", null))),
                cell(c, rampsStack(c)) })));

        // ---- Pin physics (1.7.0)
        pinPhysStats = UiKit.label(c, "", 12, UiKit.ACCENT, true);
        pinFricLabel = UiKit.label(c, "", 16, UiKit.ACCENT, true);
        pinFricSlider = slider(c, 40);                                   // 0.10..0.50 step 0.01
        pinFricSlider.setOnSeekBarChangeListener(sliderListener(() -> {
            Config.set("pinFric", 0.10 + pinFricSlider.getProgress() / 100.0);
            updatePinFricLabel();
        }));
        Switch ppSwitch = toggle(c, "pinPhys", () -> {
            if (Config.b("pinPhys", false)) Config.set("pinFric", 0.0);   // the recommended value (0 = recommended)
            syncPinFric();
            tickRefresh();
        });
        LinearLayout ppStack = UiKit.row(c, false);
        ppStack.addView(rowView(c, "Realistic pin physics", "Makes a pin react when another one touches it softly (the game keeps standing pins asleep, and a soft hit was thrown away), sets the pins' friction (below), and gives the ball continuous collision. Tested in a copy of the game's own physics (PhysX 4.1 with the game's pins, lane and materials) against the bowling congress's 30,360 robot throws at real pins, spot by spot: the game as it comes is about 24 points off real pins' strike rate, this about 22, and with Double physics rate about 17. Turning it on uses the recommended value. Practice only.", ppSwitch));
        ppStack.addView(pinPhysStats, mt(c, 6));
        View fricCell = sliderCell(c, "Pin friction", pinFricLabel, pinFricSlider,
                "How much the pins grip each other, the ball and the deck (the game multiplies it by what they touch). The game's own pins use 0.50 (sliding) / 0.30 (starting). In the model, lower friction knocks down fewer pins. Recommended (\u2605): 0.40, or 0.25 with Double physics rate. Tap Reset for it.",
                () -> { Config.set("pinFric", 0.0); syncPinFric(); });
        syncPinFric();
        Switch rateSwitch = toggle(c, "pinRate2x", () -> {
            if (Config.b("pinRate2x", false) && !Config.b("pinPhys", false)) {   // it needs realistic pin physics
                Config.set("pinPhys", true); Config.set("pinFric", 0.0);
                syncAll();
            }
            syncPinFric();                                                     // the recommended friction follows this switch
            tickRefresh();
        });
        View rateCell = cell(c, rowView(c, "Double physics rate (experimental)", "Runs the game's physics twice as often (every 3.75 ms instead of 7.5), so hits are worked out in smaller steps. In the model this brings the pins closest to real ones (see Realistic pin physics), and the 10 pin becomes the most common single pin left, as on real lanes. The recommended friction is 0.25 with it. Unity doesn't let apps change this, so BowlingPlus changes the engine's own setting, checks the game sees it, and checks every throw that the ball moves at its real speed; if not, it switches itself off. Practice only, with Realistic pin physics on.", rateSwitch));
        stack.addView(card(2, group(c, "\uD83C\uDFB3", "Pin physics", "pinphys", true, new View[]{ cell(c, ppStack), fricCell, rateCell })));

        // ---- Fixes
        ballLabel = UiKit.label(c, "", 12, UiKit.dim(0.5f), false);
        LinearLayout skinStack = UiKit.row(c, false);
        skinStack.addView(rowView(c, "Match Up skins", "Fixes the Match Up Pearl/BP missing/incorrect ball textures.", toggle(c, "tex", () -> tickRefresh())));
        skinStack.addView(ballLabel, mt(c, 6));
        stack.addView(card(3, group(c, "\uD83D\uDEE0", "Fixes", "fixes", true, new View[]{
                cell(c, skinStack),
                cell(c, rowView(c, "Fix connection", "If loading sits on \"connecting\" for 30 s, shows the game's gray offline button. A loading circle stuck for 30 s gets hidden so you can try again.", toggle(c, "unstick", null))),
                cell(c, rowView(c, "Game server over IPv4", "The game always picks IPv6 when some DNS servers offer it, but its servers don't answer on IPv6, so it hangs indefinitely. This forces IPv4 to fix an infinite loading screen bug.", toggle(c, "ipv4", null))),
                cell(c, rowView(c, "Replay scoreboard placement fix", "During replays the scoreboard at the very top of the screen gets cut off on phones with a camera cut-out. This moves it down to see all of it. Phones without a cut-out (or where the game isn't drawn under it) are unaffected.", toggle(c, "replayNotch", null))) })));

        // ---- Pins & display
        fpsLabel = UiKit.label(c, "", 12, UiKit.dim(0.5f), false);
        LinearLayout fpsStack = UiKit.row(c, false);
        fpsStack.addView(rowView(c, "High frame rate", "Runs menus and gameplay at your screen's top refresh rate (120 Hz, 144 Hz...): smoother, with faster touch response. The game normally uses 30 FPS menus / 60 FPS play. Uses more battery.", toggle(c, "fps120", () -> tickRefresh())));
        fpsStack.addView(fpsLabel, mt(c, 6));
        pinImageLabel = UiKit.label(c, "", 12, UiKit.ACCENT, true);
        Switch pinImageSwitch = toggle(c, "pinImage", () -> {
            if (Config.b("pinImage", false)) {
                Pins.useLast();
                if (!Config.b("pinImage", false)) { hide(); Pins.show(act); return; }   // nothing chosen yet: open the library
            }
            tickRefresh();
        });
        Button choose = UiKit.button(c, "\uD83C\uDFB3  Choose pins\u2026", false, true);
        choose.setOnClickListener(v -> { hide(); Pins.show(act); });
        LinearLayout pinStack = UiKit.row(c, false);
        pinStack.addView(rowView(c, "Custom pins", "Puts a picture on the pins (all lanes): Brunswick Max Crown is built in, and you can add your own. Choose pins shows each one turning in 3D first. Looks only.", pinImageSwitch));
        pinStack.addView(choose, mt(c, 8)); pinStack.addView(pinImageLabel, mt(c, 8));
        bgLabel = UiKit.label(c, "", 12, UiKit.ACCENT, true);
        Switch bgSwitch = toggle(c, "bgImage", () -> {
            if (Config.b("bgImage", false)) {
                java.io.File f = Bg.image();
                if (f == null || !f.exists()) { Config.set("bgImage", false); hide(); Bg.show(act); return; }   // nothing picked yet
            }
            tickRefresh();
        });
        Button bgChoose = UiKit.button(c, "\uD83D\uDDBC  Choose picture\u2026", false, true);
        bgChoose.setOnClickListener(v -> { hide(); Bg.show(act); });
        LinearLayout bgStack = UiKit.row(c, false);
        bgStack.addView(rowView(c, "Alley background", "Puts your own picture behind the lanes instead of the room's (Orange Tenpin Bowl...): from Photos or Files, filled, fitted, stretched or tiled. Looks only.", bgSwitch));
        bgStack.addView(bgChoose, mt(c, 8)); bgStack.addView(bgLabel, mt(c, 8));
        stack.addView(card(2, group(c, "\uD83C\uDFA8", "Pins & display", "look", true, new View[]{ cell(c, fpsStack), cell(c, pinStack), cell(c, bgStack) })));

        // ---- Trajectory line (1.7.9)
        trajSwatches.clear();
        trajRgb.clear();
        LinearLayout swatchRow = UiKit.row(c, true);
        String[] colors = N.call("trajColors").split(";");
        for (int i = 0; i < colors.length; i++) {
            String[] f = colors[i].split(",");
            if (f.length < 4) continue;
            final int idx = i;
            int rgb = Color.rgb(Integer.parseInt(f[0]), Integer.parseInt(f[1]), Integer.parseInt(f[2]));
            View sw = new View(c);
            sw.setContentDescription(f[3]);
            sw.setOnClickListener(v -> {
                Config.set("trajColor", (double) idx);
                if (!Config.b("trajCustom", false)) { Config.set("trajCustom", true); syncSwitches(overlay); }   // picking a color means you want it
                syncTraj();
            });
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(UiKit.dp(c, 24), UiKit.dp(c, 24));   // 9 x 29 dp: fits a 320 dp card
            lp.rightMargin = UiKit.dp(c, 5);
            swatchRow.addView(sw, lp);
            trajSwatches.add(sw);
            trajRgb.add(rgb);
        }
        LinearLayout colorStack = UiKit.row(c, false);
        colorStack.addView(rowView(c, "Color", "The line's color (the game's own are purple and light blue).", null));
        colorStack.addView(swatchRow, mt(c, 8));
        trajAlphaLabel = UiKit.label(c, "", 16, UiKit.ACCENT, true);
        trajWidthLabel = UiKit.label(c, "", 16, UiKit.ACCENT, true);
        trajLengthLabel = UiKit.label(c, "", 16, UiKit.ACCENT, true);
        trajAlphaSlider = slider(c, 18);                                // 10..100 % in 5 % steps
        trajAlphaSlider.setOnSeekBarChangeListener(sliderListener(() -> { Config.set("trajAlpha", 0.10 + trajAlphaSlider.getProgress() * 0.05); syncTraj(); }));
        trajWidthSlider = slider(c, 58);                                // 0.1x..3x in 0.05x steps
        trajWidthSlider.setOnSeekBarChangeListener(sliderListener(() -> { Config.set("trajWidth", 0.10 + trajWidthSlider.getProgress() * 0.05); syncTraj(); }));
        trajLengthSlider = slider(c, 15);                               // 25..100 % in 5 % steps
        trajLengthSlider.setOnSeekBarChangeListener(sliderListener(() -> { Config.set("trajLength", 0.25 + trajLengthSlider.getProgress() * 0.05); syncTraj(); }));
        stack.addView(card(2, group(c, "\uD83C\uDFAF", "Trajectory line", "traj", true, new View[]{
                cell(c, rowView(c, "Custom trajectory line", "Draws the aim line the game shows before you throw your way: the color, how see-through and how wide it is, whether it fades toward the pins, and how far down the lane it goes (shorter, to aim at the arrows like a real bowler). Off: the game's own purple or light blue line. Looks only.", toggle(c, "trajCustom", null))),
                cell(c, colorStack),
                sliderCell(c, "Opacity", trajAlphaLabel, trajAlphaSlider, "100 % is solid; lower lets the lane show through.", () -> { Config.set("trajAlpha", 0.85); syncTraj(); }),
                sliderCell(c, "Width", trajWidthLabel, trajWidthSlider, "0.25x looks as wide as the game's own line; go up for a bolder line.", () -> { Config.set("trajWidth", 0.25); syncTraj(); }),
                sliderCell(c, "Length", trajLengthLabel, trajLengthSlider, "How much of the line shows, from your release toward the pins.", () -> { Config.set("trajLength", 1.0); syncTraj(); }),
                cell(c, rowView(c, "Fade toward the pins", "The line gets fainter the farther it goes.", toggle(c, "trajFade", null))) })));
        syncTraj();

        // ---- Help & diagnostics
        Button debug = UiKit.button(c, "Copy debug info", false, false);
        Button log = UiKit.button(c, "Copy log", false, false);
        Button net = UiKit.button(c, "Run connection test", false, false);
        // "debug" waits for Unity (up to 4 s): ask on a worker thread so the UI never freezes
        debug.setOnClickListener(v -> copyAsync(debug, "Copy debug info", false));
        log.setOnClickListener(v -> copyAsync(log, "Copy log", true));
        net.setOnClickListener(v -> { N.call("netTest"); net.setText("Testing (~20 s)..."); BP.UI.postDelayed(() -> net.setText("Run connection test"), 20000); });
        TextView dh = UiKit.label(c, "If something looks off, tap Copy debug info and paste it in a GitHub issue. The log records loading, the connection and network checks from the moment the game starts: run the connection test, wait ~20 s, then Copy log.", 12, UiKit.dim(0.6f), false);
        dh.setVisibility(Config.b("menuHelp", false) ? View.VISIBLE : View.GONE);
        helpLabels.add(dh);
        LinearLayout diag = UiKit.row(c, false);
        diag.addView(debug);
        LinearLayout logRow = UiKit.row(c, true);
        logRow.addView(log, UiKit.lpWeight(1)); logRow.addView(space(c, 8)); logRow.addView(net, UiKit.lpWeight(1));
        diag.addView(logRow, mt(c, 8)); diag.addView(dh, mt(c, 8));
        stack.addView(card(3, group(c, "\uD83E\uDE7A", "Help & diagnostics", "help", false, new View[]{ cell(c, diag) })));

        // ---- Menu button (an alternative/addition to shaking)
        LinearLayout btnStack = UiKit.row(c, false);
        btnStack.addView(rowView(c, "On-screen menu button", "An on-screen button you can tap to open the menu. Press, hold, and drag it to move it; it remembers where you put it. Shake and the three-finger tap keep working too.", toggle(c, "menuButton", () -> MenuButton.refresh())));
        stack.addView(card(3, group(c, "\uD83D\uDD18", "Menu button", "menubtn", false, new View[]{ cell(c, btnStack) })));

        // ---- Facebook login + diagnostics
        LinearLayout fb = UiKit.row(c, false);
        fb.addView(rowView(c, "Browser Facebook login", "The normal login hands off to the Facebook app, which rejects a re-signed app (\"invalid key hash\"). This makes login open Facebook in a browser tab instead, which logs in by App ID, not the app's signature. Uses the game's own Facebook app, and you log in on Facebook's real page. On: the only login that can work on a patched build. Change needs a restart to take full effect.", toggle(c, "fbWebLogin", null)));
        fb.addView(cell(c, rowView(c, "Log all server hosts", "Writes every server name the game looks up to the log (once each). After a login, Copy log shows whether your profile is fetched from Facebook or from the game's own servers. Leave off unless you're checking.", toggle(c, "logHosts", null))), mt(c, 8));
        stack.addView(card(3, group(c, "\uD83D\uDD11", "Account & login", "login", false, new View[]{ cell(c, fb) })));

        // ---- Back up my data
        Button backup = UiKit.button(c, "\uD83D\uDCE6  Back up my data", true, false);
        backup.setOnClickListener(v -> Backup.run(act));
        TextView backupHelp = UiKit.label(c, "Saves everything the game keeps on this phone - settings, local save data, and a cached Facebook session if you've logged in - to one file you can save to Drive, email to yourself, etc. A safety net if the game or its Facebook login ever stop working. Doesn't include anything from the game's servers. Keep the file private, like a password: the cached Facebook session in it can be used to get into your account.", 12, UiKit.dim(0.6f), false);
        stack.addView(card(3, group(c, "\uD83D\uDCBE", "Backup", "backup", false, new View[]{ cell(c, backup), cell(c, backupHelp) })));

        stack.addView(footer(c), mt(c, 12));

        ScrollView holder = UiKit.cardScroll(a, stack, Gravity.CENTER, 380);
        ov.addView(holder);
        return ov;
    }

    // ---- helpers ----
    static LinearLayout.LayoutParams mt(Context c, int topDp) { LinearLayout.LayoutParams p = UiKit.lp(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT); p.topMargin = UiKit.dp(c, topDp); return p; }
    static LinearLayout.LayoutParams mlH(Context c, int leftDp) { LinearLayout.LayoutParams p = UiKit.lp(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT); p.leftMargin = UiKit.dp(c, leftDp); return p; }
    static View space(Context c, int w) { View v = new View(c); v.setLayoutParams(UiKit.lp(UiKit.dp(c, w), 1)); return v; }

    static Switch handSwitch;                // Left-handed: the game's G_LEFT_HAND (from "state"), set through N.call("leftHand")
    static boolean handSyncing;
    static Switch toggle(Context c, final String key, final Runnable after) {
        final Switch s = UiKit.sw(c, Config.b(key, false));
        s.setOnCheckedChangeListener((bv, on) -> { Config.set(key, on); if (after != null) after.run(); });
        s.setTag(key);
        return s;
    }

    // one row: title (+ (i) and a hidden description), the control on the right
    static View rowView(Context c, String title, String help, View control) {
        LinearLayout top = UiKit.row(c, true);
        final TextView t = UiKit.label(c, title + (help != null ? "  \u24D8" : ""), 16, Color.WHITE, true);
        top.addView(t, UiKit.lpWeight(1));
        if (control != null) top.addView(control);
        LinearLayout col = UiKit.row(c, false);
        col.addView(top);
        if (help != null) {
            final TextView h = UiKit.label(c, help, 12, UiKit.dim(0.6f), false);
            h.setVisibility(Config.b("menuHelp", false) ? View.VISIBLE : View.GONE);
            helpLabels.add(h);
            col.addView(h, mt(c, 6));
            t.setOnClickListener(v -> h.setVisibility(h.getVisibility() == View.VISIBLE ? View.GONE : View.VISIBLE));
        }
        return col;
    }

    static View cell(Context c, View content) {
        LinearLayout cl = UiKit.row(c, false);
        int p = UiKit.dp(c, 12), ph = UiKit.dp(c, 14);
        cl.setPadding(ph, p, ph, p);
        cl.addView(content);
        return cl;
    }

    static View group(Context c, String icon, String title, final String key, boolean defOpen, View[] cells) {
        final boolean[] open = { prefBool("menuOpen." + key, defOpen) };
        LinearLayout g = UiKit.row(c, false);              // the card: its title (cyan) inside, then the rows
        g.setBackground(UiKit.round(UiKit.PANEL_BG, 12, c));
        LinearLayout headRow = UiKit.row(c, true);
        TextView head = UiKit.label(c, icon + "  " + title, 16, UiKit.ACCENT, true);
        final TextView chev = UiKit.label(c, "\u203A", 22, UiKit.dim(0.45f), true);
        headRow.addView(head, UiKit.lpWeight(1));
        headRow.addView(chev);
        headRow.setPadding(UiKit.dp(c, 14), UiKit.dp(c, 10), UiKit.dp(c, 14), UiKit.dp(c, 4));

        final LinearLayout panel = UiKit.row(c, false);
        for (int i = 0; i < cells.length; i++) {
            if (i > 0) { View sep = new View(c); sep.setBackgroundColor(UiKit.dim(0.07f)); sep.setLayoutParams(UiKit.lp(ViewGroup.LayoutParams.MATCH_PARENT, 1)); panel.addView(sep); }
            panel.addView(cells[i]);
        }
        chev.setRotation(open[0] ? 90 : 0);
        panel.setVisibility(open[0] ? View.VISIBLE : View.GONE);
        headRow.setOnClickListener(v -> {
            open[0] = !open[0];
            setPref("menuOpen." + key, open[0]);
            chev.setRotation(open[0] ? 90 : 0);
            panel.setVisibility(open[0] ? View.VISIBLE : View.GONE);
        });
        LinearLayout.LayoutParams glp = mt(c, 12);
        g.addView(headRow);
        g.addView(panel);
        LinearLayout wrap = UiKit.row(c, false);           // (the gap above each card)
        wrap.addView(g, glp);
        return wrap;
    }

    static SeekBar slider(Context c, int max) {
        SeekBar s = new SeekBar(c);
        s.setMax(max);
        s.getProgressDrawable().setTint(UiKit.ACCENT);
        s.getThumb().setTint(UiKit.ACCENT);
        return s;
    }

    interface Run { void run(); }
    static SeekBar.OnSeekBarChangeListener sliderListener(final Run onChange) {
        return new SeekBar.OnSeekBarChangeListener() {
            public void onProgressChanged(SeekBar sb, int p, boolean user) { if (user) onChange.run(); }
            public void onStartTrackingTouch(SeekBar sb) {}
            public void onStopTrackingTouch(SeekBar sb) {}
        };
    }

    static View sliderCell(Context c, String title, TextView value, SeekBar slider, String help, final Run reset) {
        View head = rowView(c, title, help, null);
        LinearLayout top = (LinearLayout) ((LinearLayout) head).getChildAt(0);
        top.addView(value);
        Button r = UiKit.button(c, "Reset", false, true);
        r.setOnClickListener(v -> reset.run());
        top.addView(r, mlH(c, 8));
        LinearLayout col = UiKit.row(c, false);
        col.addView(head);
        col.addView(slider, mt(c, 8));
        return cell(c, col);
    }

    static View footer(Context c) {
        LinearLayout col = UiKit.row(c, false);
        col.setGravity(Gravity.CENTER_HORIZONTAL);
        LinearLayout row1 = UiKit.row(c, true);
        row1.setGravity(Gravity.CENTER);   // this row is full width; without this its items sat at the left
        row1.addView(UiKit.image(c, N.bytes("logo"), 25));
        Button gh = linkButton(c, "BowlingPlus", "https://github.com/NicholasBly/BowlingPlus");
        Button donate = linkButton(c, "\u2665 Donate", "https://github.com/sponsors/NicholasBly");
        row1.addView(gh, mlH(c, 8));
        row1.addView(UiKit.label(c, "\u00B7", 15, UiKit.dim(0.35f), true), mlH(c, 8));
        row1.addView(donate, mlH(c, 8));
        col.addView(row1);
        Button updates = linkButton(c, "Check for updates", null);
        updates.setOnClickListener(v -> checkForUpdates());
        col.addView(updates, mt(c, 4));
        updateButton = UiKit.button(c, "", false, true);
        updateButton.setBackgroundColor(Color.TRANSPARENT);
        updateButton.setVisibility(View.GONE);
        updateButton.setOnClickListener(v -> { if (updateUrl != null) UiKit.openUrl(act, updateUrl); });
        col.addView(updateButton);
        return col;                                      // (the version line is in the header)
    }

    static Button linkButton(Context c, String title, final String url) {
        Button b = UiKit.button(c, title, false, true);
        b.setBackgroundColor(Color.TRANSPARENT);
        b.setTextColor(UiKit.ACCENT);
        b.setPaintFlags(b.getPaintFlags() | android.graphics.Paint.UNDERLINE_TEXT_FLAG);
        if (url != null) b.setOnClickListener(v -> UiKit.openUrl(act, url));
        return b;
    }

    // ---- live refresh ----
    static JSONObject lastState = new JSONObject();

    static void tickRefresh() {
        if (!stateFetchInFlight.compareAndSet(false, true)) return;   // one in flight is enough; this tick's data will arrive moments later
        IO.execute(() -> {
            String s = null;
            try { s = N.call("state"); } finally { stateFetchInFlight.set(false); }
            final String fs = s;
            if (fs != null) BP.UI.post(() -> applyState(fs));
        });
    }

    static void applyState(String s) {
        try { lastState = new JSONObject(s); Config.load(lastState.optJSONObject("cfg").toString()); } catch (Throwable ignored) {}
        if (!visible()) return;
        setText(statusLabel, lastState.optString("status"));
        setTextOrHide(ballLabel, lastState.optString("ball"));
        setTextOrHide(ballRackLabel, lastState.optString("customBall"));
        setText(arsenalLabel, lastState.optString("arsenal"));
        setTextOrHide(fpsLabel, lastState.optString("fps"));
        setTextOrHide(oilLabel, lastState.optString("oil"));
        String ob = lastState.optString("oilBall");
        setText(oilBallLabel, ob.isEmpty() ? "Pick up a ball in Practice to see its type." : "In your hand: " + ob);
        String pinName = Config.b("pinImage", false) ? Pins.activeName() : null;
        setText(pinImageLabel, pinName != null ? pinName + " \u00B7 " + lastState.optString("pinImage") : lastState.optString("pinImage"));
        setText(bgLabel, Bg.status());
        setText(pinPhysStats, lastState.optString("pinPhys"));
        int hand = lastState.optInt("leftHand", -1);
        if (handSwitch != null && hand >= 0 && handSwitch.isChecked() != (hand == 1)) {
            handSyncing = true; handSwitch.setChecked(hand == 1); handSyncing = false;
        }
        int best = Config.i("rampsBest", 0), last = lastState.optInt("rampsLast", -1);
        setTextOrHide(rampsLabel, best > 0 ? "Best game: " + best + (last >= 0 ? " \u00B7 last: " + last : "") : "");
        boolean safe = lastState.optBoolean("safe", false);
        int safeVis = safe ? View.VISIBLE : View.GONE;
        if (resumeButton.getVisibility() != safeVis) resumeButton.setVisibility(safeVis);
        boolean auto = Config.b("auto", false);
        setText(autoLabel, !auto ? "" : Config.b("spare", false)
                ? "Auto-racking " + pinsText(Config.i("mask", BF.ALL_PINS)) + " every frame"
                : "Turn on Spare shooting mode to use Auto-rack");
        int autoVis = auto ? View.VISIBLE : View.GONE;
        if (autoLabel.getVisibility() != autoVis) autoLabel.setVisibility(autoVis);
    }

    static void syncAll() {
        tickRefresh();
        syncHelpButton();
        for (TextView h : helpLabels) h.setVisibility(Config.b("menuHelp", false) ? View.VISIBLE : View.GONE);
        if (overlay == null) return;
        syncSwitches(overlay);
        speedSlider.setProgress((int) Math.round((Config.d("speed", 1) - 1) * 10));
        spinSlider.setProgress((int) Math.max(0, Math.round((Config.d("spin", 1) - 0.5) * 2)));
        updateSpeedLabels();
        syncWearButton();
        for (Switch q : quickSwitches) {
            boolean want = (Config.i("quickItems", 31) & (Integer) q.getTag()) != 0;
            if (q.isChecked() != want) q.setChecked(want);
        }
        showTab(curTab());
        if (loftSlider != null) loftSlider.setProgress((int) Math.round(Config.d("loftFt", 0) * 2));
        updateLoftLabel();
        syncPinFric();
        syncArsSortButton();
        syncColorButton();
        syncTraj();
    }

    static void syncSwitches(View v) {
        if (v instanceof Switch && v.getTag() instanceof String) {
            Switch s = (Switch) v;
            s.setChecked(Config.b((String) v.getTag(), s.isChecked()));
        } else if (v instanceof ViewGroup) {
            ViewGroup g = (ViewGroup) v;
            for (int i = 0; i < g.getChildCount(); i++) syncSwitches(g.getChildAt(i));
        }
    }

    static double recommendedPinFric() { return Config.b("pinRate2x", false) ? 0.25 : 0.40; }   // Game.cpp PinFriction()

    static void updatePinFricLabel() {
        if (pinFricLabel == null) return;
        double f = Config.d("pinFric", 0);
        boolean rec = f < 0.05;
        if (rec) f = recommendedPinFric();
        pinFricLabel.setText(String.format(java.util.Locale.US, rec ? "%.2f \u2605" : "%.2f", f));
    }

    static void syncPinFric() {
        if (pinFricSlider == null) return;
        double f = Config.d("pinFric", 0);
        pinFricSlider.setProgress((int) Math.round(((f >= 0.05 ? f : recommendedPinFric()) - 0.10) * 100));
        updatePinFricLabel();
    }

    static void updateLoftLabel() {
        if (loftLabel == null) return;
        double ft = Config.d("loftFt", 0);
        loftLabel.setText(ft < 0.25 ? "Off" : (ft == Math.floor(ft) ? String.format(java.util.Locale.US, "%.0f ft", ft) : String.format(java.util.Locale.US, "%.1f ft", ft)));
    }

    static final String[] ARS_KEYS = { "Original", "Name", "Power", "Hook", "Length", "RPM", "Condition" };

    static void syncArsSortButton() {
        if (arsSortButton == null) return;
        int k = Config.i("arsSort", 0);
        if (k < 0 || k >= ARS_KEYS.length) k = 0;
        boolean desc = Config.b("arsDesc", false);
        String dir = k == 0 ? "" : k == 1 ? (desc ? " Z\u2192A" : " A\u2192Z") : (desc ? " \u2193" : " \u2191");
        arsSortButton.setText(ARS_KEYS[k] + dir);
    }

    static void pickArsenalOrder(Activity a) {
        final List<String> names = new ArrayList<>();
        final List<int[]> opts = new ArrayList<>();                      // {key, desc}
        names.add("Original"); opts.add(new int[]{ 0, 0 });
        names.add("Name A\u2192Z"); opts.add(new int[]{ 1, 0 });
        names.add("Name Z\u2192A"); opts.add(new int[]{ 1, 1 });
        for (int k = 2; k < ARS_KEYS.length; k++) {
            names.add(ARS_KEYS[k] + ": high to low"); opts.add(new int[]{ k, 1 });
            names.add(ARS_KEYS[k] + ": low to high"); opts.add(new int[]{ k, 0 });
        }
        int cur = 0, k0 = Config.i("arsSort", 0);
        boolean d0 = Config.b("arsDesc", false);
        for (int i = 0; i < opts.size(); i++) if (opts.get(i)[0] == k0 && (k0 == 0 || (opts.get(i)[1] == 1) == d0)) cur = i;
        UiKit.choices(a, "Sort the Arsenal by", "Every time you open the Arsenal.", names.toArray(new String[0]), cur, which -> {
            Config.set("arsSort", (double) opts.get(which)[0]);
            Config.set("arsDesc", opts.get(which)[1] == 1);
            syncArsSortButton();
        });
    }

    static View rampsStack(Context c) {
        rampsLabel = UiKit.label(c, "", 12, UiKit.ACCENT, true);
        LinearLayout col = UiKit.row(c, false);
        col.addView(rowView(c, "Ramps & obstacles", "Every frame gets a random lane: ramps you have to roll over (28 layouts), Brunswick pin barstools to miss (14) or gates to get through (14: one or two barriers across the lane). Miss the ramp, or hit a barstool or a gate (the ball bounces off into the gutter), and the shot scores 0. Pick which ones you get below. In the 10th frame a ramp may slide across the lane. Replays show the lane each shot was bowled on. Your best game in this mode is kept. Practice only. Tip: the \uD83C\uDFB2 Mode button on the practice pattern screen picks a mode and starts the game again at frame 1.", toggle(c, "rampsMode", () -> tickRefresh())));
        final Switch[] kinds = new Switch[3];
        final String[] keys = { "roRamps", "roStools", "roGates" }, names = { "Ramps", "Barstools", "Gates" };
        for (int i = 0; i < 3; i++) {
            final Switch sw = UiKit.sw(c, Config.b(keys[i], true));
            final String key = keys[i];
            kinds[i] = sw;
            sw.setOnCheckedChangeListener((bv, on) -> {        // at least one stays on
                if (!on && !kinds[0].isChecked() && !kinds[1].isChecked() && !kinds[2].isChecked()) { sw.setChecked(true); return; }
                Config.set(key, on);
            });
            col.addView(rowView(c, names[i], null, sw), mt(c, 6));
        }
        col.addView(rampsLabel, mt(c, 6));
        return col;
    }

    // Tap the spin number: type the rpm a full-spin throw should have, or a multiplier (src/SpinInput.h reads it).
    static void typeSpin(Context c) {
        UiKit.ask(act, "Ball spin", "The rpm for a full-spin throw (the game's max is 600). Or a multiplier like 1.5x. 100 to 10,200 rpm.",
                new String[] { "" }, new String[] { String.valueOf(Math.round(600 * Config.d("spin", 1))) }, new String[] { "e.g. 450" },
                android.text.InputType.TYPE_CLASS_TEXT | android.text.InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS, "Set", v -> {
                    String m = N.call("spinText", v[0]);
                    if (m == null || m.isEmpty()) return;               // not a number: nothing changes
                    double x = Double.parseDouble(m);
                    Config.set("spin", x);
                    spinSlider.setProgress((int) Math.max(0, Math.round((x - 0.5) * 2)));
                    updateSpeedLabels();
                });
    }

    static final String[] WEAR = { "Real", "Faster (2x)", "Fastest (4x)" };
    static void syncWearButton() {
        int w = Math.max(0, Math.min(2, Config.i("oilWearX", 0)));
        if (oilWearButton != null) oilWearButton.setText(WEAR[w]);
    }
    static void pickWear(Context c) {
        UiKit.choices(act, "Wear speed", "How fast your ball wears the oil", WEAR, Math.max(0, Math.min(2, Config.i("oilWearX", 0))), which -> {
            Config.set("oilWearX", (double) which);
            syncWearButton();
        });
    }
    static void pickCover(Context c) {
        String[] items = { "From its spec sheet", "Reactive", "Urethane", "Plastic" };
        UiKit.choices(act, "Ball type", "For the ball in your hand", items, -1, which -> {
            N.call("coverSet", String.valueOf(which - 1));
            BP.UI.postDelayed(Menu::tickRefresh, 600);
        });
    }

    // a card in one of the tabs (0 Play, 1 Oil, 2 Look, 3 Setup): shown only on its tab
    static View card(int tab, View v) {
        tabCards.add(v);
        tabCardTabs.add(tab);
        v.setVisibility(tab == curTab() ? View.VISIBLE : View.GONE);
        return v;
    }
    // the open tab's cyan line: 2 dp along the bottom, the middle ~90% of the tab wide
    static android.graphics.drawable.Drawable tabLine(Context c) {
        android.graphics.drawable.GradientDrawable line = UiKit.round(UiKit.ACCENT, 1, c);
        android.graphics.drawable.LayerDrawable l = new android.graphics.drawable.LayerDrawable(new android.graphics.drawable.Drawable[]{ line });
        int inset = UiKit.dp(c, 6);
        l.setLayerInset(0, inset, UiKit.dp(c, 38), inset, 0);
        return l;
    }
    static int curTab() { int t = Config.i("menuTab", 0); return t < 0 || t > 3 ? 0 : t; }
    static void showTab(int tab) {
        for (int i = 0; i < tabCards.size(); i++) tabCards.get(i).setVisibility(tabCardTabs.get(i) == tab ? View.VISIBLE : View.GONE);
        for (int i = 0; i < tabButtons.size(); i++) {
            Button b = tabButtons.get(i);
            boolean on = i == tab;
            b.setTextColor(on ? UiKit.ACCENT : UiKit.dim(0.75f));
            b.setTypeface(UiKit.font(on ? 600 : 500));
            b.setBackground(on ? tabLine(b.getContext()) : null);
        }
        if (searchField != null) searchField.clearFocus();
    }

    static void updateSpeedLabels() {
        double spin = Config.d("spin", 1), speed = Config.d("speed", 1);
        if (spinLabel != null) {
            String l = N.call("spinLabel", Double.toString(spin));   // the same label as iOS (src/SpinInput.h)
            spinLabel.setText(l != null ? l : String.format("%.2fx", spin));
        }
        if (speedLabel != null) speedLabel.setText(String.format("%.1fx", speed));
    }

    // The trajectory card's sliders, values and the picked color's ring.
    static void syncTraj() {
        if (trajAlphaSlider == null || act == null) return;
        double a = Config.d("trajAlpha", 0.85), w = Config.d("trajWidth", 0.25), l = Config.d("trajLength", 1);
        trajAlphaSlider.setProgress((int) Math.round((a - 0.10) / 0.05));
        trajWidthSlider.setProgress((int) Math.round((w - 0.10) / 0.05));
        trajLengthSlider.setProgress((int) Math.round((l - 0.25) / 0.05));
        trajAlphaLabel.setText(Math.round(a * 100) + " %");
        trajWidthLabel.setText(String.format(java.util.Locale.US, "%.2fx", w));
        trajLengthLabel.setText(Math.round(l * 100) + " %");
        int pick = Config.i("trajColor", 0);
        for (int i = 0; i < trajSwatches.size(); i++) {
            boolean on = i == pick;
            trajSwatches.get(i).setBackground(UiKit.roundStroke(trajRgb.get(i), 12, on ? Color.WHITE : Color.argb(64, 255, 255, 255), on ? 3 : 1, act));
        }
    }

    static void syncColorButton() {
        double hue = Config.d("oilHue", -1);
        if (oilColorButton == null) return;
        int color = hue < 0 ? Color.rgb(219, 179, 128) : Color.HSVToColor(new float[]{ (float) (hue * 360), 0.85f, 0.95f });
        oilColorButton.setBackground(UiKit.round(color, 15, act));
        oilColorButton.setText(hue < 0 ? "game" : "");
        oilColorButton.setTextSize(10);
        oilColorButton.setTextColor(Color.rgb(50, 50, 50));
    }

    static void toggleHelp() {
        boolean on = !Config.b("menuHelp", false);
        Config.set("menuHelp", on);
        syncHelpButton();
        for (TextView h : helpLabels) h.setVisibility(on ? View.VISIBLE : View.GONE);
    }

    static void syncHelpButton() {
        if (helpButton == null) return;
        boolean on = Config.b("menuHelp", false);
        helpButton.setText("\u24D8");
        helpButton.setTextColor(on ? UiKit.ACCENT : UiKit.dim(0.7f));
        helpButton.setBackground(UiKit.round(on ? UiKit.accent(0.16f) : UiKit.dim(0.1f), 17, act));
    }

    static void onPinPicked(String msg) { if (pinImageLabel != null) pinImageLabel.setText(msg); tickRefresh(); }

    static void copyAsync(final Button b, final String reset, final boolean withLog) {
        b.setText("Collecting\u2026");
        IO.execute(() -> {
            String text = N.call("debug");
            if (withLog) text = text + "\n" + N.call("log");
            final String t = text;
            BP.UI.post(() -> { try { copy(b, reset, t); } catch (Throwable ignored) {} });
        });
    }

    static void copy(Button b, String reset, String text) {
        android.content.ClipboardManager cm = (android.content.ClipboardManager) act.getSystemService(Context.CLIPBOARD_SERVICE);
        cm.setPrimaryClip(android.content.ClipData.newPlainText("BowlingPlus", text == null ? "" : text));
        b.setText("Copied!");
        BP.UI.postDelayed(() -> b.setText(reset), 2500);
    }

    // ---- "Find a ball": the maker, then the ball (the built-in list, BFBallBrandsJson / BFBallFindJson), then the import;
    // and the ready-made balls

    // The ready-made balls as a list to pick from (the menu's own panel, as Find a ball's): picked, imported like its link.
    static void readyMade(final Activity a) {
        try {
            final org.json.JSONArray ps = new org.json.JSONArray(N.call("ballPresets", ""));
            if (ps.length() == 0) return;
            String[] titles = new String[ps.length()];
            for (int i = 0; i < ps.length(); i++) titles[i] = ps.getJSONObject(i).optString("name");
            UiKit.choices(a, "Ready-made balls", "Checked: they come out right.", titles, -1, which -> {
                String u = ps.optJSONObject(which) == null ? "" : ps.optJSONObject(which).optString("url");
                if (!u.isEmpty()) { ballField.setText(u); importBall(u); }
            });
        } catch (Throwable ignored) {}
    }

    static void findBall(final Activity a) {
        try {
            final org.json.JSONArray brands = new org.json.JSONArray(N.call("ballBrands", ""));
            String[] titles = new String[brands.length()];
            for (int i = 0; i < brands.length(); i++) {
                JSONObject b = brands.getJSONObject(i);
                int n = b.optInt("count"), t = b.optInt("turntables");
                titles[i] = b.optString("brand") + "  (" + n + (t > 0 ? ", " + t + " with a 360\u00B0 view" : "") + ")";
            }
            UiKit.choices(a, "Find a ball", "Pick the maker, then the ball. Balls the game already has aren't listed. A 360\u00B0 view makes the whole ball; the others come from one photo.", titles, -1, which -> {
                try {
                    String brand = brands.getJSONObject(which).optString("brand");
                    showBalls(a, new org.json.JSONArray(N.call("ballFind", brand + "\n")), brand, false);
                } catch (Throwable ignored) {}
            });
        } catch (Throwable ignored) {}
    }

    // A list of balls with a box that narrows it as you type; picking one imports it.
    static void showBalls(final Activity a, final org.json.JSONArray balls, String title, boolean withBrand) {
        final UiKit.Sheet sh = UiKit.sheet(a, title, "360\u00B0: the whole ball from its maker's 360\u00B0 view. \u2713: checked, comes out right.");
        final EditText filter = UiKit.field(a, "Type to narrow the list");
        filter.setInputType(android.text.InputType.TYPE_CLASS_TEXT | android.text.InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);
        sh.col.addView(filter, UiKit.gap(a, 12));
        final TextView none = UiKit.label(a, "No ball by that name in the list. You can still paste its page's link in the menu.", 12, UiKit.dim(0.6f), false);
        sh.col.addView(none, UiKit.gap(a, 8));
        final List<Button> rows = new ArrayList<>();
        final List<String> keys = new ArrayList<>();
        for (int i = 0; i < balls.length(); i++) {
            JSONObject b = balls.optJSONObject(i);
            String t = (withBrand ? b.optString("brand") + " " : "") + b.optString("name") + (b.optBoolean("turntable") ? "  \u00B7 360\u00B0" : "") + (b.optBoolean("checked") ? "  \u2713" : "");
            final String url = b.optString("url");
            rows.add(sh.add(t, false, () -> { ballField.setText(url); importBall(url); }));
            keys.add(filterKey(t));
        }
        final Runnable narrow = () -> {
            String k = filterKey(filter.getText().toString());
            int shown = 0;
            for (int i = 0; i < rows.size(); i++) {
                boolean on = k.isEmpty() || keys.get(i).contains(k);
                rows.get(i).setVisibility(on ? View.VISIBLE : View.GONE);
                if (on) shown++;
            }
            none.setVisibility(shown == 0 ? View.VISIBLE : View.GONE);
        };
        filter.addTextChangedListener(new android.text.TextWatcher() {
            public void beforeTextChanged(CharSequence s, int st, int c, int af) {}
            public void onTextChanged(CharSequence s, int st, int b, int c) {}
            public void afterTextChanged(android.text.Editable e) { narrow.run(); }
        });
        narrow.run();
        sh.cancel("Cancel");
        sh.show(Gravity.TOP);
    }

    static volatile JSONObject lastBuild;   // the last import's result (for its RG question)

    // RG and differential for a library ball (the page had none, or the box's numbers): ballSetRg.
    static void askRg(final Activity a, final int id, final String name, double rg, double diff, String why) {
        UiKit.ask(a, "RG and differential: " + name, why != null && !why.isEmpty() ? why : "The 15 lb numbers from its box or a review. Hook and Length follow them.",
                new String[] { "RG (2.300 to 2.900)", "Differential (0.000 to 0.080)" },
                new String[] { String.format(java.util.Locale.ROOT, "%.3f", rg), String.format(java.util.Locale.ROOT, "%.3f", diff) },
                new String[] { "RG", "Differential" },
                android.text.InputType.TYPE_CLASS_NUMBER | android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL, "Save", v -> {
                    String r = N.call("ballSetRg", id + " " + v[0] + " " + v[1]);
                    try {
                        JSONObject j = new JSONObject(r);
                        setText(ballStatus, j.optBoolean("ok") ? name + ": " + j.optString("line") + "." : "Couldn't use those numbers: " + j.optString("error") + ".");
                    } catch (Throwable t) { setText(ballStatus, "Couldn't use those numbers."); }
                    refreshBallList();
                });
    }

    // A web address rather than a ball's name: http, www., .com, or a dot and a slash (a name can have a slash: Identity B/C/P).
    static boolean isBallLink(String t) {
        String l = t.toLowerCase(java.util.Locale.ROOT);
        return l.startsWith("http") || l.contains("www.") || l.contains(".com") || (l.contains(".") && l.contains("/"));
    }

    // A list entry reduced for the filter box: lower case, letters and digits only, "!q" as "iq" (Storm's !Q balls).
    static String filterKey(String t) {
        String l = t.toLowerCase(java.util.Locale.ROOT).replace("!q", "iq");
        StringBuilder o = new StringBuilder();
        for (int i = 0; i < l.length(); i++) { char ch = l.charAt(i); if ((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9')) o.append(ch); }
        return o.toString();
    }

    // ---- custom balls: the import runs on its own thread (the page, then its photo), the native side does the rest
    static void importBall(String link) {
        if (link.isEmpty()) { setText(ballStatus, "Type a ball's name or paste its page first, or tap Find a ball."); return; }
        if (!isBallLink(link)) {   // a name (even with a slash, Identity B/C/P): the built-in list
            try {
                org.json.JSONArray hits = new org.json.JSONArray(N.call("ballFind", "\n" + link));
                boolean one = hits.length() == 1 || (hits.length() > 1 && hits.getJSONObject(0).optBoolean("exact") && !hits.getJSONObject(1).optBoolean("exact"));
                if (hits.length() == 0) { setText(ballStatus, "No ball called \u201C" + link + "\u201D in the list. Tap Find a ball to browse by maker, or paste the link to its page."); return; }
                if (!one) { if (BP.activity != null) showBalls(BP.activity, hits, "Balls matching \u201C" + link + "\u201D", true); return; }
                link = hits.getJSONObject(0).optString("url");
                ballField.setText(link);
            } catch (Throwable t) { setText(ballStatus, "Couldn't search the list: " + t.getMessage()); return; }
        }
        final String theLink = link;
        setText(ballStatus, "Reading the page\u2026");
        new Thread(() -> {
            lastBuild = null;
            final String fm = importBallNow(theLink, found -> BP.UI.post(() -> setText(ballStatus, "Found " + found + ", getting its picture\u2026")));
            final JSONObject built = lastBuild;
            BP.UI.post(() -> {
                setText(ballStatus, fm);
                refreshBallList();
                if (built != null && built.optBoolean("rgAsk") && BP.activity != null)   // no RG / differential on the page, or a light ball's: ask
                    askRg(BP.activity, built.optInt("id"), built.optString("name"), built.optDouble("rg"), built.optDouble("diff"), built.optString("rgWhy"));
            });
        }).start();
    }

    interface Found { void name(String n); }

    // The whole import, blocking (the menu's thread, or the emulator trial's "importBall"): what to tell the player.
    static String importBallNow(String link, Found found) {
        if (!isBallLink(link)) {   // a name (the emulator trial): the built-in list
            try {
                org.json.JSONArray hits = new org.json.JSONArray(N.call("ballFind", "\n" + link));
                if (hits.length() == 0) return "No ball called \u201C" + link + "\u201D in the list.";
                if (hits.length() > 1 && !(hits.getJSONObject(0).optBoolean("exact") && !hits.getJSONObject(1).optBoolean("exact")))
                    return hits.length() + " balls match \u201C" + link + "\u201D, the first " + hits.getJSONObject(0).optString("brand") + " " + hits.getJSONObject(0).optString("name");
                link = hits.getJSONObject(0).optString("url");
            } catch (Throwable t) { return "Couldn't search the list: " + t.getMessage(); }
        }
        try {
            String url = N.call("ballUrl", link);
            String ready = N.call("ballReadyMade", link);   // a ready-made ball with its own numbers: no page to read
            JSONObject p = new JSONObject(ready != null && !ready.isEmpty() ? ready
                    : N.call("ballParse", url + "\n" + new String(httpGet(url, 6 << 20), "UTF-8")));
            if (!p.optBoolean("ok")) throw new Exception(p.optString("error", "nothing found"));
            if (found != null) found.name(p.optString("name"));
            String spin = p.optString("spin");
            String wu = p.optString("weightsUrl"), wb = p.optString("weightsBody");
            if (!wu.isEmpty() && !wb.isEmpty()) {   // Storm-family: the page shows one weight's RG; the store has the 15 lb ball's
                String reply = "";
                try { reply = new String(httpPostJson(wu, wb, 4 << 20), "UTF-8"); } catch (Throwable t) { }
                N.call("ballWeights", reply);   // nothing back: the page's numbers stay
            }
            int frames = p.optInt("frames"), got = 0;
            org.json.JSONArray sides = p.optJSONArray("frameUrls");   // a ready-made ball's photos of its sides
            if (sides != null && sides.length() == 0) sides = null;
            for (int k = 0; (!spin.isEmpty() || sides != null) && k < frames; k++) {   // Storm's 360-degree view, or the sides
                try {
                    String fu = sides != null ? sides.getString(k) : spin + String.format(java.util.Locale.US, "%05d.png", k);
                    byte[] fb = httpGet(fu, 8 << 20);
                    android.graphics.Bitmap fbm = android.graphics.BitmapFactory.decodeByteArray(fb, 0, fb.length);
                    int[] wh = new int[2];
                    byte[] rgba = fbm == null ? null : rgbaOf(fbm, sides != null ? 1000 : 480, wh);
                    if (rgba != null && N.ballFrame(k, frames, rgba, wh[0], wh[1])) got++;
                } catch (Throwable e) { if (k == 0 && sides == null) break; }   // no viewer after all: the photo alone
                if (found != null && sides != null) found.name(p.optString("name") + " (photos " + got + "/" + frames + ")");
                else if (found != null && got > 0 && got % 6 == 0) found.name(p.optString("name") + " (360\u00B0 view " + got + "/" + frames + ")");
            }
            byte[] rgba = null;
            int[] wh = new int[2];
            try {
                byte[] img = httpGet(p.optString("image"), 24 << 20);
                android.graphics.Bitmap bm = android.graphics.BitmapFactory.decodeByteArray(img, 0, img.length);
                if (bm == null) throw new Exception("its picture couldn't be read");
                rgba = rgbaOf(bm, 1600, wh);   // plenty for a 512 sheet
            } catch (Throwable e) { if (sides == null || got < 2) throw e; }   // the sides came: the photo's only the arsenal's picture
            JSONObject r = new JSONObject(N.ballBuild(rgba, wh[0], wh[1]));
            if (!r.optBoolean("ok")) throw new Exception(r.optString("error", "it couldn't be made"));
            lastBuild = r;
            String how = r.optBoolean("turntable") ? " (from its 360\u00B0 view)" : r.optBoolean("frontBack") ? " (from photos of its front and back)"
                    : r.optInt("views") > 0 ? " (from " + r.optInt("views") + " photos of its sides)" : "";
            return "Added " + r.optString("name") + how + ": " + r.optString("line") + ". It's the ball in use: it joins your arsenal in Practice.";
        } catch (Throwable e) {
            return "Couldn't import that ball: " + (e.getMessage() == null ? e.toString() : e.getMessage());
        }
    }

    // A bitmap as RGBA bytes (rows top to bottom), no side over max; wh gets its size.
    static byte[] rgbaOf(android.graphics.Bitmap bm, int max, int[] wh) {
        int w = bm.getWidth(), h = bm.getHeight();
        if (Math.max(w, h) > max) {
            float k = (float) max / Math.max(w, h);
            bm = android.graphics.Bitmap.createScaledBitmap(bm, Math.max(1, Math.round(w * k)), Math.max(1, Math.round(h * k)), true);
            w = bm.getWidth(); h = bm.getHeight();
        }
        int[] argb = new int[w * h];
        bm.getPixels(argb, 0, w, 0, 0, w, h);
        byte[] rgba = new byte[w * h * 4];
        for (int i = 0; i < argb.length; i++) {
            int c = argb[i];
            rgba[i * 4] = (byte) (c >> 16); rgba[i * 4 + 1] = (byte) (c >> 8); rgba[i * 4 + 2] = (byte) c; rgba[i * 4 + 3] = (byte) (c >>> 24);
        }
        wh[0] = w; wh[1] = h;
        return rgba;
    }

    // A GET, tried again after a pause when the site says it's busy (429 / 5xx: Shopify stores do that to quick requests).
    static byte[] httpGet(String url, int max) throws Exception {
        for (int attempt = 1; ; attempt++) {
            try { return httpGetOnce(url, max); }
            catch (BusyException e) { if (attempt >= 4) throw new Exception("the site is busy (" + e.code + "), try again in a minute"); Thread.sleep(1500L * attempt); }
        }
    }

    static class BusyException extends Exception { final int code; BusyException(int c) { code = c; } }

    // A JSON POST: a Storm-family store's product search (every weight's RG). Throws unless it answers 200.
    static byte[] httpPostJson(String url, String json, int max) throws Exception {
        java.net.HttpURLConnection c = (java.net.HttpURLConnection) new java.net.URL(url).openConnection();
        c.setRequestMethod("POST");
        c.setDoOutput(true);
        c.setRequestProperty("User-Agent", "Mozilla/5.0 (Linux; Android 14) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/124.0 Mobile Safari/537.36");
        c.setRequestProperty("Content-Type", "application/json");
        c.setRequestProperty("X-Requested-With", "XMLHttpRequest");
        c.setConnectTimeout(20000); c.setReadTimeout(30000);
        java.io.OutputStream os = c.getOutputStream();
        os.write(json.getBytes("UTF-8"));
        os.close();
        int code = c.getResponseCode();
        if (code != 200) throw new Exception("the store answered " + code);
        java.io.InputStream in = c.getInputStream();
        java.io.ByteArrayOutputStream out = new java.io.ByteArrayOutputStream();
        byte[] buf = new byte[65536];
        int n;
        while ((n = in.read(buf)) > 0) { out.write(buf, 0, n); if (out.size() > max) throw new Exception("the reply is too big"); }
        in.close();
        return out.toByteArray();
    }

    static byte[] httpGetOnce(String url, int max) throws Exception {
        java.net.HttpURLConnection c = (java.net.HttpURLConnection) new java.net.URL(url).openConnection();
        c.setRequestProperty("User-Agent", "Mozilla/5.0 (Linux; Android 14) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/124.0 Mobile Safari/537.36");
        c.setRequestProperty("Accept", "*/*");
        c.setConnectTimeout(20000); c.setReadTimeout(30000);
        c.setInstanceFollowRedirects(true);
        int code = c.getResponseCode();
        if (code == 429 || code >= 500) throw new BusyException(code);
        if (code != 200) throw new Exception("the site answered " + code);
        java.io.InputStream in = c.getInputStream();
        java.io.ByteArrayOutputStream out = new java.io.ByteArrayOutputStream();
        byte[] buf = new byte[65536];
        int n;
        while ((n = in.read(buf)) > 0) { out.write(buf, 0, n); if (out.size() > max) throw new Exception("the page is too big"); }
        in.close();
        return out.toByteArray();
    }

    static boolean ballsOpen, ballDetailsOpen;   // 2.0.1: Your balls (folded at first) and the shown ball's details

    // The ball in your hand (2.0.1; else the one in use): its spinning preview, a line about it (its page's details on
    // request), Ball mods and its picture; under it Your balls, folded at first: each ball on the rack or not, and its
    // Ball mods (drilling, surface, RG / diff, delete).
    static void refreshBallList() {
        if (ballList == null) return;
        IO.execute(() -> {
            String s = N.call("ballList", "");
            BP.UI.post(() -> {
                ballList.removeAllViews();
                ballPicRow.removeAllViews();
                Context c = ballList.getContext();
                JSONObject active = null, held = null;
                try {
                    org.json.JSONArray a = new org.json.JSONArray(s == null ? "[]" : s);
                    for (int i = 0; i < a.length(); i++) {
                        JSONObject b = a.getJSONObject(i);
                        if (b.optBoolean("active")) active = b;
                        if (b.optBoolean("held")) held = b;
                    }
                    if (a.length() > 0) {
                        Button fold = UiKit.button(c, (ballsOpen ? "\u25BE" : "\u25B8") + "  Your balls (" + a.length() + ")", false, true);
                        fold.setGravity(Gravity.CENTER_VERTICAL | Gravity.START);
                        fold.setOnClickListener(v -> { ballsOpen = !ballsOpen; refreshBallList(); });
                        ballList.addView(fold, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));
                    }
                    for (int i = 0; ballsOpen && i < a.length(); i++) {
                        JSONObject b = a.getJSONObject(i);
                        final int id = b.optInt("id");
                        final boolean on = b.optBoolean("onRack"), inHand = b.optBoolean("held");
                        LinearLayout text = UiKit.row(c, false);
                        String tag = inHand ? "  \u270B in your hand" : on ? "  \u2022 on the rack" : "";
                        text.addView(UiKit.label(c, b.optString("brand") + " " + b.optString("name") + tag, 14, on || inHand ? UiKit.ACCENT : Color.WHITE, true));
                        text.addView(UiKit.label(c, b.optString("line"), 12, UiKit.dim(0.6f), false));
                        ballList.addView(text, mt(c, 10));
                        // one button for the rack (a rack preset on: in it or not; none on: the ball in use), one for its mods
                        LinearLayout row = UiKit.row(c, true);
                        Button rack = UiKit.button(c, on ? "Remove from rack" : "Add to rack", !on, true);
                        rack.setOnClickListener(v -> IO.execute(() -> {
                            String r = N.call(on ? "rackRemoveCustom" : "rackAddCustom", String.valueOf(id));
                            if (r == null || r.isEmpty()) N.call("ballSelect", String.valueOf(on ? 0 : id));
                            final String msg = r == null || r.isEmpty() ? "" : (on ? "Taken off " : "Added to ") + r + ".";
                            BP.UI.post(() -> { if (!msg.isEmpty()) setText(ballStatus, msg); refreshRacks(); refreshBallList(); });
                        }));
                        row.addView(rack, UiKit.lpWeight(1));
                        Button mods = UiKit.button(c, "Ball mods\u2026", b.optBoolean("rgAsk"), true);
                        mods.setOnClickListener(v -> drill(act, id));
                        LinearLayout.LayoutParams mp = UiKit.lpWeight(1);
                        mp.leftMargin = UiKit.dp(c, 8);
                        row.addView(mods, mp);
                        ballList.addView(row, mt(c, 4));
                    }
                } catch (Throwable ignored) {}
                final boolean inHand = held != null;
                if (held != null) active = held;              // the spinning ball (ballPreview picks the same one)
                boolean has = active != null;
                ballSpinHolder.setVisibility(has ? View.VISIBLE : View.GONE);
                ballDetails.setVisibility(has ? View.VISIBLE : View.GONE);
                ballPicRow.setVisibility(has ? View.VISIBLE : View.GONE);
                ballSpin.reload();
                if (!has) return;
                String head = active.optString("brand") + " " + active.optString("name") + (inHand ? " (in your hand)" : " (in use)");
                ballDetails.setText(head + "\n" + (ballDetailsOpen ? active.optString("details") : active.optString("line")));
                final int id = active.optInt("id");
                final boolean site = active.optBoolean("custom");
                LinearLayout row = UiKit.row(c, true);
                Button mods = UiKit.button(c, "Ball mods (" + active.optString("layout", "pin down") + ")\u2026", true, true);
                mods.setOnClickListener(v -> drill(act, id));
                row.addView(mods, UiKit.lpWeight(1));
                Button pic = UiKit.button(c, "Picture\u2026", false, true);
                pic.setOnClickListener(v -> {
                    String[] opts = site ? new String[] { "Use my own picture", "Back to the website's picture" } : new String[] { "Use my own picture" };
                    UiKit.choices(act, "Its picture", "Your own: a ball photo, or any picture to wrap round it.", opts, -1, k -> {
                        if (k == 1) { N.call("ballSite", String.valueOf(id)); setText(ballStatus, "Back to the website's picture."); refreshBallList(); return; }
                        Pickers.pickImage(act, bmp -> {
                            if (bmp == null) return;
                            setText(ballStatus, "Making its look from your picture\u2026");
                            IO.execute(() -> {
                                int[] wh = new int[2];
                                byte[] rgba = rgbaOf(bmp, 1600, wh);
                                String r = N.ballPicture(id, rgba, wh[0], wh[1]);
                                String msg;
                                try { JSONObject j = new JSONObject(r); msg = j.optBoolean("ok") ? "Your picture is on it (" + j.optString("how") + ")." : "Couldn't use that picture: " + j.optString("error"); }
                                catch (Throwable e) { msg = "Couldn't use that picture."; }
                                final String fm = msg;
                                BP.UI.post(() -> { setText(ballStatus, fm); refreshBallList(); });
                            });
                        });
                    });
                });
                LinearLayout.LayoutParams pp = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
                pp.leftMargin = UiKit.dp(c, 8);
                row.addView(pic, pp);
                ballPicRow.addView(row);
                Button det = UiKit.button(c, ballDetailsOpen ? "\u25BE Fewer details" : "\u25B8 All its details", false, true);
                det.setGravity(Gravity.CENTER_VERTICAL | Gravity.START);
                det.setOnClickListener(v -> { ballDetailsOpen = !ballDetailsOpen; refreshBallList(); });
                ballPicRow.addView(det, mt(c, 6));
            });
        });
    }

    // The release window's Drill / RG / diff copies ("drill <id>" / "rg <id>"): BowlingPlus's panel for that ball.
    static void openReleaseTap(final Activity a, String what) {
        String[] w = what.split(" ");
        if (a == null || w.length < 2) return;
        final int id;
        try { id = Integer.parseInt(w[1]); } catch (Throwable e) { return; }
        if (w[0].equals("drill") || w[0].equals("mods")) { drill(a, id); return; }   // (the Ball mods screen: drilling, surface, RG)
        IO.execute(() -> {
            String s = N.call("ballList", "");
            BP.UI.post(() -> {
                try {
                    org.json.JSONArray arr = new org.json.JSONArray(s == null ? "[]" : s);
                    for (int i = 0; i < arr.length(); i++) {
                        JSONObject b = arr.getJSONObject(i);
                        if (b.optInt("id") == id) askRg(a, id, b.optString("name"), b.optDouble("rg"), b.optDouble("diff"), null);
                    }
                } catch (Throwable ignored) {}
            });
        });
    }

    // ---- Racks (2.0.1): the presets, put on, edited, renamed, deleted; a new one from the rack as it is or picked
    static void refreshRacks() {
        if (rackList == null) return;
        IO.execute(() -> {
            String s = N.call("rackList", "");
            BP.UI.post(() -> {
                rackList.removeAllViews();
                Context c = rackList.getContext();
                JSONObject d;
                try { d = new JSONObject(s == null ? "{}" : s); } catch (Throwable e) { d = new JSONObject(); }
                org.json.JSONArray rs = d.optJSONArray("racks");
                if (rs == null) rs = new org.json.JSONArray();
                racks = rs;
                int active = d.optInt("active");
                rackList.addView(UiKit.label(c, "Up to 10 sets of balls to swap onto your rack in Practice. At the rack, the Quick bar's RACKS button shows a dial at the right: tap it for the next rack, or turn it. Rack 1 is your own (the game's), and leaving Practice puts it back.", 12, UiKit.dim(0.6f), false));
                final boolean dialOn = d.optBoolean("dial");                       // the same as the Quick bar's RACKS
                Switch dialSw = UiKit.sw(c, dialOn);
                dialSw.setOnCheckedChangeListener((bv, on) -> { if (on != dialOn) IO.execute(() -> { N.call("rackDialToggle", ""); BP.UI.post(Menu::refreshRacks); }); });
                rackList.addView(rowView(c, "Dial at the rack", "Also the Quick bar's RACKS button.", dialSw), mt(c, 6));
                if (!d.optBoolean("ready")) rackList.addView(UiKit.label(c, "Open Practice once so BowlingPlus can list your balls.", 12, UiKit.ACCENT, false), mt(c, 6));
                for (int i = 0; i < rs.length(); i++) {
                    JSONObject r = rs.optJSONObject(i);
                    if (r == null) continue;
                    final int idx = r.optInt("index");
                    final boolean on = active == idx + 1;
                    StringBuilder names = new StringBuilder();
                    org.json.JSONArray bl = r.optJSONArray("balls");
                    for (int k = 0; bl != null && k < bl.length(); k++) { if (k > 0) names.append(", "); names.append(bl.optJSONObject(k) == null ? "" : bl.optJSONObject(k).optString("name")); }
                    rackList.addView(UiKit.label(c, r.optString("name") + (on ? "  (on the rack)" : ""), 14, on ? UiKit.ACCENT : Color.WHITE, true), mt(c, 10));
                    rackList.addView(UiKit.label(c, names.length() > 0 ? names.toString() : "No balls yet", 12, UiKit.dim(0.6f), false));
                    LinearLayout row = UiKit.row(c, true);
                    Button put = UiKit.button(c, on ? "On" : "Put on", !on, true);
                    put.setOnClickListener(v -> { N.call("rackSelect", String.valueOf(idx + 1)); refreshRacks(); refreshBallList(); });
                    row.addView(put, UiKit.lpWeight(1));
                    final JSONObject rr = r;
                    // Edit (2.0.1: one button, not three): its balls, its name, or delete it
                    Button edit = UiKit.button(c, "Edit\u2026", false, true);
                    edit.setOnClickListener(v -> UiKit.choices(act, rr.optString("name"), null,
                            new String[] { "Change its balls\u2026", "Rename\u2026", "Delete" }, -1, k -> {
                        if (k == 0) pickRack(act, idx, rr.optString("name"), rr.optJSONArray("balls"));
                        else if (k == 1) UiKit.ask(act, "Rename", null, new String[]{ "Name" }, new String[]{ rr.optString("name") }, new String[]{ "Name" },
                                android.text.InputType.TYPE_CLASS_TEXT, "Save", vals -> { N.call("rackRename", idx + " " + vals[0]); refreshRacks(); });
                        else if (k == 2) UiKit.confirm(act, "Delete this rack?", "Your balls stay; only this set goes.", "Delete",
                                () -> { N.call("rackDelete", String.valueOf(idx)); refreshRacks(); refreshBallList(); });
                    }));
                    LinearLayout.LayoutParams ep = UiKit.lpWeight(1);
                    ep.leftMargin = UiKit.dp(c, 8);
                    row.addView(edit, ep);
                    rackList.addView(row, mt(c, 4));
                }
                if (active > 0) {
                    Button mine = UiKit.button(c, "Back to your rack", false, true);
                    mine.setOnClickListener(v -> { N.call("rackSelect", "0"); refreshRacks(); refreshBallList(); });
                    rackList.addView(mine, mt(c, 10));
                }
                if (rs.length() < 10) {
                    LinearLayout row = UiKit.row(c, true);
                    final int n = rs.length() + 2;                 // the dial's number: Rack 1 is your own
                    Button save = UiKit.button(c, "Save this rack as\u2026", true, true);
                    save.setOnClickListener(v -> UiKit.ask(act, "Save this rack", "The balls on your rack now (Practice), as a rack to swap back to.", new String[]{ "Name" },
                            new String[]{ "Rack " + n }, new String[]{ "Name" }, android.text.InputType.TYPE_CLASS_TEXT, "Save",
                            vals -> IO.execute(() -> { N.call("rackSaveCurrent", vals[0]); BP.UI.post(Menu::refreshRacks); })));
                    row.addView(save);
                    Button pick = UiKit.button(c, "New rack\u2026", false, true);
                    pick.setOnClickListener(v -> UiKit.ask(act, "New rack", "Name it, then pick its balls.", new String[]{ "Name" }, new String[]{ "Rack " + n },
                            new String[]{ "Name" }, android.text.InputType.TYPE_CLASS_TEXT, "Next", vals -> pickRack(act, -1, vals[0], null)));
                    row.addView(pick, mlH(c, 8));
                    rackList.addView(row, mt(c, 10));
                }
            });
        });
    }

    // The picker for a rack's balls: your game balls, then your custom balls, up to your rack's slots.
    static void pickRack(final Activity a, final int index, final String name, final org.json.JSONArray current) {
        IO.execute(() -> {
            String s = N.call("rackChoices", "");
            BP.UI.post(() -> {
                JSONObject c;
                try { c = new JSONObject(s == null ? "{}" : s); } catch (Throwable e) { return; }
                org.json.JSONArray game = c.optJSONArray("game"), custom = c.optJSONArray("custom");
                int ng = game == null ? 0 : game.length(), nc = custom == null ? 0 : custom.length();
                final String[] titles = new String[ng + nc], subs = new String[ng + nc], kinds = new String[ng + nc];
                final int[] ids = new int[ng + nc];
                boolean[] on = new boolean[ng + nc];
                for (int i = 0; i < ng + nc; i++) {
                    JSONObject g = i < ng ? game.optJSONObject(i) : custom.optJSONObject(i - ng);
                    titles[i] = g == null ? "" : g.optString("name");
                    subs[i] = i < ng ? "A ball you own" : "Your custom ball";
                    kinds[i] = i < ng ? "game" : "custom";
                    ids[i] = g == null ? 0 : g.optInt("id");
                    for (int k = 0; current != null && k < current.length(); k++) {
                        JSONObject b = current.optJSONObject(k);
                        if (b != null && kinds[i].equals(b.optString("kind")) && b.optInt("id") == ids[i]) on[i] = true;
                    }
                }
                int slots = Math.max(1, Math.min(10, c.optInt("slots", 10)));
                UiKit.pick(a, name, "Up to " + slots + " balls (your rack's slots)." + (c.optBoolean("ready") ? "" : " Open Practice once to list the balls you own."),
                        titles, subs, on, slots, picked -> {
                    try {
                        JSONObject j = new JSONObject();
                        j.put("name", name);
                        org.json.JSONArray balls = new org.json.JSONArray();
                        for (int p : picked) { JSONObject b = new JSONObject(); b.put("kind", kinds[p]); b.put("id", ids[p]); balls.put(b); }
                        j.put("balls", balls);
                        final String js = j.toString();
                        IO.execute(() -> { N.call("rackSet", index + " " + js); BP.UI.post(() -> { refreshRacks(); refreshBallList(); }); });
                    } catch (Throwable ignored) {}
                });
            });
        });
    }

    // ---- the drill screen (the same as iOS's BFShowDrill; the work is kept natively, CustomBalls.inc): drag either
    // picture to move the ball's design under the game's finger holes, twist it round the pin, pin down or pin up

    // One side of the ball being drilled (0 the grip, 1 the other side), redrawn after each drag on it.
    static final class DrillPic extends android.widget.ImageView {
        final int side, px;
        Runnable changed, dragEnded;   // (dragEnded: the pin's line updated once a drag ends)
        private float lastX, lastY;
        private final int[] argb;
        DrillPic(Context c, int side, int sizeDp) {
            super(c);
            this.side = side;
            px = Math.min(360, UiKit.dp(c, sizeDp));
            argb = new int[px * px];
        }
        void redraw() {
            if (!N.drillRender(side, px, px, argb)) return;
            setImageBitmap(android.graphics.Bitmap.createBitmap(argb, px, px, android.graphics.Bitmap.Config.ARGB_8888));
        }
        @Override public boolean onTouchEvent(MotionEvent e) {
            if (e.getActionMasked() == MotionEvent.ACTION_DOWN) {
                lastX = e.getX(); lastY = e.getY();
                if (getParent() != null) getParent().requestDisallowInterceptTouchEvent(true);   // the drag is the ball's, not the scroll's
                return true;
            }
            if (e.getActionMasked() == MotionEvent.ACTION_MOVE && getWidth() > 0) {
                float k = px / (float) getWidth();
                float dx = (e.getX() - lastX) * k, dy = (e.getY() - lastY) * k;
                lastX = e.getX(); lastY = e.getY();
                String r = N.call("drillRadius", px + " " + px);
                N.call("drillDrag", side + " " + dx + " " + dy + " " + (r == null ? "1" : r));
                if (changed != null) changed.run();
                return true;
            }
            if ((e.getActionMasked() == MotionEvent.ACTION_UP || e.getActionMasked() == MotionEvent.ACTION_CANCEL) && dragEnded != null) dragEnded.run();
            return true;
        }
    }

    interface Shown { void accept(String json); }   // (not java.util.function: the app runs from API 23)

    // The drill screen for a library ball.
    static void drill(final Activity a, int id) {
        if (a == null) return;
        JSONObject st;
        try { st = new JSONObject(N.call("drillOpen", String.valueOf(id))); } catch (Throwable t) { st = new JSONObject(); }
        if (!st.optBoolean("ok")) { setText(ballStatus, "Couldn't open the drill: " + st.optString("error", "?") + "."); return; }
        // 2.0.1: the Ball mods screen: drilling, surface and RG / differential in one place, and Delete
        final String ballName = st.optString("name");
        final UiKit.Sheet sh = UiKit.sheet(a, "Ball mods: " + ballName, null);
        sh.col.addView(UiKit.label(a, "DRILLING", 11, UiKit.dim(0.55f), true), UiKit.gap(a, 4));
        sh.col.addView(UiKit.label(a, "Drag the ball to move its design under the finger holes. The red dot is the pin: move it (Move: Pin) onto the ball's own pin, or put it where you'd drill it.", 12, UiKit.dim(0.6f), false), UiKit.gap(a, 4));
        // the grip's side big, the other side small under it (side by side they don't fit a narrow phone)
        final DrillPic grip = new DrillPic(a, 0, 200), other = new DrillPic(a, 1, 84);
        LinearLayout pics = UiKit.row(a, false);
        pics.setGravity(Gravity.CENTER_HORIZONTAL);
        pics.addView(grip, new LinearLayout.LayoutParams(UiKit.dp(a, 200), UiKit.dp(a, 200)));
        LinearLayout otherRow = UiKit.row(a, true);
        otherRow.setGravity(Gravity.CENTER);
        otherRow.addView(other, new LinearLayout.LayoutParams(UiKit.dp(a, 84), UiKit.dp(a, 84)));
        TextView otherLabel = UiKit.label(a, "The other side\n(drag it too)", 11, UiKit.dim(0.6f), false);
        LinearLayout.LayoutParams olp = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        olp.leftMargin = UiKit.dp(a, 10);
        otherRow.addView(otherLabel, olp);
        LinearLayout.LayoutParams orp = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        orp.topMargin = UiKit.dp(a, 6);
        pics.addView(otherRow, orp);
        sh.col.addView(pics, UiKit.gap(a, 12));
        final Runnable redraw = () -> { grip.redraw(); other.redraw(); };
        grip.changed = redraw;
        other.changed = redraw;

        boolean mp0 = st.optBoolean("movePin");
        final Button moveBall = UiKit.button(a, "Move: Ball", !mp0, false), movePin = UiKit.button(a, "Move: Pin", mp0, false);
        LinearLayout moves = UiKit.row(a, true);
        moves.addView(moveBall, UiKit.lpWeight(1));
        LinearLayout.LayoutParams mvp = UiKit.lpWeight(1);
        mvp.leftMargin = UiKit.dp(a, 8);
        moves.addView(movePin, mvp);
        sh.col.addView(moves, UiKit.gap(a, 10));
        LinearLayout twists = UiKit.row(a, true);
        Button twL = UiKit.button(a, "\u21BA Twist", false, false), twR = UiKit.button(a, "Twist \u21BB", false, false);
        twL.setOnClickListener(v -> { N.call("drillTwist", "-15"); redraw.run(); });
        twR.setOnClickListener(v -> { N.call("drillTwist", "15"); redraw.run(); });
        twists.addView(twL, UiKit.lpWeight(1));
        LinearLayout.LayoutParams twp = UiKit.lpWeight(1);
        twp.leftMargin = UiKit.dp(a, 8);
        twists.addView(twR, twp);
        sh.col.addView(twists, UiKit.gap(a, 10));

        boolean up = "up".equals(st.optString("layout"));
        final Button pinDown = UiKit.button(a, "Pin down", !up, false), pinUp = UiKit.button(a, "Pin up", up, false);
        LinearLayout layouts = UiKit.row(a, true);
        layouts.addView(pinDown, UiKit.lpWeight(1));
        LinearLayout.LayoutParams lpp = UiKit.lpWeight(1);
        lpp.leftMargin = UiKit.dp(a, 8);
        layouts.addView(pinUp, lpp);
        sh.col.addView(layouts, UiKit.gap(a, 10));
        boolean nt0 = st.optBoolean("noThumb");
        final Button thumb = UiKit.button(a, nt0 ? "No thumb hole (two-handed) \u2713" : "No thumb hole (two-handed)", nt0, false);
        sh.col.addView(thumb, UiKit.gap(a, 10));
        Button reset = UiKit.cancelPill(a, "Start over (logo above the fingers)");
        sh.col.addView(reset, UiKit.gap(a, 6));
        // the surface (2.0.1's grit): the box finish, a grit, or polished; and the RG / differential
        sh.col.addView(UiKit.label(a, "SURFACE AND CORE", 11, UiKit.dim(0.55f), true), UiKit.gap(a, 14));
        final Button surface = UiKit.button(a, "Surface: " + st.optString("surfaceName", "Box finish") + " \u25BE", false, false);
        sh.col.addView(surface, UiKit.gap(a, 8));
        Button rgB = UiKit.button(a, "RG / differential\u2026", false, false);
        rgB.setOnClickListener(v -> openReleaseTap(a, "rg " + id));
        sh.col.addView(rgB, UiKit.gap(a, 8));
        final TextView line = UiKit.label(a, st.optString("surfaceLine").isEmpty() ? st.optString("line") : st.optString("line") + "\n" + st.optString("surfaceLine"), 12, UiKit.dim(0.7f), false);
        line.setGravity(Gravity.CENTER_HORIZONTAL);
        sh.col.addView(line, UiKit.gap(a, 6));
        final Shown show = json -> {
            try {
                JSONObject j = new JSONObject(json);
                boolean u = "up".equals(j.optString("layout")), mp = j.optBoolean("movePin"), nt = j.optBoolean("noThumb");
                UiKit.setFilled(a, pinDown, !u);
                UiKit.setFilled(a, pinUp, u);
                UiKit.setFilled(a, moveBall, !mp);
                UiKit.setFilled(a, movePin, mp);
                UiKit.setFilled(a, thumb, nt);
                thumb.setText(nt ? "No thumb hole (two-handed) \u2713" : "No thumb hole (two-handed)");
                if (j.has("surfaceName")) surface.setText("Surface: " + j.optString("surfaceName") + " \u25BE");
                if (j.has("line")) line.setText(j.optString("surfaceLine").isEmpty() ? j.optString("line") : j.optString("line") + "\n" + j.optString("surfaceLine"));
            } catch (Throwable ignored) {}
            redraw.run();
        };
        grip.dragEnded = () -> show.accept(N.call("drillState", ""));
        other.dragEnded = grip.dragEnded;
        moveBall.setOnClickListener(v -> show.accept(N.call("drillMovePin", "0")));
        movePin.setOnClickListener(v -> show.accept(N.call("drillMovePin", "1")));
        thumb.setOnClickListener(v -> {
            boolean nt = false;
            try { nt = new JSONObject(N.call("drillState", "")).optBoolean("noThumb"); } catch (Throwable ignored) {}
            show.accept(N.call("drillThumb", nt ? "0" : "1"));
        });
        surface.setOnClickListener(v -> {
            try {
                JSONObject now = new JSONObject(N.call("drillState", ""));
                final org.json.JSONArray opts = now.optJSONArray("surfaces");
                if (opts == null) return;
                String[] names = new String[opts.length()];
                int cur = -1;
                for (int i = 0; i < opts.length(); i++) {
                    names[i] = opts.getJSONObject(i).optString("name");
                    if (opts.getJSONObject(i).optInt("v") == now.optInt("surface")) cur = i;
                }
                UiKit.choices(a, "Surface", "Rougher (lower grit) grips the oil sooner: earlier, smoother hook, less length, duller. Smoother (higher grit, polish) skids further and turns harder late, and shines.",
                        names, cur, i -> { try { show.accept(N.call("drillSurface", String.valueOf(opts.getJSONObject(i).optInt("v")))); } catch (Throwable ignored) {} });
            } catch (Throwable ignored) {}
        });
        pinDown.setOnClickListener(v -> show.accept(N.call("drillLayout", "0")));
        pinUp.setOnClickListener(v -> show.accept(N.call("drillLayout", "1")));
        reset.setOnClickListener(v -> show.accept(N.call("drillReset", "")));
        sh.add("Save", true, () -> {
            String msg;
            try {
                JSONObject r = new JSONObject(N.call("drillSave", ""));
                msg = r.optBoolean("ok") ? "Drilled: " + r.optString("line") + "." : "Couldn't save the drill: " + r.optString("error") + ".";
            } catch (Throwable t) { msg = "Couldn't save the drill."; }
            setText(ballStatus, msg);
            refreshBallList();
        });
        Button cancel = UiKit.cancelPill(a, "Cancel");
        cancel.setOnClickListener(v -> { N.call("drillClose", ""); sh.close(); });
        sh.col.addView(cancel, UiKit.gap(a, 10));
        // out of your library for good (it used to be each row's Remove, with no question)
        Button del = UiKit.cancelPill(a, "Delete from your library\u2026");
        del.setTextColor(Color.rgb(255, 115, 115));
        del.setOnClickListener(v -> UiKit.confirm(a, "Delete " + ballName + "?", "It leaves your library. You can import it again later.", "Delete", () -> {
            N.call("drillClose", "");
            N.call("ballRemove", String.valueOf(id));
            sh.close();
            setText(ballStatus, "Deleted " + ballName + ".");
            refreshBallList();
        }));
        sh.col.addView(del, UiKit.gap(a, 6));
        sh.show(Gravity.CENTER);
        redraw.run();
    }

    // The ball in use, spinning (native BallTexture.h's preview, shared with iOS), about 30 times a second while it
    // shows. Drag sideways to turn it.
    static final class BallSpin extends android.widget.ImageView {
        private volatile boolean running = true, has = false;
        private volatile float angle = 0;
        private volatile long holdUntil = 0;
        private volatile android.graphics.Bitmap onScreen, prevScreen, posted;   // (2.0.3: never written to while shown, just replaced or waiting)
        private float lastX;

        BallSpin(Context c) {
            super(c);
            setScaleType(ScaleType.FIT_CENTER);
            Thread t = new Thread(this::loop, "bp-ballspin");
            t.setDaemon(true);
            t.start();
        }

        void reload() { has = true; }   // the next frame reads the ball in use again (native side caches it)

        private void loop() {
            long last = System.nanoTime();
            int[] px = null;
            android.graphics.Bitmap[] bufs = new android.graphics.Bitmap[3];   // one shown, one waiting, one to draw
            while (running) {
                long now = System.nanoTime();
                float dt = (now - last) / 1e9f;
                last = now;
                boolean shown = isShown() && Menu.visible();
                if (System.currentTimeMillis() >= holdUntil) angle += dt * 6.2831853f / 6.0f;   // one turn every 6 s
                int w = Math.min(getWidth(), 400), h = Math.min(getHeight(), 400);
                if (has && shown && w > 8 && h > 8) {
                    if (px == null || px.length != w * h) { px = new int[w * h]; bufs[0] = bufs[1] = bufs[2] = null; }
                    int which = -1;   // (none while the last frame still waits for the screen: it's skipped, not overwritten)
                    for (int i = 0; i < 3 && which < 0 && posted == null; i++) if (bufs[i] != onScreen && bufs[i] != prevScreen) which = i;
                    if (which >= 0 && N.ballPreview(angle, w, h, px)) {
                        if (bufs[which] == null || bufs[which].getWidth() != w || bufs[which].getHeight() != h) bufs[which] = android.graphics.Bitmap.createBitmap(w, h, android.graphics.Bitmap.Config.ARGB_8888);
                        final android.graphics.Bitmap bmp = bufs[which];
                        bmp.setPixels(px, 0, w, 0, 0, w, h);
                        posted = bmp;
                        post(() -> { setImageBitmap(bmp); prevScreen = onScreen; onScreen = bmp; posted = null; });
                    } else if (which >= 0) has = false;
                }
                try { Thread.sleep(shown ? 33 : 300); } catch (InterruptedException e) { return; }
            }
        }

        @Override public boolean onTouchEvent(MotionEvent e) {
            if (e.getAction() == MotionEvent.ACTION_DOWN) { lastX = e.getX(); getParent().requestDisallowInterceptTouchEvent(true); }
            else if (e.getAction() == MotionEvent.ACTION_MOVE) { angle += (e.getX() - lastX) * 0.012f; lastX = e.getX(); }
            holdUntil = System.currentTimeMillis() + 1500;
            return true;
        }
    }

    static void checkForUpdates() {
        updateButton.setVisibility(View.VISIBLE);
        updateButton.setText("Checking GitHub\u2026");
        updateButton.setTextColor(UiKit.dim(0.55f));
        new Thread(() -> {
            String latest = null, page = "https://github.com/NicholasBly/BowlingPlus/releases/latest";
            int status = 0;
            try {
                java.net.HttpURLConnection c = (java.net.HttpURLConnection) new java.net.URL("https://api.github.com/repos/NicholasBly/BowlingPlus/releases/latest").openConnection();
                c.setRequestProperty("Accept", "application/vnd.github+json");
                c.setRequestProperty("User-Agent", "BowlingPlus/" + BF.VERSION);
                c.setConnectTimeout(15000); c.setReadTimeout(15000);
                status = c.getResponseCode();   // 404 = the repo has no published release yet (not a network problem)
                java.io.BufferedReader r = new java.io.BufferedReader(new java.io.InputStreamReader(c.getInputStream()));
                StringBuilder sb = new StringBuilder(); String ln; while ((ln = r.readLine()) != null) sb.append(ln);
                r.close();
                JSONObject j = new JSONObject(sb.toString());
                latest = j.optString("tag_name", "").replaceAll("[vV ]", "");
                if (j.has("html_url")) page = j.optString("html_url");
            } catch (Throwable ignored) {}
            final String fl = latest, fp = page;
            final int fs = status;
            BP.UI.post(() -> {
                if (fs == 404) { updateButton.setText("No release has been published on GitHub yet."); updateButton.setTextColor(UiKit.dim(0.55f)); }
                else if (fl == null || fl.isEmpty()) { updateButton.setText("Couldn't reach GitHub. Check your connection and try again."); updateButton.setTextColor(UiKit.dim(0.55f)); }
                else if (BF.compareVersions(fl, BF.VERSION) > 0) { updateUrl = fp; updateButton.setText("BowlingPlus " + fl + " is out (you have " + BF.VERSION + "). Tap to download."); updateButton.setTextColor(UiKit.ACCENT); }
                else { updateButton.setText("You're up to date (" + BF.VERSION + ")."); updateButton.setTextColor(UiKit.dim(0.55f)); }
            });
        }).start();
    }

    // The menu refreshes twice a second; re-setting identical text still costs a layout pass of the whole menu,
    // which is felt while scrolling. Only touch a label whose text actually changed.
    static void setText(TextView t, String s) {
        if (t == null) return;
        String v = s == null ? "" : s;
        if (!v.contentEquals(t.getText())) t.setText(v);
    }
    static void setTextOrHide(TextView t, String s) {
        if (t == null) return;
        setText(t, s);
        int vis = s == null || s.isEmpty() ? View.GONE : View.VISIBLE;
        if (t.getVisibility() != vis) t.setVisibility(vis);
    }

    static boolean prefBool(String k, boolean def) { return act.getSharedPreferences("BowlingPlus", Context.MODE_PRIVATE).getBoolean(k, def); }
    static void setPref(String k, boolean v) { act.getSharedPreferences("BowlingPlus", Context.MODE_PRIVATE).edit().putBoolean(k, v).apply(); }

    static String pinsText(int mask) {
        mask &= BF.ALL_PINS;
        if (mask == BF.ALL_PINS) return "a full rack";
        List<String> pins = new ArrayList<>();
        for (int i = 0; i < 10; i++) if ((mask & (1 << i)) != 0) pins.add(String.valueOf(i + 1));
        return pins.isEmpty() ? "no pins" : android.text.TextUtils.join("-", pins);
    }

    // ===================== pin picker =====================
    static Picker picker;

    static boolean pickerVisible() { return picker != null && picker.overlay.getParent() != null; }

    public static void showPicker(Activity a, int mask, boolean oneShot) {
        act = a;
        hidePickerView();
        picker = new Picker(a, mask & BF.ALL_PINS, oneShot);
        FrameLayout root = UiKit.content(a);
        if (root != null) root.addView(picker.overlay);
    }

    public static void hidePicker() { hidePickerView(); N.call("pickerHidden"); }
    static void hidePickerView() { if (picker != null) { FrameLayout root = UiKit.content(act); if (root != null) root.removeView(picker.overlay); picker = null; } }

    static final class Picker {
        FrameLayout overlay;
        int mask;
        boolean oneShot;
        Button[] pins = new Button[10];
        Button rack, auto;

        Picker(final Activity a, int startMask, boolean one) {
            Context c = a;
            this.oneShot = one;
            this.mask = startMask != 0 ? startMask : BF.ALL_PINS;
            overlay = UiKit.overlay(a, null);
            LinearLayout stack = UiKit.row(c, false);

            LinearLayout header = UiKit.row(c, true);
            header.addView(UiKit.label(c, one ? "Pick your pins" : "Spare mode: pick your pins", 18, Color.WHITE, true), UiKit.lpWeight(1));
            Button x = UiKit.button(c, "\u2715", false, false);
            x.setBackgroundColor(Color.TRANSPARENT);
            x.setTextColor(UiKit.dim(0.7f));
            x.setOnClickListener(v -> { hidePicker(); N.call("spareDismissed"); });
            header.addView(x);
            stack.addView(header);
            stack.addView(UiKit.label(c, one
                    ? "Tap pins to add or remove them, then hit Rack 'em. This is just for this shot: next frame is a full rack again. Turn on Spare shooting mode in the menu to be asked every frame. Scores are just for fun."
                    : "Tap pins to add or remove them, then hit Rack 'em. Auto racks the same pins every frame until you turn it off (shake for the menu). The X leaves everything as it is. Scores in this mode are just for fun.", 12, UiKit.dim(0.55f), false), mt(c, 6));

            // the rack as seen from the foul line: back row on top, head pin at the bottom
            LinearLayout tri = UiKit.row(c, false);
            tri.setGravity(Gravity.CENTER_HORIZONTAL);
            int[][] rows = { { 7, 8, 9, 10 }, { 4, 5, 6 }, { 2, 3 }, { 1 } };
            for (int i = 0; i < 10; i++) pins[i] = pinButton(c, i + 1);
            for (int[] r : rows) {
                LinearLayout rr = UiKit.row(c, true);
                rr.setGravity(Gravity.CENTER);
                for (int p : r) { rr.addView(pins[p - 1]); rr.addView(space(c, 14)); }
                tri.addView(rr, mt(c, 10));
            }
            stack.addView(tri, mt(c, 10));

            String[] presetTitles = { "10 pin", "7 pin", "7-10", "Bucket" };
            int[] presets = { 1 << 9, 1 << 6, (1 << 6) | (1 << 9), (1 << 1) | (1 << 3) | (1 << 4) | (1 << 7) };
            LinearLayout presetRow = UiKit.row(c, true);
            for (int i = 0; i < presetTitles.length; i++) {
                final int m = presets[i];
                Button b = UiKit.button(c, presetTitles[i], false, true);
                b.setOnClickListener(v -> { mask = m; updatePins(); });
                presetRow.addView(b, UiKit.lpWeight(1));
                if (i < presetTitles.length - 1) presetRow.addView(space(c, 8));
            }
            stack.addView(presetRow, mt(c, 10));

            LinearLayout quick = UiKit.row(c, true);
            Button all = UiKit.button(c, "All", false, true), none = UiKit.button(c, "None", false, true), full = UiKit.button(c, "Full rack", false, true);
            all.setOnClickListener(v -> { mask = BF.ALL_PINS; updatePins(); });
            none.setOnClickListener(v -> { mask = 0; updatePins(); });
            full.setOnClickListener(v -> { hidePicker(); N.call(one ? "spareNow" : "spare", String.valueOf(BF.ALL_PINS)); BP.poke(); });
            quick.addView(all, UiKit.lpWeight(1)); quick.addView(space(c, 8)); quick.addView(none, UiKit.lpWeight(1)); quick.addView(space(c, 8)); quick.addView(full, UiKit.lpWeight(1));
            stack.addView(quick, mt(c, 8));

            rack = UiKit.button(c, "Rack 'em", true, false);
            auto = UiKit.button(c, "Auto (every frame)", false, false);
            rack.setOnClickListener(v -> { if (mask == 0) return; hidePicker(); N.call(one ? "spareNow" : "spare", String.valueOf(mask)); BP.poke(); });
            auto.setOnClickListener(v -> { if (mask == 0 || one) return; Config.set("auto", true); hidePicker(); N.call("spare", String.valueOf(mask)); BP.poke(); });
            auto.setVisibility(one ? View.GONE : View.VISIBLE);
            LinearLayout go = UiKit.row(c, true);
            go.addView(rack, UiKit.lpWeight(1));
            if (!one) { go.addView(space(c, 8)); go.addView(auto, UiKit.lpWeight(1)); }
            stack.addView(go, mt(c, 10));

            ScrollView holder = UiKit.cardScroll(a, stack, Gravity.BOTTOM, 360);
            overlay.addView(holder);
            updatePins();
        }

        Button pinButton(Context c, final int pin) {
            Button b = new Button(c);
            b.setAllCaps(false);
            b.setText(String.valueOf(pin));
            b.setTextSize(17);
            b.setTypeface(Typeface.DEFAULT_BOLD);
            b.setStateListAnimator(null);
            b.setLayoutParams(UiKit.lp(UiKit.dp(c, 46), UiKit.dp(c, 46)));
            b.setPadding(0, 0, 0, 0);
            b.setOnClickListener(v -> { mask ^= (1 << (pin - 1)); updatePins(); });
            return b;
        }

        void updatePins() {
            for (int i = 0; i < 10; i++) {
                boolean up = (mask & (1 << i)) != 0;
                pins[i].setBackground(UiKit.roundStroke(up ? Color.WHITE : Color.TRANSPARENT, 23, up ? Color.WHITE : UiKit.dim(0.3f), 2, pins[i].getContext()));
                pins[i].setTextColor(up ? Color.rgb(199, 31, 31) : UiKit.dim(0.4f));
            }
            rack.setEnabled(mask != 0);
            rack.setAlpha(mask != 0 ? 1f : 0.4f);
            if (auto != null) { auto.setEnabled(mask != 0); auto.setAlpha(mask != 0 ? 1f : 0.4f); }
        }
    }

    // ===================== skip tutorial button =====================
    static Button skip;
    public static void setSkipVisible(final Activity a, boolean vis) {
        act = a;
        FrameLayout root = UiKit.content(a);
        if (root == null) return;
        if (!vis) { if (skip != null) root.removeView(skip); return; }
        if (skip == null) {
            skip = UiKit.button(a, "\u23ED Skip tutorial", true, false);
            skip.setOnClickListener(v -> {
                UiKit.confirm(act, "Skip the tutorial?",
                        "This uses the game's own skip function: the tutorial gets marked as done and you go to the main screen, where you can log in to your account.",
                        "Skip", () -> { setSkipVisible(act, false); N.call("skipTutorial"); BP.poke(); });
            });
        }
        if (skip.getParent() != root) {
            if (skip.getParent() != null) ((ViewGroup) skip.getParent()).removeView(skip);
            FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
            lp.gravity = Gravity.TOP | Gravity.END;
            lp.topMargin = UiKit.dp(a, 8); lp.rightMargin = UiKit.dp(a, 12);
            root.addView(skip, lp);
        }
        skip.bringToFront();
    }
}
