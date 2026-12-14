package com.bowlingplus;

import android.app.Activity;
import android.content.Context;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.text.InputType;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.Switch;
import android.widget.TextView;

// Shared look ("frosted glass", from nickbly.com/Portfolio: Poppins, cyan #00aced on dark glass with a cyan glow;
// the same values as src/Theme.h) and view helpers, so Menu.java and Oil.java read like the iOS UIKit code. All overlays are added to the activity's content FrameLayout and sit on top of
// the game; none of the game's own views are touched.
final class UiKit {
    static final int ACCENT = Color.rgb(0, 172, 237);         // #00aced
    static final int ACCENT_DEEP = Color.rgb(13, 150, 224);   // #0d96e0
    static final int YELLOW = Color.rgb(255, 204, 61);
    static final int CARD_BG = Color.argb(214, 18, 18, 18);   // the glass (no blur behind on Android, so a little darker than iOS)
    static final int PANEL_BG = Color.argb(26, 255, 255, 255);  // a card on the glass
    static int accent(float a) { return Color.argb((int) (a * 255), 0, 172, 237); }

    // Poppins (src/PoppinsFont.h, from the native side: N.bytes), saved once to the cache folder for Typeface; the
    // system font if that fails
    private static Typeface[] fonts;
    static Typeface font(int weight) {             // 400, 500 or 600
        if (fonts == null) {
            fonts = new Typeface[3];
            int[] w = { 400, 500, 600 };
            for (int i = 0; i < 3; i++) {
                try {
                    java.io.File f = new java.io.File(BP.app.getCacheDir(), "BowlingPlus-poppins" + w[i] + ".ttf");
                    byte[] b = N.bytes("poppins" + w[i]);
                    if (b != null && (!f.exists() || f.length() != b.length)) {
                        try (java.io.FileOutputStream o = new java.io.FileOutputStream(f)) { o.write(b); }
                    }
                    if (f.exists()) fonts[i] = Typeface.createFromFile(f);
                } catch (Throwable ignored) {}
                if (fonts[i] == null) fonts[i] = i == 2 ? Typeface.DEFAULT_BOLD : Typeface.DEFAULT;
            }
        }
        return fonts[weight >= 600 ? 2 : weight >= 500 ? 1 : 0];
    }

    private UiKit() {}

