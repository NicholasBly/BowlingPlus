// Shared by src/Game.mm and android/native/Game.cpp (each includes it at the same place, so it sees the same
// names around it). Match Up ball skins: the right picture on the Match Up Pearl and BP, the current ball's name.
// ---------------------------------------------------------------------------
// Match Up skins (v1.1.1)
// How the game picks a ball's 3D skin: the ball's store entry has a list of "DLC" ids
// (dlc_link). getDLC(TEXTURE) returns the first one the skin catalog lists as a texture.
// That catalog record's dlc_url is the texture's path inside the game's own asset bundles.
// Most skin files hold two balls side by side, and the store entry's texc flag picks the half.
//
// What's wrong: the Match Up Pearl's store entry points at the wrong skin (the same black look
// as the BP). Its real art (burgundy/black/silver) is the left half of
// Text_MatchupPearl_MatchupHybrid, the file the Match Up Hybrid uses. So we point the Pearl at
// that file (after checking the file's path) and pick the half the Hybrid doesn't use. Then the
// game's own code draws it right everywhere: rack, Arsenal, previews, your hand, replays.
// Match Up BP is left alone when it has a skin of its own. Only if it has none, it gets the
// black art the Pearl had (or, as a last resort, a drawn look-alike on the ball in your hand).
// ---------------------------------------------------------------------------
enum Skin { SKIN_NONE = 0, SKIN_PEARL = 1, SKIN_BP = 2 };
static const char *kPearlAsset = "assets/bundledata/art/balls/fulltextures/text_matchuppearl_matchuphybrid.png";
static const char *kPearlTexName = "Text_MatchupPearl_MatchupHybrid";
static const char *kPearlSheetKey = "matchuppearl";   // in the Pearl/Hybrid file's name
static const int kKnownBlackPearlSkin = 770;               // tex_blackpearl_flameturquoise.png in 1.907 (name is checked first)

enum { PF_OK = 0, PF_WAITING, PF_NO_PEARL, PF_NO_SHEET, PF_LINK_FAILED, PF_OFF };

struct Link {                 // our change to one store entry, so it can be undone
    bool changed = false;
    int origDlc = -1, origTexc = -1;
    int removed[4] = { -1, -1, -1, -1 };
    int nRemoved = 0, added = -1;
};

static ObjRef sPearlShop, sHybridShop, sBPShop, sSolidShop;   // store entries (plain C# objects)
static Link sPearlLink, sBPLink;
static void *sScannedList = nullptr;             // the store list we last looked at
static int sScannedCount = -1;
static bool sPearlFixed = false, sBPFixed = false, sBPHasSkin = false;
static int sPearlFail = PF_WAITING, sPearlSheet = -1, sGamePearlDlc = -1, sGamePearlTexc = -1;
static bool sNeedRackRefresh = false, sNeedHandReload = false;

static GCHandle sPearlTex = 0, sBPTex = 0;       // last-resort textures (ball in your hand only)
static int sPearlTries = 0, sBPTries = 0;
static double sPearlNextTry = 0;

static std::unordered_map<int, Str> sNames;
static Str sBallLine;
static void *sLastItem = nullptr;
static Skin sCurSkin = SKIN_NONE;

static Skin SkinForName(const Str &name) {
    Str n = Squash(name);
    if (!StrHasPrefix(n, "matchup")) return SKIN_NONE;
    if (n == "matchuppearl") return SKIN_PEARL;
    if (StrHas(n, "black") || StrHasSuffix(n, "bp")) return SKIN_BP;
    return SKIN_NONE;
}

static void *FindShopItem(int shopId) {
    if (!N.IH_GetShopItemById || shopId <= 0) return nullptr;
    void *holder = ReadStaticObj(N.ih_instance, N.ItemHolder, "_instance");   // never create it ourselves
    if (!holder) return nullptr;
    void *a[] = { &shopId };
    return Invoke(N.IH_GetShopItemById, holder, a);
}

