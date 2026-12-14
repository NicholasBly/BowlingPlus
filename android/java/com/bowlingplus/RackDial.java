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
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.TextView;

import org.json.JSONArray;
import org.json.JSONObject;

// 2.0.1: the rack presets' overlay at the rack in Practice (iOS: src/RackDial.mm): a name bar to swipe (or tap its
// arrows) and a dial at the bottom right (a ball seen from the grip side, its grip turned to the rack that's on, ten
// pin-shaped notches round it; tap: next, drag round: pick). src/shared/RackPresets.inc does the swapping. Shown when
// rackState says so and the menu and its pop-ups are closed. The asking happens on a background thread (N.call waits
// for Unity), the views on the UI thread.
final class RackDial {
    private static FrameLayout box;     // the bar and the dial, over the game
    private static TextView name, sub;
    private static Dial dial;
    private static Thread poller;
    private static JSONObject last = new JSONObject();

    private RackDial() {}

    // Starts the half-second look (from BP, with the oil tab).
    static void start() {
        if (poller != null) return;
        poller = new Thread(() -> {
            for (;;) {
                try {
                    Thread.sleep(500);
                    if (BP.activity == null) continue;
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

    private static void update(JSONObject st) {
        last = st;
        Activity a = BP.activity;
        boolean show = a != null && st.optBoolean("show") && !Menu.visible() && !Menu.pickerVisible();
        FrameLayout root = a == null ? null : UiKit.content(a);
        if (!show || root == null) { if (box != null && box.getParent() != null) ((ViewGroup) box.getParent()).removeView(box); return; }
        if (box == null || box.getContext() != a) build(a);
        if (box.getParent() != root) {
            if (box.getParent() != null) ((ViewGroup) box.getParent()).removeView(box);
            root.addView(box, new FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, UiKit.dp(a, 112), Gravity.BOTTOM));
        }
        box.bringToFront();
        JSONArray names = st.optJSONArray("names");
        int n = names == null ? 1 : names.length();
        int act = Math.max(0, Math.min(n - 1, st.optInt("active")));
        name.setText(names == null ? "Your rack" : names.optString(act));
        String note = st.optString("note");
        sub.setText((act + 1) + " of " + n + (note.isEmpty() ? "" : " · " + note));
        dial.count = Math.min(10, n);
        dial.active = act;
        dial.invalidate();
    }

    private static void build(Activity a) {
        box = new FrameLayout(a);
        int m = UiKit.dp(a, 16);
        dial = new Dial(a);
        FrameLayout.LayoutParams dp = new FrameLayout.LayoutParams(UiKit.dp(a, 96), UiKit.dp(a, 96), Gravity.BOTTOM | Gravity.END);
        dp.setMargins(0, 0, m, m);
        box.addView(dial, dp);
        LinearLayout bar = new LinearLayout(a);
        bar.setOrientation(LinearLayout.HORIZONTAL);
        bar.setGravity(Gravity.CENTER_VERTICAL);
        android.graphics.drawable.GradientDrawable bg = new android.graphics.drawable.GradientDrawable();
        bg.setColor(Color.argb(210, 10, 30, 40));
        bg.setCornerRadius(UiKit.dp(a, 22));
        bg.setStroke(UiKit.dp(a, 1), Color.rgb(93, 202, 165));
        bar.setBackground(bg);
        TextView l = arrow(a, "‹", () -> ask("rackStep", "-1")), r = arrow(a, "›", () -> ask("rackStep", "1"));
        LinearLayout mid = new LinearLayout(a);
        mid.setOrientation(LinearLayout.VERTICAL);
        mid.setGravity(Gravity.CENTER_HORIZONTAL);
        name = new TextView(a);
        name.setTextColor(Color.rgb(225, 245, 238));
        name.setTextSize(14);
        name.setTypeface(android.graphics.Typeface.DEFAULT_BOLD);
        name.setSingleLine(true);
        name.setEllipsize(android.text.TextUtils.TruncateAt.END);
        sub = new TextView(a);
        sub.setTextColor(Color.argb(150, 255, 255, 255));
        sub.setTextSize(10);
        sub.setSingleLine(true);
        mid.addView(name);
        mid.addView(sub);
        bar.addView(l, new LinearLayout.LayoutParams(UiKit.dp(a, 34), ViewGroup.LayoutParams.MATCH_PARENT));
        bar.addView(mid, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1));
        bar.addView(r, new LinearLayout.LayoutParams(UiKit.dp(a, 34), ViewGroup.LayoutParams.MATCH_PARENT));
        bar.setOnTouchListener(new View.OnTouchListener() {   // a swipe on it: left the next rack, right the one before
            float x0;
            @Override public boolean onTouch(View v, MotionEvent e) {
                if (e.getActionMasked() == MotionEvent.ACTION_DOWN) { x0 = e.getX(); return true; }
                if (e.getActionMasked() == MotionEvent.ACTION_UP) {
                    float dx = e.getX() - x0;
                    if (Math.abs(dx) > UiKit.dp(v.getContext(), 30)) ask("rackStep", dx < 0 ? "1" : "-1");
                    return true;
                }
                return true;
            }
        });
        FrameLayout.LayoutParams bp = new FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, UiKit.dp(a, 44), Gravity.BOTTOM);
        bp.setMargins(m, 0, m + UiKit.dp(a, 96 + 8), m + UiKit.dp(a, 26));
        box.addView(bar, bp);
        box.setClickable(false);
    }

    private static TextView arrow(Context c, String t, Runnable r) {
        TextView v = new TextView(c);
        v.setText(t);
        v.setTextColor(Color.rgb(242, 242, 242));
        v.setTextSize(24);
        v.setGravity(Gravity.CENTER);
        v.setOnClickListener(x -> r.run());
        return v;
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
            p.setColor(Color.rgb(226, 75, 74));
            g.drawCircle(0, -8, 1.8f, p);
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