    static int dim(float a) { return Color.argb((int) (a * 255), 255, 255, 255); }
    static int dp(Context c, float v) { return Math.round(TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_DIP, v, c.getResources().getDisplayMetrics())); }

    static FrameLayout content(Activity act) { return act == null ? null : act.findViewById(android.R.id.content); }

    static GradientDrawable round(int color, float radius, Context c) {
        GradientDrawable g = new GradientDrawable();
        g.setColor(color);
        g.setCornerRadius(dp(c, radius));
        return g;
    }

    static GradientDrawable roundStroke(int color, float radius, int strokeColor, float strokeW, Context c) {
        GradientDrawable g = round(color, radius, c);
        g.setStroke(Math.max(1, dp(c, strokeW)), strokeColor);
        return g;
    }

    static TextView label(Context c, String text, float sp, int color, boolean bold) {
        TextView t = new TextView(c);
        t.setText(text);
        t.setTextSize(sp);
        t.setTextColor(color);
        t.setTypeface(font(bold ? 600 : 400));
        return t;
    }

    static Switch sw(Context c, boolean on) {
        Switch s = new Switch(c);
        s.setChecked(on);
        s.setShowText(false);
        GradientDrawable knob = new GradientDrawable();          // a white knob, inset in its 26 dp track (no ON / OFF text)
        knob.setShape(GradientDrawable.OVAL);
        knob.setColor(Color.WHITE);
        knob.setSize(dp(c, 26), dp(c, 26));
        knob.setStroke(dp(c, 3), Color.TRANSPARENT);
        s.setThumbDrawable(knob);
        android.graphics.drawable.StateListDrawable track = new android.graphics.drawable.StateListDrawable();
        GradientDrawable onT = round(ACCENT, 13, c), offT = round(dim(0.18f), 13, c);
        onT.setSize(dp(c, 46), dp(c, 26));
        offT.setSize(dp(c, 46), dp(c, 26));
        track.addState(new int[]{ android.R.attr.state_checked }, onT);
        track.addState(new int[]{}, offT);
        s.setTrackDrawable(track);
        s.setSwitchMinWidth(dp(c, 46));                           // as wide as its pill, not the system's default
        s.setMinWidth(0);
        s.setMinimumWidth(0);
        return s;
    }

    static Button button(Context c, String title, boolean filled, boolean small) {
        Button b = new Button(c);
        b.setAllCaps(false);
        b.setText(title);
        b.setTextSize(small ? 13 : 15);
        b.setTypeface(font(600));
        b.setTextColor(filled ? Color.WHITE : ACCENT);   // cyan pills; unfilled ones are a cyan outline
        b.setBackground(filled ? round(ACCENT, 30, c) : roundStroke(Color.TRANSPARENT, 30, ACCENT, 1, c));
        b.setStateListAnimator(null);
        int padV = dp(c, small ? 8 : 10), padH = dp(c, small ? 8 : 14);
        b.setPadding(padH, padV, padH, padV);
        b.setMinHeight(0);
        b.setMinimumHeight(0);
        return b;
    }

    // A pill switched between filled (the current choice) and outlined.
    static void setFilled(Context c, Button b, boolean filled) {
        b.setTextColor(filled ? Color.WHITE : ACCENT);
        b.setBackground(filled ? round(ACCENT, 30, c) : roundStroke(Color.TRANSPARENT, 30, ACCENT, 1, c));
    }

    static LinearLayout row(Context c, boolean horizontal) {
        LinearLayout l = new LinearLayout(c);
        l.setOrientation(horizontal ? LinearLayout.HORIZONTAL : LinearLayout.VERTICAL);
        if (horizontal) l.setGravity(Gravity.CENTER_VERTICAL);
        return l;
    }

    static LinearLayout.LayoutParams lp(int w, int h) { return new LinearLayout.LayoutParams(w, h); }
    static LinearLayout.LayoutParams lpWeight(float weight) {
        LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT);
        p.weight = weight;
        return p;
    }

    static EditText field(Context c, String hint) {
        EditText f = new EditText(c);
        f.setHint(hint);
        f.setHintTextColor(dim(0.35f));
        f.setTextColor(Color.WHITE);
        f.setTextSize(15);
        f.setTypeface(font(400));
        f.setSingleLine(true);
        f.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);
        f.setBackground(roundStroke(Color.argb(77, 0, 0, 0), 30, dim(0.15f), 1, c));
        f.setPadding(dp(c, 14), dp(c, 10), dp(c, 14), dp(c, 10));
        return f;
    }

    static ImageView image(Context c, byte[] png, float size) {
        ImageView iv = new ImageView(c);
        if (png != null) iv.setImageBitmap(android.graphics.BitmapFactory.decodeByteArray(png, 0, png.length));
        iv.setAdjustViewBounds(true);
        iv.setLayoutParams(new LinearLayout.LayoutParams(dp(c, size), dp(c, size)));
        return iv;
    }

    // A dimmed full-screen overlay holding a centered card; tap outside to dismiss.
    interface OnDismiss { void run(); }

    // How many BowlingPlus panels are on screen right now. Counted by the panel itself when it is attached to /
    // removed from a window, so it is right however a panel gets closed. The native side caps the game's frame
    // rate while this is above 0 (the lane behind a panel isn't being played), and the on-screen menu button
    // steps out of the way.
    private static int overlayCount;
    static boolean overlayOpen() { return overlayCount > 0; }

    private static void overlayChanged(int delta) {
        boolean before = overlayCount > 0;
        overlayCount = Math.max(0, overlayCount + delta);
        if (before != (overlayCount > 0)) {
            try { N.call("overlay", overlayCount > 0 ? "1" : "0"); } catch (Throwable ignored) {}
        }
        BP.UI.post(() -> { try { MenuButton.refresh(); BP.applyFps(); } catch (Throwable ignored) {} });   // posted: we may be inside removeView
    }

    private static final class Overlay extends FrameLayout {
        private boolean counted;
        Overlay(Context c) {
            super(c);
            // Android 15+: the panel asks for the screen's top refresh rate (View.setRequestedFrameRate with
            // REQUESTED_FRAME_RATE_CATEGORY_HIGH = -4; called by name so the build doesn't depend on the SDK's flagged API)
            if (android.os.Build.VERSION.SDK_INT >= 35) {
                try { View.class.getMethod("setRequestedFrameRate", float.class).invoke(this, -4f); } catch (Throwable ignored) {}
            }
        }
        @Override protected void onAttachedToWindow() { super.onAttachedToWindow(); if (!counted) { counted = true; overlayChanged(+1); } }
        @Override protected void onDetachedFromWindow() { super.onDetachedFromWindow(); if (counted) { counted = false; overlayChanged(-1); } }
    }

    static FrameLayout overlay(Activity act, final OnDismiss onOutside) {
        final FrameLayout ov = new Overlay(act);
        ov.setBackgroundColor(Color.argb(115, 0, 0, 0));
        ov.setLayoutParams(new FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));
        ov.setClickable(true);
        if (onOutside != null) ov.setOnClickListener(v -> onOutside.run());
        return ov;
    }

    // Build a dimmed overlay with the card inside it, tap-outside dismisses, and add it to the activity.
    // Returns the overlay (remove it to dismiss). The card scrolls and is height-capped.
    static final String PRESENTED = "BowlingPlus card";   // the tag on every card present() puts up

    // One of our cards (a sheet, a question, the drill screen) is up over the game.
    static boolean presentOpen(Activity act) {
        FrameLayout root = content(act);
        for (int i = 0; root != null && i < root.getChildCount(); i++) if (PRESENTED.equals(root.getChildAt(i).getTag())) return true;
        return false;
    }

    static FrameLayout present(Activity act, LinearLayout content, int gravity, int maxWidthDp, OnDismiss onOutside) {
        final FrameLayout[] ovh = new FrameLayout[1];
        FrameLayout ov = overlay(act, () -> {
            FrameLayout root = content(act);
            if (root != null && ovh[0] != null) root.removeView(ovh[0]);
            if (onOutside != null) onOutside.run();
        });
        ovh[0] = ov;
        ov.setTag(PRESENTED);
        ov.addView(cardScroll(act, content, gravity, maxWidthDp));
        FrameLayout root = content(act);
        if (root != null) root.addView(ov);
        return ov;
    }

    static ScrollView cardScroll(Activity act, LinearLayout content, int gravity, int maxWidthDp) {
        Context c = act;
        // callers give only a vertical position (TOP / CENTER / BOTTOM); with no horizontal part Android puts the
        // card against the left edge, so every card is centered across the screen unless asked otherwise
        if ((gravity & Gravity.HORIZONTAL_GRAVITY_MASK) == 0) gravity |= Gravity.CENTER_HORIZONTAL;
        LinearLayout card = new LinearLayout(c);
        card.setOrientation(LinearLayout.VERTICAL);
        card.setBackground(roundStroke(CARD_BG, 20, accent(0.35f), 1, c));   // the glass, with a cyan edge
        card.setClickable(true);   // taps on the card don't dismiss
        // The card used to hold a ScrollView of its own inside the height-capped ScrollView below. The inner one
        // never scrolled (it was given unlimited height) but still sat in the middle of every touch and layout
        // pass. The outer one does all the scrolling, so the content goes straight into the card.
        card.addView(content, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));
        int pad = dp(c, 18);
        content.setPadding(pad, pad, pad, pad);
        int w = Math.min(dp(c, maxWidthDp), act.getResources().getDisplayMetrics().widthPixels - dp(c, 24));
        FrameLayout.LayoutParams clp = new FrameLayout.LayoutParams(w, ViewGroup.LayoutParams.WRAP_CONTENT);
        clp.gravity = gravity;
        clp.topMargin = clp.bottomMargin = dp(c, 12);
        int maxH = act.getResources().getDisplayMetrics().heightPixels - dp(c, 40);
        card.setLayoutParams(clp);
        card.setTag(maxH);
        return wrapMaxHeight(card, maxH);
    }

    // card whose height is capped (so a long menu scrolls)
    private static ScrollView wrapMaxHeight(final LinearLayout card, final int maxH) {
        ScrollView holder = new ScrollView(card.getContext()) {
            @Override protected void onMeasure(int w, int h) {
                super.onMeasure(w, View.MeasureSpec.makeMeasureSpec(maxH, View.MeasureSpec.AT_MOST));
            }
        };
        holder.setLayoutParams(card.getLayoutParams());
        card.setLayoutParams(new FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));
        holder.addView(card);
        // the cyan glow around the panel: a rounded shadow tinted cyan (Android 9+; grey before)
        final float r = dp(card.getContext(), 20);
        holder.setOutlineProvider(new android.view.ViewOutlineProvider() {
            @Override public void getOutline(View v, android.graphics.Outline o) { o.setRoundRect(0, 0, v.getWidth(), v.getHeight(), r); o.setAlpha(1f); }
        });
        holder.setClipToOutline(true);
        holder.setElevation(dp(card.getContext(), 16));
        if (android.os.Build.VERSION.SDK_INT >= 28) { holder.setOutlineSpotShadowColor(ACCENT); holder.setOutlineAmbientShadowColor(ACCENT); }
        return holder;
    }

    // ---- the menu's pop-ups (the same as iOS's BFShowChoices, BFConfirm, BFAskText and BFAskNumbers in OilUI.mm):
    // the menu's glass card over the game, a title and a dim line, cyan pills (filled: the current or main choice)
    // and a grey Cancel. Not the system's dialogs, which don't look like the menu.
    interface IntPick { void run(int index); }
    interface TextsDone { void run(String[] values); }

    static final class Sheet {
        final Activity act;
        final LinearLayout col;
        FrameLayout overlay;
        Sheet(Activity a, LinearLayout c) { act = a; col = c; }
        void close() {
            FrameLayout root = content(act);
            if (root != null && overlay != null) root.removeView(overlay);
            overlay = null;
        }
        // a pill that closes the sheet, then runs what it does
        Button add(String title, boolean filled, Runnable r) {
            Button b = button(act, title, filled, false);
            b.setOnClickListener(v -> { close(); if (r != null) r.run(); });
            col.addView(b, gap(act, 10));
            return b;
        }
        Button cancel(String title) {
            Button b = cancelPill(act, title);
            b.setOnClickListener(v -> close());
            col.addView(b, gap(act, 14));
            return b;
        }
        void show(int gravity) {
            overlay = present(act, col, gravity, 430, null);
            if (overlay != null) overlay.setBackgroundColor(Color.argb(170, 0, 0, 0));   // darker than the menu's: it's on top of the menu
        }
    }

    static LinearLayout.LayoutParams gap(Context c, int topDp) {
        LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        p.topMargin = dp(c, topDp);
        return p;
    }

    static Button cancelPill(Context c, String title) {
        Button b = button(c, title, false, false);
        b.setTextColor(Color.WHITE);
        b.setBackground(round(dim(0.1f), 30, c));
        return b;
    }

    static Sheet sheet(Activity a, String title, String subtitle) {
        LinearLayout col = row(a, false);
        TextView t = label(a, title, 19, Color.WHITE, true);
        t.setGravity(Gravity.CENTER_HORIZONTAL);
        col.addView(t, gap(a, 0));
        if (subtitle != null && !subtitle.isEmpty()) {
            TextView st = label(a, subtitle, 12, dim(0.6f), false);
            st.setGravity(Gravity.CENTER_HORIZONTAL);
            col.addView(st, gap(a, 6));
        }
        return new Sheet(a, col);
    }

    // a list of choices, the current one (or none: -1) filled and ticked
    static void choices(Activity a, String title, String subtitle, String[] titles, int current, IntPick picked) {
        if (a == null) return;
        Sheet sh = sheet(a, title, subtitle);
        for (int i = 0; i < titles.length; i++) {
            final int k = i;
            sh.add(i == current ? titles[i] + "  \u2713" : titles[i], i == current, () -> { if (picked != null) picked.run(k); });
        }
        sh.cancel("Cancel");
        sh.show(Gravity.CENTER);
    }

    interface Picked { void done(int[] picked); }

    // pick up to max of a list (a rack's balls): each a pill that fills when picked, its dim line under its title;
    // Save hands back the picked indexes in list order. titles / subs: one each; on: picked at the start.
    static void pick(Activity a, String title, String subtitle, String[] titles, String[] subs, boolean[] on, int max, Picked done) {
        if (a == null) return;
        Sheet sh = sheet(a, title, subtitle);
        final boolean[] p = new boolean[titles.length];
        int n0 = 0;
        for (int i = 0; i < titles.length; i++) if (on[i] && n0 < max) { p[i] = true; n0++; }
        final TextView count = label(a, "", 12, dim(0.6f), false);
        count.setGravity(Gravity.CENTER_HORIZONTAL);
        sh.col.addView(count, gap(a, 6));
        final Button[] bs = new Button[titles.length];
        final Runnable show = new Runnable() {
            @Override public void run() {
                int n = 0;
                for (int i = 0; i < bs.length; i++) { setFilled(a, bs[i], p[i]); if (p[i]) n++; }
                count.setText(n + " of " + max + " picked");
            }
        };
        for (int i = 0; i < titles.length; i++) {
            final int k = i;
            Button b = button(a, subs[i] == null || subs[i].isEmpty() ? titles[i] : titles[i] + "\n" + subs[i], false, false);
            b.setOnClickListener(v -> {
                int n = 0;
                for (boolean x : p) if (x) n++;
                if (p[k]) p[k] = false; else if (n < max) p[k] = true;
                show.run();
            });
            bs[i] = b;
            sh.col.addView(b, gap(a, 8));
        }
        show.run();
        sh.add("Save", true, () -> {
            int n = 0;
            for (boolean x : p) if (x) n++;
            int[] out = new int[n];
            for (int i = 0, j = 0; i < p.length; i++) if (p[i]) out[j++] = i;
            if (done != null) done.done(out);
        });
        sh.cancel("Cancel");
        sh.show(Gravity.CENTER);
    }

    // a question and its one action (a filled pill) and Cancel; with no action title, a message and OK
    static void confirm(Activity a, String title, String message, String action, Runnable done) {
        if (a == null) return;
        Sheet sh = sheet(a, title, message);
        if (action != null && !action.isEmpty()) sh.add(action, true, done);
        sh.cancel(action != null && !action.isEmpty() ? "Cancel" : "OK");
        sh.show(Gravity.CENTER);
    }

    // a few boxes to type in (at the top, the keyboard below); the action hands back what's in them, Cancel nothing
    static void ask(Activity a, String title, String subtitle, String[] labels, String[] values, String[] hints, int inputType, String action, TextsDone done) {
        if (a == null) return;
        final Sheet sh = sheet(a, title, subtitle);
        final EditText[] fs = new EditText[labels.length];
        for (int i = 0; i < labels.length; i++) {
            if (labels[i] != null && !labels[i].isEmpty()) sh.col.addView(label(a, labels[i], 13, dim(0.8f), true), gap(a, 10));
            fs[i] = field(a, hints != null && i < hints.length ? hints[i] : "");
            fs[i].setInputType(inputType);
            if (values != null && i < values.length) fs[i].setText(values[i]);
            fs[i].setSelectAllOnFocus(true);
            sh.col.addView(fs[i], gap(a, 6));
        }
        sh.add(action, true, () -> {
            String[] out = new String[fs.length];
            for (int i = 0; i < fs.length; i++) out[i] = fs[i].getText().toString().replace(',', '.');
            if (done != null) done.run(out);
        });
        sh.cancel("Cancel");
        sh.show(Gravity.TOP);
        if (fs.length > 0) fs[0].requestFocus();
    }

    static void toast(Activity act, String text) {
        if (act == null) return;
        android.widget.Toast.makeText(act, text, android.widget.Toast.LENGTH_SHORT).show();
    }

    static void openUrl(Activity act, String url) {
        try { act.startActivity(new android.content.Intent(android.content.Intent.ACTION_VIEW, android.net.Uri.parse(url))); } catch (Throwable ignored) {}
    }
}