static void *ShopItemOf(void *item) {        // inventory item -> store entry (item_id, then base_ide)
    if (!item) return nullptr;
    int ids[2] = { N.item_itemId >= 0 ? At<int>(item, N.item_itemId) : -1,
                   N.item_baseId >= 0 ? At<int>(item, N.item_baseId) : -1 };
    for (int i = 0; i < 2; i++) {
        void *si = FindShopItem(ids[i]);
        if (si) return si;
    }
    return nullptr;
}

static Str ItemName(void *item) {
    if (!item || N.shop_name < 0) return Str();
    int key = N.item_itemId >= 0 ? At<int>(item, N.item_itemId) : 0;
    auto it = sNames.find(key);
    if (it != sNames.end()) return it->second;
    void *si = ShopItemOf(item);
    Str name = si ? Text(At<void *>(si, N.shop_name)) : Str();
    if (!name.empty()) sNames[key] = name;
    return name;
}

static int SkinDlcOf(void *shopItem) {       // the skin file the game would load, -1 = none
    if (!shopItem || !N.SI_getDLC) return -1;
    int type = DLC_TEXTURE, sub = 0;
    void *a[] = { &type, &sub };
    return InvokeInt(N.SI_getDLC, shopItem, a, -1);
}

static int TexcOff(void *shopBall) {         // mdl_Shop_Item_Ball.texc: which half of the file
    return shopBall ? FieldOffset(ClassOf(shopBall), "texc") : -1;
}

static int TexcOf(void *shopBall) {
    int o = TexcOff(shopBall);
    return o >= 0 ? (At<bool>(shopBall, o) ? 1 : 0) : -1;
}

static void *ShopItemsList() {               // ItemHolder._instance._shop._shopItems
    void *holder = ReadStaticObj(N.ih_instance, N.ItemHolder, "_instance");
    if (!holder || N.ih_shop < 0) return nullptr;
    void *shop = At<void *>(holder, N.ih_shop);
    if (!shop) return nullptr;
    static int itemsOff = -2;
    if (itemsOff == -2) itemsOff = FieldOffset(ClassOf(shop), "_shopItems");
    return itemsOff >= 0 ? At<void *>(shop, itemsOff) : nullptr;
}

// The skin catalog the game itself uses: ItemsVisualData, a ScriptableObject shipped in
// sharedassets0.assets (getDLC asks it through Director.DataObject). v1.1.1 asked
// DLCManager.all_server_dlc instead, which turned out to be empty on device.
static Ref sVisualData;
static void *VisualData() {
    void *v = sVisualData.get();
    if (v) return v;
    static int tries = 0;
    if (!N.IVD || !N.tIVD || N.ivd_items < 0 || tries > 20) return nullptr;
    tries++;
    Il2CppArray *all = FindAllLoaded(N.tIVD);
    int best = 0;
    for (size_t i = 0; i < Len(all); i++) {     // the loaded copy with the most entries
        void *o = Elem(all, i);
        ListView lv;
        if (Alive(o) && ReadList(At<void *>(o, N.ivd_items), lv) && lv.size > best) { best = lv.size; v = o; }
    }
    if (v) sVisualData.set(v);
    return v;
}

static Str DlcPath(int id) {                 // the skin file's path inside the game's asset bundles
    if (id < 0 || !N.IVD_GetItemDataByID) return Str();
    void *v = VisualData();
    if (!v) return Str();
    void *a[] = { &id };
    void *rec = Invoke(N.IVD_GetItemDataByID, v, a);   // Models.mdl_DLS_Item
    if (!rec) return Str();
    static int urlOff = -2;
    if (urlOff == -2) urlOff = FieldOffset(ClassOf(rec), "dlc_url");
    return urlOff >= 0 ? Text(At<void *>(rec, urlOff)) : Str();
}

