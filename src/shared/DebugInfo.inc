// Shared by src/Game.mm and android/native/Game.cpp (each includes it at the same place, so it sees the same
// names around it). Copy debug info: the text the menu button copies (and the two-lane report in it).
// ---- the game's two-lane system (read-only, for Copy debug info) ----
// The game still has it: RoadChanger (currentLane, laneNum, oneLane, shiftBy, shiftToLaneNumber(int)),
// SwitchLaneDrag (the drag-your-shoes gesture), DragManager.firstLaneLeft / secondLaneRight and the
// setting SettingType.CHANGE_LANE. Nothing here changes anything: it reports what the game has live, with
// each field's real C# type, so switching lanes can be added on facts instead of guesses.
static void FieldText(void *obj, Il2CppClass *k, const char *name, char *out, size_t n) {
    int off = k ? FieldOffset(k, name) : -1;
    if (off < 0) { snprintf(out, n, " %s=missing", name); return; }
    char tn[96];
    FieldTypeName(k, name, tn, sizeof(tn));
    // An instance field never sits below 0x10 (the object header), so a smaller offset is a static field's
    // offset in the class's static data (1.6.2 read currentLane from the object header: 475208576).
    alignas(8) unsigned char sbuf[16] = { 0 };
    bool isStatic = off < 0x10;
    if (isStatic) { FieldInfo *f = StaticField(k, name); if (!f) { snprintf(out, n, " %s=?", name); return; } StaticRead(f, sbuf); obj = sbuf; off = 0; }
    const char *tag = isStatic ? "(static)" : "";
    if (!obj) { snprintf(out, n, " %s:%s", name, tn[0] ? tn : "?"); return; }
    if (!strcmp(tn, "System.Single[]")) {   // print the array's contents (lane offsets?)
        Il2CppArray *arr = At<Il2CppArray *>(obj, off);
        int len = arr ? (int)Len(arr) : -1, w = snprintf(out, n, " %s%s=[", name, tag);
        for (int j = 0; arr && j < len && j < 6 && w > 0 && (size_t)w < n; j++) w += snprintf(out + w, n - w, j ? ",%.3f" : "%.3f", ((float *)Data(arr))[j]);
        if (w > 0 && (size_t)w < n) snprintf(out + w, n - w, len > 6 ? ",...](%d)" : "]", len);
        return;
    }
    if (!strcmp(tn, "System.Int32")) snprintf(out, n, " %s%s=%d", name, tag, At<int>(obj, off));
    else if (!strcmp(tn, "System.Single")) snprintf(out, n, " %s%s=%.3f", name, tag, At<float>(obj, off));
    else if (!strcmp(tn, "System.Boolean")) snprintf(out, n, " %s%s=%d", name, tag, At<bool>(obj, off) ? 1 : 0);
    else if (!strcmp(tn, "UnityEngine.Vector3")) { const float *v = &At<float>(obj, off); snprintf(out, n, " %s=(%.2f,%.2f,%.2f)", name, v[0], v[1], v[2]); }
    else snprintf(out, n, " %s:%s=%s", name, tn[0] ? tn : "?", At<void *>(obj, off) ? "set" : "null");
}

static void LaneDebug(char *buf, size_t size) {
    char tmp[160];
    FieldText(sInvData.get(), N.InvData, "UsePinHolder", tmp, sizeof(tmp));   // which pin system the game uses
    snprintf(buf, size, "lane: InventaryData%s | oil far edge rows=%d scale=%.4f", tmp, sSizeYRows, sSizeYScale);
}

