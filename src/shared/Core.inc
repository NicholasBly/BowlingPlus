// Shared by src/Game.mm and android/native/Game.cpp (each includes it at the same place, so it sees the same
// names around it). The base: names looked up in the game, helpers, game state, the per-frame timing, the pin collision fix.
#include <math.h>
#include <string>
#include <vector>
#include <map>
#include <set>
#include <unordered_map>
#include "KegelParse.h"
#include <ctype.h>
#include <string.h>
#include <stdlib.h>
#include <algorithm>
#include <sys/stat.h>

using namespace IL;

// ---- what each platform's Game file supplies (defined there, after the shared code) ----
static Str PictureDir();                             // the pictures you pick (iOS Documents/BowlingPlus, Android files/BowlingPlus)
static Str StreamingAssetsDir();                     // Unity's streamingAssetsPath (iOS <app>/Data/Raw, Android jar:file://<apk>!/assets)
static bool NtTopInset(float *top, float *height);   // the screen's top safe area and its height (points / dp), false if unknown
static const char *FpsBlocked();                     // why this copy of the game can't run above 60 Hz, or nullptr
static void AppState(bool *foreground, bool *dataLocked);   // the app's state, for Copy debug info's settings line
static void RunGuarded(void (*body)());              // runs one frame's work (iOS: also catches an Objective-C exception)
// Also from each platform, declared in its BFShared.h: BFDataDir, BFAppAssetList, BFDeviceLine, BFScreenMaxHz,
// BFOverlayVisible, BFMakeMatchUpBPTexturePNG, BFPrivacyDebug, BFLogEvent.

// GameParams._playerLocation (enum PLAYER_STATE in the game)
enum { LOC_UPPER_SCREEN = 0, LOC_BALL_RETURNER = 1, LOC_BOTTOM_MONITOR = 2, LOC_START_POS = 3,
       LOC_THROWING = 4, LOC_ON_PINDECK = 5, LOC_REPLAYER = 6 };
// GameParams.gameMode (enum GameModes). FUN = Practice ("Play Now" in the code, local session).
// COMPETE = online head-to-head, NONE = tournaments/menus, TUTORIAL = tutorial.
enum { MODE_FUN = 0, MODE_COMPETE = 2, MODE_NONE = 4, MODE_TUTORIAL = 5 };
// UnityEngine.CollisionDetectionMode
enum { CDM_DISCRETE = 0, CDM_CONTINUOUS_DYNAMIC = 2, CDM_SPECULATIVE = 3 };
// Sweep-based CCD (ContinuousDynamic) only follows straight-line motion. Speculative CCD also
// accounts for spin, which can help when a tumbling pin's top swings into another pin, so it's
// an experimental option for PINS ONLY. Never the ball: the ball spins at ~600 rpm, so speculative
// contacts reach far ahead of it and "ghost" contacts with the pin deck and pins launched it into
// the air (1.2.0 bug).
static int BallCDM() { return CDM_CONTINUOUS_DYNAMIC; }
// DLC_TYPE.DLC_TEXTURE: the game's id for "3D ball skin file"
enum { DLC_TEXTURE = 3 };