static const std::set<Str> &AppAssetNames() {   // file names of every asset shipped in the app's bundles
    static std::set<Str> names;
    static bool done = false;
    if (done) return names;
    Str txt = BFAppAssetList();                 // every bundle's .manifest (iOS: in the app; Android: in the APK, read by Java)
    if (txt.empty()) return names;              // not readable yet: try again next time
    done = true;
    for (const Str &raw : StrSplit(txt, "\n")) {
        Str line = StrTrim(raw);
        if (!StrHas(line, "- Assets/")) continue;
        names.insert(StrLower(StrDelExt(StrLastPath(line))));
    }
    return names;
}

static int Shipped(int id) {                 // 1 = its skin file ships with the app, 0 = it doesn't, -1 = can't tell
    Str p = DlcPath(id);
    const std::set<Str> &names = AppAssetNames();
    if (p.empty() || names.empty()) return -1;
    return names.count(StrLower(StrDelExt(StrLastPath(p)))) ? 1 : 0;
}

// Two-ball files are named after both balls, first ball = left half = texc 0 (checked on device:
// Pearl texc 0 / Hybrid texc 1 on text_matchuppearl_matchuphybrid). Returns -1 if `key` isn't in the name.
static int HalfOf(const Str &path, const Str &key) {
    Str stem = StrLower(StrDelExt(StrLastPath(path)));
    std::vector<Str> parts = StrSplit(stem, "_");
    while (!parts.empty() && (parts[0] == "tex" || parts[0] == "text")) parts.erase(parts.begin());
    for (size_t i = 0; i < parts.size(); i++)
        if (StrHas(Squash(parts[i]), key)) return i == 0 ? 0 : 1;
    return -1;
}

static bool PathHas(const Str &path, const Str &key) { return !path.empty() && StrHas(Squash(path), key); }

// Make getDLC(TEXTURE) on this store entry return `want`, showing half `texc`.
static bool SetLink(void *item, int want, int texc, Link &L) {
    int to = TexcOff(item);
    void *links = (item && N.si_dlcLink >= 0) ? At<void *>(item, N.si_dlcLink) : nullptr;
    if (to < 0 || !links) return false;
    Il2CppClass *lk = ClassOf(links);
    const MethodInfo *add = FindMethod(lk, "Add", 1), *rem = FindMethod(lk, "Remove", 1);
    if (!add || !rem) return false;
    if (!L.changed) { L.changed = true; L.origDlc = SkinDlcOf(item); L.origTexc = TexcOf(item); }
    for (int guard = 0; guard < 4; guard++) {   // take off skins the game would pick before ours
        int cur = SkinDlcOf(item);
        if (cur < 0 || cur == want) break;
        int id = cur;
        void *a[] = { &id };
        Invoke(rem, links, a);
        if (L.nRemoved < 4) L.removed[L.nRemoved++] = cur;
    }
    if (SkinDlcOf(item) != want) {
        int id = want;
        void *a[] = { &id };
        Invoke(add, links, a);
        L.added = want;
    }
    At<bool>(item, to) = texc != 0;
    return SkinDlcOf(item) == want;
}

static void UndoLink(void *item, Link &L) {
    if (!L.changed) return;
    void *links = (item && N.si_dlcLink >= 0) ? At<void *>(item, N.si_dlcLink) : nullptr;
    if (links) {
        Il2CppClass *lk = ClassOf(links);
        const MethodInfo *add = FindMethod(lk, "Add", 1), *rem = FindMethod(lk, "Remove", 1);
        if (rem && L.added >= 0) { int id = L.added; void *a[] = { &id }; Invoke(rem, links, a); }
        for (int i = 0; add && i < L.nRemoved; i++) { int id = L.removed[i]; void *a[] = { &id }; Invoke(add, links, a); }
    }
    int to = TexcOff(item);
    if (item && to >= 0 && L.origTexc >= 0) At<bool>(item, to) = L.origTexc != 0;
    L = Link();
}