Str BFDebugInfo(void) {
    Str s;
#ifndef BP_BUILD_C
#define BP_BUILD_C "local"   // the build's commit (the Makefile / android/build.sh pass it): which test build is running
#endif
    s += Fmt("BowlingPlus v%s build %s (%s) | %s\n", BF_VERSION_C, BP_BUILD_C, BF_PLATFORM_VERSION, BFDeviceLine());
    s += Fmt("engine=%d settled=%d safe=%d mode=%d loc=%d offline=%d tutorial=%d frame=%d\n",
        gBFStatus.engineReady, sSettled, gBFSafeMode, sMode, sLoc, gBFStatus.offline, sInTutorial, sFrame);
    s += Fmt("tick: BowlingPlus's own work each frame, avg %.0f us, slowest %.0f us (last %d frames), slowest since start %.0f us, %d frames timed\n",
        sTickTime.avgUs, sTickTime.maxUs, (int)BP_TICK_WINDOW, sTickTime.worstUs, sTickTime.frames);
    { char tp[1400]; sTickParts.Report(tp, sizeof(tp), 5); s += Fmt("tick %s\n", tp); }
    { bool fg = true, locked = false; AppState(&fg, &locked); s += BPCfgLine(gBFCfg, fg, locked) + "\n"; }
    { char ow[1000]; BFOilWearText(ow, sizeof(ow)); if (ow[0]) s += Str(ow) + "\n"; }
    { char tj[400]; BFTrajText(tj, sizeof(tj)); s += Str(tj) + "\n"; }
    { char sk[3200]; BFShotKeepText(sk, sizeof(sk)); s += Str(sk) + "\n"; }
    s += Fmt("cfg: skin=%d pinPhys=%d pinFric=%.2f speed=%.1f spare=%d auto=%d mask=0x%03x fps120=%d\n",
        gBF.textureFix, gBF.pinPhys, PinFriction(), gBF.speedMult, gBF.spareMode, gBF.spareAuto, gBF.lastPinMask, gBF.fps120);
    s += Fmt("%s | skinKind=%d\n", !sBallLine.empty() ? sBallLine : Str("no current ball"), (int)sCurSkin);
    bool live = N.ok && !gBFSafeMode && sSettled;
    ListView cat;
    void *vd = live ? VisualData() : nullptr;
    s += Fmt("catalog: %d entries, %lu app assets\n", (vd && ReadList(At<void *>(vd, N.ivd_items), cat)) ? cat.size : -1,
        (unsigned long)AppAssetNames().size());
    s += Fmt("pearl fix: fail=%d fixed=%d sheet=%d | game had: %s texc=%d | bp fixed=%d hasSkin=%d (game had %s)\n",
        sPearlFail, sPearlFixed, sPearlSheet, live ? PathInfo(sGamePearlDlc) : Str("-"), sGamePearlTexc, sBPFixed, sBPHasSkin,
        live && sBPLink.changed ? PathInfo(sBPLink.origDlc) : Str("-"));
    struct { const char *name; ObjRef *ref; } balls[] = { { "Pearl", &sPearlShop }, { "Hybrid", &sHybridShop }, { "BP", &sBPShop }, { "Solid", &sSolidShop } };
    for (auto &b : balls) {
        void *it = b.ref->get();
        if (!it) { s += Fmt("%s: not found\n", b.name); continue; }
        s += Fmt("%s: skin %s texc=%d\n", b.name, live ? PathInfo(SkinDlcOf(it)) : Str("-"), TexcOf(it));
    }
    s += CustomBallsLine() + "\n";
    s += RackPresetsLine() + "\n";
    s += ReleaseButtonsLine() + "\n";
    s += Fmt("arsenal: query=%s shown=%d total=%d\n", sQuery.empty() ? Str("-") : sQuery, sShown, sTotal);
    int tgt = live && N.App_getFps ? InvokeInt(N.App_getFps, nullptr, nullptr, -1) : -1;
    s += Fmt("fps: on=%d applied=%d target=%d table(orig)=%d/%d allowed=%d screenMax=%d panelCap=%d | %s\n",
        gBF.fps120, sFpsApplied, tgt, sOrigMenuFps, sOrigGameFps, FpsBlocked() ? 0 : 1, BFScreenMaxHz(), sOverlayRestoreFps,
        BFPrivacyDebug());
    { Str sd = BFSavedDataLine(); if (!sd.empty()) s += sd + "\n"; }
    { Str rg = BFRingerLine(); if (!rg.empty()) s += rg + "\n"; }
    {
        ListView ol;
        int nOils = OilList(ol) ? ol.size : -1;
        s += Fmt("oil textures ready=%d | thickness colors=%s | ", sPrewarmDone, sThickApplied ? "on" : "off");
        s += Fmt("oil: mirror=%d lanes=%d breakdown=%d redraws=%d invisible=%d picks=%d custom=%s applied=%s sel=%d patterns=%d %s\n",
            gBF.oilMirrorFix, sMirrorLanes, gBF.oilBreakdown, sBreakdownRedraws, gBF.oilInvisible, sInvisPicks,
            sCustomPattern.isNull() ? Str("-") : sCustomPattern["name"].str(), !sCustomAppliedId.empty() ? "yes" : "no",
            live ? OilSelected() : -1, nOils, sCustomNote);
        s += OilReport(live);
    }
    s += Fmt("pin image: on=%d materials=%d size=%d fails=%d\n", gBF.pinImage, sPinImgMats, sPinImgSize, sPinImgFails);
    s += Fmt("loading: unstick=%d rescued=%d spinner=%d | ipv4=%d dnsSlots=%d | ball cdm=%d\n",
        gBF.unstick, sUnstuckCount, sSpinnerCount, gBF.gameIPv4, BFDnsHookSlots(), BallCDM());
    {
        void *inv = SpinInventary();
        s += Fmt("pin tap: %s\n", sTapNote);
        s += Fmt("spin boost: x%.2f last %d -> %d rpm grip x%.2f | rpmFactor=%.3f maxOmega=%.1f\n", gBF.spinMult, sSpunFrom, sSpunTo, sGrip,
            (inv && N.inv_rpmFactor >= 0) ? At<float>(inv, N.inv_rpmFactor) : -1.f, (inv && N.inv_maxOmega >= 0) ? At<float>(inv, N.inv_maxOmega) : -1.f);
    }
    void *holder = sHolders[0].get();
    ListView lv;
    if (live && holder && N.ph_pins >= 0 && ReadList(At<void *>(holder, N.ph_pins), lv) && lv.size > 0 && lv.items[0]) {
        void *rb = GetComp(GameObjectOf(At<void *>(lv.items[0], N.pin_physic)), N.tRigidbody);
        if (rb) s += Fmt("pin1: cdm=%d kinematic=%d linDamp=%.3f angDamp=%.3f pins=%d\n",
                    InvokeInt(N.RB_getCDM, rb, nullptr, -1), InvokeBool(N.RB_isKinematic, rb, nullptr, false),
                    N.RB_getLinDamp ? InvokeFloat(N.RB_getLinDamp, rb, -1) : -1.f,
                    N.RB_getAngDamp ? InvokeFloat(N.RB_getAngDamp, rb, -1) : -1.f, lv.size);
    }
    { char lanes[1024]; LaneDebug(lanes, sizeof(lanes)); s += lanes; s += "\n"; TurnDebug(lanes, sizeof(lanes)); s += lanes; s += "\n"; BgDebug(lanes, sizeof(lanes)); s += lanes; s += "\n"; PinPhysDebug(lanes, sizeof(lanes)); s += lanes; s += "\n"; PinWakeDebug(lanes, sizeof(lanes)); s += lanes; s += "\n"; RateDebug(lanes, sizeof(lanes)); s += lanes; s += "\n"; NoTapDebug(lanes, sizeof(lanes)); s += lanes; s += "\n"; Bp175Debug(lanes, sizeof(lanes)); s += lanes; s += "\n"; ArsSortDebug(lanes, sizeof(lanes)); s += lanes; s += "\n"; }
    s += OwBallsList();                           // every ball and its type (realistic oil)
    return s;
}