// ---------------------------------------------------------------------------
// Names we look up once the game has loaded
// ---------------------------------------------------------------------------
static struct {
    bool ok;
    Il2CppClass *RunPsycsTest, *GameParams, *PinHolder, *Pin, *LoadDLCTex, *InvHelper, *ItemHolder, *ShopItem, *Item, *Arsenal, *InventaryData, *Tutorial;
    Il2CppClass *UObject, *GameObject, *Component, *Rigidbody, *Renderer, *Material, *Texture2D, *AssetBundle, *ImageConversion, *Byte;
    Il2CppObject *tRunPsycsTest, *tPinHolder, *tRigidbody, *tRenderer, *tLoadDLCTex, *tArsenal, *tTexture2D, *tAssetBundle, *tTutorial;
    const MethodInfo *FindObjectsOfType, *FindObjectsOfTypeAll, *GetName, *SetHideFlags, *GetGameObject, *GetComponent, *GetComponentInChildren;
    const MethodInfo *RB_isKinematic, *RB_getCDM, *RB_setCDM, *RB_getVel, *RB_setVel, *RB_setMaxAngVel, *RB_getLinDamp, *RB_getAngDamp;
    const MethodInfo *R_getMaterial, *M_getMainTex;
    const MethodInfo *T2D_ctor, *LoadImage, *AB_LoadFromFile, *AB_LoadAsset, *AB_Unload;
    const MethodInfo *RPT_UpdatePinPositions, *LDT_textureLoaded, *LDT_loadForItem, *IH_GetShopItemById, *SI_getDLC, *Ars_InitScrollData;
    const MethodInfo *InvD_InitBallsOnReturner, *TM_IsInTutorial, *TM_SkipTutorial, *CSM_TutorialDone;
    Il2CppClass *CSM, *IVD, *Constants, *Application, *MonoCoreLoop, *InitState, *LoadingWindow;
    Il2CppObject *tMonoCoreLoop, *tLoadingWindow;
    const MethodInfo *GO_activeInHierarchy, *LW_Switch;
    int mcl_sm, sm_state, is_gdpr, lw_conn, lw_noConn, lw_login, lw_online, lw_offline;
    Il2CppClass *Connector, *Reconnect, *FloatWnd, *GameLogger, *Processing;
    Il2CppClass *OilGen, *OilDescData, *Drawer, *PracticeMgr, *Replayer;
    Il2CppObject *tOilGen, *tOilDescData, *tReplayer;
    const MethodInfo *OG_reloadCurrent, *OG_reloadRedraw, *OG_showOnLane, *OG_isActive, *D_drawFromFile, *D_graphF, *D_graphR, *OG_texForId, *OG_reloadById, *OG_colorData, *OG_genRG16, *G_getKeys, *G_setKeys, *OG_updateColor;
    const MethodInfo *R_getSharedMat, *M_hasProp, *M_getFloatI, *M_setFloatS, *M_getTexI, *Sh_propToId, *T_getWrap, *T_setWrap, *T_getH;
    int og_lines, ri_oilTex;
    const MethodInfo *Proc_Hide;
    int proc_count;
    Il2CppObject *tFloatWnd;
    const MethodInfo *App_reach;
    const MethodInfo *App_getFps, *App_setFps, *App_streaming;
    int tm_activeStage;
    Il2CppObject *tIVD;
    const MethodInfo *IVD_GetItemDataByID;
    int ivd_items;
    int rpt_sphere, rpt_sphereRender, rpt_kegsUp, rpt_kegsUpdate;
    int pin_visual, pin_hq, pin_lq, pin_mirror;
    const MethodInfo *M_setMainTex;
    const MethodInfo *TA_getText;
    // tapping the game's pin layouts
    const MethodInfo *Scr_w, *Scr_h, *Cv_mode, *Cv_cam, *Cv_root, *RT_corners, *Cam_w2s, *Cam_all, *Cam_depth, *Cam_mask,
                     *Cam_target, *Cam_main, *Beh_enabled, *GO_activeH, *GO_layer, *GO_inParent, *Col_bounds, *RTO_render;
    Il2CppClass *Vec3Cls;
    Il2CppObject *tBoxCollider, *tCanvas, *tMMBM;
    int mmbm_pinObj, mmbm_pinBack, rpt_renderMon;
    const MethodInfo *RB_getAngVel, *RB_setAngVel, *RB_getMaxAng, *Txt_get, *Txt_set;
    int rpt_rpmText;
    Il2CppClass *InvData;
    Il2CppObject *tInvData;
    int inv_pinMat, inv_mirrorMat, inv_rpmFactor, inv_maxOmega, inv_maxRpm;
    const MethodInfo *Comp_getTransform, *GO_getTransform, *Tr_getRot, *Tr_setRot, *Tr_getLocalRot, *Tr_setLocalRot,
                     *Tr_getLocalPos, *Tr_setLocalPos, *Tr_setLocalScale;
    int ph_pins, pin_physic, ldt_dlcID, ldt_toChange, ldt_objectID, item_itemId, item_baseId, shop_name, si_dlcLink;
    int ih_shop, ars_ballsData, ars_scroll;
    FieldInfo *gp_gameMode, *gp_location, *inv_currentBall, *ih_instance, *invd_instance;
} N;

static int Off(Il2CppClass *k, const char *name) {
    int o = k ? FieldOffset(k, name) : -1;
    if (k && o < 0) BFLog("field not found: %s", name);
    return o;
}

static const MethodInfo *Meth(Il2CppClass *k, const char *name, int argc, const char *p0 = nullptr, const char *p1 = nullptr) {
    const MethodInfo *m = k ? FindMethod(k, name, argc, p0, p1) : nullptr;
    if (k && !m) BFLog("method not found: %s", name);
    return m;
}

