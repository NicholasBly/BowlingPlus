package com.bowlingplus;

import android.app.Activity;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.os.Build;
import android.util.Log;

// The emulator trial's way in (.github/workflows/emulator.yml, tools/emu/run.sh): on an Android emulator only, a
// broadcast from adb runs one of BowlingPlus's own commands (N.call: "debug" for Copy debug info, "log", "set" with
// "key=value"; "menu" opens the menu, on tab <arg>, and "menu close" closes it; "press" presses a BowlingPlus button by its text; "show" scrolls the menu to a text) and prints the answer to logcat (tag BowlingPlusTest, between ===== BPTEST <cmd> <id> BEGIN/END lines;
// the id is the broadcast's "id" extra, so the trial finds its own answer in a busy log).
//   adb shell am broadcast -a com.bowlingplus.TEST -p <game package> --es cmd debug
//   adb shell am broadcast -a com.bowlingplus.TEST -p <game package> --es cmd set --es arg keepBoard=1
// Never on a phone (the emulator's hardware is "ranchu" / "goldfish"), and only senders holding android.permission.DUMP
// can reach it (adb's shell has it; apps can't get it).
final class TestBridge {
    private static final String ACTION = "com.bowlingplus.TEST", TAG = "BowlingPlusTest";
    private static boolean started;

    static boolean onEmulator() {
        return "ranchu".equals(Build.HARDWARE) || "goldfish".equals(Build.HARDWARE);
    }

    static void start(Activity act) {
        if (started || !onEmulator()) return;
        started = true;
        BroadcastReceiver r = new BroadcastReceiver() {
            @Override public void onReceive(Context c, Intent i) {
                final String cmd = i.getStringExtra("cmd"), arg = i.getStringExtra("arg"), id = i.getStringExtra("id");
                if (cmd == null) return;
                if (cmd.equals("menu")) {                // the trial's look at the menu: "menu" opens it on tab <arg>, "menu close" closes it
                    final Activity a = BP.activity;
                    BP.UI.post(() -> {
                        try {
                            if ("close".equals(arg)) Menu.hide();
                            else if (a != null) { if (arg != null && !arg.isEmpty()) Config.set("menuTab", (double) Integer.parseInt(arg)); Menu.show(a); }
                        } catch (Throwable t) { Log.e(TAG, "menu", t); }
                        print("menu " + (id == null ? "-" : id), "ok");
                    });
                    return;
                }
                if (cmd.equals("press")) {               // a BowlingPlus button (menu, panels) pressed by its text: the first one on screen whose text has <arg>
                    BP.UI.post(() -> {
                        String out = "not on screen: " + arg;
                        try {
                            android.view.View v = findText(UiKit.content(BP.activity), arg == null ? "" : arg);
                            if (v != null) { v.performClick(); out = "pressed: " + ((android.widget.TextView) v).getText(); }
                        } catch (Throwable t) { out = "failed: " + t; }
                        print("press " + (id == null ? "-" : id), out);
                    });
                    return;
                }
                if (cmd.equals("show")) {                // scrolls BowlingPlus's menu or panel to the first view on screen whose text has <arg>
                    BP.UI.post(() -> {
                        String out = "not on screen: " + arg;
                        try {
                            android.view.View v = findAnyText(UiKit.content(BP.activity), arg == null ? "" : arg);
                            if (v != null) {
                                android.graphics.Rect r = new android.graphics.Rect(0, 0, v.getWidth(), v.getHeight());
                                v.requestRectangleOnScreen(r, true);
                                android.view.ViewParent p = v.getParent();
                                int y = v.getTop();
                                for (android.view.View cur = v; p instanceof android.view.View; cur = (android.view.View) p, p = p.getParent()) {
                                    if (p instanceof android.widget.ScrollView) { ((android.widget.ScrollView) p).scrollTo(0, Math.max(0, y - 40)); break; }
                                    y += ((android.view.View) p).getTop();
                                }
                                out = "shown: " + ((android.widget.TextView) v).getText();
                            }
                        } catch (Throwable t) { out = "failed: " + t; }
                        print("show " + (id == null ? "-" : id), out);
                    });
                    return;
                }
                if (cmd.equals("ballPreview")) {         // the menu's spinning ball in use from 4 sides (0, 90, 180, 270 degrees) as one PNG, base64
                    Menu.IO.execute(() -> {
                        String out;
                        try {
                            final int sz = 160;
                            android.graphics.Bitmap strip = android.graphics.Bitmap.createBitmap(sz * 4, sz, android.graphics.Bitmap.Config.ARGB_8888);
                            int[] px = new int[sz * sz];
                            boolean any = false;
                            for (int k = 0; k < 4; k++) {
                                if (!N.ballPreview(k * 1.5707963f, sz, sz, px)) continue;
                                strip.setPixels(px, 0, sz, k * sz, 0, sz, sz);
                                any = true;
                            }
                            if (!any) out = "no ball in use";
                            else {
                                java.io.ByteArrayOutputStream bo = new java.io.ByteArrayOutputStream();
                                strip.compress(android.graphics.Bitmap.CompressFormat.PNG, 100, bo);
                                out = "PNG " + android.util.Base64.encodeToString(bo.toByteArray(), android.util.Base64.NO_WRAP);
                            }
                        } catch (Throwable t) { out = "failed: " + t; }
                        print("ballPreview " + (id == null ? "-" : id), out);
                    });
                    return;
                }
                if (cmd.equals("importBall")) {          // the custom ball import, as the menu's Import button does it
                    new Thread(() -> print("importBall " + (id == null ? "-" : id), Menu.importBallNow(arg == null ? "" : arg, null))).start();
                    return;
                }
                Menu.IO.execute(() -> {
                    String out;
                    try { out = N.call(cmd, arg == null ? "" : arg); } catch (Throwable t) { out = "failed: " + t; }
                    print(cmd + " " + (id == null ? "-" : id), out == null ? "" : out);
                });
            }
        };
        IntentFilter f = new IntentFilter(ACTION);
        try {
            if (Build.VERSION.SDK_INT >= 33) act.getApplicationContext().registerReceiver(r, f, "android.permission.DUMP", null, Context.RECEIVER_EXPORTED);
            else act.getApplicationContext().registerReceiver(r, f, "android.permission.DUMP", null);
            Log.i(TAG, "listening (emulator)");
        } catch (Throwable t) { Log.e(TAG, "couldn't listen", t); }
    }