static void SkinDataTick() {
    if (!gBF.textureFix) {
        if (sPearlFail != PF_OFF) {
            UndoLink(sPearlShop.get(), sPearlLink);
            UndoLink(sBPShop.get(), sBPLink);
            sPearlFixed = sBPFixed = false;
            sPearlFail = PF_OFF;
            sScannedList = nullptr;   // check the store data again when it's turned back on
            sScannedCount = -1;
            sNeedRackRefresh = sNeedHandReload = true;
            BFLog("skin fix: off, the game's own links are back");
        }
        return;
    }
    if (sPearlFail == PF_OFF) sPearlFail = PF_WAITING;
    if (!sSettled || sFrame % 60 != 0) return;
    void *list = ShopItemsList();
    ListView lv;
    if (!list || !ReadList(list, lv) || lv.size == 0) return;
    if (list == sScannedList && lv.size == sScannedCount) return;   // nothing new since last time
    sScannedList = list;
    sScannedCount = lv.size;

    void *pearl = nullptr, *hybrid = nullptr, *bp = nullptr, *solid = nullptr;
    for (int i = 0; i < lv.size; i++) {
        void *it = lv.items[i];
        if (!it || N.shop_name < 0) continue;
        Str n = Squash(Text(At<void *>(it, N.shop_name)));
        if (!StrHasPrefix(n, "matchup")) continue;
        if (n == "matchuppearl") pearl = it;
        else if (n == "matchuphybrid") hybrid = it;
        else if (n == "matchupsolid") solid = it;
        else if (StrHas(n, "black") || StrHasSuffix(n, "bp")) bp = it;
    }
    if (pearl != sPearlShop.get()) sPearlLink = Link();   // new objects: nothing of ours on them
    if (bp != sBPShop.get()) sBPLink = Link();
    sPearlShop.set(pearl);
    sHybridShop.set(hybrid);
    sBPShop.set(bp);
    sSolidShop.set(solid);

    // what the game itself had (before any change of ours)
    int pd = sPearlLink.changed ? sPearlLink.origDlc : SkinDlcOf(pearl);
    int pt = sPearlLink.changed ? sPearlLink.origTexc : TexcOf(pearl);
    int bd = sBPLink.changed ? sBPLink.origDlc : SkinDlcOf(bp);
    int hd = SkinDlcOf(hybrid), ht = TexcOf(hybrid);
    sGamePearlDlc = pd;
    sGamePearlTexc = pt;

    // 1) Pearl -> the Pearl/Hybrid file (path checked when the catalog has it), left half
    sPearlFixed = false;
    sPearlSheet = -1;
    if (!pearl) {
        sPearlFail = PF_NO_PEARL;
    } else {
        Str pPath = DlcPath(pd), hPath = DlcPath(hd);
        if (pd >= 0 && PathHas(pPath, kPearlSheetKey)) sPearlSheet = pd;            // right file, wrong half?
        else if (hd >= 0 && (hPath.empty() || PathHas(hPath, kPearlSheetKey))) sPearlSheet = hd;
        if (sPearlSheet < 0) {
            sPearlFail = PF_NO_SHEET;
            BFLog("skin fix: no Pearl/Hybrid file found (pearl %d %s, hybrid %d %s)", pd, pPath, hd, hPath);
        } else {
            // the Pearl is the left half; the Hybrid (right half) is the reference when it shares the file
            int want = (sPearlSheet == hd && ht >= 0) ? (ht ? 0 : 1) : 0;
            if (SkinDlcOf(pearl) == sPearlSheet && TexcOf(pearl) == want) sPearlFixed = true;
            else {
                sPearlFixed = SetLink(pearl, sPearlSheet, want, sPearlLink);
                sNeedRackRefresh = sNeedHandReload = true;
            }
            sPearlFail = sPearlFixed ? PF_OK : PF_LINK_FAILED;
            BFLog("skin fix: Pearl -> skin %d half %d (game had %d/%d %s) ok=%d", sPearlSheet, want, pd, pt, pPath.empty() ? Str("-") : pPath, sPearlFixed);
        }
    }

    // 2) BP: its own skin file isn't in the app (1.907: id 413 = black_pearl2_dif_x512.jpg), so it never
    //    loads: white on the rack, or the last ball's skin in your hand. The real Black Pearl art ships as
    //    the left half of tex_blackpearl_flameturquoise.png (id 770), the file the game had put on the Pearl.
    sBPFixed = false;
    int bs = bd >= 0 ? Shipped(bd) : 0;           // 1 fine, 0 broken, -1 can't tell
    if (bp && bs != 1) {
        int target = -1, half = 0;
        int cands[2] = { pd, kKnownBlackPearlSkin };
        for (int c : cands) {
            if (c < 0 || c == sPearlSheet) continue;
            Str path = DlcPath(c);
            if (!PathHas(path, "blackpearl") || Shipped(c) == 0) continue;
            int h = HalfOf(path, "blackpearl");
            target = c;
            half = h >= 0 ? h : 0;
            break;
        }
        if (target < 0 && bs == -1 && pd >= 0 && pd != sPearlSheet) { target = pd; half = pt == 1 ? 1 : 0; }   // catalog unreadable
        if (target >= 0) {
            sBPFixed = SetLink(bp, target, half, sBPLink);
            sNeedRackRefresh = sNeedHandReload = true;
            BFLog("skin fix: BP skin %d (shipped=%d) -> %d half %d ok=%d", bd, bs, target, half, sBPFixed);
        }
    }
    sBPHasSkin = bs == 1 || sBPFixed;
}