static bool Resolve() {
    N.RunPsycsTest = FindClass("", "RunPsycsTest");
    N.GameParams   = FindClass("", "GameParams");
    N.UObject      = FindClass("UnityEngine", "Object");
    N.GameObject   = FindClass("UnityEngine", "GameObject");
    N.Component    = FindClass("UnityEngine", "Component");
    N.Rigidbody    = FindClass("UnityEngine", "Rigidbody");
    if (!N.RunPsycsTest || !N.GameParams || !N.UObject || !N.GameObject || !N.Component || !N.Rigidbody) return false;

    N.PinHolder   = FindClass("", "PinHolder");
    N.Pin         = FindClass("", "Pin");
    N.LoadDLCTex  = FindClass("", "LoadDLCContentTexture");
    N.InvHelper   = FindClass("Managers", "InventoryHelper");
    N.ItemHolder  = FindClass("Managers", "ItemHolder");
    N.ShopItem    = FindClass("Models", "mdl_Shop_Item");
    N.Item        = FindClass("Models", "mdl_Item");
    N.Arsenal     = FindClass("Bowling.GUI", "ArsenalBallManager");
    N.Renderer    = FindClass("UnityEngine", "Renderer");
    N.Material    = FindClass("UnityEngine", "Material");
    N.Texture2D   = FindClass("UnityEngine", "Texture2D");
    N.AssetBundle = FindClass("UnityEngine", "AssetBundle");
    N.ImageConversion = FindClass("UnityEngine", "ImageConversion");
    N.Byte        = FindClass("System", "Byte");
    N.InventaryData = FindClass("", "InventaryData");
    N.Tutorial    = FindClass("Bowling.GUI", "TutorialManager");
    N.CSM         = FindClass("", "ClientSideManager");
    N.Constants   = FindClass("Client.Core", "Constants");
    N.Application = FindClass("UnityEngine", "Application");
    N.App_getFps  = Meth(N.Application, "get_targetFrameRate", 0);
    N.App_setFps  = Meth(N.Application, "set_targetFrameRate", 1);
    N.App_streaming = Meth(N.Application, "get_streamingAssetsPath", 0);   // (Android's StreamingAssetsDir)
    N.IVD         = FindClass("", "ItemsVisualData");
    N.tIVD        = TypeOf(N.IVD);
    N.IVD_GetItemDataByID = Meth(N.IVD, "GetItemDataByID", 1);
    N.ivd_items   = Off(N.IVD, "_itemDatas");
    N.tm_activeStage = Off(N.Tutorial, "_activeStage");
    N.MonoCoreLoop   = FindClass("Client.CoreLoop", "MonoCoreLoop");
    N.tMonoCoreLoop  = TypeOf(N.MonoCoreLoop);
    N.InitState      = FindClass("Client.CoreLoop", "InitState");
    N.mcl_sm         = Off(N.MonoCoreLoop, "_coreLoopSM");
    N.sm_state       = Off(FindClass("Client.CoreLoop", "CoreLoopStateMachine"), "_currentCoreLoopState");
    N.is_gdpr        = Off(N.InitState, "OnGDRPCallback");
    N.LoadingWindow  = FindClass("Bowling.GUI", "LoadingWindow");
    N.tLoadingWindow = TypeOf(N.LoadingWindow);
    N.lw_conn        = Off(N.LoadingWindow, "_connectionSection");
    N.lw_noConn      = Off(N.LoadingWindow, "_noConnectionSection");
    N.lw_login       = Off(N.LoadingWindow, "_loginSection");
    N.lw_online      = Off(N.LoadingWindow, "_onlineSection");
    N.lw_offline     = Off(N.LoadingWindow, "_offlineSection");
    N.LW_Switch      = Meth(N.LoadingWindow, "SwitchToSection", 1);
    N.GO_activeInHierarchy = Meth(N.GameObject, "get_activeInHierarchy", 0);
    N.Connector  = FindClass("", "Connector");
    N.Reconnect  = FindClass("", "ReconnectManager");
    N.FloatWnd   = FindClass("", "FloatinMenuWnd");
    N.tFloatWnd  = TypeOf(N.FloatWnd);
    N.GameLogger = FindClass("", "Logger");
    N.Processing = FindClass("", "Processing");
    N.OilGen      = FindClass("", "OilMapGenerator");
    N.tOilGen     = TypeOf(N.OilGen);
    N.OilDescData = FindClass("", "OilDescriptionData");
    N.tOilDescData = TypeOf(N.OilDescData);
    N.Drawer      = FindClass("Kegel", "Drawer");
    N.PracticeMgr = FindClass("Managers", "PracticeManager");
    N.OG_reloadCurrent = Meth(N.OilGen, "ReloadCurrentOilMap", 0);
    N.OG_reloadRedraw  = Meth(N.OilGen, "ReloadAndRedrawOil", 0);
    N.OG_showOnLane    = Meth(N.OilGen, "ShowOilOnLane", 1);
    N.OG_isActive      = Meth(N.OilGen, "IsActive", 0);
    N.og_lines         = Off(N.OilGen, "Lines");
    N.OG_texForId      = Meth(N.OilGen, "GetTextureForId", 1);
    N.OG_reloadById    = Meth(N.OilGen, "ReloadOilMap", 1);        // private; redraws one pattern's cached picture
    N.OG_colorData     = Meth(N.OilGen, "get_ColorData", 0);       // private static: the OilColorData asset
    N.OG_genRG16       = Meth(N.OilGen, "GenerateRG16Texture", 2);
    N.OG_updateColor   = Meth(N.OilGen, "UpdateOilColor", 0);      // private: pushes the game's own oil hue
    if (Il2CppClass *grad = FindClass("UnityEngine", "Gradient")) {
        N.G_getKeys = Meth(grad, "get_colorKeys", 0);
        N.G_setKeys = Meth(grad, "set_colorKeys", 1);
    }
    N.Replayer         = FindClass("", "ReplayerInterfaceManager");
    N.tReplayer        = TypeOf(N.Replayer);
    N.ri_oilTex        = Off(N.Replayer, "oilTexture");
    N.D_drawFromFile   = Meth(N.Drawer, "drawFromFile", 1);
    N.D_graphF         = Meth(N.Drawer, "Graph3DForward", 0);
    N.D_graphR         = Meth(N.Drawer, "Graph3DReverse", 0);
    N.R_getSharedMat   = Meth(N.Renderer, "get_sharedMaterial", 0);
    N.M_hasProp        = Meth(N.Material, "HasProperty", 1, "System.String");
    N.M_getFloatI      = Meth(N.Material, "GetFloat", 1, "System.Int32");
    N.M_setFloatS      = Meth(N.Material, "SetFloat", 2, "System.String");
    N.M_getTexI        = Meth(N.Material, "GetTexture", 1, "System.Int32");
    Il2CppClass *shader = FindClass("UnityEngine", "Shader"), *texture = FindClass("UnityEngine", "Texture");
    N.Sh_propToId      = Meth(shader, "PropertyToID", 1, "System.String");
    N.T_getWrap        = Meth(texture, "get_wrapMode", 0);
    N.T_setWrap        = Meth(texture, "set_wrapMode", 1);
    N.T_getH           = Meth(texture, "get_height", 0);
    N.Proc_Hide  = Meth(N.Processing, "Hide", 0);
    N.proc_count = Off(N.Processing, "_spinerCount");
    N.App_reach  = Meth(N.Application, "get_internetReachability", 0);

    N.tRunPsycsTest = TypeOf(N.RunPsycsTest);
    N.tPinHolder    = TypeOf(N.PinHolder);
    N.tRigidbody    = TypeOf(N.Rigidbody);
    N.tRenderer     = TypeOf(N.Renderer);
    N.tLoadDLCTex   = TypeOf(N.LoadDLCTex);
    N.tArsenal      = TypeOf(N.Arsenal);
    N.tTexture2D    = TypeOf(N.Texture2D);
    N.tAssetBundle  = TypeOf(N.AssetBundle);
    N.tTutorial     = TypeOf(N.Tutorial);

    N.FindObjectsOfType      = Meth(N.UObject, "FindObjectsOfType", 1, "System.Type");
    N.FindObjectsOfTypeAll   = Meth(N.UObject, "FindObjectsOfTypeAll", 1, "System.Type");
    N.GetName                = Meth(N.UObject, "get_name", 0);
    N.SetHideFlags           = Meth(N.UObject, "set_hideFlags", 1);
    N.GetGameObject          = Meth(N.Component, "get_gameObject", 0);
    N.GetComponent           = Meth(N.GameObject, "GetComponent", 1, "System.Type");
    N.GetComponentInChildren = Meth(N.GameObject, "GetComponentInChildren", 2, "System.Type", "System.Boolean");
    N.RB_isKinematic = Meth(N.Rigidbody, "get_isKinematic", 0);
    N.RB_getCDM      = Meth(N.Rigidbody, "get_collisionDetectionMode", 0);
    N.RB_setCDM      = Meth(N.Rigidbody, "set_collisionDetectionMode", 1);
    N.RB_getVel      = Meth(N.Rigidbody, "get_linearVelocity", 0);
    N.RB_setVel      = Meth(N.Rigidbody, "set_linearVelocity", 1);
    N.RB_getAngVel   = Meth(N.Rigidbody, "get_angularVelocity", 0);
    N.RB_setAngVel   = Meth(N.Rigidbody, "set_angularVelocity", 1);
    N.RB_getMaxAng   = Meth(N.Rigidbody, "get_maxAngularVelocity", 0);
    N.rpt_rpmText    = Off(N.RunPsycsTest, "rpm");
    if (Il2CppClass *tx = FindClass("UnityEngine.UI", "Text")) { N.Txt_get = Meth(tx, "get_text", 0); N.Txt_set = Meth(tx, "set_text", 1); }
    N.RB_setMaxAngVel = Meth(N.Rigidbody, "set_maxAngularVelocity", 1);
    N.RB_getLinDamp  = Meth(N.Rigidbody, "get_linearDamping", 0);
    N.RB_getAngDamp  = Meth(N.Rigidbody, "get_angularDamping", 0);
    N.R_getMaterial      = Meth(N.Renderer, "get_material", 0);
    N.M_getMainTex       = Meth(N.Material, "get_mainTexture", 0);
    N.M_setMainTex       = Meth(N.Material, "set_mainTexture", 1);
    N.Vec3Cls = FindClass("UnityEngine", "Vector3");
    if (Il2CppClass *k = FindClass("UnityEngine", "Screen")) { N.Scr_w = Meth(k, "get_width", 0); N.Scr_h = Meth(k, "get_height", 0); }
    if (Il2CppClass *k = FindClass("UnityEngine", "Canvas")) {
        N.Cv_mode = Meth(k, "get_renderMode", 0); N.Cv_cam = Meth(k, "get_worldCamera", 0); N.Cv_root = Meth(k, "get_rootCanvas", 0);
        N.tCanvas = TypeOf(k);
    }
    if (Il2CppClass *k = FindClass("UnityEngine", "RectTransform")) N.RT_corners = Meth(k, "GetWorldCorners", 1);
    if (Il2CppClass *k = FindClass("UnityEngine", "Camera")) {
        N.Cam_w2s = Meth(k, "WorldToScreenPoint", 1, "UnityEngine.Vector3"); N.Cam_all = Meth(k, "get_allCameras", 0); N.Cam_depth = Meth(k, "get_depth", 0);
        N.Cam_mask = Meth(k, "get_cullingMask", 0); N.Cam_target = Meth(k, "get_targetTexture", 0); N.Cam_main = Meth(k, "get_main", 0);
    }
    if (Il2CppClass *k = FindClass("UnityEngine", "Behaviour")) N.Beh_enabled = Meth(k, "get_enabled", 0);
    N.GO_activeH = Meth(N.GameObject, "get_activeInHierarchy", 0);
    N.GO_layer = Meth(N.GameObject, "get_layer", 0);
    N.GO_inParent = Meth(N.GameObject, "GetComponentInParent", 1, "System.Type");
    if (Il2CppClass *k = FindClass("UnityEngine", "Collider")) N.Col_bounds = Meth(k, "get_bounds", 0);
    if (Il2CppClass *k = FindClass("UnityEngine", "BoxCollider")) N.tBoxCollider = TypeOf(k);
    if (Il2CppClass *k = FindClass("Managers.Bowling", "MainMenuButtonMan")) {        // the in-game top-right pin layout
        N.tMMBM = TypeOf(k);
        N.mmbm_pinObj = Off(k, "pinObj");
        N.mmbm_pinBack = Off(k, "pinObjBack");
    }
    if (Il2CppClass *k = FindClass("", "RenderToTextureOnce")) N.RTO_render = Meth(k, "renderOnce", 0);   // refreshes the little screen under the ball return
    N.rpt_renderMon = Off(N.RunPsycsTest, "renderToTexMonitor");
    if (Il2CppClass *ta = FindClass("UnityEngine", "TextAsset")) N.TA_getText = Meth(ta, "get_text", 0);   // the built-in patterns' Kegel files
    N.InvData            = FindClass("", "InventaryData");     // holds every pin model's material
    N.tInvData           = N.InvData ? TypeOf(N.InvData) : nullptr;
    N.inv_pinMat         = N.InvData ? Off(N.InvData, "pinMaterial") : -1;
    N.inv_mirrorMat      = N.InvData ? Off(N.InvData, "mirrorPinMaterial") : -1;
    N.inv_rpmFactor      = N.InvData ? Off(N.InvData, "rpmFactor") : -1;       // spin -> grip (BallSoundManager)
    N.inv_maxOmega       = N.InvData ? Off(N.InvData, "_ballMaxOmega") : -1;   // the spin the grip formula caps at
    N.inv_maxRpm         = N.InvData ? Off(N.InvData, "ballMaxRmp") : -1;      // _ballMaxOmega = this x 2 pi / 60, filled on first use
    N.T2D_ctor        = Meth(N.Texture2D, ".ctor", 2, "System.Int32", "System.Int32");
    N.LoadImage       = Meth(N.ImageConversion, "LoadImage", 2, "UnityEngine.Texture2D", "System.Byte[]");
    N.AB_LoadFromFile = Meth(N.AssetBundle, "LoadFromFile", 1, "System.String");
    N.AB_LoadAsset    = Meth(N.AssetBundle, "LoadAsset", 2, "System.String", "System.Type");
    N.AB_Unload       = Meth(N.AssetBundle, "Unload", 1, "System.Boolean");
    N.RPT_UpdatePinPositions = Meth(N.RunPsycsTest, "UpdatePinPositions", 0);
    N.LDT_textureLoaded  = Meth(N.LoadDLCTex, "textureLoaded", 1);
    N.LDT_loadForItem    = Meth(N.LoadDLCTex, "loadTextureForItem", 3, "Models.mdl_Shop_Item");
    N.InvD_InitBallsOnReturner = Meth(N.InventaryData, "InitBallsOnReturner", 1);
    N.TM_IsInTutorial    = Meth(N.Tutorial, "IsInTutorial", 0);
    N.TM_SkipTutorial    = Meth(N.Tutorial, "SkipTutorial", 0);
    N.CSM_TutorialDone   = Meth(N.CSM, "get_IsTutorialCompleted", 0);
    N.IH_GetShopItemById = Meth(N.ItemHolder, "GetShopItemById", 1, "System.Int32");
    N.SI_getDLC          = Meth(N.ShopItem, "getDLC", 2);
    N.Ars_InitScrollData = Meth(N.Arsenal, "InitScrollData", 0);

    N.rpt_sphere       = Off(N.RunPsycsTest, "sphere");
    N.rpt_sphereRender = Off(N.RunPsycsTest, "sphere_render");
    N.rpt_kegsUp       = Off(N.RunPsycsTest, "_kegsUp");
    N.rpt_kegsUpdate   = Off(N.RunPsycsTest, "kegsUpdate");
    N.ph_pins       = Off(N.PinHolder, "_pins");
    N.pin_physic    = Off(N.Pin, "_physic");
    N.pin_visual    = Off(N.Pin, "_objVisualRoot");
    N.pin_hq        = Off(N.Pin, "_highQualityRender");
    N.pin_lq        = Off(N.Pin, "_lowQualityRender");
    N.pin_mirror    = Off(N.Pin, "_mirrorRenderer");
    N.Comp_getTransform = Meth(N.Component, "get_transform", 0);
    N.GO_getTransform   = Meth(N.GameObject, "get_transform", 0);
    if (Il2CppClass *tr = FindClass("UnityEngine", "Transform")) {
        N.Tr_getRot      = Meth(tr, "get_rotation", 0);
        N.Tr_setRot      = Meth(tr, "set_rotation", 1);
        N.Tr_getLocalRot = Meth(tr, "get_localRotation", 0);
        N.Tr_setLocalRot = Meth(tr, "set_localRotation", 1);
        N.Tr_getLocalPos = Meth(tr, "get_localPosition", 0);
        N.Tr_setLocalPos = Meth(tr, "set_localPosition", 1);
        N.Tr_setLocalScale = Meth(tr, "set_localScale", 1);
    }
    N.ldt_dlcID     = Off(N.LoadDLCTex, "dlcIDToLoad");
    N.ldt_toChange  = Off(N.LoadDLCTex, "toChangeTexture");
    N.ldt_objectID  = Off(N.LoadDLCTex, "objectID");
    N.si_dlcLink    = Off(N.ShopItem, "dlc_link");
    N.ih_shop       = Off(N.ItemHolder, "_shop");
    N.item_itemId   = Off(N.Item, "item_id");
    N.item_baseId   = Off(N.Item, "base_ide");
    N.shop_name     = Off(N.ShopItem, "itm_name");
    N.ars_ballsData = Off(N.Arsenal, "_ballsData");
    N.ars_scroll    = Off(N.Arsenal, "_ballsScroll");

    // Static fields (GameParams etc.) are read later, once the lane is up: reading one can
    // run that class's start-up code, and we never want to run it before the game does.
    if (!N.FindObjectsOfType || !N.GetComponent || !N.GetGameObject) return false;
    BFLog("connected to the game");
    return true;
}

