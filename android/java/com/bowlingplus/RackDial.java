package com.bowlingplus;

import android.app.Activity;
import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.RectF;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.TextView;

import org.json.JSONArray;
import org.json.JSONObject;

// 2.0.1: the rack presets' overlay at the rack in Practice (iOS: src/RackDial.mm): a dial at the right (a ball seen
// from the grip side, its grip turned to the rack that's on, ten pin-shaped notches round it; tap: next, drag round:
// pick) with a plain "Rack 2/3" label above it. src/shared/RackPresets.inc does the swapping. Shown when rackState says
// so (at the rack, the Quick bar's RACKS on) and the menu and its pop-ups are closed; a finger down anywhere else hides
// it at once (touchDown, from BP's touch spy). The asking happens on a background thread (N.call waits for Unity), the
// views on the UI thread.
final class RackDial {
    private static LinearLayout box;    // the label and the dial, over the game
    private static TextView label;
    private static Dial dial;
    private static Thread poller;
    private static JSONObject last = new JSONObject();
    private static boolean away;        // a finger is down off the dial (a throw, a tap on the game)
    private static long awayUntil;      // ...and half a second after it lifts

    private RackDial() {}

    // Starts the quarter-second look (from BP, with the oil tab).
    static void start() {
        if (poller != null) return;
        poller = new Thread(() -> {
            for (;;) {
                try {
                    Thread.sleep(250);
                    if (BP.activity == null) continue;
                    String rel = N.call("releaseState", "");
                    if (rel != null && !rel.isEmpty()) { final JSONObject rs = new JSONObject(rel); BP.UI.post(() -> release(rs)); }
                    String r = N.call("rackState", "");
                    if (r == null || r.isEmpty()) continue;
                    final JSONObject st = new JSONObject(r);
                    BP.UI.post(() -> update(st));
                } catch (Throwable ignored) {}
            }
        }, "BowlingPlus rack dial");
        poller.setDaemon(true);
        poller.start();
    }

    // A step or a position asked for, then the state it gives back shown.
    private static void ask(final String cmd, final String arg) {
        Menu.IO.execute(() -> {
            String r = N.call(cmd, arg);
            try { final JSONObject st = new JSONObject(r == null ? "{}" : r); BP.UI.post(() -> update(st)); } catch (Throwable ignored) {}
        });
    }

    private static void hide() { if (box != null && box.getParent() != null) ((ViewGroup) box.getParent()).removeView(box); }

    // A finger down at (x, y) (window pixels, UI thread): anywhere but the dial, the overlay goes at once.
    static void touchDown(float x, float y) {
        if (box == null || box.getParent() == null) return;
        int[] at = new int[2];
        dial.getLocationInWindow(at);
        int pad = UiKit.dp(dial.getContext(), 8);
        if (x >= at[0] - pad && x < at[0] + dial.getWidth() + pad && y >= at[1] - pad && y < at[1] + dial.getHeight() + pad) return;
        away = true;
        hide();
    }

    // All fingers up: it may come back after half a second (if the game is still at the rack).
    static void touchUp() {
        if (!away) return;
        away = false;
        awayUntil = android.os.SystemClock.uptimeMillis() + 500;
    }