static void CurrentBallTick() {
    if (!sSettled || sFrame % 20 != 0) return;
    // the game's own cached "current ball" (its getter can make the game load things early)
    void *item = ReadStaticObj(N.inv_currentBall, N.InvHelper, "_currentBall");
    if (item == sLastItem) return;
    Str nm = ItemName(item);
    sLastItem = !nm.empty() ? item : nullptr;   // retry later if the store data isn't ready yet
    sCurSkin = SkinForName(nm);
    sBallLine = !nm.empty() ? "Current ball: " + nm : Str();
}

static void ReloadInHand(void *shopItem) {   // same call the game makes when you pick up a ball
    void *rpt = sRPT.get();
    if (!rpt || !shopItem || !N.LDT_loadForItem) return;
    int sw = TexcOf(shopItem) == 1 ? 1 : 0;
    int offs[2] = { N.rpt_sphereRender, N.rpt_sphere };
    void *done = nullptr;
    for (int i = 0; i < 2; i++) {
        if (offs[i] < 0) continue;
        void *comp = GetCompInChildren(At<void *>(rpt, offs[i]), N.tLoadDLCTex);
        if (!comp || comp == done) continue;
        done = comp;
        int sub = 0;
        void *a[] = { shopItem, &sub, &sw };
        Invoke(N.LDT_loadForItem, comp, a);
    }
}

static void SkinRefreshTick() {
    if (!sSettled || sFrame % 15 != 0) return;
    if (sNeedHandReload) {
        sNeedHandReload = false;
        if (sCurSkin == SKIN_PEARL) ReloadInHand(sPearlShop.get());
        else if (sCurSkin == SKIN_BP) ReloadInHand(sBPShop.get());
    }
    if (!sNeedRackRefresh) return;
    if (sLoc != LOC_UPPER_SCREEN && sLoc != LOC_BALL_RETURNER) return;   // only while you're at the rack / top screen
    sNeedRackRefresh = false;
    void *inv = ReadStaticObj(N.invd_instance, N.InventaryData, "_instance");
    if (!inv || !N.InvD_InitBallsOnReturner) return;
    bool force = true;
    void *a[] = { &force };
    Invoke(N.InvD_InitBallsOnReturner, inv, a);   // same call the game makes when your inventory changes
    BFLog("skin fix: refreshed the ball rack");
}