// Reads a static object field directly - no game getters, so no side effects
// (e.g. ItemHolder.Instance CREATES the item database if it doesn't exist yet).
static void *ReadStaticObj(FieldInfo *&f, Il2CppClass *k, const char *name) {
    if (!k) return nullptr;
    if (!f) f = StaticField(k, name);
    void *v = nullptr;
    if (f) StaticRead(f, &v);
    return v;
}

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------
static void *Elem(Il2CppArray *a, size_t i) { return ((void **)Data(a))[i]; }

static Il2CppArray *FindAll(Il2CppObject *type) {            // active scene objects
    if (!type || !N.FindObjectsOfType) return nullptr;
    void *a[] = { type };
    return (Il2CppArray *)Invoke(N.FindObjectsOfType, nullptr, a);
}

static Il2CppArray *FindAllLoaded(Il2CppObject *type) {      // everything in memory, incl. assets
    if (!type || !N.FindObjectsOfTypeAll) return nullptr;
    void *a[] = { type };
    return (Il2CppArray *)Invoke(N.FindObjectsOfTypeAll, nullptr, a);
}

static void *FirstAlive(Il2CppArray *a) {
    for (size_t i = 0; i < Len(a); i++) {
        void *o = Elem(a, i);
        if (Alive(o)) return o;
    }
    return nullptr;
}