    private static void update(JSONObject st) {
        last = st;
        Activity a = BP.activity;
        boolean gone = away || android.os.SystemClock.uptimeMillis() < awayUntil;
        boolean show = a != null && !gone && st.optBoolean("show") && !Menu.visible() && !Menu.pickerVisible();
        FrameLayout root = a == null ? null : UiKit.content(a);
        if (!show || root == null) { hide(); return; }
        if (box == null || box.getContext() != a) build(a);
        if (box.getParent() != root) {
            hide();
            // well above the bottom right corner: the game's orange replay button lives there
            FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(UiKit.dp(a, 128), ViewGroup.LayoutParams.WRAP_CONTENT, Gravity.BOTTOM | Gravity.END);
            lp.setMargins(0, 0, 0, UiKit.dp(a, 116));
            root.addView(box, lp);
        }
        box.bringToFront();
        if (dial.preview >= 0) return;   // being turned: leave it be
        JSONArray names = st.optJSONArray("names");
        int n = names == null ? 1 : names.length();
        int act = Math.max(0, Math.min(n - 1, st.optInt("active")));
        String name = names == null ? "Your rack" : names.optString(act);
        String note = st.optString("note");
        StringBuilder small = new StringBuilder();
        if (!name.equals("Rack " + (act + 1))) small.append(name);   // its own name, when it isn't just "Rack 2"
        if (!note.isEmpty()) { if (small.length() > 0) small.append(" · "); small.append(note); }
        String head = "Rack " + (act + 1) + "/" + n;
        android.text.SpannableString t = new android.text.SpannableString(small.length() == 0 ? head : head + "\n" + small);
        t.setSpan(new android.text.style.StyleSpan(android.graphics.Typeface.BOLD), 0, head.length(), 0);
        if (small.length() > 0) {
            t.setSpan(new android.text.style.RelativeSizeSpan(0.72f), head.length() + 1, t.length(), 0);
            t.setSpan(new android.text.style.ForegroundColorSpan(Color.argb(205, 255, 255, 255)), head.length() + 1, t.length(), 0);
        }
        label.setText(t);
        dial.count = Math.min(10, n);
        dial.active = act;
        dial.invalidate();
    }

    // ---- the game's "Set up release" window showing one of your custom balls, when the game-side Drill / RG copies
    // aren't there (src/shared/ReleaseButtons.inc, releaseState): two buttons of ours just above its Apply button (or
    // at the top when its place isn't known) that open the drill screen (with Surface) or RG / diff for that ball.
    private static LinearLayout relPill;
    private static int relId;