    // The last-added (top-most) shown button or label under v whose text has t (BowlingPlus's own views; the game draws its own).
    private static android.view.View findText(android.view.View v, String t) {
        if (v == null || v.getVisibility() != android.view.View.VISIBLE) return null;
        if (v instanceof android.view.ViewGroup) {
            android.view.ViewGroup g = (android.view.ViewGroup) v;
            for (int k = g.getChildCount() - 1; k >= 0; k--) {
                android.view.View f = findText(g.getChildAt(k), t);
                if (f != null) return f;
            }
            return null;
        }
        return v instanceof android.widget.TextView && v.isClickable() && ((android.widget.TextView) v).getText().toString().contains(t) ? v : null;
    }

    // The first shown text view under v (in drawing order) whose text has t, clickable or not.
    private static android.view.View findAnyText(android.view.View v, String t) {
        if (v == null || v.getVisibility() != android.view.View.VISIBLE) return null;
        if (v instanceof android.view.ViewGroup) {
            android.view.ViewGroup g = (android.view.ViewGroup) v;
            for (int k = 0; k < g.getChildCount(); k++) {
                android.view.View f = findAnyText(g.getChildAt(k), t);
                if (f != null) return f;
            }
            return null;
        }
        return v instanceof android.widget.TextView && ((android.widget.TextView) v).getText().toString().contains(t) ? v : null;
    }

    // logcat keeps a line to about 4 KB: the answer in pieces, line by line.
    private static void print(String cmd, String text) {
        Log.i(TAG, "===== BPTEST " + cmd + " BEGIN");
        for (String line : text.split("\n", -1)) {
            for (int k = 0; k < line.length() || k == 0; k += 3000) Log.i(TAG, line.substring(k, Math.min(line.length(), k + 3000)));
        }
        Log.i(TAG, "===== BPTEST " + cmd + " END");
    }
}