static void *GameObjectOf(void *component) {
    return Alive(component) ? (void *)Invoke(N.GetGameObject, component, nullptr) : nullptr;
}

static void *GetComp(void *go, Il2CppObject *type) {
    if (!Alive(go) || !type) return nullptr;
    void *a[] = { type };
    void *c = Invoke(N.GetComponent, go, a);
    return Alive(c) ? c : nullptr;
}

static void *GetCompInChildren(void *go, Il2CppObject *type) {
    if (!Alive(go) || !type || !N.GetComponentInChildren) return nullptr;
    bool includeInactive = true;
    void *a[] = { type, &includeInactive };
    void *c = Invoke(N.GetComponentInChildren, go, a);
    return Alive(c) ? c : nullptr;
}

static Str NameOf(void *unityObject) {
    return (Alive(unityObject) && N.GetName) ? Text(Invoke(N.GetName, unityObject, nullptr)) : Str();
}

static void DontUnload(void *unityObject) {   // HideFlags.DontUnloadUnusedAsset
    if (!N.SetHideFlags || !Alive(unityObject)) return;
    int flags = 32;
    void *a[] = { &flags };
    Invoke(N.SetHideFlags, unityObject, a);
}

static Str Squash(const Str &s) {             // "Match-Up BP" -> "matchupbp"
    Str o;
    for (unsigned char c : s) if (c < 128 && isalnum((int)c)) o += (char)tolower((int)c);
    return o;
}

