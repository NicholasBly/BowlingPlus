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
// "key=value"; "menu" opens the menu, on tab <arg>, and "menu close" closes it) and prints the answer to logcat (tag BowlingPlusTest, between ===== BPTEST <cmd> <id> BEGIN/END lines;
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

    // logcat keeps a line to about 4 KB: the answer in pieces, line by line.
    private static void print(String cmd, String text) {
        Log.i(TAG, "===== BPTEST " + cmd + " BEGIN");
        for (String line : text.split("\n", -1)) {
            for (int k = 0; k < line.length() || k == 0; k += 3000) Log.i(TAG, line.substring(k, Math.min(line.length(), k + 3000)));
        }
        Log.i(TAG, "===== BPTEST " + cmd + " END");
    }
}