    private static void release(JSONObject st) {
        Activity a = BP.activity;
        FrameLayout root = a == null ? null : UiKit.content(a);
        boolean show = root != null && st.optBoolean("show") && st.optInt("id") > 0 && !Menu.visible() && !Menu.pickerVisible() && !UiKit.presentOpen(a);
        if (!show) { if (relPill != null && relPill.getParent() != null) ((ViewGroup) relPill.getParent()).removeView(relPill); relId = 0; return; }
        relId = st.optInt("id");
        if (relPill == null || relPill.getContext() != a) {
            if (relPill != null && relPill.getParent() != null) ((ViewGroup) relPill.getParent()).removeView(relPill);
            relPill = UiKit.row(a, true);
            Button d = UiKit.button(a, "Drill / grit\u2026", true, true), r = UiKit.button(a, "RG / diff\u2026", true, true);
            d.setOnClickListener(v -> { if (relId > 0) Menu.openReleaseTap(BP.activity, "drill " + relId); });
            r.setOnClickListener(v -> { if (relId > 0) Menu.openReleaseTap(BP.activity, "rg " + relId); });
            relPill.addView(d);
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
            lp.leftMargin = UiKit.dp(a, 8);
            relPill.addView(r, lp);
        }
        if (relPill.getParent() != root) {
            if (relPill.getParent() != null) ((ViewGroup) relPill.getParent()).removeView(relPill);
            root.addView(relPill, new FrameLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT, Gravity.TOP | Gravity.START));
        }
        relPill.measure(View.MeasureSpec.UNSPECIFIED, View.MeasureSpec.UNSPECIFIED);
        int pw = relPill.getMeasuredWidth(), ph = relPill.getMeasuredHeight(), W = root.getWidth(), H = root.getHeight();
        float x = (W - pw) / 2f, y = UiKit.dp(a, 80);    // (no Apply button found: the top)
        JSONArray ap = st.optJSONArray("apply");
        if (ap != null && ap.length() == 4) {             // just above the Apply button (0..1, v up)
            float cx = (float) (ap.optDouble(0) + ap.optDouble(2)) / 2f * W, top = (float) (1 - ap.optDouble(3)) * H;
            x = Math.max(UiKit.dp(a, 8), Math.min(W - pw - UiKit.dp(a, 8), cx - pw / 2f));
            y = Math.max(UiKit.dp(a, 24), top - ph - UiKit.dp(a, 10));
        }
        relPill.setX(x);
        relPill.setY(y);
        relPill.bringToFront();
    }

    private static void build(Activity a) {
        box = new LinearLayout(a);
        box.setOrientation(LinearLayout.VERTICAL);
        box.setGravity(Gravity.CENTER_HORIZONTAL);
        label = new TextView(a);
        label.setTextColor(Color.WHITE);
        label.setTextSize(14);
        label.setGravity(Gravity.CENTER);
        label.setMaxLines(2);
        label.setEllipsize(android.text.TextUtils.TruncateAt.END);
        label.setShadowLayer(UiKit.dp(a, 2), 0, 0, Color.BLACK);   // readable on the lane's wood without a bubble
        box.addView(label, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));
        dial = new Dial(a);
        LinearLayout.LayoutParams dp = new LinearLayout.LayoutParams(UiKit.dp(a, 96), UiKit.dp(a, 96));
        dp.topMargin = UiKit.dp(a, -2);
        box.addView(dial, dp);
        box.setClickable(false);
    }

    // The dial: a ball seen from the grip side, its grip pointing at the rack that's on, ten pin-shaped notches.
    static final class Dial extends View {
        int active, count = 1, preview = -1;
        private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
        Dial(Context c) { super(c); }
        // notch k's angle (degrees, 0 up, clockwise): -150 to +150
        private static float notch(int k) { return -150f + k * (300f / 9f); }
        @Override protected void onDraw(Canvas g) {
            float s = Math.min(getWidth(), getHeight()) / 96f;
            g.save();
            g.translate(getWidth() / 2f, getHeight() / 2f);
            g.scale(s, s);
            int shown = preview >= 0 ? preview : active;
            p.setStyle(Paint.Style.FILL);
            for (int k = 0; k < 10; k++) {
                double a = Math.toRadians(notch(k));
                g.save();
                g.translate((float) (Math.sin(a) * 41), (float) (-Math.cos(a) * 41));
                g.rotate(notch(k));
                p.setColor(k == shown ? Color.rgb(93, 202, 165) : k < count ? Color.argb(242, 242, 242, 242) : Color.argb(64, 242, 242, 242));
                g.drawOval(new RectF(-2.6f, -4.2f, 2.6f, 4.2f), p);
                g.drawOval(new RectF(-1.6f, -7.2f, 1.6f, -3.6f), p);
                g.restore();
            }
            p.setColor(Color.argb(242, 27, 16, 51));
            g.drawCircle(0, 0, 30, p);
            p.setStyle(Paint.Style.STROKE);
            p.setStrokeWidth(2);
            p.setColor(Color.rgb(93, 202, 165));
            g.drawCircle(0, 0, 30, p);
            p.setStyle(Paint.Style.FILL);
            g.rotate(notch(shown));
            p.setColor(Color.rgb(6, 3, 12));
            g.drawCircle(-7, -16, 4, p);
            g.drawCircle(7, -16, 4, p);
            g.drawCircle(0, 10, 5, p);
            g.restore();
        }
        @Override public boolean onTouchEvent(MotionEvent e) {
            float x = e.getX() - getWidth() / 2f, y = e.getY() - getHeight() / 2f;
            boolean moved = Math.hypot(x, y) > getWidth() * 0.2f;
            int k = Math.round((float) ((Math.toDegrees(Math.atan2(x, -y)) + 150) / (300.0 / 9.0)));
            k = Math.max(0, Math.min(Math.min(9, count - 1), k));
            switch (e.getActionMasked()) {
                case MotionEvent.ACTION_DOWN:
                    if (getParent() != null) getParent().requestDisallowInterceptTouchEvent(true);
                    downAt = System.currentTimeMillis();
                    return true;
                case MotionEvent.ACTION_MOVE:
                    if (System.currentTimeMillis() - downAt > 150 && moved) { preview = k; invalidate(); }
                    return true;
                case MotionEvent.ACTION_UP:
                    int was = preview;
                    preview = -1;
                    invalidate();
                    if (was >= 0) { if (was != active) ask("rackSelect", String.valueOf(was)); }
                    else if (count > 1) ask("rackSelect", String.valueOf((active + 1) % count));   // a tap: the next one
                    return true;
                case MotionEvent.ACTION_CANCEL:
                    preview = -1;
                    invalidate();
                    return true;
            }
            return true;
        }
        private long downAt;
    }
}