static const std::vector<Json> &Items(const Json *j) { return j ? j->items() : Json::None().items(); }

struct ListView { void **items; int size; int sizeOff; int versionOff; int version; };

static bool ReadList(void *list, ListView &lv) {   // System.Collections.Generic.List<T>
    if (!list) return false;
    Il2CppClass *k = ClassOf(list);
    int itemsOff = FieldOffset(k, "_items");
    lv.sizeOff = FieldOffset(k, "_size");
    lv.versionOff = FieldOffset(k, "_version");
    if (itemsOff < 0 || lv.sizeOff < 0) return false;
    Il2CppArray *arr = At<Il2CppArray *>(list, itemsOff);
    int size = At<int>(list, lv.sizeOff);
    if (!arr || size < 0 || (size_t)size > Len(arr)) return false;
    lv.items = (void **)Data(arr);
    lv.size = size;
    lv.version = lv.versionOff >= 0 ? At<int>(list, lv.versionOff) : 0;
    return true;
}

// Holds a game object safely between frames (GC handle + "still exists" check)
struct Ref {
    GCHandle h = 0;   // pointer-sized! (see Il2Cpp.h)
    void *get() {
        if (!h) return nullptr;
        void *o = Target(h);
        if (!Alive(o)) { Release(h); h = 0; return nullptr; }
        return o;
    }
    void set(void *o) {
        if (h) { Release(h); h = 0; }
        if (o) h = Keep(o);
    }
};

// Same, for plain C# objects (store entries etc.) that have no Unity "still exists" flag
struct ObjRef {
    GCHandle h = 0;
    void *get() { return h ? Target(h) : nullptr; }
    void set(void *o) {
        if (h) { Release(h); h = 0; }
        if (o) h = Keep(o);
    }
};

// ---------------------------------------------------------------------------
// Game state
// ---------------------------------------------------------------------------
static int sFrame = 0, sLoc = -1, sPrevLoc = -1, sMode = -1;

// How long BowlingPlus's own per-frame work takes (src/TickTime.h): Copy debug info's "tick:" line, and each part on its
// own (TIMED around every tick in BFEngineTick and its groups) so a spike has a name.
#include "TickTime.h"
#include <time.h>
static BPTickWindow sTickTime;
static BPTickParts sTickParts;
static double TickNowUs() { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); return ts.tv_sec * 1e6 + ts.tv_nsec / 1e3; }
#define TIMED(call) do { static const int tid_ = sTickParts.Id(#call); double t0_ = TickNowUs(); call; \
                         sTickParts.Add(tid_, TickNowUs() - t0_, sFrame); } while (0)

static Ref sRPT;                        // RunPsycsTest: the game's main lane/throw controller
static double sRPTSince = 0;    // when the lane controller showed up
static bool sSettled = false;           // lane up for a few seconds: safe to use game data
static bool sHealthy = false;

static void NotReady() {
    sSettled = false;
    sMode = sLoc = -1;
    gBFStatus.offline = false;
    gBFStatus.gameMode = gBFStatus.location = -1;
}

// A scene object that isn't there (no tutorial, no loading window once the game has started...) used to be searched
// for every second or two for as long as the game ran, and each search scans the scene. Now each failed search waits
// twice as long as the last before the next one (from `base` up to `cap` frames); a hit resets it.
struct Seek { int next = 0, wait = 0; };
static void *SeekFirst(Seek &k, Il2CppObject *type, int base, int cap) {
    if (!type || sFrame < k.next) return nullptr;
    void *o = FirstAlive(FindAll(type));
    if (o) { k.wait = 0; return o; }
    k.wait = k.wait ? (k.wait * 2 < cap ? k.wait * 2 : cap) : base;
    k.next = sFrame + k.wait;
    return nullptr;
}

static Ref sCoreLoop;
static Seek sCoreLoopSeek;                   // MonoCoreLoop: the game's startup / menu state machine

// The game's own main menu is up, so its startup (scene, data, login) is done. Exact name only: any other
// state keeps the plain 4 s wait. (The game has many "...State" classes; this is the one seen on a device.)
static bool AtMainMenu() {
    if (!N.tMonoCoreLoop || N.mcl_sm < 0 || N.sm_state < 0) return false;
    void *mcl = sCoreLoop.get();
    if (!mcl) { mcl = SeekFirst(sCoreLoopSeek, N.tMonoCoreLoop, 30, 600); sCoreLoop.set(mcl); }
    void *sm = mcl ? At<void *>(mcl, N.mcl_sm) : nullptr;
    void *state = sm ? At<void *>(sm, N.sm_state) : nullptr;
    const char *name = state ? ClassName(ClassOf(state)) : nullptr;
    return name && strcmp(name, "MainMenuState") == 0;
}

static void UpdateState() {
    void *rpt = sRPT.get();
    if (!rpt && sFrame % 30 == 0) {
        rpt = FirstAlive(FindAll(N.tRunPsycsTest));
        sRPT.set(rpt);
        if (rpt) { sRPTSince = BFNow(); BFLog("lane found, waiting for it to settle"); }
    }
    if (!rpt) { NotReady(); return; }
    double up = BFNow() - sRPTSince;
    // Let the game finish loading before touching anything. The game's main menu being up IS "loading
    // finished" (scene, data and login are done; it's also the first screen Practice can be reached from),
    // so BowlingPlus starts right then. Before 1.6.2 it always waited 4 s after the lane appeared, and 1.6.2
    // waited 1.5 s more after the main menu: both let a quick tap into Practice beat the oil, colors and
    // ball fixes. If the main menu can't be seen, the plain 4 s wait still applies.
    if (!sSettled && !(up >= 4.0 || AtMainMenu())) { NotReady(); return; }
    if (!N.gp_gameMode || !N.gp_location) {
        N.gp_gameMode = StaticField(N.GameParams, "gameMode");
        N.gp_location = StaticField(N.GameParams, "_playerLocation");
        if (!N.gp_gameMode || !N.gp_location) { NotReady(); return; }
    }
    int mode = -1, loc = -1;
    StaticRead(N.gp_gameMode, &mode);
    StaticRead(N.gp_location, &loc);
    sMode = mode;
    sLoc = loc;
    if (!sSettled) BFLog("settled %.1f s after the lane appeared%s", up, up < 4.0 ? " (main menu up)" : "");
    sSettled = true;
    gBFStatus.gameMode = mode;
    gBFStatus.location = loc;
    gBFStatus.offline = mode == MODE_FUN && loc != LOC_REPLAYER;
    if (!sHealthy && up > 14.0) { sHealthy = true; BFMarkHealthy(); }
}

// ---------------------------------------------------------------------------
// Pin physics fix
// All 10 pins ship with "Discrete" collision detection, so a fast flying pin can move
// several cm between physics steps and pass straight through another pin's thin neck.
// "Continuous Dynamic" checks the whole path between steps. The game copies this
// setting whenever it rebuilds a pin, so it sticks.
// ---------------------------------------------------------------------------
static Ref sHolders[4];
static bool sPinFixOn = false, sBallCCDOn = false;

static void SetCDM(void *rb, int mode) {
    if (!rb || !N.RB_getCDM || !N.RB_setCDM) return;
    // Unity only allows continuous modes on bodies that are moved by physics
    if (mode != CDM_DISCRETE && InvokeBool(N.RB_isKinematic, rb, nullptr, true)) return;
    int cur = InvokeInt(N.RB_getCDM, rb, nullptr, -1);
    if (cur < 0 || cur == mode) return;
    void *a[] = { &mode };
    Invoke(N.RB_setCDM, rb, a);
}

// Pins also get a higher spin limit. They ran on Unity's old default (7 rad/s, newer Unity
// uses 50). A pin clipped low at the base has to spin faster than that to tip over, so the
// extra energy was thrown away and the pin just rocked in place.

static void *BallBody() {
    void *rpt = sRPT.get();
    if (!rpt || N.rpt_sphere < 0) return nullptr;
    return GetComp(At<void *>(rpt, N.rpt_sphere), N.tRigidbody);
}
