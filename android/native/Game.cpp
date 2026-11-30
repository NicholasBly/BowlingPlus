// Port of src/Game.mm for Android. The game logic is the iOS code unchanged; only what used Foundation /
// UIKit (strings, dictionaries, files, the screen) is replaced. Runs on Unity's main thread (Jni.cpp).
#include "BFShared.h"
#include "Il2Cpp.h"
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

using namespace IL;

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
    N.App_streaming = Meth(N.Application, "get_streamingAssetsPath", 0);   // Android: jar:file://<apk>!/assets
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

static const std::vector<Json> &Items(const Json *j) { return j ? j->items() : Json::Nil().items(); }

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


#define PIN_TURN_CLOCK BFNow()
#define PIN_TURN_LOG "pin turns: %s"
// ---- pins keep their turn (Practice) ----
// What the game does (read from its code, 1.907, the same on iOS and Android):
//  - The pins on the lane are InventaryData.kegels (UsePinHolder is off; PinHolder's pins never move).
//  - RunPsycsTest.UpdatePinPositions racks them. It first copies _kegsUp into the static
//    mdl_ShootCurrentData.CurrentData.Before, then for each kegel i, in order: moves it to its spot (or 200 m
//    under the floor when _kegsUp[i] is false), sets transform.rotation = Euler(0, 0, Random.Range(0, 16) x 22.5)
//    (a random turn about the vertical axis, world Z), resets and sleeps its Rigidbody, and puts its visible
//    model on the spot.
//  - It runs on every rack: after each throw (Reset, from endThrought) and on every ball pickup or switch
//    (ChangeBall -> RecalculatePinsUpState -> UpdatePinPositions), with the same pins up. So each pickup gave
//    every pin a new random turn.
// The fix (1.6.6): Random.Range(int, int) doesn't call the engine directly. It loads the engine's function from a
// pointer IL2CPP fills on first use (in the game's writable data), puts the caller's return address back and
// jumps to it. BowlingPlus points that pointer at its own function (BFRandomRangeInt), which always draws the
// game's own random number and, only for the call from UpdatePinPositions' Random.Range(0, 16), may hand back the
// pin's kept turn instead. That happens inside the rack, before the game sets the rotation, so a kept turn is
// never drawn any other way, not even for one frame. (1.6.2-1.6.5 put turns back after the game had already
// turned the pins, so the new turn could always show for at least the frame it was racked in.) No game code is
// changed: it's a data pointer, which is all a non-jailbroken iPhone allows.
// The rule: a pin keeps its turn while it stands. It gets a new random turn when it comes back after being down:
// knocked over (when the rack starts, before its rotation is set, its body leans more than 15 degrees) or off the
// lane at the last rack. That new turn is decided in advance (sTurnPend, BowlingPlus's own random draw; the game's
// draw still happens and is discarded), so the pinsetter can already carry the pin with it (see the pinsetter part
// below). Outside Practice the game's own turn is used (and remembered, so nothing jumps when you come back).
static double PinNow() { return PIN_TURN_CLOCK; }   // seconds (platform clock for the shared pin code)

struct Quat { float x, y, z, w; };
static Ref sInvData;                       // InventaryData (also used by the pin image code and Copy debug info)

typedef int32_t (*BFRandIntFn)(int32_t, int32_t);
static BFRandIntFn *sRandSlot = nullptr;   // the game's pointer to the engine's Random.RandomRangeInt
static BFRandIntFn sRandEngine = nullptr;  // the engine function it pointed to
static uintptr_t sTurnSite[4];             // where UpdatePinPositions' Random.Range(0, 16) returns to
static int sTurnSites = 0;
static int sTurnHook = 0;                  // 0 not tried yet, 1 in place, -1 not possible (sTurnWhy)
static const char *sTurnWhy = "not tried yet";
static const int kTurnMax = 32;
static int32_t sTurnValue[kTurnMax];       // each kegel's turn, in 22.5 degree steps (the game's own draw)
static bool sTurnHave[kTurnMax], sTurnWasUp[kTurnMax], sTurnUpKnown[kTurnMax];
static int32_t sTurnPend[kTurnMax];        // the turn kegel i gets the next time it comes back up (decided in advance)
static bool sTurnPendHave[kTurnMax];
static uint32_t sTurnRng = 0;
static int sTurnNext = 0;                  // the kegel the next call is for (they come in order, one per kegel)
static int sTurnCount = 10;                // kegels per rack (InventaryData.kegels length)
static double sTurnLast = -1;
static bool sTurnKeep = false;             // Practice: keep turns
static FieldInfo *sShotData = nullptr;     // mdl_ShootCurrentData.CurrentData (looked up on first use, see TurnPinUp)
static int sShotBefore = -2;               // mdl_ShootData.Before (bool[]): the pins up for this rack
static int sKegelsOff = -2;                // InventaryData.kegels (GameObject[])
// Copy debug info
static int sTurnRacks = 0, sTurnKept = 0, sTurnNew = 0, sTurnKnocked = 0, sTurnOffLane = 0, sTurnOther = 0;
static int sTurnUpUnknown = 0, sTurnTiltFails = 0;
static float sTurnMaxStandTilt = 0;        // the most a kept (standing) pin leaned when racked

// The kegels array (and its length) from the static InventaryData._instance: no object pointer kept around.
static Il2CppArray *TurnKegels() {
    void *inv = ReadStaticObj(N.invd_instance, N.InventaryData, "_instance");
    if (!inv) return nullptr;
    if (sKegelsOff == -2) {
        char tn[64];
        sKegelsOff = (FieldTypeName(N.InventaryData, "kegels", tn, sizeof(tn)) && !strcmp(tn, "UnityEngine.GameObject[]")) ? FieldOffset(N.InventaryData, "kegels") : -1;
    }
    return sKegelsOff >= 0x10 ? At<Il2CppArray *>(inv, sKegelsOff) : nullptr;
}

// Is kegel i up for this rack? 1 up, 0 down, -1 unknown. Read from the copy UpdatePinPositions has just made
// (so the game has run that class's start-up code by now: looking it up here has no side effects).
static int TurnPinUp(int i) {
    if (sShotBefore == -2) {
        sShotBefore = -1;
        Il2CppClass *cur = FindClass("", "mdl_ShootCurrentData");
        Il2CppClass *data = FindClass("", "mdl_ShootData");
        char tn[64];
        if (cur && data && FieldTypeName(data, "Before", tn, sizeof(tn)) && !strcmp(tn, "System.Boolean[]")) {
            sShotData = StaticField(cur, "CurrentData");
            if (sShotData) sShotBefore = FieldOffset(data, "Before");
        }
    }
    if (!sShotData || sShotBefore < 0x10) return -1;
    void *shot = nullptr;
    StaticRead(sShotData, &shot);
    Il2CppArray *a = shot ? At<Il2CppArray *>(shot, sShotBefore) : nullptr;
    if (!a || (size_t)i >= Len(a)) return -1;
    return ((bool *)Data(a))[i] ? 1 : 0;
}

// How far kegel i leans, in degrees (-1 if it can't be read). Called before the game sets its rotation, so this
// is how it was left by the last throw. Standing, its axis (local Z) is world up: cos(lean) = 1 - 2(x^2 + y^2).
static float TurnPinLean(int i) {
    Il2CppArray *k = TurnKegels();
    void *go = (k && (size_t)i < Len(k)) ? Elem(k, i) : nullptr;
    if (!go || !N.GO_getTransform || !N.Tr_getRot) return -1;
    bool ok = false;
    void *tr = Invoke(N.GO_getTransform, go, nullptr, &ok);
    if (!ok || !tr) return -1;
    Il2CppObject *b = Invoke(N.Tr_getRot, tr, nullptr, &ok);
    if (!ok || !b) return -1;
    Quat q = *(Quat *)Unbox(b);
    float c = 1.0f - 2.0f * (q.x * q.x + q.y * q.y);
    return acosf(fmaxf(-1.0f, fminf(1.0f, c))) * 57.29578f;
}

static int32_t TurnRandom16() {                    // xorshift32, seeded from the clock
    if (!sTurnRng) sTurnRng = (uint32_t)fmod(PinNow() * 1000.0, 4294967291.0) | 1u;
    sTurnRng ^= sTurnRng << 13;
    sTurnRng ^= sTurnRng >> 17;
    sTurnRng ^= sTurnRng << 5;
    return (int32_t)(sTurnRng % 16u);
}

static int32_t TurnPending(int i) {
    if (!sTurnPendHave[i]) { sTurnPend[i] = TurnRandom16(); sTurnPendHave[i] = true; }
    return sTurnPend[i];
}

// The turn kegel i will get at the next rack if it's up then: the same rule as TurnPick, decided now.
static int32_t TurnPredict(int i) {
    if (sTurnHave[i] && (sTurnWasUp[i] || !sTurnUpKnown[i]) && TurnPinLean(i) <= 15.0f) return sTurnValue[i];
    return TurnPending(i);
}

// For the pin physics counts (PinPhysRack, further down): what this rack says about the throw before it.
static int sRackKnocked = 0;
static bool sRackFull = true;
static unsigned sRackLeave = 0;
static void PinPhysRack(int knocked, bool fullRack, unsigned leave);

// Kegel i's turn for this rack. r is the game's own random draw.
static int32_t TurnPick(int32_t r) {
    double now = PinNow();
    if (now - sTurnLast > 0.25 || now < sTurnLast) {   // a new rack (the 10 calls come within a millisecond)
        sTurnNext = 0;
        Il2CppArray *k = sTurnKeep ? TurnKegels() : nullptr;
        if (k && Len(k) >= 1 && Len(k) <= (size_t)kTurnMax) sTurnCount = (int)Len(k);
    }
    sTurnLast = now;
    int i = sTurnNext % sTurnCount;                    // (two racks in a row wrap around)
    sTurnNext = i + 1;
    if (i == 0) { sTurnRacks++; sRackKnocked = 0; sRackFull = true; sRackLeave = 0; }
    int up = TurnPinUp(i);
    if (up < 0) sTurnUpUnknown++;
    bool keep = false, wasUp = sTurnHave[i] && sTurnWasUp[i];
    if (!wasUp) sRackFull = false;
    if (sTurnKeep && sTurnHave[i]) {
        if (up == 0) {                                 // off the lane: its turn doesn't show, keep it as it is
            keep = true;
            sTurnOffLane++;
            if (wasUp) sRackKnocked++;                 // (the game put it down: it fell in the last throw)
        } else if (sTurnWasUp[i] || up < 0) {         // standing at the last rack: kept unless it was knocked over
            float lean = TurnPinLean(i);
            if (lean < 0) sTurnTiltFails++;
            if (lean > 15.0f) { sTurnKnocked++; if (wasUp) sRackKnocked++; }
            else {
                keep = true;
                sTurnKept++;
                if (lean > sTurnMaxStandTilt) sTurnMaxStandTilt = lean;
                if (wasUp) sRackLeave |= 1u << i;
            }
        }
    }
    if (keep) r = sTurnValue[i];
    else {
        if (sTurnKeep) {                               // the turn decided in advance, then the next one
            r = TurnPending(i);
            sTurnPend[i] = TurnRandom16();
            sTurnNew++;
        }
        sTurnValue[i] = r;
        sTurnHave[i] = true;
    }
    if (up >= 0) sTurnWasUp[i] = up == 1;
    sTurnUpKnown[i] = up >= 0;
    if (i == sTurnCount - 1 && sTurnKeep) PinPhysRack(sRackKnocked, sRackFull, sRackLeave);
    return r;
}

// ---- the pinsetter's pins show the same turns (Practice) ----
// What the game does (1.907, read from its code and scene): when the pinsetter lifts the standing pins for your
// second ball, PinSetterManager.Update hides the real pins' visible models (kegels_renderers) and shows its own
// pin models instead, InventaryData.pinseterKegelRenderer[pin number - 1], which hang from the animated pinsetter
// joints with one fixed orientation; when it sets a new rack it shows them on the way down, and the real pins are
// racked (UpdatePinPositions) when it's done. Every frame it also copies their world position and rotation onto
// pindeckKegelRenderer. PinSetterManager.mirrorOnPinsetter[i] are their reflections, under a second, upside-down
// copy of the machine. So every lifted or lowered pin showed the same face, whatever its turn.
// The fix: each model's root (static local rotation; only the joints are animated) gets an extra twist about its
// own long axis (root local Z) so it shows the turn its pin has, or will get at the next rack (TurnPredict). From
// the clips, at the pick-up and the placing pose every model root stands upright turned -3.544 degrees, so the
// twist is turn + 3.544; the upside-down reflections need 3.544 - turn. A model is only changed while it's hidden.
static const float kSetterTwist = 3.544f;
static Ref sSetterMgr;
static int sSetterPinsOff = -2, sSetterMirrorOff = -2;
static void *sSetterGo[kTurnMax], *sMirrorGo[kTurnMax];     // identity only (to notice a new scene), never read
static Quat sSetterBase[kTurnMax], sMirrorBase[kTurnMax];    // each model root's own local rotation
static int sSetterShown[kTurnMax], sMirrorShown[kTurnMax];   // the turn it shows (-1: the game's own, -2: not set yet)
static int sSetterSets = 0, sSetterFails = 0, sSetterBusy = 0;
static double sSetterLast = -1;

static Quat QMul(Quat a, Quat b) {
    Quat r;
    r.x = a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y;
    r.y = a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x;
    r.z = a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w;
    r.w = a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z;
    return r;
}

static Quat QTurnZ(float deg) {
    float h = deg * 0.008726646f;                      // half the angle, in radians
    Quat q = { 0.0f, 0.0f, sinf(h), cosf(h) };
    return q;
}

// Sets one model root to its own rotation turned `deg` about its long axis (or back to its own rotation).
// Returns 1 done, 0 skipped (shown right now), -1 failed.
static int SetterTwist(void *go, void **seen, Quat *base, float deg, bool restore) {
    if (!go) return -1;
    if (N.GO_activeH && InvokeBool(N.GO_activeH, go, nullptr, false)) return 0;
    bool ok = false;
    void *tr = Invoke(N.GO_getTransform, go, nullptr, &ok);
    if (!ok || !tr) return -1;
    if (*seen != go) {                                 // first time (or a new scene): remember its own rotation
        Il2CppObject *b = Invoke(N.Tr_getLocalRot, tr, nullptr, &ok);
        if (!ok || !b) return -1;
        *base = *(Quat *)Unbox(b);
        *seen = go;
    }
    Quat q = restore ? *base : QMul(*base, QTurnZ(deg));
    void *a[] = { &q };
    Invoke(N.Tr_setLocalRot, tr, a, &ok);
    return ok ? 1 : -1;
}

static void PinsetterTurnTick() {
    if (!N.GO_getTransform || !N.Tr_getLocalRot || !N.Tr_setLocalRot || sTurnHook != 1) return;
    double now = PinNow();
    if (now - sSetterLast < 0.1 && now >= sSetterLast) return;   // 10 times a second is plenty: it shows them seconds later
    sSetterLast = now;
    void *inv = ReadStaticObj(N.invd_instance, N.InventaryData, "_instance");
    if (!inv) return;
    if (sSetterPinsOff == -2) {
        char tn[64];
        sSetterPinsOff = (FieldTypeName(N.InventaryData, "pinseterKegelRenderer", tn, sizeof(tn)) && !strcmp(tn, "UnityEngine.GameObject[]")) ? FieldOffset(N.InventaryData, "pinseterKegelRenderer") : -1;
        for (int i = 0; i < kTurnMax; i++) sSetterShown[i] = sMirrorShown[i] = -2;
    }
    Il2CppArray *pins = sSetterPinsOff >= 0x10 ? At<Il2CppArray *>(inv, sSetterPinsOff) : nullptr;
    if (!pins) return;
    void *mgr = sSetterMgr.get();
    if (!mgr && sFrame % 120 == 0) {
        Il2CppClass *k = FindClass("", "PinSetterManager");
        if (k && sSetterMirrorOff == -2) {
            char tn[64];
            sSetterMirrorOff = (FieldTypeName(k, "mirrorOnPinsetter", tn, sizeof(tn)) && !strcmp(tn, "UnityEngine.GameObject[]")) ? FieldOffset(k, "mirrorOnPinsetter") : -1;
        }
        if (k) { mgr = FirstAlive(FindAll(TypeOf(k))); sSetterMgr.set(mgr); }
    }
    Il2CppArray *mir = (mgr && sSetterMirrorOff >= 0x10) ? At<Il2CppArray *>(mgr, sSetterMirrorOff) : nullptr;
    int n = (int)Len(pins);
    if (n > kTurnMax) n = kTurnMax;
    for (int i = 0; i < n; i++) {
        int want = sTurnKeep ? TurnPredict(i) : -1;    // -1: the game's own model, untouched
        void *go = Elem(pins, i);
        if (want != sSetterShown[i] || go != sSetterGo[i]) {
            if (want < 0 && sSetterShown[i] == -2) sSetterShown[i] = -1;   // never touched: nothing to put back
            else {
                int r = SetterTwist(go, &sSetterGo[i], &sSetterBase[i], want * 22.5f + kSetterTwist, want < 0);
                if (r > 0) { sSetterShown[i] = want; sSetterSets++; }
                else if (r == 0) sSetterBusy++;
                else sSetterFails++;
            }
        }
        void *mgo = (mir && (size_t)i < Len(mir)) ? Elem(mir, i) : nullptr;
        if (mgo && (want != sMirrorShown[i] || mgo != sMirrorGo[i])) {
            if (want < 0 && sMirrorShown[i] == -2) sMirrorShown[i] = -1;
            else if (SetterTwist(mgo, &sMirrorGo[i], &sMirrorBase[i], kSetterTwist - want * 22.5f, want < 0) > 0) sMirrorShown[i] = want;
        }
    }
}

// ---- the sweeper's banner (everywhere, looks only) ----
// What the game has (1.907, scene level1, read from the files): the blue "BELMO" banner on the pin sweeper is a
// world-space Canvas, PinSpotter/animation_mashina/.../pinspotter_1:joint42/joint1/GrabliCaption/Canvas (about
// 198 canvas units per metre). Its layers sit at different depths (canvas z): Image (a dark plate) +7.3, Bar (the
// head-to-head timer) 0, and Logo 0 with Fan (the blue stars) 0, H2H (grey, head-to-head) -1 and Text (the
// letters) -3 under it (Logo is scaled 0.962). The sweeper bar around it (mesh polySurface2130, skinned to joint42
// and joint1) is a frame: front face at -4.95 around a window about x -122..122, y -10..11, a dark back panel at
// +4.45, end blocks reaching -7.3, and it bends during the sweep (joint1 turns up to about 12 degrees against
// joint42). So the banner sat recessed in the bar: on a device the bar covered both of its ends (B and O cut by
// straight lines, both layers), and at the back of the lane the back panel covered the whole blue layer while the
// letters, a little further forward, stayed. PinSpotterInfoPannel (jasonLogo = Logo, bar = Bar's Image) only
// switches the two on and off, so a position set on them stays.
// The fix: Logo and Bar are moved to z = -12, in front of every part of the bar (its most forward part, the end
// blocks, is at -7.3), and sized to the bar's window: x -122.2..122.2, y -10.0..11.3 (measured from the mesh).
static const float kBannerZ = -12.0f;
static Ref sBannerPanel;
static int sBannerLogoOff = -2, sBannerBarOff = -2;
static int sBannerSets = 0, sBannerFails = 0;

struct BFVec3 { float x, y, z; };

// Moves one banner layer unless it's already there. Returns 1 moved, 0 already there, -1 failed.
static int BannerPlace(void *tr, float h) {          // h: the layer's own rect height (canvas units)
    bool ok = false;
    Il2CppObject *b = Invoke(N.Tr_getLocalPos, tr, nullptr, &ok);
    if (!ok || !b) return -1;
    BFVec3 cur = *(BFVec3 *)Unbox(b);
    if (fabsf(cur.z - kBannerZ) < 0.01f) return 0;
    BFVec3 pos = { 0.0f, 0.65f, kBannerZ };
    BFVec3 scale = { 244.4f / 256.0f, 21.3f / h, 0.962f };    // (z scale kept: the Logo's layers keep their order)
    void *a[] = { &pos };
    Invoke(N.Tr_setLocalPos, tr, a, &ok);
    if (!ok) return -1;
    void *c[] = { &scale };
    Invoke(N.Tr_setLocalScale, tr, c, &ok);
    return ok ? 1 : -1;
}

static void SweeperBannerTick() {
    if (!N.Tr_getLocalPos || !N.Tr_setLocalPos || !N.Tr_setLocalScale || !N.GO_getTransform || !N.Comp_getTransform) return;
    if (sFrame % 60 != 0) return;
    void *panel = sBannerPanel.get();
    if (!panel) {
        Il2CppClass *k = FindClass("", "PinSpotterInfoPannel");
        if (!k) return;
        if (sBannerLogoOff == -2) {
            char tn[64];
            sBannerLogoOff = (FieldTypeName(k, "jasonLogo", tn, sizeof(tn)) && !strcmp(tn, "UnityEngine.GameObject")) ? FieldOffset(k, "jasonLogo") : -1;
            sBannerBarOff = (FieldTypeName(k, "bar", tn, sizeof(tn)) && !strcmp(tn, "UnityEngine.UI.Image")) ? FieldOffset(k, "bar") : -1;
        }
        panel = FirstAlive(FindAll(TypeOf(k)));
        if (!panel) return;
        sBannerPanel.set(panel);
    }
    void *logo = sBannerLogoOff >= 0x10 ? At<void *>(panel, sBannerLogoOff) : nullptr;
    void *bar = sBannerBarOff >= 0x10 ? At<void *>(panel, sBannerBarOff) : nullptr;
    bool ok = false;
    void *tr = Alive(logo) ? Invoke(N.GO_getTransform, logo, nullptr, &ok) : nullptr;
    int r = (ok && tr) ? BannerPlace(tr, 22.0f) : -1;
    if (r > 0) sBannerSets++; else if (r < 0 && logo) sBannerFails++;
    ok = false;
    tr = Alive(bar) ? Invoke(N.Comp_getTransform, bar, nullptr, &ok) : nullptr;
    r = (ok && tr) ? BannerPlace(tr, 23.0f) : -1;
    if (r > 0) sBannerSets++; else if (r < 0 && bar) sBannerFails++;
}

// Stands in for the engine's Random.RandomRangeInt. The game's Random.Range(int, int) jumps here with its
// caller's return address intact, so __builtin_return_address(0) is the call site in the game's code.
__attribute__((noinline)) static int32_t BFRandomRangeInt(int32_t lo, int32_t hi) {
    uintptr_t ra = (uintptr_t)__builtin_return_address(0);
    int32_t r = sRandEngine(lo, hi);                   // always the game's own draw, so its random sequence is unchanged
    if (lo == 0 && hi == 16) {
        for (int s = 0; s < sTurnSites; s++)
            if (ra == sTurnSite[s]) return TurnPick(r);
        sTurnOther++;
    }
    return r;
}

// The data pointer a Random.Range(int, int) / RandomRangeInt body loads the engine's function from:
//   adrp xN, page ... ldr x2, [xN, #off] ... br x2   (a tail call: the caller's return address is kept)
// Returns nullptr for anything else, including a body that returns instead of jumping.
static void *RandSlotIn(const uint32_t *code) {
    uintptr_t page[32];
    bool have[32];
    memset(have, 0, sizeof(have));
    void *slot = nullptr;
    for (int k = 0; k < 24; k++) {
        uint32_t w = code[k];
        uintptr_t pc = (uintptr_t)(code + k);
        if ((w & 0x9F000000u) == 0x90000000u) {                    // ADRP
            int64_t imm = (int64_t)((((w >> 5) & 0x7FFFFu) << 2) | ((w >> 29) & 3u));
            if (imm & (1 << 20)) imm -= (1 << 21);
            page[w & 31] = (uintptr_t)((int64_t)(pc & ~(uintptr_t)0xFFF) + imm * 4096);
            have[w & 31] = true;
        } else if ((w & 0xFFC0001Fu) == 0xF9400002u) {             // LDR X2, [Xn, #imm]
            int rn = (int)((w >> 5) & 31);
            slot = have[rn] ? (void *)(page[rn] + ((w >> 10) & 0xFFFu) * 8) : nullptr;
        } else if (w == 0xD61F0040u) {                             // BR X2
            return slot;
        } else if (w == 0xD65F03C0u) {                             // RET
            return nullptr;
        }
    }
    return nullptr;
}

// Return addresses of the Random.Range(0, 16) calls in UpdatePinPositions (the first 4 KB of it): a BL whose
// target loads the engine function from `slot`, with MOV W1, #16 among the 4 instructions before it.
static int FindTurnSites(const uint32_t *code, void *slot, uintptr_t *out, int max) {
    int n = 0;
    for (int k = 4; k < 1024 && n < max; k++) {
        uint32_t w = code[k];
        if ((w & 0xFC000000u) != 0x94000000u) continue;            // BL
        bool sixteen = false;
        for (int j = 1; j <= 4; j++) if (code[k - j] == 0x52800201u) sixteen = true;   // MOV W1, #16
        if (!sixteen) continue;
        int64_t imm = (int64_t)(w & 0x3FFFFFFu);
        if (imm & (1 << 25)) imm -= (1 << 26);
        const uint32_t *target = (const uint32_t *)((int64_t)(uintptr_t)(code + k) + imm * 4);
        if (RandSlotIn(target) == slot) out[n++] = (uintptr_t)(code + k + 1);
    }
    return n;
}

static void TurnHookInstall() {
    sTurnHook = -1;
    Il2CppClass *rnd = FindClass("UnityEngine", "Random");
    const MethodInfo *m = rnd ? FindMethod(rnd, "RandomRangeInt", 2) : nullptr;
    if (!m && rnd) m = FindMethod(rnd, "Range", 2, "System.Int32", "System.Int32");
    // MethodInfo starts with its code pointer (methodPointer)
    const uint32_t *rcode = m ? *(const uint32_t *const *)m : nullptr;
    const uint32_t *ucode = N.RPT_UpdatePinPositions ? *(const uint32_t *const *)N.RPT_UpdatePinPositions : nullptr;
    if (!rcode || !ucode) { sTurnWhy = "Random.Range or UpdatePinPositions not found"; return; }
    BFRandIntFn *slot = (BFRandIntFn *)RandSlotIn(rcode);
    if (!slot) { sTurnWhy = "Random.Range has an unexpected shape"; return; }
    sTurnSites = FindTurnSites(ucode, (void *)slot, sTurnSite, 4);
    if (!sTurnSites) { sTurnWhy = "no Random.Range(0, 16) in UpdatePinPositions"; return; }
    BFRandIntFn engine = *slot;                        // filled the first time the game drew a random number
    if (!engine) {
        typedef void *(*ResolveFn)(const char *);
        ResolveFn resolve = (ResolveFn)Api("il2cpp_resolve_icall");
        if (resolve) engine = (BFRandIntFn)resolve("UnityEngine.Random::RandomRangeInt(System.Int32,System.Int32)");
    }
    if (!engine || engine == BFRandomRangeInt) { sTurnWhy = "the engine's random function wasn't found"; return; }
    sRandEngine = engine;
    sRandSlot = slot;
    __atomic_store_n(slot, (BFRandIntFn)BFRandomRangeInt, __ATOMIC_RELEASE);
    sTurnHook = 1;
    sTurnWhy = "in place";
}

static void PinTurnTick() {
    if (!sTurnHook && sSettled && N.RPT_UpdatePinPositions) {
        TurnHookInstall();
        char msg[160];
        snprintf(msg, sizeof(msg), "%s (%d call site%s)", sTurnWhy, sTurnSites, sTurnSites == 1 ? "" : "s");
        BFLog(PIN_TURN_LOG, (const char *)msg);
    }
    sTurnKeep = sTurnHook == 1 && sSettled && sMode == MODE_FUN;   // Practice, its replays included
    if (sSettled) { PinsetterTurnTick(); SweeperBannerTick(); }
}

static void TurnDebug(char *buf, size_t size) {
    snprintf(buf, size, "pin turns: hook=%s sites=%d keep=%d kegels=%d | racks=%d kept=%d new=%d knocked=%d offLane=%d | other=%d upUnknown=%d leanFails=%d maxStandLean=%.1f | pinsetter: found=%d mirrors=%d sets=%d busy=%d fails=%d | sweeper banner: found=%d moved=%d fails=%d",
             sTurnWhy, sTurnSites, sTurnKeep ? 1 : 0, sTurnCount, sTurnRacks, sTurnKept, sTurnNew, sTurnKnocked, sTurnOffLane,
             sTurnOther, sTurnUpUnknown, sTurnTiltFails, sTurnMaxStandTilt, sSetterPinsOff >= 0x10 ? 1 : 0,
             sSetterMirrorOff >= 0x10 && sSetterMgr.get() ? 1 : 0, sSetterSets, sSetterBusy, sSetterFails,
             sBannerPanel.get() ? 1 : 0, sBannerSets, sBannerFails);
}

// ---- your own pin image (looks only) ----
// Every pin (all lanes) shares one material, "pin_diff" (Legacy Shaders/Reflective/Diffuse), and the
// lane reflection uses "keg_d"; both show the pin image as _MainTex (the game's own is "pins1", 512 x
// 512, from the pins/fulltextures bundle; Pin Arsenal designs swap it). The player's square PNG is
// loaded into a Texture2D and set as those materials' main texture; whatever the game had is kept per
// material and put back when the switch goes off. If the game changes pins (Pin Arsenal), the new
// texture becomes the one to put back and the player's image goes on again.
// Besides the 10 real pins, the scene has more pin models: the ones the pinsetter carries down for a new
// rack (pinspotter joints), the pin deck, reflections and the Arsenal display. They all share
// InventaryData.pinMaterial / mirrorPinMaterial (InventaryData.ApplyTexturePins assigns them), so those
// two get the image too; otherwise every new rack came down with the game's pins and then popped.
// Materials already changed are re-checked every frame, so a reset by the game never shows.
Str BFPinImagePath(void) {                    // files/BowlingPlus/pin_image.png (Documents/BowlingPlus on iOS)
    return BFDataDir() + "/pin_image.png";
}

static uintptr_t sPinImgTex = 0;
static double sPinImgStamp = -1;
static int sPinImgSize = 0, sPinImgFails = 0, sPinImgMats = 0;
static const int kPinMatMax = 16;
// (sInvData is declared with the pin-turn code above)
static ObjRef sPinMat[kPinMatMax];                // materials we changed
static uintptr_t sPinMatOrig[kPinMatMax];         // what each one showed before (strong handles)
static int sPinMatCount = 0;

static void *PinImageTexture() {
    Str path = BFPinImagePath();
    double stamp = 0;
    bool have = FileMTime(path, stamp);
    void *t = sPinImgTex ? Target(sPinImgTex) : nullptr;
    if (Alive(t) && have && stamp == sPinImgStamp) return t;
    if (!have || sPinImgFails >= 3 || !N.Texture2D || !N.T2D_ctor || !N.LoadImage || !N.Byte) return nullptr;
    std::vector<uint8_t> png;
    if (!ReadFile(path, png) || png.empty()) return nullptr;
    Il2CppObject *tex = NewObject(N.Texture2D);
    int w = 2, h = 2;
    bool ok = false;
    void *ca[] = { &w, &h };
    if (tex) Invoke(N.T2D_ctor, tex, ca, &ok);
    Il2CppArray *bytes = ok ? NewArray(N.Byte, png.size()) : nullptr;
    if (bytes) memcpy(Data(bytes), png.data(), png.size());
    void *la[] = { tex, bytes };
    if (!bytes || !InvokeBool(N.LoadImage, nullptr, la, false)) { sPinImgFails++; BFLog("pin image: couldn't load it"); return nullptr; }
    DontUnload(tex);
    if (sPinImgTex) Release(sPinImgTex);
    sPinImgTex = Keep(tex);
    sPinImgStamp = stamp;
    sPinImgFails = 0;
    sPinImgSize = png.size() > 24 ? (int)((uint32_t)png[16] << 24 | (uint32_t)png[17] << 16 | (uint32_t)png[18] << 8 | png[19]) : 0;   // PNG width
    BFLog("pin image loaded (%d px)", sPinImgSize);
    return tex;
}

static int PinMatIndex(void *mat) {
    for (int i = 0; i < sPinMatCount; i++) if (sPinMat[i].get() == mat) return i;
    return -1;
}

static void PinImageOn(void *mat, void *tex) {
    if (!Alive(mat)) return;
    void *cur = (void *)Invoke(N.M_getMainTex, mat, nullptr);
    if (cur == tex) return;
    int i = PinMatIndex(mat);
    if (i < 0) {
        if (sPinMatCount >= kPinMatMax) return;
        i = sPinMatCount++;
        sPinMat[i].set(mat);
        sPinMatOrig[i] = 0;
    }
    if (sPinMatOrig[i]) Release(sPinMatOrig[i]);  // the game's texture (it may have just changed pins)
    sPinMatOrig[i] = Alive(cur) ? Keep(cur) : 0;
    void *a[] = { tex };
    Invoke(N.M_setMainTex, mat, a);
}

static void PinImageRestore() {
    void *mine = sPinImgTex ? Target(sPinImgTex) : nullptr;
    for (int i = 0; i < sPinMatCount; i++) {
        void *mat = sPinMat[i].get();
        void *orig = sPinMatOrig[i] ? Target(sPinMatOrig[i]) : nullptr;
        if (Alive(mat) && Alive(orig) && (void *)Invoke(N.M_getMainTex, mat, nullptr) == mine) {
            void *a[] = { orig };
            Invoke(N.M_setMainTex, mat, a);
        }
        if (sPinMatOrig[i]) Release(sPinMatOrig[i]);
        sPinMatOrig[i] = 0;
        sPinMat[i].set(nullptr);
    }
    sPinMatCount = 0;
}

static Seek sInvDataSeek;                  // (InventaryData searches for the pin image, below)
static void PinImageTick() {
    if (!sSettled || !N.M_getMainTex || !N.M_setMainTex || !N.R_getSharedMat) return;
    bool full = sFrame % 30 == 0;
    void *tex = nullptr;
    if (gBF.pinImage) tex = full ? PinImageTexture() : (sPinImgTex ? Target(sPinImgTex) : nullptr);
    if (!Alive(tex)) {
        if (full && sPinMatCount) { PinImageRestore(); BFLog("pin image off: the game's pins are back"); }
        if (full) sPinImgMats = 0;
        return;
    }
    for (int i = 0; i < sPinMatCount; i++) {      // every frame: the materials already showing it
        void *mat = sPinMat[i].get();
        if (Alive(mat) && (void *)Invoke(N.M_getMainTex, mat, nullptr) != tex) PinImageOn(mat, tex);
    }
    if (!full) return;
    void *inv = sInvData.get();                   // the pinsetter / pin deck / reflection / Arsenal pins
    if (!inv) { inv = SeekFirst(sInvDataSeek, N.tInvData, 120, 600); sInvData.set(inv); }
    if (inv) {
        if (N.inv_pinMat >= 0) PinImageOn(At<void *>(inv, N.inv_pinMat), tex);
        if (N.inv_mirrorMat >= 0) PinImageOn(At<void *>(inv, N.inv_mirrorMat), tex);
    }
    if (N.PinHolder && N.ph_pins >= 0) {          // the real pins
        for (int i = 0; i < 4; i++) {
            void *holder = sHolders[i].get();
            ListView lv;
            if (!holder || !ReadList(At<void *>(holder, N.ph_pins), lv)) continue;
            for (int p = 0; p < lv.size; p++) {
                void *pin = lv.items[p];
                if (!Alive(pin)) continue;
                int offs[3] = { N.pin_hq, N.pin_lq, N.pin_mirror };
                for (int k = 0; k < 3; k++) {
                    void *r = offs[k] >= 0 ? At<void *>(pin, offs[k]) : nullptr;
                    if (!Alive(r)) continue;
                    void *mat = (void *)Invoke(N.R_getSharedMat, r, nullptr);
                    if (Alive(mat)) PinImageOn(mat, tex);
                }
            }
        }
    }
    sPinImgMats = sPinMatCount;
}

Str BFPinImageStatus(void) {
    double m = 0;
    bool have = FileMTime(BFPinImagePath(), m);
    if (!have) return "No image yet. Get the wrap template, draw your design on it (2:1), then pick it.";
    if (!gBF.pinImage) return "Your image is saved. Turn the switch on to use it.";
    if (sPinImgFails >= 3) return "Couldn't load that image. Try picking it again (PNG or JPEG).";
    if (sPinImgMats > 0) return Fmt("On the pins now (%d px image).", sPinImgSize);
    return "Shows on the pins when a lane is on screen.";
}

static void BallCCDTick() {   // continuous collision for the ball, while realistic pin physics or a speed boost is on
    if (sFrame % 15 != 0) return;
    bool want = gBFStatus.offline && (gBF.pinPhys || gBF.speedMult > 1.5f);
    if (!want && !sBallCCDOn) return;
    void *rb = BallBody();
    if (!rb) return;
    SetCDM(rb, want ? BallCDM() : CDM_DISCRETE);
    sBallCCDOn = want;
}

// ---------------------------------------------------------------------------
// Ball speed (Practice only)
// The game launches the ball with one push, then the hook comes from friction with
// the oil. So we wait for the launch and multiply the ball's speed once.
// ---------------------------------------------------------------------------
static bool sBoosted = false;

static void SpeedTick() {
    float mult = fminf(gBF.speedMult, BF_MAX_SPEED);
    if (!gBFStatus.offline || mult < 1.01f || sLoc != LOC_THROWING) { sBoosted = false; return; }
    if (sBoosted || !N.RB_getVel || !N.RB_setVel) return;
    void *rb = BallBody();
    if (!rb || InvokeBool(N.RB_isKinematic, rb, nullptr, true)) return;
    bool ok = false;
    Il2CppObject *boxed = Invoke(N.RB_getVel, rb, nullptr, &ok);
    if (!ok || !boxed) return;
    Vec3 v = *(Vec3 *)Unbox(boxed);
    float speed = sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
    if (speed < 1.0f) return;   // not launched yet
    if (mult > 1.5f) SetCDM(rb, BallCDM());   // a very fast ball must not skip through the pins
    Vec3 nv = { v.x * mult, v.y * mult, v.z * mult };
    void *a[] = { &nv };
    Invoke(N.RB_setVel, rb, a);
    sBoosted = true;
    BFLog("ball speed x%.1f (%.1f -> %.1f m/s)", mult, speed, speed * mult);
}

// ---------------------------------------------------------------------------
// Spin (RPM) boost (Practice only)
// At release the game turns the throw's spin (RunPsycsTest.rotation, in rpm, capped near 600 by the
// controls) into the ball's spin once: AddTorque(rotation x 2 pi / 60, VelocityChange). The hook is
// the physics engine's friction, which BallSoundManager.OnCollisionStay sets every step:
//   friction = oil x min(spin, BallMaxOmega) / BallMaxOmega x InventaryData.rpmFactor x (wear)
// so spin above BallMaxOmega adds nothing (1.4.9 spun the ball faster but didn't hook more). The boost
// multiplies the ball's spin once right after release (same axis, same hook side) and, for the spin the
// cap cuts off, raises rpmFactor by the same amount while that ball rolls (exactly the friction an
// uncapped formula would give), then puts the game's value back.
// ---------------------------------------------------------------------------
static bool sSpun = false;
static int sSpunFrom = 0, sSpunTo = 0;
static float sRpmFactorOrig = -1, sGrip = 1;
static float sSpinGripNow = 1;          // the boost's grip for the ball rolling now (1 when none); OwGripTick writes it
static Ref sSpinInv;

static void *SpinInventary() {
    void *inv = sSpinInv.get();
    if (!inv && N.tInvData) { inv = FirstAlive(FindAll(N.tInvData)); sSpinInv.set(inv); }
    return inv;
}

static void SpinGripRestore() {
    if (sRpmFactorOrig < 0) return;
    void *inv = SpinInventary();
    if (inv && N.inv_rpmFactor >= 0) At<float>(inv, N.inv_rpmFactor) = sRpmFactorOrig;
    BFLog("ball grip back to the game's (rpmFactor %.3f)", sRpmFactorOrig);
    sRpmFactorOrig = -1;
}

static void SpinTick() {
    float mult = fminf(fmaxf(gBF.spinMult, BF_MIN_SPIN), BF_MAX_SPIN);   // typed RPM can be under 1x (src/SpinInput.h)
    if (!gBFStatus.offline || fabsf(mult - 1.0f) < 0.01f || sLoc != LOC_THROWING) { sSpun = false; sSpinGripNow = 1; return; }
    if (sSpun || !N.RB_getAngVel || !N.RB_setAngVel || !N.RB_getVel) return;
    void *rb = BallBody();
    if (!rb || InvokeBool(N.RB_isKinematic, rb, nullptr, true)) return;
    bool ok = false;
    Il2CppObject *bv = Invoke(N.RB_getVel, rb, nullptr, &ok);
    if (!ok || !bv) return;
    Vec3 v = *(Vec3 *)Unbox(bv);
    if (sqrtf(v.x * v.x + v.y * v.y + v.z * v.z) < 1.0f) return;   // not released yet
    sSpun = true;
    Il2CppObject *bw = Invoke(N.RB_getAngVel, rb, nullptr, &ok);
    if (!ok || !bw) return;
    Vec3 w = *(Vec3 *)Unbox(bw);
    float rad = sqrtf(w.x * w.x + w.y * w.y + w.z * w.z);
    if (rad < 0.5f) return;                       // a no-spin throw: nothing to multiply
    if (N.RB_getMaxAng) {
        Il2CppObject *bm = Invoke(N.RB_getMaxAng, rb, nullptr, &ok);
        float maxw = (ok && bm) ? *(float *)Unbox(bm) : 0;
        if (maxw > 0 && rad * mult > maxw) mult = maxw / rad;   // never past the engine's own limit
    }
    Vec3 nw = { w.x * mult, w.y * mult, w.z * mult };
    void *a[] = { &nw };
    Invoke(N.RB_setAngVel, rb, a);
    // grip: the friction formula caps spin at BallMaxOmega; make up for what it cuts off
    void *inv = SpinInventary();
    sGrip = 1;
    if (inv && N.inv_rpmFactor >= 0 && N.inv_maxOmega >= 0) {
        float maxOmega = At<float>(inv, N.inv_maxOmega);
        if (maxOmega <= 0 && N.inv_maxRpm >= 0) maxOmega = At<float>(inv, N.inv_maxRpm) * 6.2831853f / 60.f;   // like get_BallMaxOmega
        if (maxOmega > 1) {
            sGrip = fmaxf(1.f, rad * mult / maxOmega);
            sSpinGripNow = sGrip;                 // written to rpmFactor by OwGripTick (with the oily-ball grip)
        }
    }
    sSpunFrom = (int)lroundf(rad * 60.f / 6.2831853f);
    sSpunTo = (int)lroundf(rad * mult * 60.f / 6.2831853f);
    BFLog("ball spin x%.1f (%d -> %d rpm), grip x%.2f", mult, sSpunFrom, sSpunTo, sGrip);
    // the scoreboard's "599 rpm": show the boosted number
    void *rpt = sRPT.get();
    Il2CppArray *texts = (rpt && N.rpt_rpmText >= 0) ? At<Il2CppArray *>(rpt, N.rpt_rpmText) : nullptr;
    for (size_t i = 0; i < Len(texts) && N.Txt_get && N.Txt_set; i++) {
        void *t = Elem(texts, i);
        if (!Alive(t)) continue;
        Str cur = Text((Il2CppString *)Invoke(N.Txt_get, t, nullptr));
        int shown = StrInt(cur);
        if (shown <= 0) continue;
        size_t cut = cur.find_first_not_of("0123456789");
        Str rest = cut == Str::npos ? Str() : cur.substr(cut);
        void *ta[] = { NewString(Fmt("%d%s", (int)lroundf(shown * mult), rest).c_str()) };
        Invoke(N.Txt_set, t, ta);
    }
}

// ---------------------------------------------------------------------------
// Spare shooting mode (Practice only)
// Every shot, the game builds a 10-slot "pins standing" list (RunPsycsTest._kegsUp)
// and racks it with UpdatePinPositions(). Pins set to false are dropped far below
// the lane, out of play. On a fresh rack we let you edit that list first.
// ---------------------------------------------------------------------------
static bool sSparePending = false;          // a pick was made for this frame and not thrown yet
static uint16_t sSpareMask = BF_ALL_PINS;

static bool ApplyPinMask(uint16_t mask) {
    void *rpt = sRPT.get();
    if (!rpt || N.rpt_kegsUp < 0 || !N.RPT_UpdatePinPositions) return false;
    Il2CppArray *kegs = At<Il2CppArray *>(rpt, N.rpt_kegsUp);
    size_t n = Len(kegs);
    if (!n || n > 32) return false;
    bool *k = (bool *)Data(kegs);
    for (size_t i = 0; i < n; i++) k[i] = i < 10 ? ((mask >> i) & 1) != 0 : true;   // slot i = pin i+1
    Invoke(N.RPT_UpdatePinPositions, rpt, nullptr);
    // same event the game fires after racking, so the pin display updates
    void *ev = N.rpt_kegsUpdate >= 0 ? At<void *>(rpt, N.rpt_kegsUpdate) : nullptr;
    if (ev) {
        const MethodInfo *inv = FindMethod(ClassOf(ev), "Invoke", 1);
        if (inv) { void *a[] = { kegs }; Invoke(inv, ev, a); }
    }
    BFLog("spare mode: racked pins mask 0x%03x", mask);
    return true;
}

static void SpareTick() {
    bool oneShotUp = BFMenuPickerVisible() && BFMenuPickerOneShot();
    if (oneShotUp) {                                   // opened by tapping a pin layout: stays while a shot is being set up
        bool setup = sLoc == LOC_START_POS || sLoc == LOC_BALL_RETURNER || sLoc == LOC_BOTTOM_MONITOR;
        if (!gBFStatus.offline || !setup) { BFMenuHidePinPicker(); oneShotUp = false; }
    }
    // a pick made by tapping stays in force until you throw, even with Spare shooting mode off
    bool active = gBFStatus.offline && (gBF.spareMode || sSparePending);
    if (!active) {
        if (BFMenuPickerVisible() && !oneShotUp) BFMenuHidePinPicker();
        sSparePending = false;
        return;
    }
    if (sLoc == LOC_THROWING) sSparePending = false;
    if (sLoc != LOC_START_POS) {
        if (BFMenuPickerVisible() && !oneShotUp) BFMenuHidePinPicker();
        return;
    }
    if (sPrevLoc == LOC_START_POS) return;           // act once, right when the shot gets set up
    void *rpt = sRPT.get();
    if (!rpt || N.rpt_kegsUp < 0) return;
    Il2CppArray *kegs = At<Il2CppArray *>(rpt, N.rpt_kegsUp);
    size_t n = Len(kegs);
    if (!n || n > 32) return;
    bool *k = (bool *)Data(kegs);
    for (size_t i = 0; i < n; i++) if (!k[i]) return;   // not a fresh rack (2nd ball) - leave it alone
    if (sSparePending) {                               // e.g. you switched balls: keep your pick
        if (sSpareMask != BF_ALL_PINS) ApplyPinMask(sSpareMask);
        return;
    }
    if (!gBF.spareMode) return;
    if (gBF.spareAuto) {                               // auto-rack: same pins every frame, no questions
        BFApplySpareSelection(gBF.lastPinMask);
        return;
    }
    BFMenuShowPinPicker(gBF.lastPinMask);
}

void BFApplySpareSelection(uint16_t mask) {
    mask &= BF_ALL_PINS;
    if (!mask) mask = BF_ALL_PINS;
    sSpareMask = mask;
    sSparePending = true;
    if (mask != BF_ALL_PINS) {
        gBF.lastPinMask = mask;
        BFSaveConfig();
        ApplyPinMask(mask);
    }
}

// Closed the picker with the X: no changes. In Spare mode that also means "don't ask again this frame".
void BFSpareDismissed(void) {
    if (BFMenuPickerOneShot()) return;
    sSpareMask = BF_ALL_PINS;
    sSparePending = true;
}

// Tapped a pin layout: re-rack exactly these pins right now (even all ten), and keep them if the game re-racks
// before you throw (switching balls). Only for this shot: Spare shooting mode stays off.
void BFApplySpareSelectionNow(uint16_t mask) {
    mask &= BF_ALL_PINS;
    if (!mask) mask = BF_ALL_PINS;
    sSpareMask = mask;
    sSparePending = true;
    if (mask != BF_ALL_PINS) { gBF.lastPinMask = mask; BFSaveConfig(); }
    ApplyPinMask(mask);
    void *rpt = sRPT.get();                            // the little screen under the ball return shows a picture of the pins
    void *rm = (rpt && N.rpt_renderMon >= 0) ? At<void *>(rpt, N.rpt_renderMon) : nullptr;
    if (Alive(rm) && N.RTO_render) Invoke(N.RTO_render, rm, nullptr);
}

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
    Str txt = BFAppAssetList();                 // Android: assets/AssetBundles/**/*.manifest inside the APK (read by Java)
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

#include <sys/stat.h>
#define BG_IMAGE_PATH BFBgImagePath()
#define BG_LOG "alley background: %s"
#define BF_UTF8(s) Text(s)
Str BFBgImagePath(void) { return BFDataDir() + "/bg_image.png"; }   // files/BowlingPlus/bg_image.png (Documents/BowlingPlus on iOS)
// ---- engine methods for the two parts below, found by full signature on first use ----
struct BFExtra {
    bool tried;
    Il2CppClass *Image, *Sprite, *RenderTexture, *GL, *Graphic, *Material, *Texture, *Object, *Transform, *GameObject;
    const MethodInfo *img_setOverride, *sp_create, *rt_ctor, *rt_getActive, *rt_setActive, *rt_release;
    const MethodInfo *gl_push, *gl_pop, *gl_ortho, *gl_begin, *gl_end, *gl_tex, *gl_vert, *gl_clear, *gl_color;
    const MethodInfo *gr_defaultMat, *mat_ctor, *mat_setPass, *mat_setTex, *mat_setInt, *gr_getMat, *gr_setMat;
    const MethodInfo *tex_w, *tex_h, *t2d_read, *encodePng, *obj_destroy, *obj_name, *tr_parent, *tr_find, *tr_childCount, *tr_child;
    const MethodInfo *comp_go, *go_setActive, *go_activeSelf, *go_getComponent, *tr_getPos;
};
static BFExtra X;

static const MethodInfo *XM(Il2CppClass *k, const char *name, int argc, const char *t0 = nullptr, const char *t1 = nullptr,
                            const char *t2 = nullptr, const char *t3 = nullptr) {
    if (!k) return nullptr;
    const char *types[4] = { t0, t1, t2, t3 };
    return FindMethodSig(k, name, argc, types);
}

static void ExtraResolve() {
    if (X.tried) return;
    X.tried = true;
    X.Image = FindClass("UnityEngine.UI", "Image");
    X.Graphic = FindClass("UnityEngine.UI", "Graphic");
    X.Sprite = FindClass("UnityEngine", "Sprite");
    X.RenderTexture = FindClass("UnityEngine", "RenderTexture");
    X.GL = FindClass("UnityEngine", "GL");
    X.Material = FindClass("UnityEngine", "Material");
    X.Texture = FindClass("UnityEngine", "Texture");
    X.Object = FindClass("UnityEngine", "Object");
    X.Transform = FindClass("UnityEngine", "Transform");
    X.GameObject = FindClass("UnityEngine", "GameObject");
    Il2CppClass *conv = FindClass("UnityEngine", "ImageConversion");
    Il2CppClass *t2d = FindClass("UnityEngine", "Texture2D");
    X.img_setOverride = XM(X.Image, "set_overrideSprite", 1);
    X.sp_create = XM(X.Sprite, "Create", 3, "UnityEngine.Texture2D", "UnityEngine.Rect", "UnityEngine.Vector2");
    X.rt_ctor = XM(X.RenderTexture, ".ctor", 4, "System.Int32", "System.Int32", "System.Int32", "UnityEngine.RenderTextureFormat");
    X.rt_getActive = XM(X.RenderTexture, "get_active", 0);
    X.rt_setActive = XM(X.RenderTexture, "set_active", 1);
    X.rt_release = XM(X.RenderTexture, "Release", 0);
    X.gl_push = XM(X.GL, "PushMatrix", 0);
    X.gl_pop = XM(X.GL, "PopMatrix", 0);
    X.gl_ortho = XM(X.GL, "LoadOrtho", 0);
    X.gl_begin = XM(X.GL, "Begin", 1, "System.Int32");
    X.gl_end = XM(X.GL, "End", 0);
    X.gl_tex = XM(X.GL, "TexCoord2", 2, "System.Single", "System.Single");
    X.gl_vert = XM(X.GL, "Vertex3", 3, "System.Single", "System.Single", "System.Single");
    X.gl_clear = XM(X.GL, "Clear", 3, "System.Boolean", "System.Boolean", "UnityEngine.Color");
    X.gl_color = XM(X.GL, "Color", 1, "UnityEngine.Color");
    X.gr_defaultMat = XM(X.Graphic, "get_defaultGraphicMaterial", 0);
    X.gr_getMat = XM(X.Graphic, "get_material", 0);
    X.gr_setMat = XM(X.Graphic, "set_material", 1);
    X.mat_ctor = XM(X.Material, ".ctor", 1, "UnityEngine.Material");
    X.mat_setPass = XM(X.Material, "SetPass", 1, "System.Int32");
    X.mat_setTex = XM(X.Material, "set_mainTexture", 1);
    X.mat_setInt = XM(X.Material, "SetInt", 2, "System.String", "System.Int32");
    X.tex_w = XM(X.Texture, "get_width", 0);
    X.tex_h = XM(X.Texture, "get_height", 0);
    X.t2d_read = XM(t2d, "ReadPixels", 3, "UnityEngine.Rect", "System.Int32", "System.Int32");
    X.encodePng = XM(conv, "EncodeToPNG", 1, "UnityEngine.Texture2D");
    X.obj_destroy = XM(X.Object, "Destroy", 1, "UnityEngine.Object");
    X.obj_name = XM(X.Object, "get_name", 0);
    X.tr_parent = XM(X.Transform, "get_parent", 0);
    X.tr_find = XM(X.Transform, "Find", 1, "System.String");
    X.tr_childCount = XM(X.Transform, "get_childCount", 0);
    X.tr_child = XM(X.Transform, "GetChild", 1, "System.Int32");
    X.tr_getPos = XM(X.Transform, "get_position", 0);
    X.comp_go = XM(FindClass("UnityEngine", "Component"), "get_gameObject", 0);
    X.go_setActive = XM(X.GameObject, "SetActive", 1, "System.Boolean");
    X.go_activeSelf = XM(X.GameObject, "get_activeSelf", 0);
    X.go_getComponent = XM(X.GameObject, "GetComponent", 1, "System.Type");
}

struct BFColor { float r, g, b, a; };
struct BFRect { float x, y, w, h; };
struct BFVec2 { float x, y; };

static bool NameStarts(void *obj, const char *prefix) {
    bool ok = false;
    Il2CppString *s = X.obj_name ? (Il2CppString *)Invoke(X.obj_name, obj, nullptr, &ok) : nullptr;
    if (!ok || !s) return false;
    std::string n = BF_UTF8(s);
    return n.compare(0, strlen(prefix), prefix) == 0;
}

// ---- the game's own pin picture, for the pin library's "Off" preview (looks only) ----
// What the game has (1.907): the pin pictures (pins/fulltextures, 178 of them, 512 x 512) are compressed and not
// readable, and this build has no Graphics.Blit or RenderTexture.GetTemporary. So BowlingPlus draws the picture into
// a RenderTexture itself with GL immediate mode (a copy of the UI material, which shows _MainTex as it is), reads it
// back (Texture2D.ReadPixels) and makes a PNG (ImageConversion.EncodeToPNG). Which picture: the pins' material
// (InventaryData's pin material) shows the game's own, unless a custom picture is on, then it's the original
// BowlingPlus kept for that material.
static const char *sGamePinWhy = "not asked yet";
static int sGamePinSize = 0;

static bool GamePinPNG(std::vector<uint8_t> &png) {
    ExtraResolve();
    png.clear();
    if (!X.rt_ctor || !X.rt_setActive || !X.gl_begin || !X.gl_vert || !X.gl_tex || !X.gr_defaultMat || !X.mat_ctor ||
        !X.mat_setPass || !X.mat_setTex || !X.t2d_read || !X.encodePng || !N.T2D_ctor || !N.Texture2D || !N.M_getMainTex) {
        sGamePinWhy = "a method is missing";
        return false;
    }
    void *inv = ReadStaticObj(N.invd_instance, N.InventaryData, "_instance");
    void *mat = inv && N.inv_pinMat >= 0 ? At<void *>(inv, N.inv_pinMat) : nullptr;
    if (!Alive(mat)) { sGamePinWhy = "no pin material"; return false; }
    int mi = PinMatIndex(mat);
    void *tex = mi >= 0 && sPinMatOrig[mi] ? Target(sPinMatOrig[mi]) : (void *)Invoke(N.M_getMainTex, mat, nullptr);
    if (!Alive(tex)) { sGamePinWhy = "no pin picture"; return false; }
    int w = InvokeInt(X.tex_w, tex, nullptr, 512), h = InvokeInt(X.tex_h, tex, nullptr, 512);
    if (w < 8 || h < 8 || w > 2048 || h > 2048) { w = 512; h = 512; }
    bool ok = false;
    Il2CppObject *rt = NewObject(X.RenderTexture);
    int zero = 0, fmt = 0;                                   // no depth, RenderTextureFormat.ARGB32
    void *ra[] = { &w, &h, &zero, &fmt };
    if (rt) Invoke(X.rt_ctor, rt, ra, &ok);
    if (!ok) { sGamePinWhy = "couldn't make the render texture"; return false; }
    void *base = (void *)Invoke(X.gr_defaultMat, nullptr, nullptr, &ok);
    Il2CppObject *m = (ok && base) ? NewObject(X.Material) : nullptr;
    void *ma[] = { base };
    ok = false;
    if (m) Invoke(X.mat_ctor, m, ma, &ok);
    if (!ok) { sGamePinWhy = "couldn't make the material"; return false; }
    void *ta[] = { tex };
    Invoke(X.mat_setTex, m, ta);
    void *prev = X.rt_getActive ? (void *)Invoke(X.rt_getActive, nullptr, nullptr) : nullptr;
    void *sa[] = { rt };
    Invoke(X.rt_setActive, nullptr, sa);
    if (X.gl_push) Invoke(X.gl_push, nullptr, nullptr);
    if (X.gl_ortho) Invoke(X.gl_ortho, nullptr, nullptr);
    BFColor white = { 1, 1, 1, 1 };
    bool yes = true;
    void *ca[] = { &yes, &yes, &white };
    if (X.gl_clear) Invoke(X.gl_clear, nullptr, ca);
    int pass = 0;
    void *pa[] = { &pass };
    Invoke(X.mat_setPass, m, pa);
    int quads = 7;                                           // GL.QUADS
    void *ba[] = { &quads };
    Invoke(X.gl_begin, nullptr, ba);
    void *wa[] = { &white };
    if (X.gl_color) Invoke(X.gl_color, nullptr, wa);
    const float q[4][2] = { { 0, 0 }, { 0, 1 }, { 1, 1 }, { 1, 0 } };
    float zz = 0;
    for (int k = 0; k < 4; k++) {
        float u = q[k][0], v = q[k][1];
        void *tc[] = { &u, &v };
        Invoke(X.gl_tex, nullptr, tc);
        void *vc[] = { &u, &v, &zz };
        Invoke(X.gl_vert, nullptr, vc);
    }
    Invoke(X.gl_end, nullptr, nullptr);
    if (X.gl_pop) Invoke(X.gl_pop, nullptr, nullptr);
    Il2CppObject *t2 = NewObject(N.Texture2D);
    void *da[] = { &w, &h };
    ok = false;
    if (t2) Invoke(N.T2D_ctor, t2, da, &ok);
    BFRect r = { 0, 0, (float)w, (float)h };
    void *rd[] = { &r, &zero, &zero };
    bool read = false;
    if (ok) Invoke(X.t2d_read, t2, rd, &read);
    void *pv[] = { prev };
    Invoke(X.rt_setActive, nullptr, pv);
    Il2CppArray *bytes = nullptr;
    if (read) {
        void *ea[] = { t2 };
        bytes = (Il2CppArray *)Invoke(X.encodePng, nullptr, ea, &ok);
    }
    if (bytes && Len(bytes)) png.assign((uint8_t *)Data(bytes), (uint8_t *)Data(bytes) + Len(bytes));
    if (X.rt_release) Invoke(X.rt_release, rt, nullptr);
    if (X.obj_destroy) {
        void *d1[] = { t2 }, *d2[] = { m }, *d3[] = { rt };
        if (t2) Invoke(X.obj_destroy, nullptr, d1);
        Invoke(X.obj_destroy, nullptr, d2);
        Invoke(X.obj_destroy, nullptr, d3);
    }
    sGamePinSize = w;
    sGamePinWhy = png.empty() ? "reading it back failed" : "ok";
    return !png.empty();
}

// ---- your own alley background (looks only) ----
// What the game has (1.907, scene level1): the picture behind the lanes is a world-space canvas,
// ObjectsToShift/Banners (2820 x 850: three Images OBJ_BG_banner_1..3_940x850 side by side, no gaps), with a copy for
// the floor reflection (ObjectsToShift/BannersMirror) and one more set (Banners). Each room puts its own sprite on
// them (Orange Tenpin Bowl: Banner_room_back_Orange_back) and shows its name from Banners/TitleSubcanvas
// (OBJ_headline_Orange and the others). BowlingPlus loads bg_image.png (already fitted to the wall's 2820:850 by the
// menu) and puts a third of it on each panel as Image.overrideSprite, so the game's own sprites stay underneath and
// come back as soon as it's off. While it's on, the room's name is hidden too, unless "Show the alley name" is on.
static GCHandle sBgTex = 0, sBgSprite[3] = { 0, 0, 0 };
static double sBgStamp = -1;
static int sBgW = 0, sBgH = 0, sBgFails = 0, sBgPanels = 0, sBgTitles = 0;
static const int kBgMax = 24;
static Ref sBgPanel[kBgMax];
static int sBgPanelIdx[kBgMax];
static Ref sBgTitle[4];                                       // the TitleSubcanvas objects we hid
static int sBgPanelCount = 0, sBgTitleCount = 0;
static bool sBgApplied = false;

static bool BgFileStamp(const std::string &path, double &stamp) {
    struct stat st;
    if (stat(path.c_str(), &st) != 0) return false;
    stamp = (double)st.st_mtime + st.st_size * 1e-9;
    return true;
}

static void BgDropTexture() {
    for (int i = 0; i < 3; i++) if (sBgSprite[i]) { Release(sBgSprite[i]); sBgSprite[i] = 0; }
    if (sBgTex) { Release(sBgTex); sBgTex = 0; }
}

static bool BgLoad() {                                        // bg_image.png -> texture + 3 sprites (when it changed)
    std::string path = BG_IMAGE_PATH;
    double stamp = 0;
    if (!BgFileStamp(path, stamp)) return false;
    if (sBgTex && stamp == sBgStamp && Alive(Target(sBgTex))) return true;
    if (sBgFails >= 3 || !N.Texture2D || !N.T2D_ctor || !N.LoadImage || !N.Byte || !X.sp_create) return false;
    FILE *f = fopen(path.c_str(), "rb");
    if (!f) return false;
    std::vector<uint8_t> png;
    uint8_t buf[65536];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) png.insert(png.end(), buf, buf + n);
    fclose(f);
    if (png.empty()) return false;
    Il2CppObject *tex = NewObject(N.Texture2D);
    int w = 2, h = 2;
    bool ok = false;
    void *ca[] = { &w, &h };
    if (tex) Invoke(N.T2D_ctor, tex, ca, &ok);
    Il2CppArray *bytes = ok ? NewArray(N.Byte, png.size()) : nullptr;
    if (bytes) memcpy(Data(bytes), png.data(), png.size());
    void *la[] = { tex, bytes };
    if (!bytes || !InvokeBool(N.LoadImage, nullptr, la, false)) { sBgFails++; BFLog(BG_LOG, "couldn't load the picture"); return false; }
    DontUnload(tex);
    w = InvokeInt(X.tex_w, tex, nullptr, 0);
    h = InvokeInt(X.tex_h, tex, nullptr, 0);
    if (w < 3 || h < 1) { sBgFails++; return false; }
    BgDropTexture();
    sBgTex = Keep(tex);
    for (int i = 0; i < 3; i++) {                            // a third of the picture for each panel, left to right
        BFRect r = { (float)(w * i / 3), 0, (float)(w * (i + 1) / 3 - w * i / 3), (float)h };
        BFVec2 pivot = { 0.5f, 0.5f };
        void *sa[] = { tex, &r, &pivot };
        void *sp = (void *)Invoke(X.sp_create, nullptr, sa, &ok);
        if (ok && sp) { DontUnload(sp); sBgSprite[i] = Keep(sp); }
    }
    sBgStamp = stamp;
    sBgW = w;
    sBgH = h;
    sBgFails = 0;
    sBgApplied = false;                                       // put the new one on
    BFLog(BG_LOG, "picture loaded");
    return true;
}

// The panels (OBJ_BG_banner_<n>_940x850 Images) and their TitleSubcanvas, found once and kept.
static void BgFindPanels() {
    sBgPanelCount = 0;
    sBgTitleCount = 0;
    if (!X.Image || !X.obj_name) return;
    Il2CppArray *all = FindAll(TypeOf(X.Image));
    for (size_t i = 0; all && i < Len(all) && sBgPanelCount < kBgMax; i++) {
        void *img = Elem(all, i);
        if (!Alive(img) || !NameStarts(img, "OBJ_BG_banner_")) continue;
        bool ok = false;
        Il2CppString *s = (Il2CppString *)Invoke(X.obj_name, img, nullptr, &ok);
        std::string n = ok && s ? BF_UTF8(s) : std::string();
        int idx = n.size() > 14 ? n[14] - '1' : -1;            // OBJ_BG_banner_1_..: 0, 1, 2 from the left
        if (idx < 0 || idx > 2) continue;
        sBgPanel[sBgPanelCount].set(img);
        sBgPanelIdx[sBgPanelCount] = idx;
        sBgPanelCount++;
        // its wall's room name: <wall>/TitleSubcanvas
        void *tr = Invoke(N.Comp_getTransform, img, nullptr, &ok);
        void *wall = ok && tr && X.tr_parent ? (void *)Invoke(X.tr_parent, tr, nullptr, &ok) : nullptr;
        if (ok && wall && X.tr_find && sBgTitleCount < 4) {
            void *fa[] = { NewString("TitleSubcanvas") };
            void *title = (void *)Invoke(X.tr_find, wall, fa, &ok);
            void *go = ok && title && X.comp_go ? (void *)Invoke(X.comp_go, title, nullptr, &ok) : nullptr;
            bool known = false;
            for (int k = 0; k < sBgTitleCount; k++) if (sBgTitle[k].get() == go) known = true;
            if (ok && go && !known) sBgTitle[sBgTitleCount++].set(go);
        }
    }
    sBgPanels = sBgPanelCount;
    sBgTitles = sBgTitleCount;
}

static void BgShowTitles(bool show) {
    if (!X.go_setActive) return;
    for (int k = 0; k < sBgTitleCount; k++) {
        void *go = sBgTitle[k].get();
        if (!Alive(go)) continue;
        void *a[] = { &show };
        Invoke(X.go_setActive, go, a);
    }
}

static void BgApply(bool on) {
    if (!X.img_setOverride) return;
    for (int i = 0; i < sBgPanelCount; i++) {
        void *img = sBgPanel[i].get();
        if (!Alive(img)) continue;
        void *sp = on && sBgSprite[sBgPanelIdx[i]] ? Target(sBgSprite[sBgPanelIdx[i]]) : nullptr;
        void *a[] = { sp };
        Invoke(X.img_setOverride, img, a);
    }
    BgShowTitles(!on || gBF.bgTitle);
    sBgApplied = on;
}

static bool sBgTitleShown = true;
static void BgTick() {
    if (!sSettled || sFrame % 30 != 0) return;
    ExtraResolve();
    bool want = gBF.bgImage && BgLoad();
    bool lost = false;
    for (int i = 0; i < sBgPanelCount; i++) if (!Alive(sBgPanel[i].get())) lost = true;
    if (want && (!sBgPanelCount || lost) && sFrame % 300 == 0) { BgFindPanels(); sBgApplied = false; }
    if (want && (!sBgApplied || sBgTitleShown != gBF.bgTitle)) { BgApply(true); sBgTitleShown = gBF.bgTitle; }
    else if (!want && sBgApplied) { BgApply(false); BFLog(BG_LOG, "off: the room's own picture is back"); }
}

static void BgDebug(char *buf, size_t size) {
    snprintf(buf, size, "alley background: on=%d size=%dx%d panels=%d titles=%d applied=%d fails=%d | game pin picture: %s (%d px)",
             gBF.bgImage ? 1 : 0, sBgW, sBgH, sBgPanels, sBgTitles, sBgApplied ? 1 : 0, sBgFails, sGamePinWhy, sGamePinSize);
}

// ---- the sweeper's banner stays in front of the bar (everywhere, looks only) ----
// After 1.6.8 put the banner in front of every part of the bar (as the scene data has it), a device still showed the
// bar's frame over both ends of it: blue and letters cut by the same straight lines, at the same place as before.
// Nothing in the scene's geometry, masks, materials or cameras explains it, and the bar (opaque) is drawn before the
// banner (world-space UI), so it can only hide it through the depth test. So while the sweeper is down in front of
// the pins (the banner less than 0.30 m above the lane; nothing is in front of it then), the banner's images draw
// without the depth test: a copy of the UI material with unity_GUIZTestMode = Always (8). Raised, they go back to
// the game's own material, so the banner can't show through anything above.
static bool RoOnLane();                          // obstacles on the lane (Ramps & obstacles, below)
static Ref sTopMat;
static Ref sTopImg[6];
static int sTopCount = 0, sTopOn = -1, sTopSets = 0;

static void BannerTopFind(void *logo, void *bar) {
    sTopCount = 0;
    bool ok = false;
    void *tr = Alive(logo) && N.GO_getTransform ? (void *)Invoke(N.GO_getTransform, logo, nullptr, &ok) : nullptr;
    int n = ok && tr ? InvokeInt(X.tr_childCount, tr, nullptr, 0) : 0;
    for (int i = 0; i < n && i < 5; i++) {                   // Fan, H2H, Text
        void *ia[] = { &i };
        void *ch = (void *)Invoke(X.tr_child, tr, ia, &ok);
        void *go = ok && ch ? (void *)Invoke(X.comp_go, ch, nullptr, &ok) : nullptr;
        void *ga[] = { TypeOf(X.Image) };
        void *img = ok && go ? (void *)Invoke(X.go_getComponent, go, ga, &ok) : nullptr;
        if (ok && Alive(img)) sTopImg[sTopCount++].set(img);
    }
    if (Alive(bar)) sTopImg[sTopCount++].set(bar);
}

static void BannerTopTick() {
    if (!sSettled) return;
    // The sweeper's banner only moves around a throw (the sweep, the pinsetter after it): every frame then, and
    // for 10 s after; a few times a second the rest of the time.
    static int lastPlay = -100000;
    if (sLoc == LOC_THROWING || sLoc == LOC_ON_PINDECK) lastPlay = sFrame;
    if (sFrame - lastPlay > 600 && sFrame % 10 != 0) return;
    void *panel = sBannerPanel.get();
    if (!Alive(panel) || sBannerLogoOff < 0x10) return;
    ExtraResolve();
    if (!X.gr_setMat || !X.mat_ctor || !X.mat_setInt || !X.gr_defaultMat || !X.tr_getPos || !X.tr_child || !X.go_getComponent || !X.comp_go) return;
    bool ok = false;
    void *tr = (void *)Invoke(N.Comp_getTransform, panel, nullptr, &ok);
    Il2CppObject *pb = ok && tr ? Invoke(X.tr_getPos, tr, nullptr, &ok) : nullptr;
    if (!ok || !pb) return;
    float height = ((BFVec3 *)Unbox(pb))->z;                // world up is +Z
    // Not while there are obstacles on the lane: a barstool, its pin or a gate stands in front of the banner, and
    // without the depth test the banner was drawn over them (1.7.6; giving the obstacles a later render queue didn't
    // help). The bar's frame may then cut the banner's ends again, as before 1.6.9, in that mode only.
    int want = height < 0.30f && !RoOnLane() ? 1 : 0;
    if (want == sTopOn && sFrame % 120 != 0) return;
    if (!sTopCount || sFrame % 120 == 0) {
        void *logo = At<void *>(panel, sBannerLogoOff);
        void *bar = sBannerBarOff >= 0x10 ? At<void *>(panel, sBannerBarOff) : nullptr;
        BannerTopFind(logo, bar);
    }
    void *mat = sTopMat.get();
    if (want && !Alive(mat)) {
        void *base = (void *)Invoke(X.gr_defaultMat, nullptr, nullptr, &ok);
        Il2CppObject *m = ok && base ? NewObject(X.Material) : nullptr;
        void *ma[] = { base };
        ok = false;
        if (m) Invoke(X.mat_ctor, m, ma, &ok);
        if (!ok) return;
        int always = 8;                                       // CompareFunction.Always
        void *sa[] = { NewString("unity_GUIZTestMode"), &always };
        Invoke(X.mat_setInt, m, sa);
        DontUnload(m);
        sTopMat.set(m);
        mat = m;
    }
    for (int i = 0; i < sTopCount; i++) {
        void *img = sTopImg[i].get();
        if (!Alive(img)) continue;
        void *cur = X.gr_getMat ? (void *)Invoke(X.gr_getMat, img, nullptr) : nullptr;
        bool isTop = cur && cur == mat;
        if (want && !isTop) { void *a[] = { mat }; Invoke(X.gr_setMat, img, a); sTopSets++; }
        else if (!want && isTop) { void *a[] = { nullptr }; Invoke(X.gr_setMat, img, a); sTopSets++; }
    }
    sTopOn = want;
}

#define PP_LOG "pin physics: %s"
// ---- realistic pin physics (Practice) ----
// What the game has (1.907, scene level1 + code; see VERIFIED_NOTES 5f and tools/dev/pinlab): the pins on the lane are
// PinsPhys/PinUnity1..10 (InventaryData.kegels), each with seven colliders (five convex hulls, two capsules) whose
// physics materials "Pin" / "PinButtom" have friction 0.5 dynamic / 0.3 static, combined by Multiply (Unity's
// PhysicsMaterialCombine 1) with whatever they touch: pin on pin 0.25, pin on deck 0.30, pin on ball 0.15.
// InventaryData.ResetRigidBody rebuilds every pin's Rigidbody at each rack (DestroyImmediate + AddComponent, then
// maxDepenetrationVelocity and maxAngularVelocity 100000); the colliders and their materials stay.
// A PhysX 4.1 model of exactly that setup (tools/dev/pinlab), run through the US Bowling Congress's Bowlscore test
// (23 offsets x 11 entry angles, 1,012 shots), strikes 46.5% (+-3.1) of the time; real pins strike 41.9-44.3%. With
// the pins' material friction at 0.40 it strikes 44.0%, and with 0.25 plus the double physics rate also 44.0%; 0.25
// at the game's own rate gives 38.4% (fewer strikes than real pins). Entry angle makes little difference either way.
// (1.7.0-1.7.4 used 0.25 at any rate: that model combined the materials by Minimum, which was wrong, and put the game
// at 25%. Rerun with Multiply in 1.7.5; VERIFIED_NOTES 5f.)
// So, while it's on: every lane pin collider's material (Collider.material, a per-collider copy) gets the chosen
// friction (static and dynamic), and the ball uses continuous collision. Off, outside Practice or on a new scene, the
// materials get their own values back. It also counts first balls (from a full rack) with it on and off, and logs each.
static float PinFricRecommended() { return gBF.pinRate2x ? 0.25f : 0.40f; }
static const int kPPMax = 96;
static Ref sPPMat[kPPMax];                    // the pin colliders' materials (per-collider copies)
static float sPPSf0[kPPMax], sPPDf0[kPPMax];   // their own frictions
static int sPPCount = 0, sPPSets = 0, sPPFails = 0;
static bool sPPApplied = false;
static Il2CppClass *sPPMatClass = nullptr, *sPPColClass = nullptr;
static const MethodInfo *sPPGetDf = nullptr, *sPPSetDf = nullptr, *sPPGetSf = nullptr, *sPPSetSf = nullptr, *sPPColMat = nullptr;
static bool sPPTried = false, sThrowSeen = false;
static bool sRateOn = false;                   // (the double physics rate, below)
struct PPStats { int balls, strikes, pins, leaves[10]; };
static PPStats sPPStats[3];                   // [0] the game's own pins, [1] realistic, [2] realistic + double rate

static float PinFriction() { return gBF.pinFric >= 0.05f && gBF.pinFric <= 1.0f ? gBF.pinFric : PinFricRecommended(); }

static bool PPResolve() {
    if (sPPTried) return sPPSetDf && sPPSetSf && sPPColMat;
    sPPTried = true;
    ExtraResolve();
    sPPMatClass = FindClass("UnityEngine", "PhysicsMaterial");
    sPPColClass = FindClass("UnityEngine", "Collider");
    sPPGetDf = XM(sPPMatClass, "get_dynamicFriction", 0);
    sPPSetDf = XM(sPPMatClass, "set_dynamicFriction", 1, "System.Single");
    sPPGetSf = XM(sPPMatClass, "get_staticFriction", 0);
    sPPSetSf = XM(sPPMatClass, "set_staticFriction", 1, "System.Single");
    sPPColMat = XM(sPPColClass, "get_material", 0);
    return sPPSetDf && sPPSetSf && sPPColMat;
}

static float PPFloat(const MethodInfo *m, void *obj, float def) {
    bool ok = false;
    Il2CppObject *b = m ? Invoke(m, obj, nullptr, &ok) : nullptr;
    return ok && b ? *(float *)Unbox(b) : def;
}

// Every collider under the lane pins (the pin GameObject and two levels of children), and its material.
static void PPCollect(void *tr, int depth) {
    if (!tr || depth > 2 || sPPCount >= kPPMax) return;
    bool ok = false;
    void *go = (void *)Invoke(X.comp_go, tr, nullptr, &ok);
    void *ga[] = { TypeOf(sPPColClass) };
    void *col = ok && go ? (void *)Invoke(X.go_getComponent, go, ga, &ok) : nullptr;
    if (ok && Alive(col)) {
        void *mat = (void *)Invoke(sPPColMat, col, nullptr, &ok);   // (makes this collider's own copy, once)
        if (ok && Alive(mat)) {
            sPPSf0[sPPCount] = PPFloat(sPPGetSf, mat, 0.3f);
            sPPDf0[sPPCount] = PPFloat(sPPGetDf, mat, 0.5f);
            sPPMat[sPPCount++].set(mat);
        }
    }
    int n = InvokeInt(X.tr_childCount, tr, nullptr, 0);
    for (int i = 0; i < n && i < 16; i++) {
        void *ia[] = { &i };
        void *ch = (void *)Invoke(X.tr_child, tr, ia, &ok);
        if (ok && ch) PPCollect(ch, depth + 1);
    }
}

static void PPSet(int i, float sf, float df) {
    void *mat = sPPMat[i].get();
    if (!Alive(mat)) { sPPFails++; return; }
    void *a[] = { &sf }, *b[] = { &df };
    bool ok1 = false, ok2 = false;
    Invoke(sPPSetSf, mat, a, &ok1);
    Invoke(sPPSetDf, mat, b, &ok2);
    if (ok1 && ok2) sPPSets++; else sPPFails++;
}

static void PPRestore() {
    for (int i = 0; i < sPPCount; i++) PPSet(i, sPPSf0[i], sPPDf0[i]);
    sPPApplied = false;
}

static void PinPhysTick() {
    if (!sSettled) return;
    // (a shot replay is still Practice: gBFStatus.offline is false while LOC_REPLAYER is up)
    bool want = gBF.pinPhys && (gBFStatus.offline || (sMode == MODE_FUN && sLoc == LOC_REPLAYER));
    // a real throw (the ball leaves the hand faster than 1 m/s; picking a ball up passes LOC_THROWING too)
    if (sLoc == LOC_THROWING && !sThrowSeen && N.RB_getVel) {
        void *rb = BallBody();
        bool ok = false;
        Il2CppObject *bv = rb ? Invoke(N.RB_getVel, rb, nullptr, &ok) : nullptr;
        if (ok && bv) { BFVec3 v = *(BFVec3 *)Unbox(bv); if (v.x * v.x + v.y * v.y + v.z * v.z > 1.0f) sThrowSeen = true; }
    }
    if (sFrame % 30 != 0) return;
    if (!want && !sPPApplied) return;
    if (!PPResolve() || !X.tr_child || !X.go_getComponent || !X.comp_go) return;
    if (sPPCount && !Alive(sPPMat[0].get())) { sPPCount = 0; sPPApplied = false; }   // a new scene: find them again
    if (!want) { PPRestore(); BFLog(PP_LOG, "off: the game's own pin friction is back"); return; }
    if (!sPPCount) {
        Il2CppArray *k = TurnKegels();
        for (size_t i = 0; k && i < Len(k); i++) {
            void *go = Elem(k, i);
            bool ok = false;
            void *tr = Alive(go) ? (void *)Invoke(N.GO_getTransform, go, nullptr, &ok) : nullptr;
            if (ok && tr) PPCollect(tr, 0);
        }
        if (!sPPCount) return;
        char msg[160];
        snprintf(msg, sizeof(msg), "found %d pin colliders (their own friction %.2f static / %.2f dynamic)", sPPCount, sPPSf0[0], sPPDf0[0]);
        BFLog(PP_LOG, (const char *)msg);
    }
    float f = PinFriction();
    for (int i = 0; i < sPPCount; i++) {                 // set, and put back if anything changed it
        void *mat = sPPMat[i].get();
        if (!Alive(mat)) continue;
        if (!sPPApplied || fabsf(PPFloat(sPPGetDf, mat, f) - f) > 0.001f || fabsf(PPFloat(sPPGetSf, mat, f) - f) > 0.001f) PPSet(i, f, f);
    }
    if (!sPPApplied) {
        char msg[96];
        snprintf(msg, sizeof(msg), "on: pin friction %.2f", f);
        BFLog(PP_LOG, (const char *)msg);
    }
    sPPApplied = true;
}

static void PinPhysRack(int knocked, bool fullRack, unsigned leave) {
    if (!sThrowSeen) return;                            // a rack without a throw (picking up a ball, spare mode...)
    sThrowSeen = false;
    char pins[40] = "";
    for (int i = 0; i < 10; i++)
        if (leave >> i & 1) snprintf(pins + strlen(pins), sizeof(pins) - strlen(pins), "%s%d", pins[0] ? "-" : "", i + 1);
    char msg[160];
    if (!fullRack) {
        snprintf(msg, sizeof(msg), "second ball: %d down%s%s (%s)", knocked, pins[0] ? ", left " : ", all down", pins, sPPApplied ? "realistic" : "game's own");
        BFLog(PP_LOG, (const char *)msg);
        return;
    }
    PPStats &s = sPPStats[sPPApplied ? (sRateOn ? 2 : 1) : 0];
    s.balls++;
    s.pins += knocked;
    if (knocked >= 10) s.strikes++;
    else if (knocked == 9) for (int i = 0; i < 10; i++) if (leave >> i & 1) s.leaves[i]++;
    snprintf(msg, sizeof(msg), "first ball: %s%s%s (%s, friction %.2f)", knocked >= 10 ? "strike" : "", knocked >= 10 ? "" : "left ", knocked >= 10 ? "" : pins,
             sPPApplied ? (sRateOn ? "realistic, double rate" : "realistic") : "game's own", sPPApplied ? PinFriction() : sPPCount ? sPPDf0[0] : 0.5f);
    BFLog(PP_LOG, (const char *)msg);
}

// ---- double physics rate (Practice, experimental) ----
// What the engine has (Unity 6000.0.67f1, read from libunity.so and UnityFramework; the same on both): the setter of
// Time.fixedDeltaTime is stripped (managed and native), but the native getter survives. It calls the TimeManager getter
// (its first BL) and reads the step as a rational: count (int64, +0x50) x denominator (u32, +0x5c) / numerator (u32,
// +0x58) = 1058399 / 141120000 s = 7.5 ms. The TimeManager's own sync (a virtual method) copies those 16 bytes to +0x70
// and stores 1/step as a float at +0x84. BowlingPlus writes the halved count to +0x50 and +0x70 and 2/step to +0x84 (what
// that sync would write for half the step), only after checking all of them hold exactly the expected values and the
// game's own getter agrees; it reads the getter back afterwards, and puts the old values back when it's off, outside
// Practice, or on a new scene. Safety: during every throw the ball's measured speed (how far it moves per real second)
// is compared with its own velocity; if physics runs fast or slow (ratio outside 0.8..1.25) twice in a row, it undoes the
// change and stays off until the game restarts. In the PhysX model (PIN_PHYSICS_STUDY.md): Bowlscore 37.5% -> 40.5%,
// pocket throws 37% -> 46% strikes, entry angle matters more, the 10 pin still the most common single-pin leave.
typedef void *(*BFTimeMgrFn)();
static uint8_t *sTM = nullptr;
static bool sRateTried = false, sRateBroken = false, sRateLastThrow = false;
static int64_t sRateCount0 = 0;
static float sRateInv0 = 0;
static const char *sRateWhy = "off";
static const MethodInfo *sRateGetDt = nullptr;
static int sRateChecks = 0, sRateBad = 0;
static float sRateRatio = 0, sRateRatioOff = 0;

static float RateManagedStep() {
    if (!sRateGetDt) sRateGetDt = XM(FindClass("UnityEngine", "Time"), "get_fixedDeltaTime", 0);
    return PPFloat(sRateGetDt, nullptr, -1.0f);
}

// In the native step getter's code: the first BL (the TimeManager getter), if the step is read right after it
// (ldr x?, [x0, #0x50] and ldr w?, [x0, #0x58]) as in both builds. Returns the BL's target, or null and why.
static const uint8_t *RateFindGetter(const uint32_t *code, const char **why) {
    for (int i = 0; i < 6; i++) {
        uint32_t ins = code[i];
        if ((ins & 0xFC000000u) != 0x94000000u) continue;
        bool r50 = false, r58 = false;
        for (int k = i + 1; k < i + 6; k++) {
            uint32_t c = code[k];
            if ((c & 0xFFFFFFE0u) == (0xF9400000u | (0x50u / 8) << 10)) r50 = true;
            if ((c & 0xFFFFFFE0u) == (0xB9400000u | (0x58u / 4) << 10)) r58 = true;
        }
        if (!r50 || !r58) { *why = "the step getter isn't the expected code"; return nullptr; }
        int32_t imm = (int32_t)(ins << 6) >> 6;
        return (const uint8_t *)(code + i) + (intptr_t)imm * 4;
    }
    *why = "the step getter has no call";
    return nullptr;
}

static uint8_t *RateTimeManager() {
    if (sTM || sRateTried) return sTM;
    sRateTried = true;
    typedef void *(*ResolveFn)(const char *);
    ResolveFn resolve = (ResolveFn)Api("il2cpp_resolve_icall");
    if (!resolve) { sRateWhy = "no il2cpp_resolve_icall"; return nullptr; }
    const uint32_t *code = (const uint32_t *)resolve("UnityEngine.Time::get_fixedDeltaTime");
    if (!code) code = (const uint32_t *)resolve("UnityEngine.Time::get_fixedDeltaTime()");
    if (!code) { sRateWhy = "no native step getter"; return nullptr; }
    const uint8_t *fn = RateFindGetter(code, &sRateWhy);
    if (!fn) return nullptr;
    sTM = (uint8_t *)((BFTimeMgrFn)fn)();
    if (!sTM) sRateWhy = "no TimeManager";
    return sTM;
}

static double RateStepAt(const uint8_t *tm, int off) {           // a rational at tm+off, in seconds
    int64_t count = *(const int64_t *)(tm + off);
    uint32_t num = *(const uint32_t *)(tm + off + 8), den = *(const uint32_t *)(tm + off + 12);
    return num ? (double)count * den / num : 0.0;
}

static bool RateApply(bool on) {
    uint8_t *tm = RateTimeManager();
    if (!tm) return false;
    if (on) {
        double dt = RateStepAt(tm, 0x50);
        float managed = RateManagedStep();
        bool same = *(int64_t *)(tm + 0x70) == *(int64_t *)(tm + 0x50) && *(uint64_t *)(tm + 0x78) == *(uint64_t *)(tm + 0x58);
        float inv = *(float *)(tm + 0x84);
        if (dt < 0.002 || dt > 0.05 || fabs(managed - dt) > 1e-5 || !same || fabsf(inv - (float)(1.0 / dt)) > 0.01f * (float)(1.0 / dt)) {
            sRateWhy = "the engine's step isn't laid out as expected (left alone)";
            return false;
        }
        sRateCount0 = *(int64_t *)(tm + 0x50);
        sRateInv0 = inv;
        int64_t half = (sRateCount0 + 1) / 2;
        *(int64_t *)(tm + 0x50) = half;
        *(int64_t *)(tm + 0x70) = half;
        *(float *)(tm + 0x84) = (float)(1.0 / RateStepAt(tm, 0x50));
        float now = RateManagedStep();
        if (fabs(now - dt / 2) > 1e-5) {                            // the game doesn't see it: put it back
            *(int64_t *)(tm + 0x50) = sRateCount0;
            *(int64_t *)(tm + 0x70) = sRateCount0;
            *(float *)(tm + 0x84) = sRateInv0;
            sRateWhy = "the game didn't see the new step (put back)";
            return false;
        }
        sRateOn = true;
        sRateWhy = "on";
        char msg[120];
        snprintf(msg, sizeof(msg), "double physics rate on: step %.3f ms -> %.3f ms", dt * 1000, now * 1000.0);
        BFLog(PP_LOG, (const char *)msg);
        return true;
    }
    if (!sRateOn) return true;
    *(int64_t *)(tm + 0x50) = sRateCount0;
    *(int64_t *)(tm + 0x70) = sRateCount0;
    *(float *)(tm + 0x84) = sRateInv0;
    sRateOn = false;
    if (!sRateBroken) sRateWhy = "off";
    char msg[96];
    snprintf(msg, sizeof(msg), "double physics rate off: step back to %.3f ms", RateManagedStep() * 1000.0);
    BFLog(PP_LOG, (const char *)msg);
    return true;
}

// During a throw: does the ball move as fast as its velocity says? (physics time = real time)
static double sSpdT0 = -1, sSpdY0 = 0, sSpdVSum = 0;
static int sSpdN = 0;
static bool sSpdDone = false;
static void RateSpeedCheck() {
    if (sLoc != LOC_THROWING) { sSpdT0 = -1; sSpdDone = false; return; }
    sRateLastThrow = sRateOn;                       // the rate this throw (and so its replay) is recorded at
    if (sSpdDone || !N.RB_getVel) return;
    void *rb = BallBody();
    bool ok = false;
    Il2CppObject *bv = rb ? Invoke(N.RB_getVel, rb, nullptr, &ok) : nullptr;
    if (!ok || !bv) return;
    BFVec3 v = *(BFVec3 *)Unbox(bv);
    void *tr = Invoke(N.Comp_getTransform, rb, nullptr, &ok);
    Il2CppObject *pb = ok && tr && X.tr_getPos ? Invoke(X.tr_getPos, tr, nullptr, &ok) : nullptr;
    if (!ok || !pb) return;
    float y = ((BFVec3 *)Unbox(pb))->y;
    double t = PinNow();
    if (v.y < 3.0f || y > 16.5f) { if (sSpdT0 >= 0 && v.y < 3.0f) sSpdT0 = -1; return; }   // rolling down the lane, before the pins
    if (sSpdT0 < 0) { sSpdT0 = t; sSpdY0 = y; sSpdVSum = 0; sSpdN = 0; return; }
    sSpdVSum += v.y;
    sSpdN++;
    if (t - sSpdT0 < 0.3 || sSpdN < 8) return;
    float ratio = (float)(((y - sSpdY0) / (t - sSpdT0)) / (sSpdVSum / sSpdN));
    sSpdDone = true;
    char msg[120];
    if (!sRateOn) { sRateRatioOff = ratio; snprintf(msg, sizeof(msg), "speed check (normal rate): ball moved at %.2f x its velocity", ratio); BFLog(PP_LOG, (const char *)msg); return; }
    sRateRatio = ratio;
    sRateChecks++;
    bool bad = ratio < 0.8f || ratio > 1.25f;
    sRateBad = bad ? sRateBad + 1 : 0;
    snprintf(msg, sizeof(msg), "speed check (double rate): ball moved at %.2f x its velocity%s", ratio, bad ? " - out of range" : "");
    BFLog(PP_LOG, (const char *)msg);
    if (sRateBad >= 2) {
        sRateBroken = true;
        sRateWhy = "switched itself off: physics ran at the wrong speed";
        RateApply(false);
    }
}

static void RateTick() {
    if (!sSettled) return;
    RateSpeedCheck();
    if (sFrame % 30 != 0) return;
    // A replay plays one recorded frame per physics step, so it runs at the rate its throw was recorded at (1.7.1 put
    // the normal rate back on the replay screen, which played double-rate throws at half speed).
    bool replay = sMode == MODE_FUN && sLoc == LOC_REPLAYER;
    bool want = gBF.pinPhys && gBF.pinRate2x && !sRateBroken && (replay ? sRateLastThrow : gBFStatus.offline);
    if (want && !sRateOn) RateApply(true);
    else if (!want && sRateOn) RateApply(false);
    else if (sRateOn && sTM && *(int64_t *)(sTM + 0x50) != (sRateCount0 + 1) / 2) {   // something put the step back
        sRateOn = false;
        BFLog(PP_LOG, "the engine's step changed by itself: double rate will be applied again");
    }
}

static void RateDebug(char *buf, size_t size) {
    snprintf(buf, size, "physics rate: want=%d on=%d step=%.3f ms (game %.3f) | %s | speed checks %d, last %.2f (normal rate %.2f)",
             gBF.pinRate2x ? 1 : 0, sRateOn ? 1 : 0, RateManagedStep() * 1000.0f, sRateCount0 ? sRateCount0 * 1000.0 / 141120000.0 : 7.5,
             sRateWhy, sRateChecks, sRateRatio, sRateRatioOff);
}

// ---- the game's own settings, for the game modes ----
// What the game has (1.907): GameParams.GetSetting(type) reads the current mode's GameSettings (GameParams._allSettings,
// a Dictionary<GameModes, GameSettings>; mode NONE (4) reads another mode). GameParams.SetSetting saves to disk
// (GameSettings.SaveState); GameSettings.SetSetting on the mode's own object changes memory only. SettingType:
// G_SOUNDS 0, OFF_CROSSOVER 1, CHANGE_OIL 2, CHANGE_LANE 3, SHOW_OIL_PATTERN 4, LIFT_BUMPERS 5, FRAME_COUNT 6 ...
// OilMapGenerator.IsActive = GetSetting(SHOW_OIL_PATTERN) > 0 && player level > 2, and ReDrawOil only shows the oil when
// it's active, so with that setting at 0 in memory the game never puts the oil on the lane.
static const MethodInfo *sGsGet = nullptr, *sGsSetMem = nullptr, *sGsSetSaved = nullptr, *sGsItem = nullptr;
static Il2CppClass *sGsParams = nullptr;
static void *GameSettingsNow() {
    if (!sGsParams) sGsParams = FindClass("", "GameParams");
    if (!sGsParams) return nullptr;
    void *dict = nullptr;
    static FieldInfo *all = nullptr;
    if (!all) all = StaticField(sGsParams, "_allSettings");
    if (!all) return nullptr;
    StaticRead(all, &dict);
    if (!dict) return nullptr;
    if (!sGsItem) sGsItem = XM(ClassOf(dict), "get_Item", 1);
    int mode = sMode;
    void *a[] = { &mode };
    bool ok = false;
    void *gs = sGsItem ? (void *)Invoke(sGsItem, dict, a, &ok) : nullptr;
    if (!ok || !gs) return nullptr;
    if (!sGsGet) {
        sGsGet = XM(ClassOf(gs), "GetSetting", 1);
        sGsSetMem = XM(ClassOf(gs), "SetSetting", 2);
        sGsSetSaved = XM(sGsParams, "SetSetting", 2);
    }
    return gs;
}
static int GameSettingGet(int type) {
    void *gs = GameSettingsNow();
    void *a[] = { &type };
    return gs && sGsGet ? InvokeInt(sGsGet, gs, a, -1) : -1;
}
static bool GameSettingSet(int type, int value, bool save) {   // save: through GameParams (as the game's own menu does)
    void *gs = GameSettingsNow();
    if (!gs) return false;
    void *a[] = { &type, &value };
    bool ok = false;
    if (save && sGsSetSaved) Invoke(sGsSetSaved, nullptr, a, &ok);
    else if (sGsSetMem) Invoke(sGsSetMem, gs, a, &ok);
    return ok;
}

#define NT_LOG "9-pin no-tap: %s"
// ---- game mode: 9-pin no-tap (Practice) ----
// What the game has (1.907, RunPsycsTest's update, constructor values): after a throw, once every pin is slower than
// sleepVelocity (0.1 m/s) or asleep, it sets `end` and counts `_curTimeout` down from `_timeout` (1.5 s), then calls
// endThrought, which reads each pin's position and up direction, builds the standing list and scores the throw
// (InfoScreenManager.ProcessThrow); `_globalTimeout` (3.5 s) ends it anyway if the pins never settle.
// No-tap: on a ball from a full rack, as soon as `end` is set with exactly one pin standing, BowlingPlus pushes that pin
// back toward the pit (it slides and tips over) well inside the 1.5 s, so the game counts 10 and scores its own strike.
// If it's somehow still up with 0.4 s to go, it's put under the deck, where the game keeps the pins that are down.
static int sNtEndOff = -2, sNtCurOff = -2;
static bool sNtThrow = false, sNtFull = false, sNtHandled = false;
static int sNtPin = -1, sNtKnocks = 0, sNtFallbacks = 0;

static bool NtPinStanding(int i, void *go) {
    float lean = TurnPinLean(i);
    if (lean < 0 || lean > 20.0f) return false;
    bool ok = false;
    void *tr = (void *)Invoke(N.GO_getTransform, go, nullptr, &ok);
    Il2CppObject *pb = ok && tr && X.tr_getPos ? Invoke(X.tr_getPos, tr, nullptr, &ok) : nullptr;
    if (!ok || !pb) return false;
    BFVec3 p = *(BFVec3 *)Unbox(pb);
    return p.z > -0.05f && p.z < 0.1f && p.y < 19.2f && p.y > 17.5f;   // upright, on the deck
}

static void NoTapTick() {
    bool want = gBF.noTap9 && gBFStatus.offline && sSettled && sTurnKeep;
    if (!want) { sNtThrow = false; return; }
    void *rpt = sRPT.get();
    if (!rpt || !N.RB_setVel) return;
    if (sNtEndOff == -2) {
        char tn[64];
        Il2CppClass *k = ClassOf(rpt);
        sNtEndOff = FieldTypeName(k, "end", tn, sizeof(tn)) && !strcmp(tn, "System.Boolean") ? FieldOffset(k, "end") : -1;
        sNtCurOff = FieldTypeName(k, "_curTimeout", tn, sizeof(tn)) && !strcmp(tn, "System.Single") ? FieldOffset(k, "_curTimeout") : -1;
    }
    if (sNtEndOff < 0 || sNtCurOff < 0) return;
    if (sLoc == LOC_THROWING && !sNtThrow) {             // a throw: was the rack before it full?
        bool full = sTurnCount == 10;
        for (int i = 0; i < sTurnCount; i++) if (!sTurnHave[i] || !sTurnWasUp[i]) full = false;
        sNtThrow = true;
        sNtFull = full;
        sNtHandled = false;
        sNtPin = -1;
    }
    if (sLoc == LOC_START_POS || sLoc == LOC_BALL_RETURNER) sNtThrow = false;
    if (!sNtThrow || !sNtFull || !At<bool>(rpt, sNtEndOff)) return;
    Il2CppArray *kegs = TurnKegels();
    if (!kegs || Len(kegs) != 10) return;
    if (!sNtHandled) {
        sNtHandled = true;
        int standing = 0, which = -1;
        for (int i = 0; i < 10; i++) {
            void *go = Elem(kegs, i);
            if (Alive(go) && NtPinStanding(i, go)) { standing++; which = i; }
        }
        if (standing != 1) return;
        void *rb = GetComp(Elem(kegs, which), N.tRigidbody);
        if (!rb) return;
        BFVec3 push = { 0.0f, 1.3f, 0.0f };             // toward the pit: friction at the base tips it over
        void *a[] = { &push };
        Invoke(N.RB_setVel, rb, a);
        sNtPin = which;
        sNtKnocks++;
        char msg[96];
        snprintf(msg, sizeof(msg), "9 on the first ball: the %d pin goes over for the strike", which + 1);
        BFLog(NT_LOG, (const char *)msg);
        return;
    }
    if (sNtPin < 0) return;
    float left = At<float>(rpt, sNtCurOff);
    void *go = Elem(kegs, sNtPin);
    if (left < 0.4f && Alive(go) && NtPinStanding(sNtPin, go)) {   // still up: put it where the game keeps down pins
        bool ok = false;
        void *tr = (void *)Invoke(N.GO_getTransform, go, nullptr, &ok);
        Il2CppObject *pb = ok && tr && X.tr_getPos ? Invoke(X.tr_getPos, tr, nullptr, &ok) : nullptr;
        static const MethodInfo *setPos = XM(X.Transform, "set_position", 1, "UnityEngine.Vector3");
        if (ok && pb && setPos) {
            BFVec3 p = *(BFVec3 *)Unbox(pb);
            p.z = -200.0f;
            void *a[] = { &p };
            Invoke(setPos, tr, a);
            sNtFallbacks++;
            BFLog(NT_LOG, "the pin stayed up: put it down");
        }
        sNtPin = -1;
    }
}

static void NoTapDebug(char *buf, size_t size) {
    snprintf(buf, size, "9-pin no-tap: on=%d fields=%d/%d knocked over=%d put down=%d", gBF.noTap9 ? 1 : 0, sNtEndOff, sNtCurOff, sNtKnocks, sNtFallbacks);
}

static void PinPhysStatus(char *buf, size_t size) {
    char part[3][120];
    for (int k = 0; k < 3; k++) {
        const PPStats &s = sPPStats[k];
        if (!s.balls) snprintf(part[k], sizeof(part[k]), "no first balls yet");
        else snprintf(part[k], sizeof(part[k]), "%d first ball%s, %d strike%s (%.0f%%), %.1f pins", s.balls, s.balls == 1 ? "" : "s",
                      s.strikes, s.strikes == 1 ? "" : "s", 100.0 * s.strikes / s.balls, (double)s.pins / s.balls);
    }
    snprintf(buf, size, "Realistic: %s\nRealistic + double rate: %s\nGame's own: %s%s%s", part[1], part[2], part[0],
             sRateBroken ? "\nDouble rate: " : "", sRateBroken ? sRateWhy : "");
}

static void PinPhysDebug(char *buf, size_t size) {
    int topPin = -1, topN = 0;
    for (int i = 0; i < 10; i++) if (sPPStats[1].leaves[i] > topN) { topN = sPPStats[1].leaves[i]; topPin = i + 1; }
    snprintf(buf, size, "pin physics: on=%d friction=%.2f (own %.2f/%.2f) colliders=%d applied=%d sets=%d fails=%d | first balls realistic %d/%d strikes %d pins (top leave %d x%d) | own %d/%d strikes %d pins",
             gBF.pinPhys ? 1 : 0, PinFriction(), sPPCount ? sPPSf0[0] : -1.0f, sPPCount ? sPPDf0[0] : -1.0f, sPPCount, sPPApplied ? 1 : 0, sPPSets, sPPFails,
             sPPStats[1].strikes, sPPStats[1].balls, sPPStats[1].pins, topPin, topN, sPPStats[0].strikes, sPPStats[0].balls, sPPStats[0].pins);
    size_t used = strlen(buf);
    if (used + 1 < size) snprintf(buf + used, size - used, " | double rate %d/%d strikes %d pins", sPPStats[2].strikes, sPPStats[2].balls, sPPStats[2].pins);
}

Str BFPinPhysStatus(void) {                       // for the menu
    char buf[300];
    PinPhysStatus(buf, sizeof(buf));
    return Str(buf);
}

bool BFGamePinToFile(const Str &path) {           // the game's current pin picture (for the pin library), Unity's thread
    std::vector<uint8_t> png;
    if (!sSettled || !GamePinPNG(png)) return false;
    FILE *f = fopen(path.c_str(), "wb");
    if (!f) return false;
    bool ok = fwrite(png.data(), 1, png.size(), f) == png.size();
    fclose(f);
    return ok;
}

// ---- last resort, ball in your hand only: Pearl if its file can't be linked, BP if it has no skin ----
static void *LoadPearlFrom(void *bundle) {
    if (!Alive(bundle) || !N.AB_LoadAsset || !N.tTexture2D) return nullptr;
    void *a[] = { NewString(kPearlAsset), N.tTexture2D };
    void *t = Invoke(N.AB_LoadAsset, bundle, a);
    return Alive(t) ? t : nullptr;
}

static void *LoadPearlTexture() {
    Il2CppArray *bundles = FindAllLoaded(N.tAssetBundle);      // 1) bundle already open?
    for (size_t i = 0; i < Len(bundles); i++) {
        void *b = Elem(bundles, i);
        Str nm = NameOf(b);
        if (StrHas(nm, "fulltextures")) {
            void *t = LoadPearlFrom(b);
            if (t) return t;
        }
    }
    if (N.AB_LoadFromFile && N.AB_Unload) {                    // 2) open it, copy the texture, close it
        // iOS: <app>/Data/Raw/AssetBundles/...; Android: the same folder is assets/AssetBundles inside the APK,
        // which Unity reads through Application.streamingAssetsPath ("jar:file://<apk>!/assets")
        Str root = N.App_streaming ? Text(Invoke(N.App_streaming, nullptr, nullptr)) : Str();
        Str path = root + "/AssetBundles/balls/fulltextures";
        void *a[] = { NewString(path.c_str()) };
        void *b = Invoke(N.AB_LoadFromFile, nullptr, a);
        if (Alive(b)) {
            void *t = LoadPearlFrom(b);
            bool unloadEverything = false;
            void *u[] = { &unloadEverything };
            Invoke(N.AB_Unload, b, u);
            if (t) return t;
        }
    }
    Il2CppArray *texs = FindAllLoaded(N.tTexture2D);            // 3) already in memory?
    for (size_t i = 0; i < Len(texs); i++) {
        void *t = Elem(texs, i);
        if (NameOf(t) == kPearlTexName) return t;
    }
    return nullptr;
}

static void *PearlTexture() {
    void *t = sPearlTex ? Target(sPearlTex) : nullptr;
    if (Alive(t)) return t;
    if (sPearlTex) { Release(sPearlTex); sPearlTex = 0; }
    double now = BFNow();
    if (sPearlTries >= 5 || now < sPearlNextTry) return nullptr;
    sPearlTries++;
    sPearlNextTry = now + 4;
    t = LoadPearlTexture();
    if (t) { DontUnload(t); sPearlTex = Keep(t); BFLog("Match Up Pearl sheet loaded (last resort)"); }
    return t;
}

static void *BPTexture() {
    void *t = sBPTex ? Target(sBPTex) : nullptr;
    if (Alive(t)) return t;
    if (sBPTex) { Release(sBPTex); sBPTex = 0; }
    if (sBPTries >= 3 || !N.Texture2D || !N.T2D_ctor || !N.LoadImage || !N.Byte) return nullptr;
    sBPTries++;
    std::vector<uint8_t> png = BFMakeMatchUpBPTexturePNG(512);
    if (png.empty()) return nullptr;
    Il2CppObject *tex = NewObject(N.Texture2D);
    if (!tex) return nullptr;
    int w = 2, h = 2;
    bool ok = false;
    void *ca[] = { &w, &h };
    Invoke(N.T2D_ctor, tex, ca, &ok);
    if (!ok) return nullptr;
    Il2CppArray *bytes = NewArray(N.Byte, png.size());
    if (!bytes) return nullptr;
    memcpy(Data(bytes), png.data(), png.size());
    void *la[] = { tex, bytes };
    if (!InvokeBool(N.LoadImage, nullptr, la, false)) return nullptr;
    DontUnload(tex);
    sBPTex = Keep(tex);
    BFLog("Match Up BP look-alike skin created (last resort)");
    return tex;
}

static void *MaterialOf(void *go) {
    void *r = GetComp(go, N.tRenderer);
    return (r && N.R_getMaterial) ? (void *)Invoke(N.R_getMaterial, r, nullptr) : nullptr;
}

// Hands a texture to the ball's own LoadDLCContentTexture.textureLoaded(), the code the game
// runs when a skin finishes loading. switchId (0/1, -1 = keep) is the same "which half" flag.
static void ApplySkinIfNeeded(void *comp, void *tex, int switchId) {
    if (!Alive(comp) || !tex || N.ldt_toChange < 0 || !N.LDT_textureLoaded) return;
    Il2CppArray *targets = At<Il2CppArray *>(comp, N.ldt_toChange);
    if (!Len(targets)) return;
    void *mat0 = MaterialOf(Elem(targets, 0));
    if (!mat0) return;
    if (N.M_getMainTex && (void *)Invoke(N.M_getMainTex, mat0, nullptr) == tex) return;   // already showing it
    if (switchId >= 0 && N.ldt_objectID >= 0) At<int>(comp, N.ldt_objectID) = switchId;
    void *a[] = { tex };
    Invoke(N.LDT_textureLoaded, comp, a);
}

static Ref sHandComp[2];

static void InHandFallbackTick() {           // every frame, so a wrong skin never flashes
    if (!gBF.textureFix || !sSettled || sPearlFail == PF_WAITING) return;
    bool pearl = sCurSkin == SKIN_PEARL && !sPearlFixed && (sPearlFail == PF_NO_SHEET || sPearlFail == PF_LINK_FAILED);
    bool bp = sCurSkin == SKIN_BP && !sBPHasSkin;
    if (!pearl && !bp) return;
    void *tex = bp ? BPTexture() : PearlTexture();
    if (!tex) return;
    if (sFrame % 30 == 0 || !sHandComp[0].get()) {
        void *rpt = sRPT.get();
        if (!rpt) return;
        int offs[2] = { N.rpt_sphereRender, N.rpt_sphere };
        for (int i = 0; i < 2; i++)
            sHandComp[i].set(offs[i] >= 0 ? GetCompInChildren(At<void *>(rpt, offs[i]), N.tLoadDLCTex) : nullptr);
    }
    int sw = bp ? -1 : 0;   // Pearl = left half (texc 0); the BP look-alike has the same art on both halves
    void *first = sHandComp[0].get();
    if (first) ApplySkinIfNeeded(first, tex, sw);
    void *second = sHandComp[1].get();
    if (second && second != first) ApplySkinIfNeeded(second, tex, sw);
}

// ---------------------------------------------------------------------------
// Skip tutorial
// A fresh install makes you play the tutorial before you can log in. The game already has a
// complete skip (TutorialManager.SkipTutorial: marks it done, restarts the lane, goes to the
// top screen in normal play). We just show a button for it.
// Careful: IsInTutorial() only checks the tutorial's "active stage", and SkipTutorial() never
// clears that, so it keeps saying yes after a skip (v1.1.0's button got stuck on screen).
// The game's own "tutorial completed" flag is the reliable part.
// ---------------------------------------------------------------------------
static Ref sTutorial;
static Seek sTutorialSeek;
static bool sInTutorial = false, sSkipRequested = false, sSkipDone = false;

void BFRequestSkipTutorial(void) { sSkipRequested = true; }

// SkipTutorial() leaves its active stage behind. That stage then "finishes" on your first
// throw, and the game's normal end-of-stage cleanup restarts the lane, kicking you back to the
// main menu once. We do that cleanup right away, like HandleTutorialStageEnded does:
// unhook the stage's OnStageEnded and clear _activeStage (every handler null-checks it).
static void ClearTutorialStage(void *tm) {
    if (!tm || N.tm_activeStage < 0) return;
    void *stage = At<void *>(tm, N.tm_activeStage);
    if (!stage) return;
    int ended = FieldOffset(ClassOf(stage), "OnStageEnded");
    if (ended >= 0) At<void *>(stage, ended) = nullptr;   // storing null needs no GC write barrier
    At<void *>(tm, N.tm_activeStage) = nullptr;
    BFLog("tutorial: cleared the stage SkipTutorial left behind");
}

static void TutorialTick() {
    if (!N.Tutorial || !N.TM_IsInTutorial) return;
    if (!sSkipRequested && sFrame % 30 != 0) return;
    void *tm = sTutorial.get();
    if (!tm && !sSkipDone) { tm = SeekFirst(sTutorialSeek, N.tTutorial, 60, 600); sTutorial.set(tm); }
    bool in = sSettled && tm && !sSkipDone && InvokeBool(N.TM_IsInTutorial, tm, nullptr, false);
    if (in && N.CSM_TutorialDone && InvokeBool(N.CSM_TutorialDone, nullptr, nullptr, false)) in = false;
    if (sSkipRequested) {
        sSkipRequested = false;
        if (in && N.TM_SkipTutorial) {
            BFLog("skipping the tutorial (the game's own SkipTutorial)");
            Invoke(N.TM_SkipTutorial, tm, nullptr);
            ClearTutorialStage(tm);
        }
        sSkipDone = true;     // never show the button again this session
        in = false;
    }
    if (in != sInTutorial) {
        sInTutorial = in;
        BFMenuSetSkipTutorialVisible(in);
    }
}

// ---------------------------------------------------------------------------
// Don't get stuck connecting
// With some networks (seen with NextDNS DNS-over-HTTPS) the connection neither works nor cleanly
// fails. The loading screen only offers its gray "play offline" button once the connector gives up
// for good (LoadingWindow.HandleServerDisconnected checks Connector.WithoutReconnect); otherwise it
// keeps reconnecting forever. The startup wait for the privacy SDK (InitState.WaitGDRPCallback)
// has no time limit either. With no internet at all both fail fast, which is why that case works.
// So we add the time limits the game is missing:
//  - loading screen on "connecting" for 30 s straight -> show the game's own offline section
//    (SwitchToSection(_offlineSection)). If the connection comes through later, the game
//    switches sections itself.
//  - privacy SDK silent for 20 s while no privacy page is on screen -> mark the wait done, which
//    is what happens when the SDK can't reach its server.
// ---------------------------------------------------------------------------
static Seek sLoadingWndSeek;
static Ref sLoadingWnd;   // (sCoreLoop is declared before UpdateState, which uses it)
static double sGdprWaitSince = 0, sConnectingSince = 0;
static int sUnstuckCount = 0;

static bool GOActive(void *go) {
    return go && N.GO_activeInHierarchy && InvokeBool(N.GO_activeInHierarchy, go, nullptr, false);
}

static bool SectionActive(void *lw, int off) { return off >= 0 && GOActive(At<void *>(lw, off)); }

static void StuckTick() {
    if (!gBF.unstick || sFrame % 30 != 0) return;
    double now = BFNow();

    // 1) startup wait for the privacy SDK
    if (!sSettled && N.MonoCoreLoop && N.InitState && N.mcl_sm >= 0 && N.sm_state >= 0 && N.is_gdpr >= 0) {
        void *mcl = sCoreLoop.get();
        if (!mcl) { mcl = SeekFirst(sCoreLoopSeek, N.tMonoCoreLoop, 30, 600); sCoreLoop.set(mcl); }
        void *sm = mcl ? At<void *>(mcl, N.mcl_sm) : nullptr;
        void *state = sm ? At<void *>(sm, N.sm_state) : nullptr;
        bool waiting = state && ClassOf(state) == N.InitState && !At<bool>(state, N.is_gdpr);
        if (!waiting || BFPrivacyPageVisible()) sGdprWaitSince = 0;   // never cut short a page you're reading
        else if (!sGdprWaitSince) sGdprWaitSince = now;
        else if (now - sGdprWaitSince > 20) {
            At<bool>(state, N.is_gdpr) = true;
            sGdprWaitSince = 0;
            sUnstuckCount++;
            BFLog("loading: privacy SDK silent for 20 s, carrying on (like with no internet)");
        }
    }

    // 2) loading screen stuck on "connecting"
    if (!N.LoadingWindow || !N.LW_Switch || N.lw_offline < 0) return;
    void *lw = sLoadingWnd.get();
    if (!lw) { lw = SeekFirst(sLoadingWndSeek, N.tLoadingWindow, 60, 600); sLoadingWnd.set(lw); }
    bool stuck = lw && (SectionActive(lw, N.lw_conn) || SectionActive(lw, N.lw_noConn)) &&
                 !SectionActive(lw, N.lw_offline) && !SectionActive(lw, N.lw_login) && !SectionActive(lw, N.lw_online);
    if (!stuck) { sConnectingSince = 0; return; }
    if (!sConnectingSince) { sConnectingSince = now; return; }
    if (now - sConnectingSince < 30) return;
    void *a[] = { At<void *>(lw, N.lw_offline) };
    Invoke(N.LW_Switch, lw, a);
    sConnectingSince = 0;   // if it goes back to "connecting", wait another 30 s
    sUnstuckCount++;
    BFLog("loading: stuck connecting for 30 s, showing the game's offline button");
}

// ---------------------------------------------------------------------------
// Spinner watchdog
// The white loading circle (Processing) shows while the game waits for a server answer
// (e.g. PracticeOil.HandleApplyClicked -> Processing.Show -> PracticeManager.PlayPractice ->
// Connector.Sender). It has no time limit, so a request lost on a dead connection spins forever.
// After 30 s we hide it (Processing.Hide until its count is 0; Hide floors the count at 0, so a
// late answer can't break the next spinner). You're back on the screen you came from and can retry.
// ---------------------------------------------------------------------------
static FieldInfo *sProcInst;
static double sSpinnerSince = 0;
static int sSpinnerCount = 0;

static void SpinnerTick() {
    if (sFrame % 30 != 0 || !sSettled || !N.Processing || !N.Proc_Hide || N.proc_count < 0) return;
    void *p = ReadStaticObj(sProcInst, N.Processing, "_instance");
    sSpinnerCount = (p && Alive(p)) ? At<int>(p, N.proc_count) : 0;
    if (!gBF.unstick || sSpinnerCount <= 0) { sSpinnerSince = 0; return; }
    double now = BFNow();
    if (!sSpinnerSince) { sSpinnerSince = now; return; }
    if (now - sSpinnerSince < 30) return;
    int was = sSpinnerCount;
    for (int i = 0; i < 10 && At<int>(p, N.proc_count) > 0; i++) Invoke(N.Proc_Hide, p, nullptr);
    sSpinnerSince = 0;
    sUnstuckCount++;
    BFLog("spinner: no server answer for 30 s, hid it so you can try again (count was %d)", was);
}

// ---------------------------------------------------------------------------
// Diagnostics: write the loading/connection state to the log whenever it changes
// (core loop state, loading screen sections, Connector + ReconnectManager statics, the
// Photon peer's server and protocol, iOS reachability, which game windows are open).
// Connector/ReconnectManager are only read once the game itself is using them (loading
// window up, or startup past InitState): reading a class's statics runs its static setup.
// The game's own Logger is turned up to "All" for the first 2 minutes so its messages land
// in the captured console output.
// ---------------------------------------------------------------------------
static double sStartTime = 0;   // first engine tick (about when the game starts)
static Str sLastDiag, sLastWindows;
static FieldInfo *sCsState, *sCsConnecting, *sCsDoReconnect, *sCsDiscByServer, *sCsWithout, *sCsRedirect, *sCsPeer, *sCsRelays, *sCsClientApi, *sCsServerApi;
static FieldInfo *sRmState, *sRmCount, *sRmEnd, *sLgLevel, *sLgGlobal;
static int sLoggerOrig = -100;
static bool sLoggerRestored = false;

static int SInt(Il2CppClass *k, FieldInfo *&f, const char *name) {
    if (!k) return -99;
    if (!f) f = StaticField(k, name);
    int v = -99;
    if (f) StaticRead(f, &v);
    return v;
}
static int SBool(Il2CppClass *k, FieldInfo *&f, const char *name) {
    if (!k) return -1;
    if (!f) f = StaticField(k, name);
    uint8_t v = 0;
    if (!f) return -1;
    StaticRead(f, &v);
    return v ? 1 : 0;
}
static Str SStr(Il2CppClass *k, FieldInfo *&f, const char *name) {
    void *o = ReadStaticObj(f, k, name);
    return o ? Text(o) : Str("-");
}

static Str QueueStrings(void *q) {   // System.Collections.Generic.Queue<string>, read by field names
    if (!q) return "-";
    Il2CppClass *k = ClassOf(q);
    int arrOff = FieldOffset(k, "_array"), headOff = FieldOffset(k, "_head"), sizeOff = FieldOffset(k, "_size");
    if (arrOff < 0 || headOff < 0 || sizeOff < 0) return "?";
    Il2CppArray *arr = At<Il2CppArray *>(q, arrOff);
    int head = At<int>(q, headOff), size = At<int>(q, sizeOff);
    size_t len = Len(arr);
    if (!arr || size < 0 || len == 0 || (size_t)size > len || head < 0 || (size_t)head >= len) return "?";
    std::vector<Str> out;
    for (int i = 0; i < size && i < 8; i++) {
        void *s = ((void **)Data(arr))[((size_t)head + i) % len];
        out.push_back(s ? Text(s) : Str("?"));
    }
    return "[" + StrJoin(out, " ") + "]";
}

static void GameLoggerTick() {   // more game output for the first 2 minutes
    if (!N.GameLogger || sLoggerRestored) return;
    if (!sLgLevel) sLgLevel = StaticField(N.GameLogger, "CommonMaxLoggingLevel");
    if (!sLgLevel) return;
    static int levelOff = -2;
    void *global = ReadStaticObj(sLgGlobal, N.GameLogger, "Global");
    if (levelOff == -2) levelOff = FieldOffset(N.GameLogger, "_loggingLevel");
    if (sLoggerOrig == -100) {
        StaticRead(sLgLevel, &sLoggerOrig);
        BFLog("game logger: level was %d, set to 0 (All) for 2 minutes", sLoggerOrig);
    }
    int all = 0;
    if (BFNow() - sStartTime < 120) {
        StaticWrite(sLgLevel, &all);
        if (global && levelOff >= 0) At<int>(global, levelOff) = 0;
    } else {
        StaticWrite(sLgLevel, &sLoggerOrig);
        sLoggerRestored = true;
        BFLog("game logger: back to level %d", sLoggerOrig);
    }
}

static void DiagTick() {
    // twice a second while the game starts (the startup log); once the game is up, every 2 s is enough to log
    // a connection change
    if (sFrame % (sHealthy && !BFMenuVisible() ? 120 : 30) != 0) return;
    GameLoggerTick();
    // where startup is
    Str core = "-";
    bool pastInit = sSettled;
    void *mcl = sCoreLoop.get();
    if (!mcl) { mcl = SeekFirst(sCoreLoopSeek, N.tMonoCoreLoop, 30, 600); sCoreLoop.set(mcl); }
    void *sm = (mcl && N.mcl_sm >= 0) ? At<void *>(mcl, N.mcl_sm) : nullptr;
    void *state = (sm && N.sm_state >= 0) ? At<void *>(sm, N.sm_state) : nullptr;
    if (state) {
        core = ClassName(ClassOf(state));
        if (ClassOf(state) == N.InitState && N.is_gdpr >= 0) core += Fmt("(gdprDone=%d)", At<bool>(state, N.is_gdpr) ? 1 : 0);
        else pastInit = true;
    }
    void *lw = sLoadingWnd.get();
    if (!lw) { lw = SeekFirst(sLoadingWndSeek, N.tLoadingWindow, 60, 600); sLoadingWnd.set(lw); }
    Str load = "-";
    if (lw) {
        pastInit = true;
        load = Fmt("%c%c%c%c%c",
                SectionActive(lw, N.lw_noConn) ? 'N' : 'n', SectionActive(lw, N.lw_conn) ? 'C' : 'c', SectionActive(lw, N.lw_login) ? 'L' : 'l',
                SectionActive(lw, N.lw_online) ? 'O' : 'o', SectionActive(lw, N.lw_offline) ? 'F' : 'f');
    }
    Str conn = "(not started)";
    if (pastInit && N.Connector) {
        static const char *names[] = { "OFFLINE", "MASTER_CONNECTING", "MASTER_CONNECTED", "GAME_CONNECTING", "GAME_CONNECTED" };
        int st = SInt(N.Connector, sCsState, "_state");
        void *peer = ReadStaticObj(sCsPeer, N.Connector, "peer");
        Str server = "-";
        int proto = -1, v6 = -1;
        if (peer) {
            static int pbOff = -2;
            static const MethodInfo *isV6 = nullptr;
            if (pbOff == -2) pbOff = FieldOffset(ClassOf(peer), "peerBase");
            void *pb = pbOff >= 0 ? At<void *>(peer, pbOff) : nullptr;
            if (pb && !isV6) isV6 = FindMethod(ClassOf(pb), "get_IsIpv6", 0);
            if (pb && isV6) v6 = InvokeBool(isV6, pb, nullptr, false) ? 1 : 0;
            static const MethodInfo *addr = nullptr, *tp = nullptr;
            if (!addr) addr = FindMethod(ClassOf(peer), "get_ServerAddress", 0);
            if (!tp) tp = FindMethod(ClassOf(peer), "get_TransportProtocol", 0);
            if (addr) { void *sa = Invoke(addr, peer, nullptr); server = sa ? Text(sa) : Str("?"); }
            if (tp) proto = InvokeInt(tp, peer, nullptr, -1);
        }
        Str relays = QueueStrings(ReadStaticObj(sCsRelays, N.Connector, "_relays"));
        conn = Fmt("%s(%d) connecting=%d reconnect=%d discByServer=%d noReconnect=%d server=%s proto=%d ipv6=%d redirect=%s relays=%s api=%s/%s",
                st >= 0 && st <= 4 ? names[st] : "?", st, SBool(N.Connector, sCsConnecting, "_isConnecting"),
                SBool(N.Connector, sCsDoReconnect, "doReconnect"), SBool(N.Connector, sCsDiscByServer, "wasDiscByServer"),
                SBool(N.Connector, sCsWithout, "WithoutReconnect"), server, proto, v6, SStr(N.Connector, sCsRedirect, "redirectTo"), relays,
                SStr(N.Connector, sCsClientApi, "Client_API_Version"), SStr(N.Connector, sCsServerApi, "Server_API_Version"));
        if (N.Reconnect)
            conn += Fmt(" | reconnectMgr state=%d count=%d end=%d", SInt(N.Reconnect, sRmState, "reconnectState"),
                    SInt(N.Reconnect, sRmCount, "reconnectCount"), SInt(N.Reconnect, sRmEnd, "reconnectSequenceEnd"));
    }
    int reach = N.App_reach ? InvokeInt(N.App_reach, nullptr, nullptr, -1) : -1;   // 0 none, 1 cellular, 2 wifi
    Str diag = Fmt("core=%s | loading=%s | conn=%s | reach=%d | spinner=%d", core, load, conn, reach, sSpinnerCount);
    if (diag != sLastDiag) {
        sLastDiag = diag;
        BFLogEvent("game", diag);
    }
    // which game windows are open (every 2 s)
    if (sFrame % 120 == 0 && N.tFloatWnd) {
        std::vector<Str> names;
        Il2CppArray *all = FindAll(N.tFloatWnd);
        for (size_t i = 0; i < Len(all); i++) {
            void *w = Elem(all, i);
            if (Alive(w) && GOActive(GameObjectOf(w))) names.push_back(ClassName(ClassOf(w)));
        }
        std::sort(names.begin(), names.end());
        Str list = names.empty() ? Str("(none)") : StrJoin(names, ", ");
        if (list != sLastWindows) {
            sLastWindows = list;
            BFLogEvent("ui", "windows open: " + list);
        }
    }
}

// ---------------------------------------------------------------------------
// 120 FPS mode
// The game takes its frame rate from a table in Client.Core.Constants: on phones MENU_FRAME_RATE
// = 30 and GAME_FRAME_RATE = 60 (the PC / Facebook GameRoom build used FB_FRAME_RATE = 200). We
// set the phone values to 120, so the game applies 120 itself at every screen change, and we
// re-apply it if anything sets a lower rate. iOS only allows more than 60 Hz when Info.plist has
// CADisableMinimumFrameDurationOnPhone = YES, which the patched IPA sets.
// ---------------------------------------------------------------------------
static FieldInfo *sGameFpsF, *sMenuFpsF;
static int sOrigGameFps = -1, sOrigMenuFps = -1;
static bool sFpsApplied = false;



static void SetTargetFps(int v) {
    void *a[] = { &v };
    Invoke(N.App_setFps, nullptr, a);
}

// High frame rate mode's target: the screen's top refresh rate at its resolution (BP.java: 120, 144 Hz...), or 120
// if that isn't known or the screen is a 60 Hz one (the mode then just asks for more than it can show)
static int HighFps() {
    int hz = BFScreenMaxHz();
    return hz >= 90 && hz <= 240 ? hz : 120;
}

// While a BowlingPlus panel (the menu, the oil library, the editor...) is open, the lane behind it is dimmed
// and not being played, but the game would keep drawing it at 60 or 120 FPS. That load shares the phone's GPU
// with the panel's own scrolling, which then stutters. So while a panel is open the game is capped to the
// 30 FPS it already uses for its own menus, and put back the moment the panel closes.
static int sOverlayRestoreFps = -1;     // the rate to go back to; -1 = not capped right now
static bool sOverlayWas = false;

static void OverlayFpsTick() {
    if (!sSettled || !N.App_setFps || !N.App_getFps) return;
    bool ov = BFOverlayVisible();
    bool change = ov != sOverlayWas;
    if (!change && !(ov && sFrame % 30 == 0)) return;   // only act on a change, or re-check once in a while
    sOverlayWas = ov;
    int cur = InvokeInt(N.App_getFps, nullptr, nullptr, -1);
    if (ov) {
        if (cur > 30) {
            if (sOverlayRestoreFps < 0) sOverlayRestoreFps = cur;
            SetTargetFps(30);
            if (change) BFLog("panel open: game capped to 30 FPS (was %d)", cur);
        }
    } else if (sOverlayRestoreFps > 0) {
        int back = (gBF.fps120 && sFpsApplied) ? HighFps() : sOverlayRestoreFps;
        SetTargetFps(back);
        BFLog("panel closed: game back to %d FPS", back);
        sOverlayRestoreFps = -1;
    }
}

static void FpsTick() {
    OverlayFpsTick();
    if (!sSettled || sFrame % 30 != 0 || !N.Constants || !N.App_setFps) return;
    if (!sGameFpsF) sGameFpsF = StaticField(N.Constants, "GAME_FRAME_RATE");
    if (!sMenuFpsF) sMenuFpsF = StaticField(N.Constants, "MENU_FRAME_RATE");
    if (!sGameFpsF || !sMenuFpsF) return;
    if (gBF.fps120) {
        if (!sFpsApplied) {
            StaticRead(sGameFpsF, &sOrigGameFps);
            StaticRead(sMenuFpsF, &sOrigMenuFps);
            int v = HighFps();
            StaticWrite(sGameFpsF, &v);
            StaticWrite(sMenuFpsF, &v);
            sFpsApplied = true;
            BFLog("high frame rate: frame rate table menu %d / game %d -> %d", sOrigMenuFps, sOrigGameFps, v);
        }
        int hi = HighFps();
        if (sOverlayRestoreFps < 0 && InvokeInt(N.App_getFps, nullptr, nullptr, hi) != hi) SetTargetFps(hi);   // (not while a panel has it capped)
    } else if (sFpsApplied) {
        int game = sOrigGameFps > 0 ? sOrigGameFps : 60, menu = sOrigMenuFps > 0 ? sOrigMenuFps : 30;
        StaticWrite(sGameFpsF, &game);
        StaticWrite(sMenuFpsF, &menu);
        SetTargetFps(game);   // the game sets its own value again at the next screen change
        sFpsApplied = false;
        if (sOverlayRestoreFps >= 0) sOverlayRestoreFps = game;   // a panel has it capped: closing it restores the normal rate, not 120
        BFLog("high frame rate: off, frame rate table back to %d / %d", menu, game);
    }
}

Str BFFpsLine(void) {
    // iOS also needed CADisableMinimumFrameDurationOnPhone in Info.plist; Android has no such switch, but the
    // screen must offer a fast mode (BP.java asks the window for the fastest one while this is on)
    long screenMax = BFScreenMaxHz();
    if (screenMax > 0 && screenMax < 90) return Fmt("This screen tops out at %ld Hz.", screenMax);
    if (!gBF.fps120) return Fmt("Off: the game's normal 30 FPS menus / 60 FPS gameplay (this screen can do %ld Hz).", screenMax);
    if (!sFpsApplied) return "On: applies once the lane has loaded.";
    int cur = N.App_getFps ? InvokeInt(N.App_getFps, nullptr, nullptr, -1) : -1;
    return Fmt("On: game asks for %d FPS (screen max %ld Hz).", cur, screenMax);
}

static void ArsNameC(void *item, char *buf, size_t size) {   // (for the shared Arsenal order block below)
    Str n = ItemName(item);
    snprintf(buf, size, "%s", n.c_str());
}

// ---- Arsenal order (1.7.5) ----
// ArsenalBallManager._ballsData holds the player's balls (mdl_Item_Ball). Their stats are plain fields: power (and
// extraPower from upgrades), hook, lenght (sic), RPM, conditionCurrent. BowlingPlus sorts that list in place, after
// the search filter and the same way the filter edits it, so the game's own scroll view shows the new order each time
// the Arsenal builds its list. ArsNameC (just above) gives a ball's name.
enum { ARS_GAME = 0, ARS_NAME, ARS_POWER, ARS_HOOK, ARS_LENGTH, ARS_RPM, ARS_COND, ARS_KEYS };
static const char *const kArsKeyName[ARS_KEYS] = { "the game's order", "name", "power", "hook", "length", "RPM", "condition" };
static Il2CppClass *sArsItemClass = nullptr;
static int sArsOff[6] = { -1, -1, -1, -1, -1, -1 };   // power, extraPower, hook, lenght, RPM, conditionCurrent
static int sArsKind[6] = { 0, 0, 0, 0, 0, 0 };        // 1 float, 2 int

static void ArsResolve(void *it) {
    Il2CppClass *k = ClassOf(it);
    if (k == sArsItemClass) return;
    static const char *const names[6] = { "power", "extraPower", "hook", "lenght", "RPM", "conditionCurrent" };
    for (int i = 0; i < 6; i++) {
        char tn[64];
        sArsOff[i] = -1;
        sArsKind[i] = 0;
        if (!FieldTypeName(k, names[i], tn, sizeof(tn))) continue;
        if (!strcmp(tn, "System.Single")) sArsKind[i] = 1;
        else if (!strcmp(tn, "System.Int32")) sArsKind[i] = 2;
        else continue;
        sArsOff[i] = FieldOffset(k, names[i]);
    }
    sArsItemClass = k;
}

static float ArsField(void *it, int i) {
    if (sArsOff[i] < 0) return 0;
    return sArsKind[i] == 1 ? At<float>(it, sArsOff[i]) : (float)At<int>(it, sArsOff[i]);
}

static float ArsValue(void *it, int key) {
    ArsResolve(it);
    switch (key) {
        case ARS_POWER: return ArsField(it, 0) + ArsField(it, 1);
        case ARS_HOOK: return ArsField(it, 2);
        case ARS_LENGTH: return ArsField(it, 3);
        case ARS_RPM: return ArsField(it, 4);
        case ARS_COND: return ArsField(it, 5);
    }
    return 0;
}

#include <algorithm>

static int ArsSortWanted() {                      // key | 0x100 for high to low (Z to A); 0 = the game's order
    int k = gBF.arsSort;
    if (k <= ARS_GAME || k >= ARS_KEYS) return 0;
    return k | (gBF.arsDesc ? 0x100 : 0);
}

static void ArsSortItems(void **items, int n, int sort) {
    int key = sort & 0xff;
    bool desc = (sort & 0x100) != 0;
    if (key <= ARS_GAME || key >= ARS_KEYS || n < 2) return;
    struct E { void *it; float v; std::string name; };
    std::vector<E> e((size_t)n);
    for (int i = 0; i < n; i++) {
        e[i].it = items[i];
        e[i].v = 0;
        if (!items[i]) continue;
        if (key == ARS_NAME) {
            char b[160];
            ArsNameC(items[i], b, sizeof(b));
            for (char *c = b; *c; c++) *c = (char)tolower((unsigned char)*c);
            e[i].name = b;
        } else e[i].v = ArsValue(items[i], key);
    }
    std::stable_sort(e.begin(), e.end(), [&](const E &a, const E &b) {
        if (!a.it || !b.it) return a.it != nullptr && b.it == nullptr;     // empty slots last
        int c = key == ARS_NAME ? a.name.compare(b.name) : (a.v < b.v ? -1 : a.v > b.v ? 1 : 0);
        return desc ? c > 0 : c < 0;
    });
    for (int i = 0; i < n; i++) items[i] = e[i].it;
}

static void ArsSortDebug(char *buf, size_t size) {
    snprintf(buf, size, "arsenal order: %s%s (fields %d/%d/%d/%d/%d/%d)", kArsKeyName[gBF.arsSort > 0 && gBF.arsSort < ARS_KEYS ? gBF.arsSort : 0],
             gBF.arsSort > 0 && gBF.arsSort < ARS_KEYS ? (gBF.arsDesc ? ", high to low" : ", low to high") : "",
             sArsOff[0], sArsOff[1], sArsOff[2], sArsOff[3], sArsOff[4], sArsOff[5]);
}

// ---------------------------------------------------------------------------
// Arsenal search
// The Arsenal list draws from ArsenalBallManager._ballsData (a List of your balls).
// We keep only the matching balls in that list and tell the scroll view to reload.
// InitScrollData() puts the full list back.
// ---------------------------------------------------------------------------
static Str sQuery, sAppliedQuery;   // "" = none (nil on iOS)
static Ref sArsenal;
static void *sFilteredList = nullptr;
static int sFilteredVersion = 0, sShown = -1, sTotal = -1;
static bool sArsenalDirty = false;

void BFSetArsenalQuery(const Str &q) {
    sQuery = StrTrim(q);
    sArsenalDirty = true;
}

// The game itself calls ResetScroll() after building the list: it re-counts the items and
// resizes the scroll area. (v1.0 called ReloadData(), which only redraws the cells already on
// screen, so the list kept the old size: empty space and missing balls when scrolling.)
static void ResetArsenalScroll(void *ars) {
    if (N.ars_scroll < 0) return;
    void *scroll = At<void *>(ars, N.ars_scroll);
    if (!Alive(scroll)) return;
    Il2CppClass *k = ClassOf(scroll);
    const MethodInfo *m = FindMethod(k, "ResetScroll", 0);
    if (!m) m = FindMethod(k, "ReloadData", 0);
    if (m) Invoke(m, scroll, nullptr);
}

static int sAppliedSort = 0;

static void ArsenalTick() {
    if (!N.Arsenal || N.ars_ballsData < 0 || !sSettled) return;
    if (!sArsenalDirty && sFrame % 15 != 0) return;
    int sort = ArsSortWanted();
    if (sQuery.empty() && sAppliedQuery.empty() && !sort && !sAppliedSort) { sArsenalDirty = false; return; }
    void *ars = sArsenal.get();
    if (!ars && (sArsenalDirty || sFrame % 30 == 0)) {
        ars = FirstAlive(FindAll(N.tArsenal));
        sArsenal.set(ars);
    }
    sArsenalDirty = false;
    if (!ars) { sFilteredList = nullptr; sAppliedQuery.clear(); sAppliedSort = 0; sShown = sTotal = -1; return; }

    if (sQuery.empty() && !sort) {                    // search cleared, no order: put the game's full list back
        if (N.Ars_InitScrollData) { Invoke(N.Ars_InitScrollData, ars, nullptr); ResetArsenalScroll(ars); }
        sAppliedQuery.clear(); sAppliedSort = 0; sFilteredList = nullptr; sShown = sTotal = -1;
        return;
    }
    void *list = At<void *>(ars, N.ars_ballsData);
    ListView lv;
    if (!ReadList(list, lv)) return;
    bool rebuilt = list != sFilteredList || lv.version != sFilteredVersion;   // the game refreshed the list
    if (!rebuilt && sQuery == sAppliedQuery && sort == sAppliedSort) return;
    if (!rebuilt) {                                    // new search or order on an already-changed list
        if (!N.Ars_InitScrollData) return;
        Invoke(N.Ars_InitScrollData, ars, nullptr);
        list = At<void *>(ars, N.ars_ballsData);
        if (!ReadList(list, lv)) return;
    }
    int keep = lv.size;
    if (!sQuery.empty()) {
        std::vector<Str> words;
        for (const Str &w : StrSplitWS(sQuery)) {
            Str s = Squash(w);
            if (!s.empty()) words.push_back(s);
        }
        keep = 0;
        for (int i = 0; i < lv.size; i++) {
            void *it = lv.items[i];
            if (!it) continue;
            Str name = Squash(ItemName(it));
            bool match = true;
            for (const Str &w : words) if (!StrHas(name, w)) { match = false; break; }
            if (match) lv.items[keep++] = it;
        }
    }
    ArsSortItems(lv.items, keep, sort);
    sTotal = lv.size;
    sShown = keep;
    At<int>(list, lv.sizeOff) = keep;
    if (lv.versionOff >= 0) At<int>(list, lv.versionOff) += 1;
    ResetArsenalScroll(ars);
    sFilteredList = list;
    sFilteredVersion = lv.versionOff >= 0 ? At<int>(list, lv.versionOff) : 0;
    sAppliedQuery = sQuery;
    sAppliedSort = sort;
    if (!sQuery.empty()) BFLog("arsenal search '%s': %d of %d balls%s", sQuery, sShown, sTotal, sort ? ", sorted" : "");
    if (sort) BFLog("arsenal sorted by %s, %s", kArsKeyName[sort & 0xff], (sort & 0x100) ? "high to low" : "low to high");
}

// ---------------------------------------------------------------------------
// Oil (practice)
// How the game's oil works (see VERIFIED_NOTES.md section 12):
//  - Each pattern is an OilDescription (OilDescriptionData.Oils) with a live grid OilMatrix
//    [board, row] and a clean copy _sourceOilMatrix. GameParams.OIL_SELECTED is 1 + its index.
//  - While the ball touches the lane, BallSoundManager moves 20% of the oil from the cell it just
//    left to the cell it's on (breakdown + carrydown). A new game copies the clean grid back.
//  - The lane shader draws the grid with u = 1 - x/_SizeX, which mirrors it left/right against the
//    physics (board = (x + W/2)/W * columns). Symmetric patterns hide it; the ball track and
//    carrydown show up on the wrong side. Fix: _SizeX < 0 and the oil texture on Repeat, so
//    u = 1 + x/_SizeX wraps to exactly x/_SizeX (the mesh spans 0..SizeX).
//  - Patterns are real Kegel lane-machine files, turned into the grid at runtime by the game's
//    Kegel engine: Drawer.drawFromFile -> Pattern (forward/reverse PatternLoadScreens of
//    start board, stop board, loads, speed) -> Units; OilMatrix[w,h] = Units[w + 1, h / 4].
// Everything here changes the game only in offline practice and is undone when you leave it.
// ---------------------------------------------------------------------------
struct OilGrid { void *arr = nullptr; float *data = nullptr; int w = 0, h = 0; };

static bool GridOf(void *arr, OilGrid &g) {      // float[,]: bounds at +0x10, data at +0x20
    g = OilGrid();
    if (!arr) return false;
    uint8_t *bounds = At<uint8_t *>(arr, 0x10);
    if (!bounds) return false;
    size_t d0 = *(size_t *)bounds, d1 = *(size_t *)(bounds + 0x10);
    if (d0 == 0 || d1 == 0 || d0 > 4096 || d1 > 65536) return false;
    g.arr = arr;
    g.w = (int)d0;
    g.h = (int)d1;
    g.data = (float *)((uint8_t *)arr + 0x20);
    return true;
}

static Ref sOilGen, sOilData;
static Seek sOilGenSeek;
static FieldInfo *sGpSel, *sGpMapW, *sGpMapH, *sDrPattern, *sDrUnits, *sOgColor, *sPmData;
static int sOdOils = -2, sOdMatrix = -2, sOdSource = -2, sOdSrcAsset = -2, sOdName = -2, sOdId = -2, sOdDist = -2, sOdVol = -2;

static void *OilGenerator() {
    void *g = sOilGen.get();
    if (!g) { g = SeekFirst(sOilGenSeek, N.tOilGen, 60, 300); sOilGen.set(g); }
    return g;
}

static bool OilList(ListView &lv) {
    void *d = sOilData.get();
    if (!d && N.tOilDescData) { d = FirstAlive(FindAllLoaded(N.tOilDescData)); sOilData.set(d); }
    if (!d) return false;
    if (sOdOils == -2) sOdOils = FieldOffset(ClassOf(d), "Oils");
    return sOdOils >= 0 && ReadList(At<void *>(d, sOdOils), lv) && lv.size > 0;
}

static void OilDescOffsets(void *desc) {
    if (sOdMatrix != -2 || !desc) return;
    Il2CppClass *k = ClassOf(desc);
    sOdMatrix = FieldOffset(k, "OilMatrix");
    sOdSource = FieldOffset(k, "_sourceOilMatrix");
    sOdSrcAsset = FieldOffset(k, "_source");
    sOdName = FieldOffset(k, "LongName");
    sOdId = FieldOffset(k, "Id");
    sOdDist = FieldOffset(k, "Distance");
    sOdVol = FieldOffset(k, "Volume");
}

static int OilSelected() { int v = 0; if (!sGpSel) sGpSel = StaticField(N.GameParams, "OIL_SELECTED"); if (sGpSel) StaticRead(sGpSel, &v); return v; }
static void SetOilSelected(int v) { if (!sGpSel) sGpSel = StaticField(N.GameParams, "OIL_SELECTED"); if (sGpSel) StaticWrite(sGpSel, &v); }

static void *OilDescAt(int index) {
    ListView lv;
    if (!OilList(lv) || index < 0 || index >= lv.size) return nullptr;
    void *d = lv.items[index];
    OilDescOffsets(d);
    return d;
}
static void *CurrentOilDesc() { return OilDescAt(OilSelected() - 1); }

static bool LiveIsClean(void *desc) {             // live grid == clean grid (fresh oil, e.g. a new game)
    OilGrid live, src;
    if (!desc || sOdMatrix < 0 || sOdSource < 0) return false;
    if (!GridOf(At<void *>(desc, sOdMatrix), live) || !GridOf(At<void *>(desc, sOdSource), src)) return false;
    return live.w == src.w && live.h == src.h && memcmp(live.data, src.data, sizeof(float) * live.w * live.h) == 0;
}

static bool InPractice() {
    return sSettled && gBFStatus.offline && sMode == MODE_FUN && !sInTutorial;
}

// For the oil features a shot replay is still part of the practice game. (gBFStatus.offline is false
// while LOC_REPLAYER is up, which made custom/invisible oil restore the original pattern for the replay.)
static bool InPracticeOil() {
    return sSettled && sMode == MODE_FUN && !sInTutorial && (gBFStatus.offline || sLoc == LOC_REPLAYER);
}

// ---- 1) mirror fix ----
static int sIdSizeX = 0, sIdOilMap = 0;
static int sMirrorLanes = 0;

// The flip needs the oil texture on Repeat, but the game makes each pattern's texture on Clamp when it
// first shows it (GenerateRG16Texture; later redraws reuse it). So: every frame we check the lane's
// current texture, and in the background we create every pattern's texture once
// (OilMapGenerator.GetTextureForId) and set it, so swiping the pattern carousel never flashes blank.
static void SetOilWrap(void *tex) {
    if (!Alive(tex) || !N.T_getWrap || !N.T_setWrap) return;
    int wrap = gBF.oilMirrorFix ? 0 : 1;          // 0 Repeat, 1 Clamp (the game's own setting)
    if (InvokeInt(N.T_getWrap, tex, nullptr, -1) == wrap) return;
    void *a[] = { &wrap };
    Invoke(N.T_setWrap, tex, a);
}

static int sPrewarmNext = 0, sPrewarmFor = -1, sPrewarmDone = 0;
static void OilPrewarmStep() {
    ListView lv;
    if (!N.OG_texForId || !OilList(lv)) return;
    if (sPrewarmFor != (int)gBF.oilMirrorFix) { sPrewarmFor = gBF.oilMirrorFix; sPrewarmNext = 0; sPrewarmDone = 0; }
    for (int n = 0; n < 6 && sPrewarmNext < lv.size; n++, sPrewarmNext++) {
        int idx = sPrewarmNext;                   // the picture cache is keyed by list position, not OilDescription.Id
        void *a[] = { &idx };
        void *tex = Invoke(N.OG_texForId, nullptr, a);
        if (Alive(tex)) { SetOilWrap(tex); sPrewarmDone++; }
    }
}

// The shot replay draws the recorded oil into its own texture (ReplayerInterfaceManager.manageOilOnLane,
// field oilTexture), made on Clamp, so it needs the same treatment.
static Ref sReplayer;
static Seek sReplayerSeek;
static void ReplayOilTick() {
    if (!N.tReplayer || N.ri_oilTex < 0) return;
    void *r = sReplayer.get();
    if (!r) { r = SeekFirst(sReplayerSeek, N.tReplayer, 60, 300); sReplayer.set(r); }
    if (r) SetOilWrap(At<void *>(r, N.ri_oilTex));
}

// redraw one pattern's cached picture (carousel previews and the lane use these)
static void ReloadOilIndex(int idx) {
    void *gen = OilGenerator();
    if (!gen || idx < 0) return;
    if (N.OG_reloadById) { void *a[] = { &idx }; Invoke(N.OG_reloadById, gen, a); }
    else if (N.OG_reloadCurrent) Invoke(N.OG_reloadCurrent, gen, nullptr);
    if (N.OG_texForId) { void *a[] = { &idx }; SetOilWrap(Invoke(N.OG_texForId, nullptr, a)); }
}

static void *sLaneTex[16];
static int sIdOilHue = 0;
static float sHueShown = -1;                      // the hue BowlingPlus last put on the lane (-1 = game's own)

// Oil color: the lane shader only takes a hue (_OilHue; it uses full saturation and brightness).
static void ApplyHueTo(void *mat) {
    if (gBF.oilHue < 0 || !sIdOilHue || !N.M_getFloatI || !N.M_setFloatS) return;
    void *ga[] = { &sIdOilHue };
    bool ok = false;
    Il2CppObject *boxed = Invoke(N.M_getFloatI, mat, ga, &ok);
    float cur = (ok && boxed) ? *(float *)Unbox(boxed) : -2;
    if (fabsf(cur - gBF.oilHue) < 0.0005f) return;
    float v = gBF.oilHue;
    void *sa[] = { NewString("_OilHue"), &v };
    Invoke(N.M_setFloatS, mat, sa);
}

// The mirror fix needs the oil texture on Repeat, and this game only has Unity's one wrap setting for both
// directions (set_wrapModeU / V are stripped). Along the lane that wraps the far edge onto the foul-line row:
// the GPU blends the two over the last half row, which drew a thin line of heavy oil, in the oil color,
// behind the pins. The shader's lane coordinate is y / _SizeY and the lane surface ends exactly at 1, so
// _SizeY is made a hair longer: the far edge then stops inside the last row, short of the wrap. For a
// 240-row map that's 0.25% (the drawing ends about an inch short at 40 ft). Looks only: the oil you bowl
// on is the game's grid, which this doesn't touch. The game's own value is kept per material and put back
// when the mirror fix is off.
static struct { void *mat; float base; } sSizeY[16];
static int sIdSizeY = 0, sSizeYRows = 0;
static float sSizeYScale = 1.0f;

static void LaneLengthFix(void *mat, void *tex) {
    if (!sIdSizeY && N.Sh_propToId) { void *a[] = { NewString("_SizeY") }; sIdSizeY = InvokeInt(N.Sh_propToId, nullptr, a, 0); }
    void *ha[] = { NewString("_SizeY") };
    if (!sIdSizeY || !InvokeBool(N.M_hasProp, mat, ha, false)) return;
    void *ga[] = { &sIdSizeY };
    bool ok = false;
    Il2CppObject *boxed = Invoke(N.M_getFloatI, mat, ga, &ok);
    if (!ok || !boxed) return;
    float v = *(float *)Unbox(boxed);
    int slot = -1, empty = -1;
    for (int j = 0; j < 16; j++) {
        if (sSizeY[j].mat == mat) { slot = j; break; }
        if (!sSizeY[j].mat && empty < 0) empty = j;
    }
    if (slot < 0) {                                // first time we see this material: its value is the game's
        static int sNextSlot = 0;
        if (v == 0) return;
        slot = empty >= 0 ? empty : (sNextSlot++ % 16);   // full: reuse the oldest entry
        sSizeY[slot].mat = mat; sSizeY[slot].base = v;
    }
    float base = sSizeY[slot].base;
    int rows = (N.T_getH && Alive(tex)) ? InvokeInt(N.T_getH, tex, nullptr, 0) : 0;
    if (rows < 16) rows = 240;                     // the game's maps are 240 rows (4 per foot over 60 ft)
    float scale = gBF.oilMirrorFix ? rows / (rows - 0.6f) : 1.0f;   // last sample lands 0.1 row inside the edge
    sSizeYRows = rows; sSizeYScale = scale;
    float want = base * scale;
    if (fabsf(v - want) > fabsf(base) * 1e-5f) {
        void *sa[] = { NewString("_SizeY"), &want };
        Invoke(N.M_setFloatS, mat, sa);
    }
}

static void OilMirrorTick() {
    if (!sSettled || !N.R_getSharedMat || !N.M_hasProp || !N.M_getFloatI || !N.M_setFloatS) return;
    bool full = sFrame % 30 == 0;
    void *gen = OilGenerator();
    ListView lines;
    if (!gen || N.og_lines < 0 || !ReadList(At<void *>(gen, N.og_lines), lines)) return;
    if (!sIdSizeX && N.Sh_propToId) {
        void *a1[] = { NewString("_SizeX") };
        sIdSizeX = InvokeInt(N.Sh_propToId, nullptr, a1, 0);
        void *a2[] = { NewString("_OilMap") };
        sIdOilMap = InvokeInt(N.Sh_propToId, nullptr, a2, 0);
        void *a3[] = { NewString("_OilHue") };
        sIdOilHue = InvokeInt(N.Sh_propToId, nullptr, a3, 0);
    }
    if (!sIdOilMap) return;
    int lanes = 0;
    for (int i = 0; i < lines.size && i < 16; i++) {
        void *r = lines.items[i];
        if (!Alive(r)) continue;
        void *mat = Invoke(N.R_getSharedMat, r, nullptr);
        if (!Alive(mat)) continue;
        if (N.M_getTexI) {                         // every frame: a new texture on the lane gets Repeat at once
            void *ta[] = { &sIdOilMap };
            void *tex = Invoke(N.M_getTexI, mat, ta);
            if (tex != sLaneTex[i]) { sLaneTex[i] = tex; SetOilWrap(tex); }
        }
        ApplyHueTo(mat);                           // every frame, so the game can't put its own color back
        if (!full) { lanes++; continue; }
        void *ha[] = { NewString("_SizeX") };
        if (!InvokeBool(N.M_hasProp, mat, ha, false)) continue;
        void *ga[] = { &sIdSizeX };
        bool ok = false;
        Il2CppObject *boxed = Invoke(N.M_getFloatI, mat, ga, &ok);
        if (!ok || !boxed) continue;
        float v = *(float *)Unbox(boxed);
        float want = gBF.oilMirrorFix ? -fabsf(v) : fabsf(v);
        if (v != want && v != 0) {
            void *sa[] = { NewString("_SizeX"), &want };
            Invoke(N.M_setFloatS, mat, sa);
        }
        if (N.M_getTexI) {
            void *ta[] = { &sIdOilMap };
            SetOilWrap(Invoke(N.M_getTexI, mat, ta));
        }
        LaneLengthFix(mat, sLaneTex[i]);
        lanes++;
    }
    sMirrorLanes = lanes;
    if (gBF.oilHue < 0 && sHueShown >= 0) {       // back to the game's own color
        if (N.OG_updateColor) Invoke(N.OG_updateColor, gen, nullptr);
        sHueShown = -1;
    } else if (gBF.oilHue >= 0) sHueShown = gBF.oilHue;
    if (sLoc == LOC_REPLAYER || full) ReplayOilTick();   // its texture only matters in the replayer
    if (full) OilPrewarmStep();
}

// ---- 2) show breakdown after every shot ----
static int sOilPrevLoc = -1;
static int sBreakdownRedraws = 0;

static void OilBreakdownTick() {
    int prev = sOilPrevLoc;
    sOilPrevLoc = sLoc;
    if (!gBF.oilBreakdown || gBF.oilInvisible || !InPracticeOil() || !N.OG_reloadCurrent) return;
    bool shotDone = (prev == LOC_THROWING || prev == LOC_ON_PINDECK || prev == LOC_REPLAYER) &&
                    (sLoc == LOC_START_POS || sLoc == LOC_BALL_RETURNER || sLoc == LOC_UPPER_SCREEN);
    if (!shotDone) return;
    void *gen = OilGenerator();
    if (!gen) return;
    Invoke(N.OG_reloadCurrent, gen, nullptr);     // redraws from the live grid if it changed
    sBreakdownRedraws++;
}

// ---- 3) invisible oil: hidden drawing + a random unlocked built-in pattern every game ----
static int sInvisOrig = -1, sInvisCur = -1, sInvisPicks = 0;
static bool sOilWasDirty = false;
static Str sInvisNote;

static int RandomUnlockedOil(int avoid) {         // returns OIL_SELECTED value (1 + list index), or -1
    if (!sPmData) sPmData = StaticField(N.PracticeMgr, "_practiceData");
    void *pd = nullptr;
    if (sPmData) StaticRead(sPmData, &pd);
    static int oilDataOff = -2;
    if (pd && oilDataOff == -2) oilDataOff = FieldOffset(ClassOf(pd), "oil_data");
    Il2CppArray *arr = (pd && oilDataOff >= 0) ? At<Il2CppArray *>(pd, oilDataOff) : nullptr;
    ListView oils;
    if (!arr || !Len(arr) || !OilList(oils)) { sInvisNote = "couldn't read your unlocked patterns"; return -1; }
    static int idOff = -2, stOff = -2;
    std::vector<int> picks;
    for (size_t i = 0; i < Len(arr); i++) {
        void *e = Elem(arr, i);
        if (!e) continue;
        if (idOff == -2) { idOff = FieldOffset(ClassOf(e), "oil_id"); stOff = FieldOffset(ClassOf(e), "state"); }
        if (idOff < 0 || stOff < 0 || At<int>(e, stOff) != 2) continue;    // EOilState.Unlocked
        int oilId = At<int>(e, idOff);
        for (int k = 0; k < oils.size; k++) {
            void *d = oils.items[k];
            OilDescOffsets(d);
            if (d && sOdId >= 0 && At<int>(d, sOdId) == oilId && k + 1 != avoid) { picks.push_back(k + 1); break; }
        }
    }
    if (picks.empty()) { sInvisNote = "no other unlocked patterns"; return -1; }
    sInvisNote = Fmt("picks from your %lu unlocked patterns", (unsigned long)picks.size() + 1);
    return picks[arc4random_uniform((uint32_t)picks.size())];
}

// The oil used to flash on the lane for a moment after picking a ball: the game's SelectBall redraws the oil and shows it
// (OilMapGenerator.ReDrawOil), and this tick hid it again a frame later. Now, while invisible oil is on, the game's own
// "show oil pattern" setting is 0 in memory (not saved), so the game never shows it; it's restored (and saved) when
// invisible oil is turned off. gBF.oilShowOrig keeps the original across a crash.
#define INVIS_LOG "invisible oil: %s"
static int sInvisShowOrig = 0;
static void OilInvisibleTick() {
    void *gen = OilGenerator();
    bool want = gBF.oilInvisible && InPracticeOil();
    bool safe = sLoc == LOC_START_POS || sLoc == LOC_BALL_RETURNER || sLoc == LOC_UPPER_SCREEN;
    if (!sInvisShowOrig && gBF.oilShowOrig > 0) sInvisShowOrig = gBF.oilShowOrig;   // (left over from a crash)
    if (want && sSettled && sMode == MODE_FUN) {
        int cur = GameSettingGet(4);                    // SHOW_OIL_PATTERN
        if (cur > 0 && GameSettingSet(4, 0, false)) {
            if (!sInvisShowOrig) sInvisShowOrig = cur;
            if (gBF.oilShowOrig != sInvisShowOrig) { gBF.oilShowOrig = sInvisShowOrig; BFSaveConfig(); }
            bool off = false;
            void *a[] = { &off };
            if (gen && N.OG_showOnLane) Invoke(N.OG_showOnLane, gen, a);   // hide what's on the lane now
            BFLog(INVIS_LOG, "the game's oil display is off while invisible oil is on");
        }
    }
    if (!want && sInvisShowOrig > 0 && safe && sSettled && sMode == MODE_FUN) {
        if (GameSettingSet(4, sInvisShowOrig, true)) {  // back, and saved (as the game's own settings menu does)
            sInvisShowOrig = 0;
            gBF.oilShowOrig = 0;
            BFSaveConfig();
            if (gen && N.OG_reloadRedraw && sInvisOrig <= 0) Invoke(N.OG_reloadRedraw, gen, nullptr);   // show it again
            BFLog(INVIS_LOG, "the game's oil display is back");
        }
    }
    if (!want) {
        if (sInvisOrig > 0 && safe && gen && N.OG_reloadRedraw) {   // put the pattern you picked back
            SetOilSelected(sInvisOrig);
            Invoke(N.OG_reloadRedraw, gen, nullptr);
            BFLog("invisible oil: off, back to your pattern");
        }
        if (safe) sInvisOrig = sInvisCur = -1;
        return;
    }
    if (gen && N.OG_isActive && N.OG_showOnLane && InvokeBool(N.OG_isActive, gen, nullptr, false)) {
        bool off = false;
        void *a[] = { &off };
        Invoke(N.OG_showOnLane, gen, a);
    }
    if (!safe || !gen || !N.OG_reloadRedraw) return;
    int sel = OilSelected();
    bool clean = LiveIsClean(CurrentOilDesc());
    bool newGame = sOilWasDirty && clean && !gBF.keepOil;   // Don't re-oil keeps the hidden pattern too
    sOilWasDirty = !clean;
    if (sel == sInvisCur && !newGame) return;
    if (sel != sInvisCur) sInvisOrig = sel;        // the pattern the game / lobby set
    int pick = RandomUnlockedOil(sInvisOrig);
    if (pick <= 0) { sInvisCur = sel; return; }
    SetOilSelected(pick);
    Invoke(N.OG_reloadRedraw, gen, nullptr);       // fresh oil for that pattern
    bool off = false;
    void *a[] = { &off };
    if (N.OG_showOnLane) Invoke(N.OG_showOnLane, gen, a);
    sInvisCur = pick;
    sInvisPicks++;
    BFLog("invisible oil: random unlocked pattern for this game");
}

// ---- 4) custom patterns through the game's Kegel engine ----
static Json sCustomPattern;                       // set by the pattern library; null = off
static Str sCustomAppliedId;                      // "" = nothing applied
static ObjRef sCustomTarget;
static int sCustomTargetIdx = -1;               // its list position (the picture cache's key)
static Json sLastKegel;                           // what the engine computed for the custom pattern (oil report)
static Str sOilReportSource;
static int sLastKegelBase = -1;
static std::vector<float> sCustomBackup;
static Str sCustomNote;

static void *TemplateAsset(int index) {           // a real pattern file, for the machine settings
    void *d = OilDescAt(index);
    if (!d) d = OilDescAt(0);
    return (d && sOdSrcAsset >= 0) ? At<void *>(d, sOdSrcAsset) : nullptr;
}

static bool KegelSteps(void *pattern, const Json *fwd, const Json *rev) {
    static int fOff = -2, rOff = -2;
    if (fOff == -2) { fOff = FieldOffset(ClassOf(pattern), "mForward"); rOff = FieldOffset(ClassOf(pattern), "mReverse"); }
    void *lists[2] = { fOff >= 0 ? At<void *>(pattern, fOff) : nullptr, rOff >= 0 ? At<void *>(pattern, rOff) : nullptr };
    const Json *steps[2] = { fwd, rev };
    for (int d = 0; d < 2; d++) {
        void *list = lists[d];
        if (!list) return false;
        const MethodInfo *clear = FindMethod(ClassOf(list), "Clear", 0), *add = FindMethod(ClassOf(list), "Add", 5);
        if (!clear || !add) return false;
        Invoke(clear, list, nullptr);
        for (const Json &s : Items(steps[d])) {
            if (s.size() < 4) continue;
            int start = s[0].i(), stop = s[1].i(), loads = s[2].i(), speed = s[3].i();
            // the engine works out a step's end from loads x speed; zero-load (travel only) steps use this
            float ef = s.size() > 4 ? s[4].f() : 0;
            void *a[] = { &start, &stop, &loads, &speed, &ef };
            Invoke(add, list, a);
        }
    }
    return true;
}

static Json KegelReadSteps(void *list) {          // [[start, stop, loads, speed, endFeet], ...]
    ListView lv;
    Json out = Json::Arr();
    if (!list || !ReadList(list, lv)) return out;
    static int sO = -2, eO, lO, pO;
    static const MethodInfo *ef = nullptr;
    for (int i = 0; i < lv.size; i++) {
        void *ls = lv.items[i];
        if (!ls) continue;
        if (sO == -2) {
            Il2CppClass *k = ClassOf(ls);
            sO = FieldOffset(k, "mStart"); eO = FieldOffset(k, "mStop"); lO = FieldOffset(k, "mLoads"); pO = FieldOffset(k, "mSpeed");
            ef = FindMethod(k, "get_EndFootage", 0);
        }
        if (sO < 0) break;
        bool ok = false;
        Il2CppObject *f = ef ? Invoke(ef, ls, nullptr, &ok) : nullptr;
        out.push(JNums({ (double)At<int>(ls, sO), (double)At<int>(ls, eO), (double)At<int>(ls, lO), (double)At<int>(ls, pO),
                         ok && f ? (double)*(float *)Unbox(f) : 0.0 }));
    }
    return out;
}

// Runs the game's Kegel engine. With steps == nil, returns the template pattern's own steps.
// drop = the sheet's "Reverse Brush Drop" in feet (Pattern.mTravel, 0xC4). Graph3DReverse only lays a
// reverse step's oil if that step ends short of it, so a custom pattern must not inherit the template's
// value. 0 = keep the template's.
static Json KegelRun(int templateIndex, const Json *fwd, const Json *rev, int drop) {
    if (!N.D_drawFromFile || !N.D_graphF || !N.D_graphR || !N.Drawer) return Json();
    void *asset = TemplateAsset(templateIndex);
    if (!asset) return Json();
    void *a[] = { asset };
    bool ok = false;
    Invoke(N.D_drawFromFile, nullptr, a, &ok);
    if (!ok) return Json();
    void *pattern = ReadStaticObj(sDrPattern, N.Drawer, "mPattern");
    if (!pattern) return Json();
    static int travOff = -2;
    if (travOff == -2) travOff = FieldOffset(ClassOf(pattern), "mTravel");
    int templateDrop = travOff >= 0 ? At<int>(pattern, travOff) : -1;
    if ((fwd || rev) && drop > 0 && travOff >= 0) At<int>(pattern, travOff) = drop;
    int usedDrop = travOff >= 0 ? At<int>(pattern, travOff) : -1;
    if (fwd || rev) {
        if (!KegelSteps(pattern, fwd, rev)) return Json();
        OilGrid u;
        if (!GridOf(ReadStaticObj(sDrUnits, N.Drawer, "Units"), u)) return Json();
        memset(u.data, 0, sizeof(float) * u.w * u.h);
        Invoke(N.D_graphF, nullptr, nullptr, &ok);
        if (!ok) return Json();
        Invoke(N.D_graphR, nullptr, nullptr, &ok);
        if (!ok) return Json();
    }
    OilGrid u;
    if (!GridOf(ReadStaticObj(sDrUnits, N.Drawer, "Units"), u)) return Json();
    int w = 0, h = 0;
    if (!sGpMapW) sGpMapW = StaticField(N.GameParams, "OIL_MAP_WIDTH");
    if (!sGpMapH) sGpMapH = StaticField(N.GameParams, "OIL_MAP_LENGTH");
    if (sGpMapW) StaticRead(sGpMapW, &w);
    if (sGpMapH) StaticRead(sGpMapH, &h);
    if (w <= 0 || h <= 0 || w > 1024 || h > 16384) return Json();
    std::vector<float> grid((size_t)w * h);
    float *g = grid.data(), maxv = 0, sum = 0;
    for (int x = 0; x < w; x++)
        for (int y = 0; y < h; y++) {               // OilDescription.Parce: OilMatrix[w,h] = Units[w + 1, h / 4]
            int ux = x + 1, uy = y / 4;
            float v = (ux < u.w && uy < u.h) ? u.data[(size_t)ux * u.h + uy] : 0;
            g[(size_t)x * h + y] = v;
            maxv = fmaxf(maxv, v);
            sum += v;
        }
    void *fl = nullptr, *rl = nullptr;
    static int fOff = -2, rOff = -2;
    if (fOff == -2) { fOff = FieldOffset(ClassOf(pattern), "mForward"); rOff = FieldOffset(ClassOf(pattern), "mReverse"); }
    if (fOff >= 0) fl = At<void *>(pattern, fOff);
    if (rOff >= 0) rl = At<void *>(pattern, rOff);
    Json r = Json::Obj();
    r.set("w", w); r.set("h", h); r.set("grid", Json::FloatsOf(std::move(grid))); r.set("max", maxv); r.set("sum", sum);
    r.set("fwd", KegelReadSteps(fl)); r.set("rev", KegelReadSteps(rl)); r.set("drop", usedDrop); r.set("tdrop", templateDrop);
    return r;
}

// ---- BowlingPlus's copy of the game's Kegel drawing (Kegel.Drawer.Graph3DForward / Graph3DReverse) ----
// Decoded instruction by instruction and checked against the game on device (1.4.1 oil report: every
// sampled cell matched). Custom patterns are drawn with this instead of going through the game's
// PatternLoadScreens.Add, which rejects forward travel (zero-load) steps and places the first reverse
// step at a template setting (Pattern 0xC8), so sheets came out wrong. Here every step's distance is
// the sheet's (exact patterns) or the engine's own "new math" (patterns made in the editor).
struct KStep { int start, stop, loads, speed; float end; float ul = 50; };   // ul: the step's microliters per board

static int NetRound(double x) {                   // .NET Math.Round: halves go to the even number
    double f = floor(x), d = x - f;
    if (d == 0.5) return ((long long)f % 2 == 0) ? (int)f : (int)f + 1;
    return (int)floor(x + 0.5);
}

// Step ends: exact = the sheet's "End" column; otherwise LoadScreen.get_EndFootage's new math.
static void KegelEnds(const Json *fwdIn, const Json *revIn, bool exact, std::vector<KStep> &fwd, std::vector<KStep> &rev) {
    float prev = 0;
    bool first = true;
    for (int d = 0; d < 2; d++) {
        for (const Json &a : Items(d == 0 ? fwdIn : revIn)) {
            if (a.size() < 4) continue;
            KStep k = { a[0].i(), a[1].i(), a[2].i(), a[3].i(), a.size() > 4 ? a[4].f() : 0,
                        a.size() > 5 && a[5].f() > 0 ? a[5].f() : 50.f };
            if (k.speed <= 0) continue;
            if (!exact && k.loads != 0) {
                float dist = k.loads * k.speed * 17.f / 120.f;
                if (d == 0) k.end = first ? (k.loads - 1) * k.speed * 17.f / 120.f : prev + dist;
                else { k.end = prev - dist; if (k.end < 1.f) k.end = 0; }
            }
            prev = k.end;
            first = false;
            (d == 0 ? fwd : rev).push_back(k);
        }
    }
}

// fillGaps (BowlingPlus improvement, custom patterns only): the game only carries oil past a board's
// LAST oiled foot. A pattern that skips a board and comes back to it (2026 PBA Regional 37: 7L-7R, then
// 4L-9R; Kegel's "Start 5 and Stop 15" calibration pattern: alternating 2 ft bars) leaves it bare in
// between. Kegel draws those feet as buffed, a thin film. They get the same film the game's own transfer
// ends at (the board's loads so far x 1.5), never more than the oil on either side, before the reverse pass.
static void KegelDraw(const std::vector<KStep> &fwd, const std::vector<KStep> &rev, int travel, float U[41][60], bool fillGaps) {
    memset(U, 0, sizeof(float) * 41 * 60);
    float spd[61] = {}, buff[39] = {};
    int last[39] = {}, loads[39] = {};
    static bool cov[41][60];
    static int lsum[41][60];                       // loads a board has had once the oil head covers this foot
    memset(cov, 0, sizeof(cov));
    memset(lsum, 0, sizeof(lsum));
    auto put = [&](int b, int r, float v) { if (b >= 0 && b < 41 && r >= 0 && r < 60) U[b][r] = v; };
    auto get = [&](int b, int r) -> float { return (b >= 0 && b < 41 && r >= 0 && r < 60) ? U[b][r] : 0.f; };
    // forward
    int cur = 0, prevEnd = -1, end = 0;
    for (const KStep &k : fwd) {
        end = NetRound(k.end);
        float sp = (float)k.speed;
        if (k.loads != 0) {
            if (cur <= end) {
                for (int r = cur; r <= end; r++) {
                    if (r <= 60) spd[r] = sp;
                    for (int b = k.start; b <= k.stop; b++) {
                        put(b, r, 339.f / sp);
                        if (b >= 0 && b < 41 && r >= 0 && r < 60) {
                            cov[b][r] = true;
                            lsum[b][r] = (b < 39 ? loads[b] : 0) + k.loads;
                        }
                        if (r == end && b >= 0 && b < 39) { last[b] = end; loads[b] += k.loads; }
                    }
                }
                for (int b = 2; b <= 38; b++)       // boards this step doesn't oil keep building machine time
                    if (b < k.start || b > k.stop) buff[b] += (float)(end - prevEnd) / sp;
            }
        } else {                                  // travel: no oil, machine time for every board
            for (int b = 2; b <= 38; b++) {
                buff[b] += (float)(end - prevEnd) / sp;
                if (last[b] == 0) last[b] = cur;
            }
            for (int r = cur; r <= end && r <= 60; r++) spd[r] = sp;
        }
        cur = end + 1;
        prevEnd = end;
    }
    // transfer brush: each board fades from its last oiled foot to loads x 1.5 at the pattern's end
    int endRow = end;
    for (int b = 2; b <= 38; b++) {
        put(b, endRow, loads[b] * 1.5f);
        float slope = buff[b] != 0 ? (get(b, endRow) - get(b, last[b])) / buff[b] : 0.f;
        for (int r = last[b] + 1; r < endRow; r++) put(b, r, get(b, r - 1) + (spd[r] > 0 ? slope / spd[r] : 0.f));
    }
    if (fillGaps) {
        for (int b = 2; b <= 38; b++) {
            int p = -1;
            for (int r = 0; r <= endRow && r < 60; r++) {
                if (!cov[b][r]) continue;
                if (p >= 0 && r - p > 1) {            // feet p+1 .. r-1 were skipped by the oil head
                    float film = fminf(lsum[b][p] * 1.5f, fminf(U[b][p], U[b][r]));
                    for (int q = p + 1; q < r; q++) if (U[b][q] == 0) U[b][q] = film;
                }
                p = r;
            }
        }
    }
    // reverse: new = 2 x old + 339 / speed; only steps ending short of the reverse brush drop pick
    // their own boards (others keep the previous step's); a travel step to the foul line still oils
    int bs = 0, be = 0, row = 0;
    for (const KStep &k : rev) {
        int e = NetRound(k.end);
        float add = 339.f / (float)k.speed;
        if (k.loads >= 1) {
            if (e < travel) { bs = k.start; be = k.stop; }
            if (row >= e && bs <= be)
                for (int r = row; r >= e; r--) for (int b = bs; b <= be; b++) put(b, r, 2 * get(b, r) + add);
            row = e - 1;
        } else if (k.loads == 0 && e >= 1) {
            row = e - 1;
        } else if (e == 0) {
            if (row >= 0 && bs <= be)
                for (int r = row; r >= 0; r--) for (int b = bs; b <= be; b++) put(b, r, 2 * get(b, r) + add);
        } else {
            row = e - 1;
        }
    }
}

// custom = a BowlingPlus pattern: fill skipped gaps, and put Kegel's left boards on the bowler's left.
// The game's own grids have lane column 0 on the bowler's RIGHT (OilMatrix[w] = Units[w + 1]), so its
// Kegel patterns are mirrored; device screenshots of 2026 PBA Regional 37 (lopsided: 2L-6R, 4L-9R)
// showed the left-side features on the right. custom = false reproduces the game exactly (self-check).
// ---- Kegel-accurate oil, v2 (custom patterns, "Kegel-accurate oil" on) ----
// Everything below was measured from Kegel's own charts and files (2025 U.S. Open #4, 2017 SEA Games Long,
// 2026 Regional 37, the Start 5 / Stop 15 calibration pattern; see VERIFIED_NOTES.md "Kegel's chart"):
//  * Geometry is continuous. A load travels speed x 0.14 ft (14 in/s = 1.96 ft per load), the first step of
//    the forward pass counts loads - 1, and a step covers exactly [previous end, end]. The sheet's whole-foot
//    "10 -> 14" is that rounded for display (it is 9.80 -> 13.72). The lane's oil map has 4 rows per foot, so
//    edges land within 0.125 ft and a partly covered row gets its share of the oil.
//  * Oil per foot per board = 339 / speed x uL / 50 (the game's density, Kegel's own for 50 uL), added for
//    every pass over a cell. Reverse oil counts only below the reverse brush drop.
//  * The final travel to the foul line carries the last loaded reverse step's oil down the front of the lane
//    (over that step's boards), like the brush on a real machine.
//  * A brushed film covers EVERY board from 2 to 38 (also boards the oil head never crossed) from the foul
//    line to the pattern distance: strongest at the foul line, fading linearly, then a lighter tier from the
//    reverse brush drop to the distance. Kegel's chart draws exactly this under the passes.
//  * No scaling to the game's total: the units are the game's own single-pass units (a 50 uL pass at 14 in/s
//    is 24), so the oil amounts are the sheet's, not inflated.
static const float kFilmFront = 25.f;           // film at the foul line, in game oil units (about one 50 uL pass)
static float KegelDensity(const KStep &k) { return k.speed > 0 ? 339.f / k.speed * (k.ul / 50.f) : 0.f; }

// Step ends from the sheet's loads and speeds. precise: the given ends are exact (Kegel's .Pattern file, the
// collection): use them as they are. Otherwise (PDF / text / editor) the loaded steps are recomputed with
// Kegel's rule and only the travel destinations (zero-load steps) are taken from the sheet.
static void KegelExactChainV(const std::vector<KStep> &fwdIn, const std::vector<KStep> &revIn, int drop, bool precise,
                             std::vector<KStep> &fwd, std::vector<KStep> &rev) {
    float pos = 0;
    bool first = true;
    for (KStep k : fwdIn) {
        if (k.speed <= 0) continue;
        if (k.loads > 0 && !precise) k.end = pos + fmaxf(0, (float)(first ? k.loads - 1 : k.loads)) * k.speed * 0.14f;
        if (k.end < pos) k.end = pos;              // oil never goes back up the lane in the forward pass
        pos = k.end;
        first = false;
        fwd.push_back(k);
    }
    float rpos = 0;
    bool started = false;
    for (KStep k : revIn) {
        if (k.speed <= 0) continue;
        if (k.loads > 0) {
            if (!started) { rpos = drop > 0 ? (float)drop : pos; started = true; }
            if (!precise) k.end = rpos - k.loads * k.speed * 0.14f;
        } else if (started && k.end > rpos) k.end = rpos;   // a travel never goes back up either
        if (k.end < 0) k.end = 0;
        started = true;
        rpos = k.end;
        rev.push_back(k);
    }
}

static std::vector<KStep> KegelParseSteps(const Json *in) {
    std::vector<KStep> out;
    for (const Json &a : Items(in)) {
        if (a.size() < 4) continue;
        out.push_back({ a[0].i(), a[1].i(), a[2].i(), a[3].i(), a.size() > 4 ? a[4].f() : 0,
                        a.size() > 5 && a[5].f() > 0 ? a[5].f() : 50.f });
    }
    return out;
}

static void KegelDrawExactK(const std::vector<KStep> &fwd, const std::vector<KStep> &rev, int drop, int feet, float V[41][240]) {
    memset(V, 0, sizeof(float) * 41 * 240);
    float lastFwd = 0;
    for (const KStep &k : fwd) lastFwd = fmaxf(lastFwd, k.end);
    float dist = feet > 0 ? (float)feet : ceilf(lastFwd);
    if (dist > 60.f) dist = 60.f;
    float dropEff = (drop > 0 && drop < dist) ? (float)drop : dist;
    // [boards b0..b1] x [ft a..b] += v, each 0.25 ft row by the share of it the interval covers
    auto addRect = [&](int b0, int b1, float a, float b, float v) {
        a = fmaxf(a, 0.f);
        b = fminf(b, 60.f);
        if (b <= a || v == 0) return;
        int r0 = (int)floorf(a * 4.f), r1 = (int)ceilf(b * 4.f) - 1;
        for (int r = r0; r <= r1 && r < 240; r++) {
            float lo = fmaxf(a, r / 4.f), hi = fminf(b, (r + 1) / 4.f);
            float cov = (hi - lo) * 4.f;
            if (cov <= 0) continue;
            for (int bd = b0; bd <= b1; bd++) if (bd >= 1 && bd <= 39) V[bd][r] += v * cov;
        }
    };
    // the brushed film, boards 2..38 (Kegel's chart: strongest at the foul line, lighter past the brush drop)
    auto film = [&](float ft) -> float {
        float fa = kFilmFront * (1.f - 0.01177f * ft);
        if (ft < dropEff) return fa;
        float atDrop = 0.6f * kFilmFront * (1.f - 0.01177f * dropEff), atEnd = 0.27f * kFilmFront;
        return dist > dropEff ? atDrop + (atEnd - atDrop) * (ft - dropEff) / (dist - dropEff) : atDrop;
    };
    for (int r = 0; r < 240; r++) {
        float ft = (r + 0.5f) / 4.f;
        if (ft >= dist) break;
        float f = film(ft);
        for (int bd = 2; bd <= 38; bd++) V[bd][r] += f;
    }
    float prev = 0;
    for (const KStep &k : fwd) {                   // forward passes: [previous end, end]
        if (k.loads > 0) addRect(k.start, k.stop, prev, k.end, KegelDensity(k));
        prev = k.end;
    }
    float p = drop > 0 ? (float)drop : dist;       // reverse passes: [end, previous end], below the brush drop
    bool haveLast = false;
    int lb0 = 0, lb1 = -1;
    float ldens = 0;
    for (const KStep &k : rev) {
        if (k.loads > 0) {
            float hi = drop > 0 ? fminf(p, (float)drop) : p;
            addRect(k.start, k.stop, k.end, hi, KegelDensity(k));
            haveLast = true; lb0 = k.start; lb1 = k.stop; ldens = KegelDensity(k);
        } else if (k.end < 0.5f && haveLast) {     // the last travel to the foul line: the brush carries the last load down
            addRect(lb0, lb1, 0.f, p, ldens);
        }
        p = k.end;
    }
}

static Json KegelDrawPattern(const Json *fwdIn, const Json *revIn, int drop, bool exact, bool custom, int feet = 0, bool precise = false) {
    std::vector<KStep> fwd, rev;
    bool kegel2 = custom;                          // BowlingPlus patterns always use the Kegel-accurate model
    static float U[41][60], V[41][240];
    if (kegel2) {                                  // Kegel-accurate v2: exact distances, 0.25 ft rows, full-lane film
        KegelExactChainV(KegelParseSteps(fwdIn), KegelParseSteps(revIn), drop, precise, fwd, rev);
        KegelDrawExactK(fwd, rev, drop, feet, V);
    } else {                                       // the game's own model
        KegelEnds(fwdIn, revIn, exact, fwd, rev);
        KegelDraw(fwd, rev, drop > 0 ? drop : 60, U, custom);
    }
    int w = 0, h = 0;
    if (!sGpMapW) sGpMapW = StaticField(N.GameParams, "OIL_MAP_WIDTH");
    if (!sGpMapH) sGpMapH = StaticField(N.GameParams, "OIL_MAP_LENGTH");
    if (sGpMapW) StaticRead(sGpMapW, &w);
    if (sGpMapH) StaticRead(sGpMapH, &h);
    if (w <= 0 || h <= 0 || w > 1024 || h > 16384) { w = 39; h = 240; }
    std::vector<float> grid((size_t)w * h);
    float *g = grid.data(), maxv = 0, sum = 0;
    for (int x = 0; x < w; x++)
        for (int y = 0; y < h; y++) {               // like OilDescription.Parce: OilMatrix[w,h] = Units[w + 1, h / 4]
            int board = custom ? w - x : x + 1;
            float v = 0;
            if (board >= 0 && board < 41) {
                if (kegel2) v = V[board][y * 240 / h];            // the map's rows are the model's rows (4 per foot)
                else if (y / 4 < 60) v = U[board][y / 4];
            }
            g[(size_t)x * h + y] = v;
            maxv = fmaxf(maxv, v);
            sum += v;
        }
    Json fo = Json::Arr(), ro = Json::Arr();
    for (const KStep &k : fwd) fo.push(JNums({ (double)k.start, (double)k.stop, (double)k.loads, (double)k.speed, k.end, k.ul }));
    for (const KStep &k : rev) ro.push(JNums({ (double)k.start, (double)k.stop, (double)k.loads, (double)k.speed, k.end, k.ul }));
    Json r = Json::Obj();
    r.set("w", w); r.set("h", h); r.set("grid", Json::FloatsOf(std::move(grid))); r.set("max", maxv); r.set("sum", sum);
    r.set("fwd", fo); r.set("rev", ro); r.set("drop", drop > 0 ? drop : 60); r.set("tdrop", drop); r.set("feet", feet);
    return r;
}

// Engine self-check for the oil report: draw one of the game's own patterns with our copy (its steps and
// brush drop as the game reads them) and compare with the game's own drawing.
static Str KegelSelfCheck(int index) {
    Json game = KegelRun(index, nullptr, nullptr, 0);
    if (game.isNull()) return "self-check: couldn't read the pattern";
    Json ours = KegelDrawPattern(&game["fwd"], &game["rev"], game["tdrop"].i(), true, false);
    const Json &a = game["grid"], &b = ours["grid"];
    if (!a.fl || !b.fl || a.fl->size() != b.fl->size()) return "self-check: size mismatch";
    const float *x = a.fl->data(), *y = b.fl->data();
    size_t n = a.fl->size(), bad = 0;
    float worst = 0;
    for (size_t i = 0; i < n; i++) { float d = fabsf(x[i] - y[i]); if (d > 0.05f) bad++; worst = fmaxf(worst, d); }
    return Fmt("self-check vs game's own drawing of pattern %d: max diff %.3f, %zu of %zu cells differ", index + 1, worst, bad, n);
}

static void KeepOilReleaseFor(void *desc);   // 1.7.7 block: Don't re-oil's clean grid goes back before custom oil changes a pattern
static void RestoreCustom() {
    KeepOilReleaseFor(sCustomTarget.get());
    void *d = sCustomTarget.get();
    OilGrid src, live;
    if (d && sOdSource >= 0 && GridOf(At<void *>(d, sOdSource), src) && (size_t)src.w * src.h == sCustomBackup.size()) {
        memcpy(src.data, sCustomBackup.data(), sizeof(float) * sCustomBackup.size());
        if (sOdMatrix >= 0 && GridOf(At<void *>(d, sOdMatrix), live) && live.w == src.w && live.h == src.h)
            memcpy(live.data, src.data, sizeof(float) * sCustomBackup.size());
        ReloadOilIndex(sCustomTargetIdx);         // redraw THAT pattern's picture, not whichever is current
        BFLog("custom oil: the original pattern is back");
    }
    sCustomTarget.set(nullptr);
    sCustomTargetIdx = -1;
    sCustomBackup.clear();
    sCustomAppliedId.clear();
}

static void OilCustomTick() {
    bool want = !sCustomPattern.isNull() && InPracticeOil() && !gBF.oilInvisible;
    void *cur = CurrentOilDesc();
    bool safe = sLoc == LOC_START_POS || sLoc == LOC_BALL_RETURNER || sLoc == LOC_UPPER_SCREEN;
    Str pid = sCustomPattern["id"].str();
    if (!sCustomAppliedId.empty() && (!want || cur != sCustomTarget.get() || pid != sCustomAppliedId)) {
        if (!want || safe) RestoreCustom();
    }
    if (!want || !sCustomAppliedId.empty() || !cur || !safe || sOdSource < 0 || sOdMatrix < 0) return;
    OilGrid src, live;
    if (!GridOf(At<void *>(cur, sOdSource), src) || !GridOf(At<void *>(cur, sOdMatrix), live) || src.w != live.w || src.h != live.h) return;
    // Build from the pattern's own starting template, never from the pattern it replaces: the template's
    // machine settings would leak in and the same custom pattern would look different on each host.
    ListView ol;
    int base = sCustomPattern["base"].i();
    if (!OilList(ol) || base < 0 || base >= ol.size) base = 0;
    Json r = KegelDrawPattern(&sCustomPattern["fwd"], &sCustomPattern["rev"], sCustomPattern["drop"].i(),
                              sCustomPattern["exact"].truthy(), true,
                              sCustomPattern["feet"].i(), sCustomPattern["precise"].truthy());
    sLastKegel = r;
    sLastKegelBase = base;
    const Json &grid = r["grid"];
    if (r["w"].i() != src.w || r["h"].i() != src.h || !grid.fl || grid.fl->size() != (size_t)src.w * src.h) {
        sCustomNote = "couldn't build the pattern";
        sCustomAppliedId = pid.empty() ? Str("?") : pid;      // don't retry every tick
        return;
    }
    KeepOilReleaseFor(cur);                       // the source grid must be the pattern's own, not Don't re-oil's worn one
    if (!GridOf(At<void *>(cur, sOdSource), src)) return;
    sCustomBackup.assign(src.data, src.data + (size_t)src.w * src.h);
    memcpy(src.data, grid.fl->data(), sizeof(float) * grid.fl->size());    // a new game copies this clean grid back, so it stays
    memcpy(live.data, grid.fl->data(), sizeof(float) * grid.fl->size());
    sCustomTarget.set(cur);
    sCustomTargetIdx = OilSelected() - 1;
    sCustomAppliedId = pid.empty() ? Str("?") : pid;
    sCustomNote.clear();
    ReloadOilIndex(sCustomTargetIdx);
    BFLog("custom oil: \"%s\" is on the lane", sCustomPattern["name"].str());
}

// ---- 4b) the game's own patterns as Kegel steps (the editor's "Start from") ----
// The game builds its 48 patterns with its simplified Kegel engine, but each still carries its real Kegel file
// (OilDescription._source, a TextAsset). The pattern editor can start a custom pattern from one of them.
static std::map<int, Json> sBuiltinSpec;      // null = its file couldn't be read
static int sBuiltinFails = 0;

static const Json *BuiltinSpec(int idx, void *desc) {
    if (idx < 0 || idx >= 64 || !desc) return nullptr;
    auto found = sBuiltinSpec.find(idx);
    if (found != sBuiltinSpec.end()) return found->second.isNull() ? nullptr : &found->second;
    OilDescOffsets(desc);
    Json spec;
    void *ta = sOdSrcAsset >= 0 ? At<void *>(desc, sOdSrcAsset) : nullptr;
    if (Alive(ta) && N.TA_getText) {
        Str text = Text(Invoke(N.TA_getText, ta, nullptr));
        if (!text.empty()) {
            std::vector<std::string> lines = StrSplit(text, "\n");
            KegelFile f = KegelParseLines(lines);
            if (f.ok) {
                Json fw = Json::Arr(), rv = Json::Arr();
                for (const KegelFileStep &k : f.fwd) fw.push(JNums({ (double)k.start, (double)k.stop, (double)k.loads, (double)k.speed, k.end, (double)f.ul }));
                for (const KegelFileStep &k : f.rev) rv.push(JNums({ (double)k.start, (double)k.stop, (double)k.loads, (double)k.speed, k.end, (double)f.ul }));
                Str nm = sOdName >= 0 ? Text(At<void *>(desc, sOdName)) : Str();
                spec = Json::Obj();
                spec.set("fwd", fw); spec.set("rev", rv); spec.set("drop", f.drop); spec.set("feet", f.feet); spec.set("ul", f.ul);
                spec.set("name", nm.empty() ? Str("pattern") : nm);
            }
        }
    }
    Json &slot = sBuiltinSpec[idx];
    slot = spec;
    if (spec.isNull()) { sBuiltinFails++; BFLog("built-in oil pattern %d: couldn't read its Kegel file, it keeps the game's drawing", idx + 1); return nullptr; }
    return &slot;
}

Json BFOilBuiltinSpec(int idx) {                  // for the editor's "Start from"
    void *d = OilDescAt(idx);
    const Json *s = d ? BuiltinSpec(idx, d) : nullptr;
    return s ? *s : Json();
}

// ---- 5) show oil thickness (display only) ----
// GenerateRG16Texture bakes each cell's color from OilColorData: Gradient.Evaluate(oil / MaxHeight) ->
// RGBToHSV -> texture R = brightness, G = tint. The lane shader then does wood x mix(white, your oil
// color, G) x R. The game's gradient gives every cell above ~6 units the same tint (MaxHeight 100), so
// real patterns (about 10-70 units) all look one color. This swaps in a thickness scale over 0-75
// units (thicker = more tint and darker), redraws every pattern's picture, and puts the original back
// when turned off. Physics never reads the gradient.
static bool sThickSaved = false, sThickApplied = false;
static uint8_t sThickOrigKeys[8 * 20];
static int sThickOrigCount = 0, sThickRedrawNext = -1;
static float sThickOrigMax = 100;

static void HsvToRgb(float h, float s, float v, float out[3]) {
    float r = fabsf(h * 6 - 3) - 1, g = 2 - fabsf(h * 6 - 2), b = 2 - fabsf(h * 6 - 4);
    float c[3] = { fminf(fmaxf(r, 0), 1), fminf(fmaxf(g, 0), 1), fminf(fmaxf(b, 0), 1) };
    for (int i = 0; i < 3; i++) out[i] = v * (1 - s + s * c[i]);
}

static bool ThickApply(bool on) {
    void *cd = N.OG_colorData ? Invoke(N.OG_colorData, nullptr, nullptr) : nullptr;
    if (!Alive(cd) || !N.G_getKeys || !N.G_setKeys) return false;
    static int offG = -2, offM = -2;
    if (offG == -2) { offG = FieldOffset(ClassOf(cd), "OilGradient"); offM = FieldOffset(ClassOf(cd), "MaxHeight"); }
    if (offG < 0 || offM < 0) return false;
    void *grad = At<void *>(cd, offG);
    if (!grad) return false;
    Il2CppArray *keys = (Il2CppArray *)Invoke(N.G_getKeys, grad, nullptr);
    size_t n = Len(keys);
    if (n < 5 || n > 8) return false;             // this game's gradient has 5 color keys
    uint8_t *data = (uint8_t *)keys + 0x20;       // GradientColorKey { Color color; float time } = 20 bytes
    if (!sThickSaved) {
        memcpy(sThickOrigKeys, data, n * 20);
        sThickOrigCount = (int)n;
        sThickOrigMax = At<float>(cd, offM);
        sThickSaved = true;
    }
    if (on) {
        // { time, tint (S), brightness (V) }; hue doesn't matter, the shader uses your oil color
        static const float k[5][3] = { {0.00f, 0.00f, 1.00f}, {0.01f, 0.20f, 1.00f}, {0.25f, 0.45f, 0.97f},
                                       {0.55f, 0.75f, 0.85f}, {1.00f, 1.00f, 0.65f} };
        for (size_t i = 0; i < n; i++) {
            const float *kk = k[i < 5 ? i : 4];
            float rgb[3];
            HsvToRgb(0.6f, kk[1], kk[2], rgb);
            float *e = (float *)(data + i * 20);
            e[0] = rgb[0]; e[1] = rgb[1]; e[2] = rgb[2]; e[3] = 1; e[4] = kk[0];
        }
        At<float>(cd, offM) = 75.f;
    } else {
        if (sThickOrigCount != (int)n) return false;
        memcpy(data, sThickOrigKeys, n * 20);
        At<float>(cd, offM) = sThickOrigMax;
    }
    void *a[] = { keys };
    bool ok = false;
    Invoke(N.G_setKeys, grad, a, &ok);
    return ok;
}

static void ThickRedrawIndex(int idx) {          // redraw one pattern's cached picture with the current colors
    void *d = OilDescAt(idx);
    if (!d || !N.OG_genRG16 || !N.OG_texForId) return;
    OilDescOffsets(d);
    void *m = sOdMatrix >= 0 ? At<void *>(d, sOdMatrix) : nullptr;
    void *a1[] = { &idx };
    void *tex = Invoke(N.OG_texForId, nullptr, a1);
    if (!m || !Alive(tex)) return;
    void *a2[] = { m, &tex };                     // (float[,] oilMap, ref Texture2D tex): redrawn in place
    Invoke(N.OG_genRG16, nullptr, a2);
    SetOilWrap(tex);
}

static void OilThicknessTick() {                  // every 30 frames
    if (!sSettled) return;
    if (gBF.oilThickness != sThickApplied && ThickApply(gBF.oilThickness)) {
        sThickApplied = gBF.oilThickness;
        ThickRedrawIndex(OilSelected() - 1);      // the lane you're looking at first
        sThickRedrawNext = 0;                     // then every pattern, a few at a time
        BFLog("oil thickness colors %s", sThickApplied ? "on" : "off");
    }
    ListView lv;
    if (sThickRedrawNext < 0 || !OilList(lv)) return;
    for (int n = 0; n < 6 && sThickRedrawNext < lv.size; n++) ThickRedrawIndex(sThickRedrawNext++);
    if (sThickRedrawNext >= lv.size) sThickRedrawNext = -1;
}

// "Copy debug info" oil report: what the engine computed for the custom pattern next to what is on the
// lane right now, sampled every 5 ft on an outside (3), mid (10) and center (20) board.
static Str OilReport(bool live) {
    Str s;
    Json r = sLastKegel;
    sOilReportSource = !sCustomAppliedId.empty() ? "custom pattern, Kegel-accurate model" : "";
    int w = r["w"].i(), h = r["h"].i();
    const float *eg = r["grid"].fl ? r["grid"].fl->data() : nullptr;
    OilGrid lane = {};
    void *d = live ? CurrentOilDesc() : nullptr;
    if (d) { OilDescOffsets(d); if (sOdMatrix >= 0) GridOf(At<void *>(d, sOdMatrix), lane); }
    if (r.isNull() && !lane.data) return "";
    int lw = lane.data ? lane.w : w, lh = lane.data ? lane.h : h;
    s += Fmt("oil report: map %dx%d (%.2f rows/ft) | custom template #%d brush drop used %s (template %s) | %s | lane = pattern %d\n",
        lw, lh, lh / 60.0, sLastKegelBase, r.has("drop") ? r["drop"].str() : Str("-"), r.has("tdrop") ? r["tdrop"].str() : Str("-"),
        sOilReportSource, live ? OilSelected() : -1);
    std::vector<Str> fe, re;
    for (const Json &st : r["fwd"].items()) fe.push_back(Fmt("%.1f", st[4].f()));
    for (const Json &st : r["rev"].items()) re.push_back(Fmt("%.1f", st[4].f()));
    if (!r.isNull()) s += Fmt("  engine step ends: fwd %s | rev %s\n", StrJoin(fe, " "), StrJoin(re, " "));
    if (live) s += Fmt("  %s\n", KegelSelfCheck(OilSelected() - 1));
    s += "  ft: engine c3/c10/c20 | lane c3/c10/c20 (lane columns, 1 = bowler's right)\n";
    int b[3] = { 3, 10, 20 };
    for (int ft = 0; ft <= 45; ft += 5) {
        s += Fmt("  %2d:", ft);
        for (int k = 0; k < 3; k++) {
            int x = b[k] - 1, y = h > 0 ? (int)((ft + 0.5) * h / 60.0) : 0;
            s += Fmt(" %5.1f", (eg && x < w && y < h) ? eg[(size_t)x * h + y] : -1.f);
        }
        s += " |";
        for (int k = 0; k < 3; k++) {
            int x = b[k] - 1, y = (int)((ft + 0.5) * lh / 60.0);
            s += Fmt(" %5.1f", (lane.data && x < lane.w && y < lane.h) ? lane.data[(size_t)x * lane.h + y] : -1.f);
        }
        s += "\n";
    }
    return s;
}

void BFOilApplyHue(void) {                         // called by the color picker: the next frame shows it
    if (gBF.oilHue >= 0) sHueShown = gBF.oilHue;
}

#define BP175_LOG "%s"
#define BP175_CLOCK BFNow()
// ---- 1.7.5: ball stats off, loft, game modes, ramps & obstacles ----
// (shared by src/Game.mm and android/native/Game.cpp; BP175_LOG and BP175_CLOCK are set just above this block)
#include <stdarg.h>

static void Bp175Log(const char *fmt, ...) {
    char buf[300];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    BFLog(BP175_LOG, (const char *)buf);
}

static bool BpPractice() { return InPracticeOil() && sLoc != LOC_REPLAYER; }   // Practice, not its replays or the tutorial

static bool BpBallPos(BFVec3 &p) {
    void *rpt = sRPT.get();
    if (!rpt || N.rpt_sphere < 0 || !X.tr_getPos) return false;
    void *go = At<void *>(rpt, N.rpt_sphere);
    bool ok = false;
    void *tr = Alive(go) ? (void *)Invoke(N.GO_getTransform, go, nullptr, &ok) : nullptr;
    Il2CppObject *b = ok && tr ? Invoke(X.tr_getPos, tr, nullptr, &ok) : nullptr;
    if (!ok || !b) return false;
    p = *(BFVec3 *)Unbox(b);
    return true;
}

static bool BpBallVel(void *rb, BFVec3 &v) {
    bool ok = false;
    Il2CppObject *b = rb && N.RB_getVel ? Invoke(N.RB_getVel, rb, nullptr, &ok) : nullptr;
    if (!ok || !b) return false;
    v = *(BFVec3 *)Unbox(b);
    return true;
}

// ---- hide the ball stats (looks only, everywhere) ----
// What the game has (1.907, level1): the ball in your hand shows its stats on BallManager/Canvas/Hook (Ball_Description
// is on BallManager itself): the style name ("Belmo" for two-handed; stroker, tweener and cranker have their own), the
// power / hook / length dots, the tilt / RPM / rotation arcs and the condition bar. The ball rack's balls are
// ObjectsToShift/ObjectsOnBallSelect/ball1..ball10 (BallOnReturnerInfo); each one's stats are its child
// "OBJ_arc_all_120x90" (the three arcs and the style name; "butt", the select button, stays). BallOnReturnerInfo.Update
// calls SetActive on that child every frame (`+0x60`, CanShowBallInfo), so switching it off doesn't stick (1.7.5's first
// build did that). BowlingPlus shrinks both to nothing instead (Transform.localScale 0, which the game never sets) and
// puts each one's own scale back when the setting goes off.
static const int kBsMax = 24;
static Ref sBsTr[kBsMax];                 // the stats transforms we shrank
static BFVec3 sBsScale[kBsMax];           // ...and their own scale
static int sBsCount = 0, sBsSearches = 0;
static Il2CppClass *sBsDesc = nullptr, *sBsRack = nullptr;
static const MethodInfo *sBsGetScale = nullptr, *sBsSetScale = nullptr;
static bool sBsLooked = false;

static bool BsGetScale(void *tr, BFVec3 &s) {
    bool ok = false;
    Il2CppObject *b = sBsGetScale ? Invoke(sBsGetScale, tr, nullptr, &ok) : nullptr;
    if (!ok || !b) return false;
    s = *(BFVec3 *)Unbox(b);
    return true;
}

static void BsSetScale(void *tr, BFVec3 s) {
    void *a[] = { &s };
    if (sBsSetScale) Invoke(sBsSetScale, tr, a);
}

static void BsHideUnder(void *comp, const char *path) {
    if (!Alive(comp) || !X.tr_find) return;
    void *go = GameObjectOf(comp);
    bool ok = false;
    void *tr = Alive(go) ? (void *)Invoke(N.GO_getTransform, go, nullptr, &ok) : nullptr;
    if (!ok || !tr) return;
    void *fa[] = { NewString(path) };
    void *ch = (void *)Invoke(X.tr_find, tr, fa, &ok);
    if (!ok || !Alive(ch)) return;
    for (int i = 0; i < sBsCount; i++) if (sBsTr[i].get() == ch) return;   // already ours
    BFVec3 s;
    if (sBsCount >= kBsMax || !BsGetScale(ch, s)) return;
    if (s.x == 0 && s.y == 0 && s.z == 0) s = { 1, 1, 1 };
    sBsScale[sBsCount] = s;
    sBsTr[sBsCount++].set(ch);
    BsSetScale(ch, BFVec3{ 0, 0, 0 });
}

static void BallStatsTick() {
    if (sFrame % 10 != 0) return;
    if (!gBF.hideBallStats || !sSettled) {
        if (!sBsCount) return;
        for (int i = 0; i < sBsCount; i++) { void *tr = sBsTr[i].get(); if (tr) BsSetScale(tr, sBsScale[i]); sBsTr[i].set(nullptr); }
        sBsCount = 0;
        Bp175Log("ball stats: shown again");
        return;
    }
    ExtraResolve();
    if (!sBsLooked) {
        sBsLooked = true;
        sBsDesc = FindClass("", "Ball_Description");
        sBsRack = FindClass("", "BallOnReturnerInfo");
        sBsGetScale = XM(X.Transform, "get_localScale", 0);
        sBsSetScale = XM(X.Transform, "set_localScale", 1, "UnityEngine.Vector3");
    }
    if (!sBsGetScale || !sBsSetScale) return;
    // the ones already found, every 10 frames; a fresh search every 2 s (the rack's balls come and go)
    bool search = sFrame % 120 == 0 || sBsCount == 0;
    if (!search) {
        for (int i = 0; i < sBsCount; i++) {
            void *tr = sBsTr[i].get();
            BFVec3 s;
            if (tr && BsGetScale(tr, s) && (s.x != 0 || s.y != 0 || s.z != 0)) BsSetScale(tr, BFVec3{ 0, 0, 0 });
        }
        return;
    }
    if (sBsCount == 0 && sFrame % 60 != 0) return;     // nothing found yet: look once a second
    int before = sBsCount;
    Il2CppArray *d = sBsDesc ? FindAllLoaded(TypeOf(sBsDesc)) : nullptr;
    for (size_t i = 0; i < Len(d); i++) BsHideUnder(Elem(d, i), "Canvas/Hook");
    Il2CppArray *r = sBsRack ? FindAllLoaded(TypeOf(sBsRack)) : nullptr;
    for (size_t i = 0; i < Len(r); i++) BsHideUnder(Elem(r, i), "OBJ_arc_all_120x90");
    sBsSearches++;
    if (sBsCount != before) Bp175Log("ball stats: hidden (%d stat panels)", sBsCount);
}

// ---- loft (Practice) ----
// The ball leaves your hand with one push (see Ball speed). Loft adds an upward speed at that moment, worked out so
// the ball comes down the chosen distance further on: a flight of d metres at forward speed v needs
// vz = g d / (2 v). The lane's bounciness (0.65 x the ball's 0.65, Multiply) would bounce a ball that comes down from
// the air, so while it's flying BowlingPlus watches it, and as it touches the lane its upward speed is taken away
// (the "landing damper"; the ramps use it too). It only runs before the pins.
static bool sLoftDone = false;
static double sDampUntil = 0;
static bool sDampAir = false;
static float sLaneZ = 0, sLaneX = 0, sFoulY = 0, sHeadY = 18.263f;   // from the head pin while it stands
static bool sLaneRef = false;
static int sLoftThrows = 0, sDampHits = 0;
static float sLoftLastVz = 0;

// The head pin is only taken from a full rack (all ten up, as the pinsetter set them), and once known it may only move
// a few cm unless three readings in a row agree on a new place (another lane). While obstacles are on the lane it
// doesn't change at all: they were placed from it, and the throw checks use it. Before 1.7.6 a head pin left standing
// but pushed aside by a first ball moved the lane reference, so the obstacles were looked for where they weren't
// drawn and a ball could roll through a barstool.
static int sLaneMoveVotes = 0;
static int sRoParts = 0;                       // (the obstacles' pieces on the lane; see Ramps & obstacles below)
static void LaneRefTick() {                      // where this lane is (the head pin, standing on its spot)
    if (sFrame % 30 != 0 || !sSettled || sLoc == LOC_THROWING || sLoc == LOC_ON_PINDECK) return;
    if (sLaneRef && sRoParts > 0) return;          // obstacles on the lane were placed from it: it stays until they go
    void *rpt = sRPT.get();
    if (!rpt || N.rpt_kegsUp < 0) return;
    Il2CppArray *up = At<Il2CppArray *>(rpt, N.rpt_kegsUp);
    if (!up || Len(up) < 10) return;
    for (int i = 0; i < 10; i++) if (!((bool *)Data(up))[i]) return;   // a full rack only
    Il2CppArray *kegs = TurnKegels();
    if (!kegs || Len(kegs) < 1) return;
    void *go = Elem(kegs, 0);
    bool ok = false;
    void *tr = Alive(go) ? (void *)Invoke(N.GO_getTransform, go, nullptr, &ok) : nullptr;
    Il2CppObject *pb = ok && tr && X.tr_getPos ? Invoke(X.tr_getPos, tr, nullptr, &ok) : nullptr;
    if (!ok || !pb) return;
    BFVec3 p = *(BFVec3 *)Unbox(pb);
    if (p.z < -0.05f || p.z > 0.05f) return;      // not on its spot
    if (sLaneRef && (fabsf(p.x - sLaneX) > 0.03f || fabsf(p.y - sHeadY) > 0.03f)) {
        if (++sLaneMoveVotes < 3) return;         // a moved pin, or really another lane: wait for it to repeat
        Bp175Log("lane reference moved from (%.3f, %.3f) to (%.3f, %.3f)", sLaneX, sHeadY, p.x, p.y);
    }
    sLaneMoveVotes = 0;
    sLaneX = p.x;
    sHeadY = p.y;
    sFoulY = p.y - 18.263f;                       // Constants: the head pin is 18.263 m from the foul line
    sLaneZ = p.z + 0.0005f;                       // pins stand 0.5 mm into the lane
    sLaneRef = true;
}

static float sDampPrevVz = 0;
static int sLoftCapped = 0;
static float sLoftLastH0 = 0;

static void DampStart(double seconds) {
    double until = BP175_CLOCK + seconds;
    if (until > sDampUntil) sDampUntil = until;
    sDampAir = false;
    sDampPrevVz = 0;
}

// The upward speed for a loft of ft feet, the ball let go at vh m/s (along the lane) h0 m above where it rolls (its
// centre's height on the lane). It must come down d past here: with z(t) = h0 + vz t - g t^2 / 2 = 0 at t = d / vh,
// vz = g d / (2 vh) - h0 vh / d. (Up to 1.7.5 the h0 term was missing, so a ball let go above the lane flew further than
// asked, most at small lofts.) The flight's top is held to 1 m above the lane (a slow ball asked for a long loft would go
// up 1.5 m or more): such a ball comes down short of the setting (capped). A ball let go high with a tiny loft is aimed
// down, but gently (no faster than 1 m/s).
static float LoftVz(float ft, float vh, float h0, bool &capped) {
    const float g = 9.81f;
    float d = fminf(ft, (float)BF_MAX_LOFT) * 0.3048f;
    float vz = g * d / (2.0f * vh) - h0 * vh / d;
    float top = sqrtf(2.0f * g * fmaxf(1.0f - h0, 0.0f));
    capped = vz > top;
    if (capped) vz = top;
    return fmaxf(vz, -1.0f);
}

static void LoftTick() {
    if (!BpPractice() || sLoc != LOC_THROWING) { sLoftDone = false; return; }
    if (sLoftDone || !N.RB_getVel || !N.RB_setVel) return;
    float ft = gBF.loftFt;
    if (!(ft > 0.05f)) return;
    void *rb = BallBody();
    if (!rb || InvokeBool(N.RB_isKinematic, rb, nullptr, true)) return;
    BFVec3 v;
    if (!BpBallVel(rb, v)) return;
    float vh = sqrtf(v.x * v.x + v.y * v.y);
    if (vh < 1.0f) return;                        // not launched yet
    sLoftDone = true;
    BFVec3 p;
    float h0 = sLaneRef && BpBallPos(p) ? fminf(fmaxf(p.z - (sLaneZ + 0.108f), 0.0f), 1.0f) : 0.0f;
    bool capped = false;
    float vz = LoftVz(ft, vh, h0, capped);
    if (capped) sLoftCapped++;
    v.z = vz;
    void *a[] = { &v };
    Invoke(N.RB_setVel, rb, a);
    sLoftThrows++;
    sLoftLastVz = vz;
    sLoftLastH0 = h0;
    DampStart(4.0);
    Bp175Log("loft %.1f ft: %.2f m/s up at %.1f m/s, let go %.2f m above the lane%s", ft, vz, vh, h0, capped ? " (held to a 1 m high flight)" : "");
}

bool BFLoftHudVisible(void) {                    // the loft slider: holding the ball in Practice
    return N.ok && sSettled && gBF.loftHud && gBFStatus.offline && sMode == MODE_FUN && !sInTutorial && sLoc == LOC_START_POS;
}

// ---- game modes (Practice) ----
// The game mode button on the practice pattern screen picks one of these and restarts the game at frame 1, the way
// the game's own pattern screen does when you apply a pattern (PracticeOil.HandlePlayPracticeUpdated, 1.907): the
// session's AddMode = 1, RunPsycsTest.restartGame(true), RunPsycsTest.StartFun(true, true, false), and the floating
// window closes (FloatingMenu.closeClick).
enum { GM_NORMAL = 0, GM_INVISIBLE = 1, GM_NOTAP = 2, GM_RAMPS = 3, GM_COUNT = 4 };
static bool sGmRestart = false;
static int sGmRestartAt = 0, sGmRestarts = 0;
static const char *sGmWhy = "";

int BFGameModeNow(void) {
    if (gBF.rampsMode) return GM_RAMPS;
    if (gBF.noTap9) return GM_NOTAP;
    if (gBF.oilInvisible) return GM_INVISIBLE;
    return GM_NORMAL;
}

void BFGameModeSelect(int m) {                    // from the UI; the restart happens on the next frames, on Unity's thread
    if (m < 0 || m >= GM_COUNT) return;
    gBF.oilInvisible = m == GM_INVISIBLE;
    gBF.noTap9 = m == GM_NOTAP;
    gBF.rampsMode = m == GM_RAMPS;
    BFSaveConfig();
    sGmRestart = true;
    sGmRestartAt = sFrame;
}

static void *GmField(void *obj, const char *name) {
    if (!obj) return nullptr;
    int off = FieldOffset(ClassOf(obj), name);
    void *v = off >= 0 ? At<void *>(obj, off) : nullptr;
    return v;
}

static void *GmSession() {                       // InfoScreenManager.SessionP1 (the session Practice plays in)
    void *im = GmField(sRPT.get(), "infoManager");
    if (!im) return nullptr;
    static const MethodInfo *get = nullptr;
    if (!get) get = FindMethod(ClassOf(im), "get_SessionP1", 0);
    bool ok = false;
    void *s = get ? (void *)Invoke(get, im, nullptr, &ok) : nullptr;
    return ok ? s : nullptr;
}

static void *GmGame() {                          // the game being played: SessionP1.GetLastGame()
    void *s = GmSession();
    if (!s) return nullptr;
    static const MethodInfo *last = nullptr;
    if (!last) last = FindMethod(ClassOf(s), "GetLastGame", 0);
    bool ok = false;
    void *g = last ? (void *)Invoke(last, s, nullptr, &ok) : nullptr;
    return ok ? g : nullptr;
}

static int sGmCurOff = -2, sGmCountOff = -2, sGmEndOff = -2;
static const MethodInfo *sGmScore = nullptr;
static bool GmGameInfo(void *g, int &cur, int &count, bool &end) {
    if (!g) return false;
    if (sGmCurOff == -2) {
        Il2CppClass *k = ClassOf(g);
        char tn[64];
        sGmCurOff = FieldTypeName(k, "curFrame", tn, sizeof(tn)) && !strcmp(tn, "System.Int32") ? FieldOffset(k, "curFrame") : -1;
        sGmCountOff = FieldTypeName(k, "FRAME_COUNT", tn, sizeof(tn)) && !strcmp(tn, "System.Int32") ? FieldOffset(k, "FRAME_COUNT") : -1;
        sGmEndOff = FieldTypeName(k, "endOfGame", tn, sizeof(tn)) && !strcmp(tn, "System.Boolean") ? FieldOffset(k, "endOfGame") : -1;
        sGmScore = FindMethod(k, "GetGameScore", 0);
    }
    if (sGmCurOff < 0 || sGmCountOff < 0 || sGmEndOff < 0) return false;
    cur = At<int>(g, sGmCurOff);
    count = At<int>(g, sGmCountOff);
    end = At<bool>(g, sGmEndOff);
    return count > 0 && count <= 30;
}

static bool GmRestartGame() {
    void *rpt = sRPT.get();
    if (!rpt) { sGmWhy = "no lane"; return false; }
    Il2CppClass *k = ClassOf(rpt);
    static const MethodInfo *restart = nullptr, *startFun = nullptr;
    if (!restart) restart = FindMethod(k, "restartGame", 1);
    if (!startFun) startFun = FindMethod(k, "StartFun", 3);
    if (!restart) { sGmWhy = "restartGame not found"; return false; }
    void *s = GmSession();
    static const MethodInfo *addMode = nullptr;
    if (s && !addMode) addMode = FindMethod(ClassOf(s), "set_AddMode", 1);
    int one = 1, zero = 0;
    if (s && addMode) { void *a[] = { &one }; Invoke(addMode, s, a); }
    bool ok = false;
    void *ra[] = { &one };
    Invoke(restart, rpt, ra, &ok);
    if (!ok) { sGmWhy = "restartGame failed"; return false; }
    if (startFun) { void *sa[] = { &one, &one, &zero }; Invoke(startFun, rpt, sa, &ok); }
    if (BFPracticeLobbyOpen()) {                  // the pattern screen: close it, as the game's own Apply does
        void *fm = GmField(rpt, "floatingMenuManager");
        static const MethodInfo *close = nullptr;
        if (fm && !close) close = FindMethod(ClassOf(fm), "closeClick", 0);
        if (fm && close) Invoke(close, fm, nullptr);
    }
    sGmRestarts++;
    sGmWhy = "restarted";
    return true;
}

// ---- ramps & obstacles (Practice) ----
// Each new rack gets a random layout (src/RampLayouts.h: 28 ramp layouts, 14 barstool layouts; never both at once).
// Ramps: the ball has to roll over one, or the shot scores 0 (it's put in the gutter once it's past them without
// climbing one). Barstools: touch one and the shot scores 0 the same way. In the last frame a ramp layout has a 45%
// chance of sliding slowly from side to side. The best game played in this mode from frame 1 to the end is kept.
// The pieces are Unity primitives (GameObject.CreatePrimitive): a ramp is a cube tilted up (its back face goes into
// the lane, so it shows as a wedge; its BoxCollider is the ramp), a stool is three cylinders (base with a box collider,
// post with its own capsule, seat without one). They use a copy of the pins' material with BowlingPlus's own
// textures, on the lane's layer (drawn by the lane camera, hit by the ball and the pins). A ramp's collider gets its own
// material with no friction and no bounce: "oiled", so the ball doesn't hook on it (1.7.5's first build left Unity's
// default, 0.18 against the ball, and a spinning ball turned hard as it climbed).
#include "RampLayouts.h"

static const int kRoMaxParts = 180;                // up to 2 barstools of 40 pieces (room for more)
static Ref sRoPart[kRoMaxParts];
static int sRoKind = 0, sRoLayout = -1, sRoLastLayout = -1, sRoLastStool = -1, sRoLastGate = -1;   // kind 1 ramps, 2 stools, 3 gates
static bool sRoMoving = false;
static double sRoMoveT0 = 0;
static float sRoMoveA = 0, sRoMoveBaseX = 0;
static bool sRoThrew = true, sRoThrow = false, sRoDecided = false, sRoHit = false, sRoAirEarly = false;
static int sRoLastThrowFrame = -1000;
static BFVec3 sRoPrev = { 0, 0, 0 };
static int sRoHits = 0, sRoMisses = 0, sRoStoolHits = 0, sRoBuilds = 0, sRoFails = 0;
enum { RO_RAMP = 0, RO_BAND, RO_TOP, RO_CHROME, RO_PIN, RO_GATE, RO_MATS };
static Ref sRoMat[RO_MATS];                        // ramp, seat side, seat top, chrome, the stool's pin
static uintptr_t sRoTex[RO_MATS] = { 0, 0, 0, 0, 0, 0 };
static int sRoStoolPins = 0, sRoBounces = 0, sRoLateGutters = 0, sRoPassed = 0;
static float sRoStoolMin = 9;                      // this throw: the ball's closest pass to a barstool's middle
static bool sRoStoolHit = false, sRoLateDone = false, sRoGateHit = false;
static double sRoGateT = 0, sRoStoolT = 0;
static float sRoGateV = 0, sRoStoolV = 0;
static int sRoGateHits = 0;
static Il2CppClass *sRoGO = nullptr, *sRoRenderer = nullptr, *sRoCollider = nullptr, *sRoBox = nullptr;
static const MethodInfo *sRoCreate = nullptr, *sRoSetPos = nullptr, *sRoSetRot = nullptr, *sRoSetScale = nullptr, *sRoSetLayer = nullptr,
                        *sRoSetMat = nullptr, *sRoColEnable = nullptr, *sRoAddComp = nullptr, *sRoBoxSize = nullptr,
                        *sRoRbSetPos = nullptr, *sRoSetName = nullptr, *sRoColMat = nullptr, *sRoMatSetDf = nullptr, *sRoMatSetSf = nullptr;
static int sRoOiled = 0;
static bool sRoLooked = false;
static const char *sRoWhy = "";
static ObjRef sRoGame;                             // the game played in this mode from frame 1 (a plain C# object)
static bool sRoClean = false, sRoScored = false;
static int sRoLastScore = -1;
static uint32_t sRoRand = 0;

struct BPQuat { float x, y, z, w; };

static uint32_t RoRand() {                         // xorshift, seeded from the clock
    if (!sRoRand) sRoRand = (uint32_t)fmod(BP175_CLOCK * 1000.0, 4294967296.0) | 1u;
    sRoRand ^= sRoRand << 13; sRoRand ^= sRoRand >> 17; sRoRand ^= sRoRand << 5;
    return sRoRand;
}

static bool RoResolve() {
    if (sRoLooked) return sRoCreate && sRoSetPos && sRoSetRot && sRoSetScale && sRoSetMat;
    sRoLooked = true;
    ExtraResolve();
    sRoGO = FindClass("UnityEngine", "GameObject");
    sRoRenderer = FindClass("UnityEngine", "Renderer");
    sRoCollider = FindClass("UnityEngine", "Collider");
    sRoBox = FindClass("UnityEngine", "BoxCollider");
    Il2CppClass *tr = FindClass("UnityEngine", "Transform");
    sRoCreate = XM(sRoGO, "CreatePrimitive", 1, "UnityEngine.PrimitiveType");
    sRoSetPos = XM(tr, "set_position", 1, "UnityEngine.Vector3");
    sRoSetRot = XM(tr, "set_rotation", 1, "UnityEngine.Quaternion");
    sRoSetScale = XM(tr, "set_localScale", 1, "UnityEngine.Vector3");
    sRoSetLayer = XM(sRoGO, "set_layer", 1, "System.Int32");
    sRoSetMat = XM(sRoRenderer, "set_material", 1, "UnityEngine.Material");
    sRoColEnable = XM(sRoCollider, "set_enabled", 1, "System.Boolean");
    sRoAddComp = XM(sRoGO, "AddComponent", 1, "System.Type");
    sRoBoxSize = XM(sRoBox, "set_size", 1, "UnityEngine.Vector3");
    sRoRbSetPos = XM(N.Rigidbody, "set_position", 1, "UnityEngine.Vector3");
    sRoSetName = XM(X.Object, "set_name", 1, "System.String");
    Il2CppClass *pm = FindClass("UnityEngine", "PhysicsMaterial");
    sRoColMat = XM(sRoCollider, "get_material", 0);
    sRoMatSetDf = XM(pm, "set_dynamicFriction", 1, "System.Single");
    sRoMatSetSf = XM(pm, "set_staticFriction", 1, "System.Single");
    if (!sRoCreate || !sRoSetPos || !sRoSetRot || !sRoSetScale || !sRoSetMat) sRoWhy = "a Unity method is missing";
    return sRoCreate && sRoSetPos && sRoSetRot && sRoSetScale && sRoSetMat;
}

static void *RoTexture(int i) {
    void *t = sRoTex[i] ? Target(sRoTex[i]) : nullptr;
    if (Alive(t)) return t;
    if (!N.Texture2D || !N.T2D_ctor || !N.LoadImage || !N.Byte) return nullptr;
    static const unsigned char *const pngs[RO_MATS] = { kRampPNG, kSeatBandPNG, kSeatTopPNG, kChromePNG, kStoolPinPNG, kGatePNG };
    static const size_t lens[RO_MATS] = { sizeof(kRampPNG), sizeof(kSeatBandPNG), sizeof(kSeatTopPNG), sizeof(kChromePNG), sizeof(kStoolPinPNG), sizeof(kGatePNG) };
    const unsigned char *png = pngs[i];
    size_t len = lens[i];
    Il2CppObject *tex = NewObject(N.Texture2D);
    int w = 2, h = 2;
    bool ok = false;
    void *ca[] = { &w, &h };
    if (tex) Invoke(N.T2D_ctor, tex, ca, &ok);
    Il2CppArray *bytes = ok ? NewArray(N.Byte, len) : nullptr;
    if (!bytes) return nullptr;
    memcpy(Data(bytes), png, len);
    void *la[] = { tex, bytes };
    if (!InvokeBool(N.LoadImage, nullptr, la, false)) return nullptr;
    DontUnload(tex);
    if (sRoTex[i]) Release(sRoTex[i]);
    sRoTex[i] = Keep(tex);
    return tex;
}

static void *RoMaterial(int i) {                  // a copy of the pins' material with our texture
    void *m = sRoMat[i].get();
    if (m) return m;
    void *inv = sInvData.get();
    if (!inv && N.tInvData) { inv = FirstAlive(FindAll(N.tInvData)); sInvData.set(inv); }
    void *src = inv && N.inv_pinMat >= 0 ? At<void *>(inv, N.inv_pinMat) : nullptr;
    void *tex = RoTexture(i);
    if (!Alive(src) || !tex || !X.mat_ctor || !X.mat_setTex || !X.Material) return nullptr;
    Il2CppObject *mat = NewObject(X.Material);
    bool ok = false;
    void *ma[] = { src };
    if (mat) Invoke(X.mat_ctor, mat, ma, &ok);
    if (!ok) return nullptr;
    void *ta[] = { tex };
    Invoke(X.mat_setTex, mat, ta);
    DontUnload(mat);
    sRoMat[i].set(mat);
    return mat;
}

static void RoClear(const char *why) {
    for (int i = 0; i < sRoParts; i++) {
        void *go = sRoPart[i].get();
        if (go && X.obj_destroy) { void *a[] = { go }; Invoke(X.obj_destroy, nullptr, a); }
        sRoPart[i].set(nullptr);
    }
    if (sRoParts && why) Bp175Log("ramps: cleared (%s)", why);
    sRoParts = 0;
    sRoKind = 0;
    sRoLayout = -1;
    sRoMoving = false;
}

// one piece: a primitive (3 cube, 2 cylinder) at a world position, turned, scaled, with a material and a layer
static void *RoPiece(int type, BFVec3 pos, BPQuat q, BFVec3 scale, int mat, int layer, int collider, const char *name) {
    if (sRoParts >= kRoMaxParts) return nullptr;
    void *a[] = { &type };
    bool ok = false;
    void *go = (void *)Invoke(sRoCreate, nullptr, a, &ok);
    if (!ok || !Alive(go)) return nullptr;
    sRoPart[sRoParts++].set(go);
    if (sRoSetName) { void *na[] = { NewString(name) }; Invoke(sRoSetName, go, na); }
    void *tr = (void *)Invoke(N.GO_getTransform, go, nullptr, &ok);
    if (!ok || !tr) return go;
    void *sa[] = { &scale };
    Invoke(sRoSetScale, tr, sa);
    void *qa[] = { &q };
    Invoke(sRoSetRot, tr, qa);
    void *pa[] = { &pos };
    Invoke(sRoSetPos, tr, pa);
    if (layer >= 0 && sRoSetLayer) { void *la[] = { &layer }; Invoke(sRoSetLayer, go, la); }
    void *m = RoMaterial(mat);
    void *r = m && sRoRenderer ? GetComp(go, TypeOf(sRoRenderer)) : nullptr;
    if (r) { void *ma[] = { m }; Invoke(sRoSetMat, r, ma); }
    if (collider == 3 && sRoCollider && sRoColMat && sRoMatSetDf && sRoMatSetSf) {   // 3: its own, oiled (no friction)
        // Collider.get_material gives this collider its own copy of the default material (bounce 0); friction 0 there
        // means 0 against the ball too (the ball's Multiply wins), so a spinning ball doesn't hook on the ramp: it
        // slides up it as on the oil, and the lane's own oil friction takes over again where it lands.
        void *c = GetComp(go, TypeOf(sRoCollider));
        void *pm = c ? (void *)Invoke(sRoColMat, c, nullptr, &ok) : nullptr;
        if (ok && Alive(pm)) {
            float zero = 0;
            void *za[] = { &zero };
            bool ok1 = false, ok2 = false;
            Invoke(sRoMatSetDf, pm, za, &ok1);
            Invoke(sRoMatSetSf, pm, za, &ok2);
            if (ok1 && ok2) sRoOiled++;
        }
    }
    if (collider != 1 && collider != 3 && sRoCollider && sRoColEnable) {   // 0: none, 2: a box instead of the primitive's own
        void *c = GetComp(go, TypeOf(sRoCollider));
        bool off = false;
        if (c) { void *ea[] = { &off }; Invoke(sRoColEnable, c, ea); }
        if (collider == 2 && sRoAddComp && sRoBox) {
            void *ta[] = { TypeOf(sRoBox) };
            void *box = (void *)Invoke(sRoAddComp, go, ta, &ok);
            BFVec3 size = { 1.0f, 2.0f, 1.0f };           // the cylinder mesh: 1 wide, 2 tall (local y)
            if (ok && Alive(box) && sRoBoxSize) { void *ba[] = { &size }; Invoke(sRoBoxSize, box, ba); }
        }
    }
    return go;
}

// The lane's own layer: lane_2 and pindeck are on Default (0), which every lane camera draws and the ball and the pins
// collide with (level1's layer collision matrix). The pins are on 15 "Kegels"; the game finds what the ball hit by tag.
static int RoLayer() { return 0; }

// a ramp's box: front top edge 2 mm under the lane at y0, back top edge h up, deep enough to reach under the lane
static void RoRampPose(const BPRamp &r, float x, BFVec3 &pos, BPQuat &q, BFVec3 &scale) {
    float th = r.deg * 0.0174533f, L = r.h / sinf(th), t = r.h / cosf(th) + 0.25f;
    scale = { r.w, L, t };
    q = { sinf(th * 0.5f), 0, 0, cosf(th * 0.5f) };
    pos = { sLaneX + x, sFoulY + r.y0 + 0.5f * L * cosf(th) + 0.5f * t * sinf(th), sLaneZ - 0.002f + 0.5f * L * sinf(th) - 0.5f * t * cosf(th) };
}

// ---- the barstool: a Brunswick-style pin stool ----
// A flat X of four chrome bars from a low hub, a bowling pin (the game's own pin model, wearing the pin library's
// Brunswick Max Crown picture) standing on the hub as the post, a round chrome foot ring round the pin's belly on four
// struts from the pin's foot, and a round seat on the pin's head: blue sides with white crowns, a grey vinyl top with the
// Brunswick logo and three ball holes. The pieces have no colliders: a ball that reaches a stool is bounced off it
// by BowlingPlus (RoStoolBounce), so the legs never trip it up and the shot always ends in a gutter.
static const float kStoolLegR = 0.17f;             // the legs' reach from the post (metres)
static const float kStoolReach = 0.245f;           // ball centre to the stool's middle when the ball meets a leg or the ring
static const float kStoolPinH = 0.44f;             // the post: a pin 1.15 x real size
static const float kStoolPinBase = 0.065f;         // ...standing on the hub

static BPQuat QMul(BPQuat a, BPQuat b) {
    return { a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
             a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z };
}
static BPQuat QAxis(float ax, float ay, float az, float rad) {
    float s = sinf(rad * 0.5f);
    return { ax * s, ay * s, az * s, cosf(rad * 0.5f) };
}

// The game's own pin model: PinsRender/PinsRender/candlepin_graphicsN/pin_graphics/polySurface60 (the lane's visible
// pins, "pin_diff" material). Taken from the one standing on the head pin's spot (its renderer's world box must be a
// standing pin's), with its scale and height; cloned (Object.Instantiate: just a MeshFilter and a MeshRenderer), scaled
// up to kStoolPinH and turned so its Brunswick side faces the bowler (RoStoolPin).
static Ref sRoPinSrc;
static BFVec3 sRoPinScale = { 1, 1, 1 };
static bool sRoPinKnown = false;
static const MethodInfo *sRoFindGO = nullptr, *sRoInstantiate = nullptr, *sRoGetRot = nullptr, *sRoLossy = nullptr, *sRoBounds = nullptr;
static float sRoPinTall = 0.381f;                 // the source pin's height on the lane (its renderer's bounds)

static void RoFindPinModel() {
    if (sRoPinKnown && sRoPinSrc.get()) return;
    if (!sRoFindGO) {
        sRoFindGO = XM(sRoGO, "Find", 1, "System.String");
        sRoInstantiate = XM(X.Object, "Instantiate", 1, "UnityEngine.Object");
        sRoGetRot = XM(X.Transform, "get_rotation", 0);
        sRoLossy = XM(X.Transform, "get_lossyScale", 0);
        sRoBounds = XM(sRoRenderer, "get_bounds", 0);
    }
    if (!sRoFindGO || !sRoInstantiate || !sRoGetRot || !sRoLossy || !sRoBounds || !X.tr_getPos || !sRoRenderer) return;
    Il2CppArray *kegs = TurnKegels();
    void *keg = kegs && Len(kegs) ? Elem(kegs, 0) : nullptr;
    bool ok = false;
    void *ktr = Alive(keg) ? (void *)Invoke(N.GO_getTransform, keg, nullptr, &ok) : nullptr;
    Il2CppObject *kb = ok && ktr ? Invoke(X.tr_getPos, ktr, nullptr, &ok) : nullptr;
    if (!ok || !kb) return;
    BFVec3 kp = *(BFVec3 *)Unbox(kb);
    float best = 0.5f;
    for (int i = 1; i <= 10; i++) {
        char path[96];
        snprintf(path, sizeof(path), "PinsRender/PinsRender/candlepin_graphics%d/pin_graphics/polySurface60", i);
        void *fa[] = { NewString(path) };
        void *go = (void *)Invoke(sRoFindGO, nullptr, fa, &ok);
        if (!ok || !Alive(go)) continue;
        void *tr = (void *)Invoke(N.GO_getTransform, go, nullptr, &ok);
        Il2CppObject *pb = ok && tr ? Invoke(X.tr_getPos, tr, nullptr, &ok) : nullptr;
        if (!ok || !pb) continue;
        BFVec3 p = *(BFVec3 *)Unbox(pb);
        float dx = p.x - kp.x, dy = p.y - kp.y, d = sqrtf(dx * dx + dy * dy);
        if (d >= best) continue;
        Il2CppObject *rb = Invoke(sRoGetRot, tr, nullptr, &ok);
        Il2CppObject *sb = ok && rb ? Invoke(sRoLossy, tr, nullptr, &ok) : nullptr;
        if (!ok || !sb) continue;
        // where the model stands: its renderer's world box (centre, half size); the pin's foot is the box's bottom
        void *ren = GetComp(go, TypeOf(sRoRenderer));
        Il2CppObject *bb = ren ? Invoke(sRoBounds, ren, nullptr, &ok) : nullptr;
        if (!ok || !bb) continue;
        struct { BFVec3 c, e; } box = *(decltype(box) *)Unbox(bb);
        if (box.e.z < 0.15f || box.e.z > 0.25f || box.e.x > 0.1f || box.e.y > 0.1f) continue;   // not standing
        best = d;
        sRoPinSrc.set(go);
        sRoPinTall = 2 * box.e.z;
        sRoPinScale = *(BFVec3 *)Unbox(sb);
        sRoPinKnown = true;
    }
}

static void *RoStoolPin(float x, float y, float z, int layer) {   // the post: a clone of the game's pin, 1.15 x
    RoFindPinModel();
    void *src = sRoPinSrc.get();
    if (!src || sRoParts >= kRoMaxParts) return nullptr;
    void *a[] = { src };
    bool ok = false;
    void *go = (void *)Invoke(sRoInstantiate, nullptr, a, &ok);
    if (!ok || !Alive(go)) return nullptr;
    sRoPart[sRoParts++].set(go);
    if (sRoSetName) { void *na[] = { NewString("BowlingPlus stool pin") }; Invoke(sRoSetName, go, na); }
    void *tr = (void *)Invoke(N.GO_getTransform, go, nullptr, &ok);
    if (!ok || !tr) return go;
    const float k = kStoolPinH / sRoPinTall;
    BFVec3 sc = { sRoPinScale.x * k, sRoPinScale.y * k, sRoPinScale.z * k };
    // The lane's pins are set at random turns (BowlingPlus's own pin turns), so the source pin's turn says nothing about
    // where its logo is. The mesh (polySurface60: 0.38 tall along its own y, centred on its origin) wears the pin
    // picture's Brunswick logo toward its own -z (its USBC side toward +z; read from the mesh's UVs through the app's
    // own wrap-to-layout converter). Turned so its y is up (world z) and its -z faces the bowler (world -y): its x goes
    // to world -x, a half turn about (0, 1, 1)/sqrt(2).
    BPQuat front = { 0, 0.70710678f, 0.70710678f, 0 };
    BFVec3 pos = { x, y, z + 0.5f * kStoolPinH };   // the mesh's middle
    void *sa[] = { &sc };
    Invoke(sRoSetScale, tr, sa);
    void *qa[] = { &front };
    Invoke(sRoSetRot, tr, qa);
    void *pa[] = { &pos };
    Invoke(sRoSetPos, tr, pa);
    if (layer >= 0 && sRoSetLayer) { void *la[] = { &layer }; Invoke(sRoSetLayer, go, la); }
    void *m = RoMaterial(RO_PIN);
    void *r = m && sRoRenderer ? GetComp(go, TypeOf(sRoRenderer)) : nullptr;
    if (r) { void *ma[] = { m }; Invoke(sRoSetMat, r, ma); }
    sRoStoolPins++;
    return go;
}

static void RoStool(float x, float y, int layer) {
    const float z = sLaneZ;
    const BPQuat up = { 0.70710678f, 0, 0, 0.70710678f };   // a cylinder's own axis (local y) to world up (z)
    // the base: four flat chrome bars in an X (diagonal to the lane), from a low hub down to the lane
    const float hubZ = z + 0.04f, legLen = 0.18f, drop = 0.025f;
    float slope = atanf(drop / kStoolLegR);
    for (int k = 0; k < 4; k++) {
        float phi = 0.7853982f + k * 1.5707963f;
        BPQuat q = QMul(QAxis(0, 0, 1, phi - 1.5707963f), QAxis(1, 0, 0, -slope));   // local y: outwards and down
        float c = cosf(slope) * legLen * 0.5f;
        BFVec3 pos = { x + cosf(phi) * c, y + sinf(phi) * c, hubZ - sinf(slope) * legLen * 0.5f };
        RoPiece(3, pos, q, BFVec3{ 0.034f, legLen, 0.013f }, RO_CHROME, layer, 0, "BowlingPlus stool leg");
    }
    RoPiece(2, BFVec3{ x, y, z + 0.045f }, up, BFVec3{ 0.07f, 0.02f, 0.07f }, RO_CHROME, layer, 0, "BowlingPlus stool hub");
    // the post
    if (!RoStoolPin(x, y, z + kStoolPinBase, layer))
        RoPiece(2, BFVec3{ x, y, z + kStoolPinBase + kStoolPinH * 0.5f }, up, BFVec3{ 0.07f, kStoolPinH * 0.5f, 0.07f }, RO_CHROME, layer, 0, "BowlingPlus stool post");
    // the foot ring round the pin's belly: a circle of short chrome tubes
    const float ringR = 0.15f, ringZ = z + 0.18f;
    const int segs = 28;
    for (int k = 0; k < segs; k++) {
        float th = (k + 0.5f) * 6.2831853f / segs;
        BPQuat q = QAxis(0, 0, 1, th);                // local y along the ring
        BFVec3 pos = { x + ringR * cosf(th), y + ringR * sinf(th), ringZ };
        RoPiece(2, pos, q, BFVec3{ 0.014f, ringR * 3.1415927f / segs * 1.12f, 0.014f }, RO_CHROME, layer, 0, "BowlingPlus stool ring");
    }
    // ...held by four struts from the foot of the pin, out and up to the ring (over the legs)
    const float r0 = 0.035f, z0 = z + kStoolPinBase + 0.025f;
    float dr = ringR - r0, dz = ringZ - z0, len = sqrtf(dr * dr + dz * dz), lift = atan2f(dz, dr);
    for (int k = 0; k < 4; k++) {
        float phi = 0.7853982f + k * 1.5707963f, rm = r0 + 0.5f * dr;
        BPQuat q = QMul(QAxis(0, 0, 1, phi - 1.5707963f), QAxis(1, 0, 0, lift));    // local y: outwards and up
        RoPiece(2, BFVec3{ x + rm * cosf(phi), y + rm * sinf(phi), z0 + 0.5f * dz }, q, BFVec3{ 0.011f, len * 0.5f, 0.011f }, RO_CHROME, layer, 0, "BowlingPlus stool strut");
    }
    // the seat on the pin's head: blue sides with crowns; on top the grey vinyl with the logo and three ball holes
    const float seatZ = z + kStoolPinBase + kStoolPinH - 0.01f;
    RoPiece(2, BFVec3{ x, y, seatZ + 0.04f }, up, BFVec3{ 0.34f, 0.04f, 0.34f }, RO_BAND, layer, 0, "BowlingPlus stool seat");
    RoPiece(2, BFVec3{ x, y, seatZ + 0.086f }, up, BFVec3{ 0.325f, 0.008f, 0.325f }, RO_TOP, layer, 0, "BowlingPlus stool cushion");
}

// ---- gates: barriers across part of the lane (as in Wii bowling) ----
// One or two on one line across the lane. Each is a striped panel on two chrome posts with feet; a gate at the lane's
// edge stops 2.7 cm short of it (the ball in the gutter would show through it). No colliders: BowlingPlus bounces a ball
// that meets a panel back off its face and along it into the nearer gutter (RoGateBounce); the shot scores 0.
static const float kGateThick = 0.05f, kGateBottom = 0.045f, kGateTall = 0.20f, kGateEdge = 0.50f;

static void RoGates(const BPGateLayout &G, int layer) {
    const BPQuat up = { 0.70710678f, 0, 0, 0.70710678f };   // local y up, local z toward the bowler (the cube's
                                                            // +z face shows the picture upright: u = 0.5 - x, v = 0.5 + y)
    const float y = sFoulY + G.y, z = sLaneZ;
    for (int i = 0; i < G.n; i++) {
        float x0 = fmaxf(G.g[i].x0, -kGateEdge), x1 = fminf(G.g[i].x1, kGateEdge), w = x1 - x0;
        RoPiece(3, BFVec3{ sLaneX + 0.5f * (x0 + x1), y, z + kGateBottom + 0.5f * kGateTall }, up,
                BFVec3{ w, kGateTall, kGateThick }, RO_GATE, layer, 0, "BowlingPlus gate");
        for (int e = 0; e < 2; e++) {
            float px = sLaneX + (e ? x1 : x0);
            RoPiece(2, BFVec3{ px, y, z + 0.14f }, up, BFVec3{ 0.04f, 0.14f, 0.04f }, RO_CHROME, layer, 0, "BowlingPlus gate post");
            RoPiece(3, BFVec3{ px, y, z + 0.008f }, BPQuat{ 0, 0, 0, 1 }, BFVec3{ 0.045f, 0.22f, 0.016f }, RO_CHROME, layer, 0, "BowlingPlus gate foot");
        }
    }
}

// one lane layout: what RoBuildShot puts on the lane (a rack's, or a replayed shot's)
static float sRoReplayX = NAN;                    // a replayed sliding ramp's x (NAN: follow the clock)
static float RoRampX(int i);
struct RoShot { int kind, layout; bool moving; float moveA, moveBaseX; double moveT0; };
static RoShot sRoLive = { 0, -1, false, 0, 0, 0 };   // the rack's own layout (put back after a replay)
static int sRoShowing = -1;                        // what's on the lane: -1 the rack's, -2 nothing (a replay we
                                                   // don't know), else the replayed shot's snapshot

static bool RoBuildShot(const RoShot &sh, bool log) {
    RoClear(nullptr);
    if (!sLaneRef) { sRoWhy = "lane not found yet"; return false; }
    if (sh.kind == 0 || sh.layout < 0) return false;
    int layer = RoLayer();
    sRoMoving = false;
    if (sh.kind == 1) {
        if (sh.layout >= kRampLayoutCount) return false;
        const BPRampLayout &L = kRampLayouts[sh.layout];
        sRoKind = 1; sRoLayout = sh.layout;
        sRoMoving = sh.moving; sRoMoveA = sh.moveA; sRoMoveBaseX = sh.moveBaseX; sRoMoveT0 = sh.moveT0;
        for (int i = 0; i < L.n; i++) {
            BFVec3 pos, scale; BPQuat q;
            RoRampPose(L.r[i], i == 0 && sRoMoving ? RoRampX(0) : L.r[i].x, pos, q, scale);
            RoPiece(3, pos, q, scale, 0, layer, 3, "BowlingPlus ramp");
        }
        if (log) Bp175Log("ramps: \"%s\" (%d ramp%s)%s", L.name, L.n, L.n == 1 ? "" : "s", sRoMoving ? ", sliding" : "");
    } else if (sh.kind == 3) {
        if (sh.layout >= kGateLayoutCount) return false;
        const BPGateLayout &G = kGateLayouts[sh.layout];
        sRoKind = 3; sRoLayout = sh.layout;
        RoGates(G, layer);
        if (log) Bp175Log("ramps: gates \"%s\" (%d gate%s at %.1f m)", G.name, G.n, G.n == 1 ? "" : "s", G.y);
    } else {
        if (sh.layout >= kStoolLayoutCount) return false;
        const BPStoolLayout &L = kStoolLayouts[sh.layout];
        sRoKind = 2; sRoLayout = sh.layout;
        for (int i = 0; i < L.n; i++) RoStool(sLaneX + L.s[i].x, sFoulY + L.s[i].y, layer);
        if (log) Bp175Log("ramps: obstacles \"%s\" (%d barstool%s)", L.name, L.n, L.n == 1 ? "" : "s");
    }
    if (!sRoParts) { sRoKind = 0; sRoLayout = -1; sRoMoving = false; sRoFails++; sRoWhy = "couldn't make the pieces"; return false; }
    sRoWhy = "on the lane";
    return true;
}

static bool RoBuild(bool lastFrame) {              // a new random layout for a new rack
    RoShot sh = { 0, -1, false, 0, 0, 0 };
    // which kinds are on (Ramps, Barstools, Gates in the menu; all off counts as all on), picked in proportion to
    // their number of layouts
    bool useR = gBF.roRamps, useS = gBF.roStools, useG = gBF.roGates;
    if (!useR && !useS && !useG) useR = useS = useG = true;
    int nR = useR ? kRampLayoutCount : 0, nS = useS ? kStoolLayoutCount : 0, nG = useG ? kGateLayoutCount : 0;
    int roll = (int)(RoRand() % (uint32_t)(nR + nS + nG));
    int kind = roll < nR ? 1 : roll < nR + nS ? 2 : 3;
    if (useR && lastFrame && RoRand() % 100 < 45) { kind = 1; sh.moving = true; }
    if (kind == 3) {
        int pick;
        for (int tries = 0; ; tries++) { pick = (int)(RoRand() % (uint32_t)kGateLayoutCount); if (pick != sRoLastGate || tries > 20) break; }
        sh.kind = 3; sh.layout = pick; sRoLastGate = pick;
    } else if (kind == 1) {
        int pick;
        for (int tries = 0; ; tries++) {
            pick = (int)(RoRand() % (uint32_t)kRampLayoutCount);
            if (tries > 20) break;
            if (pick == sRoLastLayout) continue;
            if (sh.moving && kRampLayouts[pick].n != 1) continue;              // only single ramps slide
            if (sh.moving && kRampLayouts[pick].r[0].w > 0.6f) continue;
            break;
        }
        const BPRampLayout &L = kRampLayouts[pick];
        if (sh.moving && L.n != 1) sh.moving = false;
        sh.kind = 1; sh.layout = pick; sRoLastLayout = pick;
        if (sh.moving) {
            sh.moveA = 0.5f - 0.5f * L.r[0].w - 0.02f;
            sh.moveBaseX = 0;
            float s0 = sh.moveA > 0.01f ? fmaxf(-1.0f, fminf(1.0f, L.r[0].x / sh.moveA)) : 0.0f;
            sh.moveT0 = BP175_CLOCK - asinf(s0) / 6.2831853f * 7.0;   // it starts where the layout puts it
        }
    } else {
        int pick;
        for (int tries = 0; ; tries++) { pick = (int)(RoRand() % (uint32_t)kStoolLayoutCount); if (pick != sRoLastStool || tries > 20) break; }
        sh.kind = 2; sh.layout = pick; sRoLastStool = pick;
    }
    sRoLive = sh;
    sRoShowing = -1;
    if (!RoBuildShot(sh, true)) return false;
    sRoBuilds++;
    return true;
}

static float RoRampX(int i) {                       // a ramp's x now (lane-relative), sliding in the last frame
    const BPRampLayout &L = kRampLayouts[sRoLayout];
    if (!sRoMoving) return L.r[i].x;
    if (sRoReplayX == sRoReplayX) return sRoReplayX;   // a replay: where it was when the ball was where it is now
    double t = BP175_CLOCK - sRoMoveT0;
    return sRoMoveBaseX + sRoMoveA * sinf((float)(t * 6.2831853 / 7.0));
}

static void RoMoveTick() {
    if (!sRoMoving || sRoKind != 1 || sRoParts < 1) return;
    void *go = sRoPart[0].get();
    bool ok = false;
    void *tr = go ? (void *)Invoke(N.GO_getTransform, go, nullptr, &ok) : nullptr;
    if (!ok || !tr) return;
    BFVec3 pos, scale; BPQuat q;
    RoRampPose(kRampLayouts[sRoLayout].r[0], RoRampX(0), pos, q, scale);
    void *pa[] = { &pos };
    Invoke(sRoSetPos, tr, pa);
}

// the shot scores 0: the ball goes into the nearer gutter, keeping its speed down the lane. It's put just above the
// gutter's middle (x +-0.649 m), clear of the lane edge, the planks and the dividers, and drops in: the engine would
// push an overlapping ball out at any speed (InventaryData.ResetRigidBody sets its max depenetration to 100000).
static void RoToGutter(const BFVec3 &p, const char *why, float speed = 0) {   // speed: down the gutter (0: the ball's own)
    void *rb = BallBody();
    BFVec3 v = { 0, 0, 0 };
    if (!rb || !sRoRbSetPos || !BpBallVel(rb, v)) return;
    float side = p.x - sLaneX >= 0 ? 1.0f : -1.0f;
    BFVec3 to = { sLaneX + side * 0.649f, p.y, sLaneZ + 0.115f };
    void *pa[] = { &to };
    Invoke(sRoRbSetPos, rb, pa);
    BFVec3 nv = { 0, speed > 0 ? speed : fmaxf(v.y, 2.0f) * 0.9f, 0 };
    void *va[] = { &nv };
    Invoke(N.RB_setVel, rb, va);
    Bp175Log("ramps: %s, 0 for this shot", why);
}

static float SegDist2(float ax, float ay, float bx, float by, float px, float py) {   // point to segment, squared
    float dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy;
    float t = l2 > 1e-8f ? ((px - ax) * dx + (py - ay) * dy) / l2 : 0;
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    float qx = ax + t * dx - px, qy = ay + t * dy - py;
    return qx * qx + qy * qy;
}

static bool RoOnRamp(const BFVec3 &p) {           // over a ramp's footprint (or just before it)
    if (sRoKind != 1 || sRoLayout < 0) return false;
    const BPRampLayout &L = kRampLayouts[sRoLayout];
    float lx = p.x - sLaneX, ly = p.y - sFoulY;
    for (int i = 0; i < L.n; i++) {
        const BPRamp &r = L.r[i];
        float back = r.y0 + r.h / tanf(r.deg * 0.0174533f);
        if (ly > r.y0 - 0.3f && ly < back + 0.05f && fabsf(lx - RoRampX(i)) < 0.5f * r.w + 0.12f) return true;
    }
    return false;
}

// the ball meets a barstool (it has no collider of its own): it bounces off the legs like off a heavy steel stand.
// Put it where it touched (kStoolReach from the stool's middle), reflect its velocity off the contact normal with some
// loss, scrub most of its spin (so the hook can't bring it back) and keep it going down the lane and off to the side the
// contact points to, fast enough to reach the gutter before the pins: a shot that hits a barstool scores 0.
static bool RoStoolBounce(const BFVec3 &p, int i) {
    const BPStoolLayout &L = kStoolLayouts[sRoLayout];
    void *rb = BallBody();
    BFVec3 v = { 0, 0, 0 };
    if (!rb || !BpBallVel(rb, v)) return false;
    float sx = L.s[i].x, sy = L.s[i].y;
    float ax = sRoPrev.x - sLaneX, ay = sRoPrev.y - sFoulY, bx = p.x - sLaneX, by = p.y - sFoulY;
    float R = kStoolReach, cx = bx, cy = by;
    float fx = ax - sx, fy = ay - sy, dx = bx - ax, dy = by - ay;
    float qa = dx * dx + dy * dy, qb = 2 * (fx * dx + fy * dy), qc = fx * fx + fy * fy - R * R;
    float db = sqrtf((bx - sx) * (bx - sx) + (by - sy) * (by - sy));
    bool inside = db < R - 0.01f;                   // the ball's centre is in the stool's reach right now
    if (qc <= 0) {                                  // already inside at the last frame: push out from where it is now
        if (!inside) return false;                  // ...and it's on its way out
        float ox = bx - sx, oy = by - sy;
        if (db < 1e-4f) { ox = dx; oy = dy; db = sqrtf(ox * ox + oy * oy); }
        if (db < 1e-4f) { ox = 1; oy = 0; db = 1; }
        cx = sx + ox / db * R; cy = sy + oy / db * R;
    } else if (qa > 1e-8f) {                        // first touch along the frame's path
        float disc = qb * qb - 4 * qa * qc;
        float t = disc > 0 ? (-qb - sqrtf(disc)) / (2 * qa) : 1;
        t = t < 0 ? 0 : t > 1 ? 1 : t;
        cx = ax + t * dx; cy = ay + t * dy;
    }
    float nx = cx - sx, ny = cy - sy, nl = sqrtf(nx * nx + ny * ny);
    if (nl < 1e-4f) return false;
    nx /= nl; ny /= nl;
    float vn = v.x * nx + v.y * ny;
    if (vn >= 0 && !inside) return false;           // moving away from it already
    float speed = sqrtf(v.x * v.x + v.y * v.y);
    if (speed < 0.3f) return false;
    // reflect: restitution 0.45 along the normal, some friction along the leg (a ball found already inside and
    // leaving is just put back outside, going the way it was)
    float e = 0.45f;
    float tx = v.x - vn * nx, ty = v.y - vn * ny;
    float vx = vn < 0 ? 0.85f * tx - e * vn * nx : v.x, vy = vn < 0 ? 0.85f * ty - e * vn * ny : v.y;
    // Off to the side the contact points to. Met head-on, to the nearer gutter (a coin toss for a stool in the middle):
    // the stools of a pair stand at the same distance, and a ball sent across the lane toward the other one bounced
    // between the two.
    float side = fabsf(nx) > 0.05f ? (nx > 0 ? 1.0f : -1.0f) : fabsf(sx) > 0.02f ? (sx > 0 ? 1.0f : -1.0f) : (RoRand() & 1) ? 1.0f : -1.0f;
    if (sRoStoolHit) {                              // a second stool in one throw: straight into the gutter
        sRoDecided = true;
        RoToGutter(p, "hit a second barstool", sRoStoolV);
        sRoBounces++;
        return true;
    }
    float out = 0.8f * speed;                       // what's left after the knock
    float pinsY = sLaneRef ? sHeadY - sFoulY : 18.263f;
    float left = fmaxf(pinsY - 0.9f - cy, 0.3f);
    float dist = 0.53f - side * cx + 0.05f;         // to just over the gutter's edge
    // Off to the side: fast enough to reach the gutter before the pins, and at least as fast as what bounced back off
    // the stool's front. Down the lane as it bounced, but never back into the stool (vx nx + vy ny >= 0 for a contact on
    // its front) and never back up the lane more steeply than one in two: a ball that meets a stool head-on bounces back
    // a little and off to the side, into the gutter, then down it (RoStoolsTick). 1.7.5 and 1.7.6's second build kept a
    // third of the speed going forward whatever the contact, so a ball that met a stool nearly head-on went into it again
    // every frame, slower each time, until it was too slow to bounce and rolled through; and one sent across the lane
    // from the inside of a pair bounced between the two (tools/tests/stools found both). The speed left is then taken
    // off evenly, so the direction stays.
    float need = 1.2f * dist / (left / fmaxf(vy, 0.35f * speed));
    float back = -e * vn * fabsf(ny);
    vx = side * fmaxf(fmaxf(need, fabsf(vx)), back);
    float vyMax = ny < -1e-3f ? vx * nx / -ny : 2.0f * fabsf(vx), vyMin = -0.5f * fabsf(vx);
    vy = fmaxf(fminf(vy, vyMax), vyMin);
    // Sent across the lane toward another stool (the inside of a pair side by side), it goes behind it (as far down the
    // lane as it may) or in front of it (as far back) if one of those is clear all the way to the gutter.
    auto clear = [&](float wy) {
        float t = dist / fmaxf(fabsf(vx), 1e-3f), ex = cx + vx * t, ey = cy + wy * t;
        for (int j = 0; j < L.n; j++)
            if (j != i && SegDist2(cx, cy, ex, ey, L.s[j].x, L.s[j].y) < (kStoolReach + 0.01f) * (kStoolReach + 0.01f)) return false;
        return true;
    };
    if (!clear(vy)) { if (clear(vyMax)) vy = vyMax; else if (clear(vyMin)) vy = vyMin; }
    float sp = sqrtf(vx * vx + vy * vy);
    if (sp > out) { vx *= out / sp; vy *= out / sp; }
    BFVec3 to = { sLaneX + cx, sFoulY + cy, p.z };
    BFVec3 nv = { vx, vy, v.z };
    if (sRoRbSetPos) { void *pa[] = { &to }; Invoke(sRoRbSetPos, rb, pa); }
    void *va[] = { &nv };
    Invoke(N.RB_setVel, rb, va);
    if (N.RB_getAngVel && N.RB_setAngVel) {         // the knock takes most of the spin off
        bool ok = false;
        Il2CppObject *bw = Invoke(N.RB_getAngVel, rb, nullptr, &ok);
        if (ok && bw) {
            BFVec3 w = *(BFVec3 *)Unbox(bw);
            BFVec3 nw = { w.x * 0.3f, w.y * 0.3f, w.z * 0.3f };
            void *wa[] = { &nw };
            Invoke(N.RB_setAngVel, rb, wa);
        }
    }
    if (!sRoStoolHit) { sRoStoolHits++; sRoStoolT = BP175_CLOCK; sRoStoolV = fmaxf(0.5f * speed, 3.0f); }
    sRoStoolHit = true;
    sRoBounces++;
    Bp175Log("ramps: bounced off barstool %d (%.2f, %.2f) -> (%.2f, %.2f), 0 for this shot", i + 1, v.x, v.y, vx, vy);
    return true;
}

// the throw among barstools, each frame (p: the ball; lx, ly, lz: the same against the lane's centre, foul line and
// surface). The stools are looked at before the gutter: a fast ball at a low frame rate can cross a stool's reach and
// the lane's edge in one frame (up to 1.7.6's second build it was then just taken as in the gutter, through the leg).
// After a stool, once the ball is over the gutter (or 2.5 s on, wherever it is), it goes down the gutter like after
// a gate: a ball sent along the stool's edge to the side has little speed down the lane.
static void RoStoolsTick(const BFVec3 &p, float lx, float ly, float lz) {
    const BPStoolLayout &L = kStoolLayouts[sRoLayout];
    float lastY = 0;
    float ax = sRoPrev.x - sLaneX, ay = sRoPrev.y - sFoulY;
    bool gutter = ly > 0.3f && fabsf(lx) > 0.58f;
    int bounces = sRoBounces;
    for (int i = 0; i < L.n; i++) {
        lastY = fmaxf(lastY, L.s[i].y);
        float d2 = SegDist2(ax, ay, lx, ly, L.s[i].x, L.s[i].y);
        if (lz < 0.70f && d2 < sRoStoolMin * sRoStoolMin) sRoStoolMin = sqrtf(d2);
        if (lz < 0.70f && d2 < kStoolReach * kStoolReach && RoStoolBounce(p, i)) break;
    }
    if (sRoBounces != bounces) return;             // just bounced: it's back on the lane at the stool
    if (sRoStoolHit && (fabsf(lx) > 0.56f || BP175_CLOCK - sRoStoolT > 2.5)) {
        sRoDecided = true;
        RoToGutter(p, "hit a barstool", sRoStoolV);
        return;
    }
    if (gutter) { sRoDecided = true; return; }     // in a gutter already: 0 anyway
    if (!sRoStoolHit && ly > lastY + 0.5f) {                              // cleared them
        sRoDecided = true;
        if (sRoStoolMin < kStoolReach - 0.03f) {   // shouldn't happen: it came that close and wasn't bounced
            sRoPassed++;
            Bp175Log("ramps: the ball came within %.2f m of a barstool's middle without a bounce", sRoStoolMin);
        }
    }
    // after a barstool the shot is 0: a ball that is somehow still on the lane near the pins goes in the gutter
    float pinsY = sLaneRef ? sHeadY - sFoulY : 18.263f;
    if (sRoStoolHit && !sRoDecided && ly > pinsY - 1.2f) {
        sRoDecided = true;
        sRoLateGutters++;
        RoToGutter(p, "still on the lane after a barstool");
    }
}

static void RoSnapStart();
static void RoSnapSample(const BFVec3 &p);

// the ball meets a gate's panel: it's put against the face, bounces back a little and runs along the face toward the
// nearer gutter, spin mostly gone; RoThrowTick sends it down the gutter once it's there. The shot scores 0.
static bool RoGateBounce(const BFVec3 &p, float cx, float face, int i) {
    void *rb = BallBody();
    BFVec3 v = { 0, 0, 0 };
    if (!rb || !BpBallVel(rb, v) || v.y <= 0.2f) return false;
    float speed = sqrtf(v.x * v.x + v.y * v.y);
    float side = fabsf(cx) > 0.01f ? (cx > 0 ? 1.0f : -1.0f) : ((RoRand() & 1) ? 1.0f : -1.0f);
    float vx = side * fminf(fmaxf(0.55f * speed, 2.0f), 5.0f), vy = -fminf(0.15f * v.y, 0.8f);
    BFVec3 to = { sLaneX + cx, sFoulY + face - 0.005f, p.z };
    BFVec3 nv = { vx, vy, fminf(v.z, 0.0f) };
    if (sRoRbSetPos) { void *pa[] = { &to }; Invoke(sRoRbSetPos, rb, pa); }
    void *va[] = { &nv };
    Invoke(N.RB_setVel, rb, va);
    if (N.RB_getAngVel && N.RB_setAngVel) {
        bool ok = false;
        Il2CppObject *bw = Invoke(N.RB_getAngVel, rb, nullptr, &ok);
        if (ok && bw) {
            BFVec3 w = *(BFVec3 *)Unbox(bw);
            BFVec3 nw = { w.x * 0.2f, w.y * 0.2f, w.z * 0.2f };
            void *wa[] = { &nw };
            Invoke(N.RB_setAngVel, rb, wa);
        }
    }
    sRoGateHit = true;
    sRoGateT = BP175_CLOCK;
    sRoGateV = fmaxf(0.6f * speed, 3.0f);
    sRoGateHits++;
    Bp175Log("ramps: hit gate %d at x %.2f (%.2f m/s), off to the %s gutter, 0 for this shot", i + 1, cx, speed, side > 0 ? "2-pin side" : "7-pin side");
    return true;
}

static void RoPinsStart();                       // (the last frame's pins, below)

static void RoThrowTick() {
    BFVec3 p;
    if (!BpBallPos(p)) return;
    if (!sRoThrow) {
        void *rb = BallBody();
        BFVec3 v;
        // let go: off the hand (not kinematic) and moving. Up to 1.7.6's second build a ball still in the hand
        // swinging faster than 1 m/s counted, and the damper below then worked on the swing (see DampTick).
        if (!rb || InvokeBool(N.RB_isKinematic, rb, nullptr, true) || !BpBallVel(rb, v) || v.x * v.x + v.y * v.y < 1.0f) return;
        sRoThrow = true; sRoThrew = true; sRoDecided = false; sRoHit = false; sRoAirEarly = false; sRoPrev = p;
        sRoStoolHit = false; sRoLateDone = false; sRoGateHit = false; sRoStoolMin = 9;
        DampStart(8.0);
        RoSnapStart();
        RoPinsStart();
    }
    RoSnapSample(p);
    if (sRoGateHit && !sRoDecided) {               // bounced off a gate: once it's over the gutter, down the gutter
        if (fabsf(p.x - sLaneX) > 0.56f || BP175_CLOCK - sRoGateT > 1.5) {
            sRoDecided = true;
            RoToGutter(p, "hit a gate", sRoGateV);
        }
        sRoPrev = p;
        return;
    }
    if (sRoDecided || sRoKind == 0 || sRoLayout < 0) { sRoPrev = p; return; }
    float lx = p.x - sLaneX, ly = p.y - sFoulY, lz = p.z - sLaneZ;
    // in a gutter already: 0 anyway (past the foul line, the ball's centre 5 cm past the lane's edge: it's going in);
    // barstools look first (RoStoolsTick)
    if (sRoKind != 2 && ly > 0.3f && fabsf(lx) > 0.58f) { sRoDecided = true; sRoPrev = p; return; }
    if (sRoKind == 1) {
        const BPRampLayout &L = kRampLayouts[sRoLayout];
        float lastBack = 0, firstY0 = 1e9f;
        for (int i = 0; i < L.n; i++) firstY0 = fminf(firstY0, L.r[i].y0);
        if (ly < firstY0 - 0.2f && lz > 0.16f) sRoAirEarly = true;          // lofted before the ramps
        for (int i = 0; i < L.n; i++) {
            const BPRamp &r = L.r[i];
            float th = r.deg * 0.0174533f, back = r.y0 + r.h / tanf(th);
            lastBack = fmaxf(lastBack, back);
            float dx = fabsf(lx - RoRampX(i));
            bool on = false;
            if (ly >= r.y0 && ly <= back && dx <= 0.5f * r.w + 0.02f) {
                float hs = (ly - r.y0) * tanf(th);              // the ramp's surface under the ball
                on = hs > 0.025f && lz >= 0.108f + 0.5f * hs && lz <= 0.108f + hs + 0.15f;
            }
            // riding the ramp's side edge: the ball's centre is just outside the ramp but the ball sits on its corner,
            // lifted off the lane (it rolls off the side, still going for the pins)
            if (!on && ly >= r.y0 && ly <= back && dx <= 0.5f * r.w + 0.10f) {
                float hs = (ly - r.y0) * tanf(th);
                on = hs > 0.03f && lz >= 0.108f + 0.02f && lz <= 0.108f + hs + 0.15f;
            }
            // just past it and flying (a slow frame can skip the climb itself), unless it was lofted over everything
            if (!on && !sRoAirEarly && ly > back && ly < back + 2.5f && dx < 0.5f * r.w + 0.3f && lz > 0.19f) on = true;
            if (on) {
                sRoHit = true;
                sRoDecided = true;
                sRoHits++;
                Bp175Log("ramps: over ramp %d of \"%s\"", i + 1, L.name);
                break;
            }
        }
        if (!sRoDecided && ly > lastBack + 0.6f) {
            sRoDecided = true;
            sRoMisses++;
            RoToGutter(p, "missed the ramp");
        }
    } else if (sRoKind == 3) {
        const BPGateLayout &G = kGateLayouts[sRoLayout];
        float face = G.y - 0.5f * kGateThick - 0.108f;   // the ball's centre when it meets a panel's face
        float ax = sRoPrev.x - sLaneX, ay = sRoPrev.y - sFoulY;
        if (ay < face && ly >= face && lz - 0.108f < kGateBottom + kGateTall) {   // reached the line, not flying over
            float t = (face - ay) / fmaxf(ly - ay, 1e-5f), cx = ax + t * (lx - ax);
            for (int i = 0; i < G.n; i++) {
                float x0 = fmaxf(G.g[i].x0, -kGateEdge), x1 = fminf(G.g[i].x1, kGateEdge);
                if (cx >= x0 - 0.10f && cx <= x1 + 0.10f && RoGateBounce(p, cx, face, i)) break;
            }
        }
        if (!sRoGateHit && ly > G.y + 0.5f) sRoDecided = true;           // through the opening
    } else RoStoolsTick(p, lx, ly, lz);
    sRoPrev = p;
}

// ---- replays: show the layout each shot was bowled on ----
// A new rack gets a new layout as soon as the pins are reset, so a replay watched later would show the wrong lane.
// Every shot bowled on a layout keeps a snapshot: the layout, the replay's own frame and throw numbers, and where the
// ball crossed the foul line and its breakpoint, read from the game's recording (RunPsycsTest.replayManager) through
// ReplayManager's own getters. In the replayer, the playing ReplayManager (ReplayerInterfaceManager.replayManagers
// [curRecordId], or any that is playing) is asked the same things; the snapshot that matches is put on the lane,
// nothing if none does (a shot from before, or with no obstacles), and the rack's layout comes back after the replay.
// A sliding ramp follows the ball: its x was sampled against the ball's distance down the lane while it was bowled.
struct RoSnap {
    RoShot shot;
    int frame, thr;                                // ReplayData.FrameIndex / ThrowIndex
    BFVec3 foul, brk;                              // the ball after the foul line, at the breakpoint
    int n;                                         // a sliding ramp's x against the ball's y
    float sy[96], sx[96];
    bool used, keyed;
    uint32_t seq;
};
static const int kRoSnaps = 24;
static RoSnap sRoSnaps[kRoSnaps];
static uint32_t sRoSnapSeq = 0;
static int sRoSnapNext = 0, sRoCurSnap = -1, sRoSnapsMade = 0, sRoReplayMatches = 0, sRoReplayUnknown = 0;
static ObjRef sRoRecMgr, sRoRecData, sRoPlayData;
static bool sRoRpLooked = false;
static int sRoOffRec = -1, sRoOffPrac = -1, sRoOffIface = -1, sRoOffMgrs = -1, sRoOffCur = -1;
static const MethodInfo *sRmData = nullptr, *sRmPlayed = nullptr, *sRmFoul = nullptr, *sRmBrk = nullptr, *sRmNow = nullptr,
                        *sRdFrame = nullptr, *sRdThrow = nullptr, *sRdCount = nullptr;
static int sRoRecFrames = 0;

static int RoTypedOff(Il2CppClass *k, const char *name, const char *type) {
    char tn[160];
    return k && FieldTypeName(k, name, tn, sizeof(tn)) && !strcmp(tn, type) ? FieldOffset(k, name) : -1;
}

static bool RoReplayResolve() {
    if (sRoRpLooked) return sRmData && sRdFrame;
    sRoRpLooked = true;
    Il2CppClass *rm = FindClass("", "ReplayManager"), *rd = FindClass("", "ReplayData"), *ri = FindClass("", "ReplayerInterfaceManager");
    if (!rm || !rd || !N.RunPsycsTest) return false;
    sRoOffRec = RoTypedOff(N.RunPsycsTest, "replayManager", "ReplayManager");
    sRoOffPrac = RoTypedOff(N.RunPsycsTest, "replayPractice", "ReplayManager");
    sRoOffIface = RoTypedOff(N.RunPsycsTest, "manReplayInterface", "ReplayerInterfaceManager");
    sRoOffMgrs = RoTypedOff(ri, "replayManagers", "ReplayManager[]");
    sRoOffCur = RoTypedOff(ri, "curRecordId", "System.Int32");
    sRmData = XM(rm, "get_Data", 0);
    sRmPlayed = XM(rm, "get_IsPlayed", 0);
    sRmFoul = XM(rm, "GetBallPositionAfterFoulFrame", 0);
    sRmBrk = XM(rm, "GetBallPositionAtBreakpointFrame", 0);
    sRmNow = XM(rm, "GetBallPositionAtCurrentFrame", 0);
    sRdFrame = XM(rd, "get_FrameIndex", 0);
    sRdThrow = XM(rd, "get_ThrowIndex", 0);
    sRdCount = XM(rd, "get_FrameCount", 0);
    Bp175Log("ramps: replay lookup rec %d practice %d iface %d managers %d cur %d methods %d", sRoOffRec, sRoOffPrac, sRoOffIface,
             sRoOffMgrs, sRoOffCur, (sRmData && sRmPlayed && sRmFoul && sRmBrk && sRmNow && sRdFrame && sRdThrow) ? 1 : 0);
    return sRmData && sRdFrame;
}

static bool RoZero(const BFVec3 &a) { return a.x == 0 && a.y == 0 && a.z == 0; }

static bool RoVecOf(const MethodInfo *m, void *obj, BFVec3 &out) {
    if (!m || !obj) return false;
    bool ok = false;
    Il2CppObject *b = Invoke(m, obj, nullptr, &ok);
    if (!ok || !b) return false;
    out = *(BFVec3 *)Unbox(b);
    return true;
}

// the shot's key, from a ReplayManager holding its data
static bool RoReplayKey(void *mgr, void *&data, int &frame, int &thr, BFVec3 &foul, BFVec3 &brk) {
    bool ok = false;
    data = mgr && sRmData ? (void *)Invoke(sRmData, mgr, nullptr, &ok) : nullptr;
    if (!ok || !data) return false;
    frame = sRdFrame ? InvokeInt(sRdFrame, data, nullptr, -1) : -1;
    thr = sRdThrow ? InvokeInt(sRdThrow, data, nullptr, -1) : -1;
    foul = brk = BFVec3{ 0, 0, 0 };
    RoVecOf(sRmFoul, mgr, foul);
    RoVecOf(sRmBrk, mgr, brk);
    return true;
}

static void RoSnapStart() {                       // a throw on a layout begins
    if (sRoKind == 0 || sRoShowing != -1 || !RoReplayResolve()) { sRoCurSnap = -1; return; }
    RoSnap &sn = sRoSnaps[sRoSnapNext];
    sRoCurSnap = sRoSnapNext;
    sRoSnapNext = (sRoSnapNext + 1) % kRoSnaps;
    sn.shot = sRoLive;
    sn.frame = sn.thr = -1;
    sn.foul = sn.brk = BFVec3{ 0, 0, 0 };
    sn.n = 0;
    sn.used = true;
    sn.keyed = false;
    sn.seq = ++sRoSnapSeq;
    sRoSnapsMade++;
    void *rpt = sRPT.get();
    void *mgr = rpt && sRoOffRec >= 0 ? At<void *>(rpt, sRoOffRec) : nullptr;
    sRoRecMgr.set(mgr);
    bool ok = false;
    void *data = mgr ? (void *)Invoke(sRmData, mgr, nullptr, &ok) : nullptr;
    sRoRecData.set(ok ? data : nullptr);
    sRoRecFrames = 0;
}

static void RoSnapSample(const BFVec3 &p) {      // a sliding ramp's x against the ball's distance down the lane
    if (sRoCurSnap < 0 || !sRoMoving) return;
    RoSnap &sn = sRoSnaps[sRoCurSnap];
    float ly = p.y - sFoulY;
    if (sn.n >= 96 || (sn.n && ly < sn.sy[sn.n - 1] + 0.2f)) return;
    sn.sy[sn.n] = ly;
    sn.sx[sn.n] = RoRampX(0);
    sn.n++;
}

static void RoSnapKeyTick() {                     // after the throw: read the recording's key (kept up to date until
    if (sRoCurSnap < 0 || sFrame % 10 != 0) return;   // the next throw, in case the game fills it in late)
    void *mgr = sRoRecMgr.get();
    void *data = nullptr, *was = sRoRecData.get();
    RoSnap &sn = sRoSnaps[sRoCurSnap];
    int frame, thr;
    BFVec3 foul, brk;
    if (!RoReplayKey(mgr, data, frame, thr, foul, brk)) return;
    // the recording moved on (the game reuses its ReplayData: StartRecord clears it): keep what we read
    int count = sRdCount ? InvokeInt(sRdCount, data, nullptr, -1) : -1;
    if ((was && data != was) || count < sRoRecFrames) { sRoCurSnap = -1; return; }
    sRoRecFrames = count;
    sn.frame = frame; sn.thr = thr; sn.foul = foul; sn.brk = brk;
    sn.keyed = frame >= 0 || !RoZero(foul) || !RoZero(brk);
}

static void *RoReplayPlayer() {                   // the ReplayManager the replayer is playing
    void *rpt = sRPT.get();
    if (!rpt) return nullptr;
    void *first = nullptr;
    void *iface = sRoOffIface >= 0 ? At<void *>(rpt, sRoOffIface) : nullptr;
    if (iface && Alive(iface) && sRoOffMgrs >= 0) {
        Il2CppArray *a = At<Il2CppArray *>(iface, sRoOffMgrs);
        int cur = sRoOffCur >= 0 ? At<int>(iface, sRoOffCur) : -1;
        if (a && cur >= 0 && (size_t)cur < Len(a)) {
            first = ((void **)Data(a))[cur];
            if (first && sRmPlayed && InvokeBool(sRmPlayed, first, nullptr, false)) return first;
        }
        for (size_t i = 0; a && i < Len(a); i++) {
            void *m = ((void **)Data(a))[i];
            if (m && sRmPlayed && InvokeBool(sRmPlayed, m, nullptr, false)) return m;
        }
    }
    int offs[2] = { sRoOffPrac, sRoOffRec };
    for (int o : offs) {
        void *m = o >= 0 ? At<void *>(rpt, o) : nullptr;
        if (m && sRmPlayed && InvokeBool(sRmPlayed, m, nullptr, false)) return m;
    }
    return first;
}

static void RoReplayTick() {
    if (!RoReplayResolve()) return;
    void *mgr = RoReplayPlayer();
    void *data = nullptr;
    int frame = -1, thr = -1;
    BFVec3 foul, brk;
    if (!mgr) return;
    if (sFrame % 5 == 0 || sRoShowing == -1) {
        if (!RoReplayKey(mgr, data, frame, thr, foul, brk)) return;
        bool fresh = data != sRoPlayData.get() || sRoShowing == -1;
        if (fresh) {
            sRoPlayData.set(data);
            int best = -2;
            float bestD = 0.06f;
            for (int k = 0; k < kRoSnaps; k++) {
                const RoSnap &sn = sRoSnaps[k];
                if (!sn.used || !sn.keyed || sn.frame != frame || sn.thr != thr) continue;
                // across the lane and up only: a saved replay may keep fewer frames (its compression), so the frame
                // nearest the foul line or the breakpoint can sit a step further down the lane, but hardly to the side
                float d = 0;
                if (!RoZero(foul) && !RoZero(sn.foul)) d += fabsf(foul.x - sn.foul.x) + fabsf(foul.z - sn.foul.z);
                if (!RoZero(brk) && !RoZero(sn.brk)) d += fabsf(brk.x - sn.brk.x);
                if (RoZero(foul) && RoZero(brk)) d = 0.05f;   // no positions to go by: the latest shot with these numbers
                if (d < bestD || (d == bestD && best >= 0 && sn.seq > sRoSnaps[best].seq)) { bestD = d; best = k; }
            }
            if (best != sRoShowing) {
                sRoReplayX = NAN;
                if (best >= 0) {
                    if (RoBuildShot(sRoSnaps[best].shot, false)) sRoReplayMatches++;
                    Bp175Log("ramps: replay of frame %d throw %d shows its layout (snapshot %d, off by %.3f m)", frame + 1, thr + 1, best, bestD);
                } else {
                    RoClear(nullptr);
                    sRoReplayUnknown++;
                    Bp175Log("ramps: replay of frame %d throw %d: no layout recorded for it, lane left clear", frame + 1, thr + 1);
                }
                sRoShowing = best;
            }
        }
    }
    if (sRoShowing >= 0 && sRoMoving && sRoKind == 1) {   // the sliding ramp, where it was when the ball was here
        const RoSnap &sn = sRoSnaps[sRoShowing];
        BFVec3 b;
        if (sn.n > 0 && RoVecOf(sRmNow, mgr, b)) {
            float ly = b.y - sFoulY, x = sn.sx[0];
            if (ly >= sn.sy[sn.n - 1]) x = sn.sx[sn.n - 1];
            else for (int i = 1; i < sn.n; i++)
                if (ly < sn.sy[i]) {
                    float t = (ly - sn.sy[i - 1]) / fmaxf(sn.sy[i] - sn.sy[i - 1], 1e-4f);
                    t = t < 0 ? 0 : t;
                    x = sn.sx[i - 1] + t * (sn.sx[i] - sn.sx[i - 1]);
                    break;
                }
            sRoReplayX = x;
            RoMoveTick();
        }
    }
}

static void RoReplayDone() {                      // out of the replayer: the rack's own layout again
    if (sRoShowing == -1) return;
    sRoShowing = -1;
    sRoReplayX = NAN;
    sRoPlayData.set(nullptr);
    if (sRoLive.kind) RoBuildShot(sRoLive, false);
    else RoClear(nullptr);
}

// A ball that was in the air came down and bounced since the last look: going up now and coming down then (a bounce
// at 60 looks a second can already be 2 cm up when it's seen, so the height alone missed some, and the ball hopped), or
// going up fast just above the lane. Up to 10 cm above its rolling height (h); DampTick then puts it back on the lane
// with no upward speed.
static bool DampBounced(bool air, float vz, float prevVz, float h) {
    return air && vz > 0.05f && h < 0.10f && (prevVz < -0.4f || (h < 0.02f && vz > 0.25f));
}

static void DampTick() {
    if (sLoc != LOC_THROWING && sLoc != LOC_ON_PINDECK) { sDampUntil = 0; return; }
    if (BP175_CLOCK > sDampUntil || !N.RB_getVel || !N.RB_setVel) return;
    BFVec3 p, v;
    void *rb = BallBody();
    if (!rb || !BpBallPos(p)) return;
    // Only a ball off the hand. In the hand it's kinematic and the animation moves it: 1.7.6's second build caught the
    // swing coming up near the lane as a "bounce" and moved the ball (the hand let go of it in the wrong place, and the
    // replay recorded it there for a frame).
    if (InvokeBool(N.RB_isKinematic, rb, nullptr, true)) { sDampAir = false; sDampPrevVz = 0; return; }
    if (!BpBallVel(rb, v)) return;
    float rest = sLaneZ + 0.108f;
    if (sLaneRef && p.y > sHeadY - 0.7f) return;  // the pins: leave the ball alone
    if (fabsf(p.x - sLaneX) > 0.55f) return;      // in a gutter
    if (RoOnRamp(p)) return;                      // climbing a ramp
    if (p.z > rest + 0.03f) sDampAir = true;
    bool bounced = DampBounced(sDampAir, v.z, sDampPrevVz, p.z - rest);
    sDampPrevVz = v.z;
    if (bounced) {
        v.z = 0;
        void *a[] = { &v };
        Invoke(N.RB_setVel, rb, a);
        static const MethodInfo *setPos = nullptr;
        if (!setPos && N.Rigidbody) setPos = XM(N.Rigidbody, "set_position", 1, "UnityEngine.Vector3");
        // (2 mm above its rolling height: a ball pushed into the lane would be thrown out of it, the game lets the
        // engine push it out at any speed)
        if (setPos && p.z > rest + 0.008f) { BFVec3 q = { p.x, p.y, rest + 0.002f }; void *pa[] = { &q }; Invoke(setPos, rb, pa); }
        sDampHits++;
        sDampPrevVz = 0;
    }
}

static bool RoOnLane() { return sRoParts > 0; }
static uint16_t RoPinsUp();

static bool RoFullRack() { return RoPinsUp() == 0x3FF; }

static uint16_t RoPinsUp() {                       // the pins up for this rack (_kegsUp), bit i for pin i + 1
    void *rpt = sRPT.get();
    if (!rpt || N.rpt_kegsUp < 0) return 0;
    Il2CppArray *up = At<Il2CppArray *>(rpt, N.rpt_kegsUp);
    if (!up || Len(up) < 10) return 0;
    uint16_t m = 0;
    for (int i = 0; i < 10; i++) if (((bool *)Data(up))[i]) m |= (uint16_t)(1u << i);
    return m;
}

static bool RoPinState(int i, BFVec3 &pos, float &lean) {   // where kegel i is now, and how far it leans (degrees)
    Il2CppArray *k = TurnKegels();
    void *go = k && (size_t)i < Len(k) ? Elem(k, i) : nullptr;
    bool ok = false;
    void *tr = Alive(go) ? (void *)Invoke(N.GO_getTransform, go, nullptr, &ok) : nullptr;
    Il2CppObject *pb = ok && tr && X.tr_getPos ? Invoke(X.tr_getPos, tr, nullptr, &ok) : nullptr;
    if (!ok || !pb) return false;
    pos = *(BFVec3 *)Unbox(pb);
    lean = TurnPinLean(i);
    return lean >= 0;
}

// A new layout only for a new rack: the game's next frame (or a new game), or, in the last frame, the full rack the
// pinsetter sets after a strike or a spare. A full rack after a throw isn't enough: a shot the game takes back (a ball
// thrown off the lane onto the next one) and a first ball that knocks nothing down leave all ten standing too, and
// up to 1.7.6's second build each of those re-rolled the layout, so a bad one could be thrown away at will. The rack a
// layout was made for is the game, its frame, and, in the last frame, whether a full rack was set again since: pins
// seen down (in _kegsUp, or knocked over during a throw, RoPinsTick) and then all ten up. A layout taken off the lane
// by something else (a new scene) comes back the same while it's the same rack, even with pins down (it used to stay
// away until the next full rack).
static ObjRef sRoRackGame;
static int sRoRackFrame = -1, sRoKept = 0, sRoPinKnocks = 0;
static bool sRoRackLast = false, sRoSawDown = false, sRoReset = false;
static RoShot sRoKeep = { 0, -1, false, 0, 0, 0 };

static bool RoKindOn(int kind) {
    bool r = gBF.roRamps, s = gBF.roStools, g = gBF.roGates;
    if (!r && !s && !g) return true;
    return kind == 1 ? r : kind == 2 ? s : kind == 3 ? g : false;
}

// What to do at a calm moment. parts: obstacles on the lane; full: all ten pins up; threw: a ball thrown since they
// were made; info: the game's frame could be read; same: the same game and frame as when they were made; reset: a
// full rack set again since; restore: the layout made for this rack can be put back (its kind still picked in the
// menu); holding: the next ball is in the hand. A rack is only taken as the same one once the next ball is picked up:
// before that the game may not have moved on to its next frame yet.
enum { RACK_WAIT = 0, RACK_TRACK, RACK_KEEP, RACK_RESTORE, RACK_NEW };
static int RoRackDecide(bool parts, bool full, bool threw, bool info, bool same, bool reset, bool restore, bool holding) {
    if (!parts) {
        if (same && !reset && restore) return RACK_RESTORE;   // the same rack, pins down or not
        return full ? RACK_NEW : RACK_WAIT;
    }
    if (!full) return RACK_WAIT;
    if (!threw) return info ? RACK_TRACK : RACK_WAIT;   // no throw since it was made: the game catching up
    if (!same || reset) return RACK_NEW;
    return holding ? RACK_KEEP : RACK_WAIT;
}

// The last frame's pins during a throw. After a strike the game racks all ten again directly (VERIFIED_NOTES 5a), so
// _kegsUp never shows them down: the pins themselves are watched instead. A pin that stood when the ball was let go
// and now leans more than 30 degrees, or has moved 5 cm along or across the lane, or dropped 5 cm, was knocked. Only
// until 2 s after the ball reaches the pins (8 s after it's let go at most): what the pinsetter does with them after
// that isn't a knock.
static BFVec3 sRoPinAt[10];
static uint16_t sRoPinWatch = 0;
static double sRoPinT0 = 0, sRoPinAtPins = 0;

static void RoPinsStart() {                        // the ball is let go
    sRoPinWatch = 0;
    sRoPinT0 = BP175_CLOCK;
    sRoPinAtPins = 0;
    if (!sRoRackLast) return;
    uint16_t up = RoPinsUp();
    for (int i = 0; i < 10; i++) {
        float lean;
        if (up >> i & 1 && RoPinState(i, sRoPinAt[i], lean)) sRoPinWatch |= (uint16_t)(1u << i);
    }
}

static void RoPinsTick() {                         // during the throw, every 5 frames
    if (!sRoPinWatch || sFrame % 5 != 0) return;
    double now = BP175_CLOCK;
    BFVec3 b;
    if (!sRoPinAtPins && BpBallPos(b) && b.y > sHeadY - 0.2f) sRoPinAtPins = now;
    if ((sRoPinAtPins && now - sRoPinAtPins > 2.0) || now - sRoPinT0 > 8.0) { sRoPinWatch = 0; return; }
    for (int i = 0; i < 10; i++) {
        if (!(sRoPinWatch >> i & 1)) continue;
        BFVec3 p;
        float lean;
        if (!RoPinState(i, p, lean)) continue;
        float dx = p.x - sRoPinAt[i].x, dy = p.y - sRoPinAt[i].y;
        if (lean > 30.0f || dx * dx + dy * dy > 0.05f * 0.05f || p.z < sRoPinAt[i].z - 0.05f) {
            sRoSawDown = true;
            sRoPinKnocks++;
            sRoPinWatch = 0;
            return;
        }
    }
}

static void RoFallTick() {                         // every 5 frames outside the replayer
    if (sFrame % 5 != 0) return;
    if (!RoFullRack()) sRoSawDown = true;
    else if (sRoSawDown) sRoReset = true;
}

static void RoRackTick() {
    // once the rack is surely done: holding the ball, or a second and a half after the throw at the rack or the top screen
    bool calm = sLoc == LOC_START_POS || ((sLoc == LOC_BALL_RETURNER || sLoc == LOC_UPPER_SCREEN) && sFrame - sRoLastThrowFrame > 90);
    if (!calm || sFrame % 15 != 0 || !sLaneRef) return;
    bool full = RoFullRack();
    if (!full && sRoParts) return;
    void *g = GmGame();
    int cur = -1, count = 10;
    bool end = false;
    bool info = GmGameInfo(g, cur, count, end);
    bool same = info && g == sRoRackGame.get() && cur == sRoRackFrame;
    switch (RoRackDecide(sRoParts > 0, full, sRoThrew, info, same, sRoReset, sRoKeep.kind && RoKindOn(sRoKeep.kind), sLoc == LOC_START_POS)) {
    case RACK_WAIT: return;
    case RACK_TRACK: sRoRackGame.set(g); sRoRackFrame = cur; sRoRackLast = cur >= count - 1; return;
    case RACK_KEEP: sRoThrew = false; sRoKept++; return;
    case RACK_RESTORE:
        sRoLive = sRoKeep;
        sRoShowing = -1;
        if (RoBuildShot(sRoKeep, true)) { sRoThrew = false; sRoKept++; }
        return;
    default:
        if (!RoBuild(info && cur >= count - 1)) return;
        sRoThrew = false;
        sRoSawDown = sRoReset = false;
        sRoKeep = sRoLive;
        sRoRackGame.set(info ? g : nullptr);
        sRoRackFrame = info ? cur : -1;
        sRoRackLast = info && cur >= count - 1;
    }
}

static void RampsTick() {
    bool want = gBF.rampsMode && InPracticeOil() && sSettled && N.ok;
    if (!want) {
        if (sRoParts) RoClear(gBF.rampsMode ? "left Practice" : "mode off");
        sRoThrow = false; sRoShowing = -1; sRoReplayX = NAN; sRoLive.kind = 0; sRoCurSnap = -1;
        return;
    }
    if (!RoResolve()) return;
    if (sRoParts && !sRoPart[0].get()) { sRoParts = 0; sRoKind = 0; sRoLayout = -1; sRoThrew = true; }   // a new scene took them
    if (sLoc == LOC_REPLAYER) { RoReplayTick(); return; }   // replays show the shot's own layout
    RoReplayDone();
    RoFallTick();
    if (sLoc == LOC_THROWING || sLoc == LOC_ON_PINDECK) { sRoLastThrowFrame = sFrame; RoMoveTick(); RoThrowTick(); RoPinsTick(); return; }
    sRoThrow = false;
    RoSnapKeyTick();
    RoMoveTick();
    RoRackTick();
}

static void RampsScoreTick() {                    // the best game in this mode, frame 1 to the end
    if (sFrame % 30 != 0 || !sSettled) return;
    void *g = GmGame();
    int cur = 0, count = 0;
    bool end = false;
    if (!GmGameInfo(g, cur, count, end)) return;
    bool on = gBF.rampsMode && BpPractice();
    if (on && g != sRoGame.get()) {               // a game we haven't seen: counts only if it starts in this mode
        static const MethodInfo *empty = nullptr;
        if (!empty) empty = FindMethod(ClassOf(g), "isCurFrameEmpty", 0);
        sRoGame.set(g);
        sRoClean = cur == 0 && !end && (!empty || InvokeBool(empty, g, nullptr, false));
        sRoScored = false;
    } else if (!gBF.rampsMode && g == sRoGame.get() && !end) sRoClean = false;
    if (end && g == sRoGame.get() && sRoClean && !sRoScored) {
        sRoScored = true;
        int score = sGmScore ? InvokeInt(sGmScore, g, nullptr, -1) : -1;
        if (score < 0) return;
        sRoLastScore = score;
        if (score > gBF.rampsBest) {
            gBF.rampsBest = score;
            BFSaveConfig();
            Bp175Log("ramps: new best game %d", score);
        } else Bp175Log("ramps: game over, %d (best %d)", score, gBF.rampsBest);
    }
}

int BFRampsLastScore(void) { return sRoLastScore; }

static void GameModeTick() {
    if (sGmRestart && sFrame - sGmRestartAt >= 2) {
        // between shots only (the pattern screen, the rack, holding the ball); asked for elsewhere, it waits a while
        bool between = sLoc == LOC_UPPER_SCREEN || sLoc == LOC_BALL_RETURNER || sLoc == LOC_START_POS || sLoc == LOC_BOTTOM_MONITOR;
        if (BpPractice() && between) {
            sGmRestart = false;
            RoClear("restart");
            sRoThrew = true;
            sRoGame.set(nullptr);
            bool ok = GmRestartGame();
            Bp175Log("game mode %d: %s", BFGameModeNow(), ok ? "the game starts again at frame 1" : sGmWhy);
        } else if (sFrame - sGmRestartAt > 600) {
            sGmRestart = false;
            sGmWhy = "not in Practice between shots";
            Bp175Log("game mode %d: set, no restart (%s)", BFGameModeNow(), sGmWhy);
        }
    }
    RampsScoreTick();
}

// ---- left or right hand (1.8.1; was "backup ball", which mirrored the spin at release): the game's own setting ----
// The game's Settings switch (Bowling.GUI.SettingsManager.LeftRightLogic) is one call, GameParams.SetSetting(G_LEFT_HAND
// 12, 1 - slider): 1 = left. Everything that cares reads it when it needs it (RunPsycsTest.ReleaseBall at the throw,
// UpdateShoes, updateGloves, ReleaseManager), so the menu and the Quick bar make the same call (saved, as the game's own
// switch does) and show what the game has. Read here on the game's thread every half second, for any thread.
static volatile int sHand = -1, sHandWant = -1;   // the game's G_LEFT_HAND (-1 not read yet), and a change asked for
static int sHandSets = 0;
int BFLeftHand(void) { int w = sHandWant; return w >= 0 ? w : sHand; }   // a change asked for shows at once
void BFRequestLeftHand(int left) { sHandWant = left ? 1 : 0; }

static void HandTick() {
    int want = sHandWant;
    if (want >= 0 && sSettled) {
        sHandWant = -1;
        if (GameSettingSet(12, want, true)) { sHandSets++; Bp175Log("hand: %s (the game's setting)", want ? "left" : "right"); }
        sHand = GameSettingGet(12);
    } else if (sSettled && sFrame % 30 == 0) sHand = GameSettingGet(12);
}

static void Bp175Tick() {                         // after SpeedTick and SpinTick
    LaneRefTick();
    BallStatsTick();
    LoftTick();
    HandTick();
    RampsTick();
    DampTick();
    GameModeTick();
}

static void Bp175Debug(char *buf, size_t size) {
    snprintf(buf, size, "1.7.5: stats hidden=%d (%d panels, %d searches) | loft %.1f ft hud=%d throws=%d last vz %.2f h0 %.2f capped %d damped %d | lane x %.3f foul %.3f z %.4f ref=%d"
                        " | mode %d restarts %d (%s) | ramps on=%d kind %d layout %d moving %d parts %d oiled %d builds %d same rack %d (frame %d, last-frame pins knocked %d) fails %d (%s) hits %d misses %d stools %d bounces %d late %d stool pins %d best %d last %d clean %d | replays: shots kept %d showing %d matched %d unknown %d | gates hit %d | stool passes %d | kinds r%d s%d g%d | hand %d (1 left, the game's setting) set %d | loft swipe %d",
             sBsCount > 0 ? 1 : 0, sBsCount, sBsSearches, gBF.loftFt, gBF.loftHud ? 1 : 0, sLoftThrows, sLoftLastVz, sLoftLastH0, sLoftCapped, sDampHits, sLaneX, sFoulY, sLaneZ, sLaneRef ? 1 : 0,
             BFGameModeNow(), sGmRestarts, sGmWhy, gBF.rampsMode ? 1 : 0, sRoKind, sRoLayout, sRoMoving ? 1 : 0, sRoParts, sRoOiled, sRoBuilds, sRoKept, sRoRackFrame + 1, sRoPinKnocks, sRoFails, sRoWhy,
             sRoHits, sRoMisses, sRoStoolHits, sRoBounces, sRoLateGutters, sRoStoolPins, gBF.rampsBest, sRoLastScore, sRoClean ? 1 : 0,
             sRoSnapsMade, sRoShowing, sRoReplayMatches, sRoReplayUnknown, sRoGateHits, sRoPassed, gBF.roRamps ? 1 : 0, gBF.roStools ? 1 : 0, gBF.roGates ? 1 : 0,
             (int)sHand, sHandSets, gBF.loftSwipe ? 1 : 0);
}

// ---- platform bits for the 1.7.7 block below (Android)
#define OW_LOG "%s"
static std::string OwBallName(void *item) { return ItemName(item); }
static std::string OwCustomKey() { return sCustomAppliedId; }
static std::string OwFilePath(const char *name) { return BFDataDir() + "/" + name; }
static double OwClock() { return BFNow(); }
static std::string OwStr(void *s) { return Text(s); }

// ---- 1.7.7: realistic oil, don't re-oil, oil rings ----
// (shared by src/Game.mm and android/native/Game.cpp; OW_LOG, OwBallName, OwCustomKey, OwFilePath, OwClock and OwStr are set
// just above this block.) Practice only. The model is src/OilWear.h (tools/tests/oil), the ball types
// src/BallCovers.h (tools/tests/balls), the decisions below are checked by tools/tests/keepoil.
//  - Realistic oil (gBF.oilReal): every frame of a throw, the ball's contact walks the current pattern's live grid
//    (OilMatrix) through ow::Step, by the ball's cover, speed and spin; the game's own push (displacement_percent)
//    is 0 meanwhile and put back after. The lane's drawing is refreshed after each shot.
//  - Each ball (by item id) keeps the oil on its surface between throws; an oily ball grips a little less. The one
//    writer of InventaryData.rpmFactor is OwGripTick (the RPM boost's grip times the oily-ball grip).
//  - Don't re-oil (gBF.keepOil): after each shot the worn live grid is copied into the pattern's _sourceOilMatrix
//    (its clean grid kept here first), so the game's new-game reset puts the worn lane back. A different pattern,
//    Re-oil now, switching it off or leaving Practice puts the clean grid back. The worn lane is also saved to
//    kept_oil.bin and comes back the next time Practice opens with the same pattern.
#include "OilWear.h"
#include "BallCovers.h"
#include "TinyPng.h"
#include <atomic>
#include <map>
#include <mutex>
#include <string>
#include <vector>

static void OwLog(const char *fmt, ...) {
    char buf[300];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    BFLog(OW_LOG, (const char *)buf);
}

// ---- keep-oil decisions (begin)
// Pure decisions (tools/tests/keepoil cuts this part out and runs it).
enum { KEEP_NONE = 0, KEEP_SAVE = 1, KEEP_REOIL = 2, KEEP_RELEASE = 3 };
struct KeepIn { bool on = false, practice = false, haveBackup = false, keyChanged = false, shotEnded = false, reoil = false; };
// What Don't re-oil does this frame: keep the worn lane (SAVE), fresh oil (REOIL), or put the clean grid back (RELEASE).
static int KeepOilDecide(const KeepIn &k) {
    if (!k.practice || !k.on) return k.haveBackup ? KEEP_RELEASE : KEEP_NONE;   // leaving Practice / switched off
    if (k.haveBackup && k.keyChanged) return KEEP_RELEASE;                     // a different pattern
    if (k.reoil) return KEEP_REOIL;
    if (k.shotEnded) return KEEP_SAVE;
    return KEEP_NONE;
}
// The game's own oil push (displacement_percent) is 0 only while realistic oil runs in Practice (its replays included).
static bool OwDispZero(bool oilReal, bool practice) { return oilReal && practice; }
// InventaryData.rpmFactor's one writer multiplies these: the RPM boost's grip and the oily-ball grip, each while active.
static float OwGripWant(bool spinActive, float spinGrip, bool ringActive, float ringGrip) {
    return (spinActive ? spinGrip : 1.0f) * (ringActive ? ringGrip : 1.0f);
}
// ---- keep-oil decisions (end)

static const float kOwWearScale[3] = { 1.0f, 2.0f, 4.0f };   // Wear speed: Real, Faster, Fastest
static const float kOwBallRadius = 0.1085f;

// ---- the game's pieces: its oil push, the lane's size (found by name; fallbacks are the scene's lane)
static FieldInfo *sOwDisp = nullptr;
static int sOwResolved = 0;                 // 0 not yet, 1 done
static float sOwDispOrig = -1;              // the game's value while BowlingPlus holds it at 0
static char sOwDispWhere[120] = "not looked up yet";
static float sOwLaneW = 1.054f, sOwLaneL = 18.288f;
static char sOwLaneFrom[120] = "the scene's lane (fallback)";

// A static float field of k by one of `names`, if it holds a value in [lo, hi].
static FieldInfo *OwStaticFloat(Il2CppClass *k, const char *const *names, float lo, float hi, float *out, const char **used) {
    if (!k) return nullptr;
    for (int i = 0; names[i]; i++) {
        char tn[64] = "";
        if (FieldTypeName(k, names[i], tn, sizeof(tn)) && strcmp(tn, "System.Single") != 0) continue;
        FieldInfo *f = StaticField(k, names[i]);
        if (!f) continue;
        float v = -1;
        StaticRead(f, &v);
        if (v >= lo && v <= hi) { *out = v; *used = names[i]; return f; }
    }
    return nullptr;
}

static void OwResolve() {
    if (sOwResolved) return;
    sOwResolved = 1;
    static const char *const kDisp[] = { "displacement_percent", nullptr };
    static const char *const kOwners[] = { "BallSoundManager", "OilMapGenerator", "OilHeightToFriction", "GameParams", "RunPsycsTest", nullptr };
    for (int i = 0; kOwners[i] && !sOwDisp; i++) {
        float v = 0;
        const char *used = nullptr;
        sOwDisp = OwStaticFloat(FindClass("", kOwners[i]), kDisp, 0.0f, 1.0f, &v, &used);
        if (sOwDisp) snprintf(sOwDispWhere, sizeof(sOwDispWhere), "%s.displacement_percent (the game's %.2f)", kOwners[i], v);
    }
    if (!sOwDisp) snprintf(sOwDispWhere, sizeof(sOwDispWhere), "displacement_percent not found: the game's own push stays on too");
    static const char *const kW[] = { "LANE_WIDTH", "laneWidth", "ROAD_WIDTH", "roadWidth", "LANE_W", "TRACK_WIDTH", nullptr };
    static const char *const kL[] = { "LANE_LENGTH", "laneLength", "ROAD_LENGTH", "roadLength", "LANE_L", "TRACK_LENGTH", nullptr };
    float w = 0, l = 0;
    const char *uw = nullptr, *ul = nullptr;
    if (OwStaticFloat(N.GameParams, kW, 0.9f, 1.2f, &w, &uw)) sOwLaneW = w;
    if (OwStaticFloat(N.GameParams, kL, 17.0f, 19.5f, &l, &ul)) sOwLaneL = l;
    snprintf(sOwLaneFrom, sizeof(sOwLaneFrom), "width %.3f (%s), length %.3f (%s)", sOwLaneW, uw ? uw : "fallback", sOwLaneL, ul ? ul : "fallback");
    OwLog("realistic oil: %s; lane %s", sOwDispWhere, sOwLaneFrom);
}

// Holds the game's oil push at 0 while realistic oil runs, and puts its value back the moment it doesn't.
static void OwDispTick() {
    bool zero = OwDispZero(gBF.oilReal, InPracticeOil());
    if (zero) OwResolve();
    if (!sOwDisp) return;
    float cur = 0;
    StaticRead(sOwDisp, &cur);
    if (zero) {
        if (sOwDispOrig < 0) { sOwDispOrig = cur; OwLog("realistic oil: the game's oil push (%.2f) is off", cur); }
        if (cur != 0) { float z = 0; StaticWrite(sOwDisp, &z); }
    } else if (sOwDispOrig >= 0) {
        StaticWrite(sOwDisp, &sOwDispOrig);
        OwLog("realistic oil: the game's oil push is back (%.2f)", sOwDispOrig);
        sOwDispOrig = -1;
    }
}

// The current pattern's live grid.
static bool OwLiveGrid(OilGrid &g) {
    void *d = CurrentOilDesc();
    if (!d) return false;
    OilDescOffsets(d);
    return sOdMatrix >= 0 && GridOf(At<void *>(d, sOdMatrix), g);
}

// ---- each ball's oil, and its type
struct OwBall { ow::BallOil oil; int cover = BP_REACTIVE, how = BP_HOW_DEFAULT; bool known = false; std::string name; };
static std::map<int, OwBall> sOwBalls;      // by item id; the oil on each ball stays with it when you switch
static std::map<std::string, int> sOwYours; // ball name -> the type you set (ball_covers.txt)
static bool sOwYoursLoaded = false;
static std::atomic<int> sOwCoverAsk{ -2 };  // from the menu (any thread): -1 back to its spec sheet, 0..2 a type
static std::atomic<bool> sOwWipeAsk{ false };
static std::atomic<float> sOwBallLevel{ 0 };   // the oiliest stripe on the ball in your hand, 0..1 of a ring's capacity
enum { OW_HOW_YOURS = 3 };
static int sOwCurBallId = -1;               // the item id of the ball in your hand
static int sRgVersion = 0;                  // the oil on a ball changed between throws: the ring picture is redrawn

static void OwYoursLoad() {
    if (sOwYoursLoaded) return;
    sOwYoursLoaded = true;
    FILE *f = fopen(OwFilePath("ball_covers.txt").c_str(), "r");
    if (!f) return;
    char line[256];
    while (fgets(line, sizeof(line), f)) {                  // "cover<TAB>ball name"
        char *tab = strchr(line, '\t');
        if (!tab) continue;
        std::string name(tab + 1);
        while (!name.empty() && (name.back() == '\n' || name.back() == '\r')) name.pop_back();
        int c = atoi(line);
        if (!name.empty() && c >= 0 && c <= 2) sOwYours[name] = c;
    }
    fclose(f);
}
static void OwYoursSave() {
    std::string path = OwFilePath("ball_covers.txt"), tmp = path + ".tmp";
    FILE *f = fopen(tmp.c_str(), "w");
    if (!f) return;
    for (auto &kv : sOwYours) fprintf(f, "%d\t%s\n", kv.second, kv.first.c_str());
    fclose(f);
    rename(tmp.c_str(), path.c_str());
}

static OwBall *OwCurrentBall() {
    void *item = ReadStaticObj(N.inv_currentBall, N.InvHelper, "_currentBall");
    if (!item) return nullptr;
    int id = N.item_itemId >= 0 ? At<int>(item, N.item_itemId) : 0;
    sOwCurBallId = id;
    auto it = sOwBalls.find(id);
    if (it == sOwBalls.end()) {
        if (sOwBalls.size() >= 16) sOwBalls.erase(sOwBalls.begin());
        it = sOwBalls.emplace(id, OwBall()).first;
        ow::BallOilClear(it->second.oil);
    }
    OwBall &b = it->second;
    if (!b.known) {
        b.name = OwBallName(item);
        if (!b.name.empty()) {                              // the store data may not be ready yet: try again later
            OwYoursLoad();
            auto y = sOwYours.find(b.name);
            if (y != sOwYours.end()) { b.cover = y->second; b.how = OW_HOW_YOURS; }
            else b.cover = BPBallCover(b.name.c_str(), &b.how);
            b.known = true;
            OwLog("ball oil: %s is %s (%s)", b.name.c_str(), BPCoverName(b.cover), b.how == OW_HOW_YOURS ? "set by you" : BPCoverHow(b.how));
        }
    }
    return &b;
}

// Menu requests, done here on the game's thread.
static void OwAsks(OwBall *b) {
    if (!b) return;
    if (sOwWipeAsk.exchange(false)) { ow::BallOilClear(b->oil); sRgVersion++; sOwBallLevel = 0; OwLog("ball oil: %s wiped", b->name.c_str()); }
    int ask = sOwCoverAsk.exchange(-2);
    if (ask != -2 && !b->name.empty()) {
        OwYoursLoad();
        if (ask < 0) { sOwYours.erase(b->name); b->cover = BPBallCover(b->name.c_str(), &b->how); }
        else { sOwYours[b->name] = ask; b->cover = ask; b->how = OW_HOW_YOURS; }
        OwYoursSave();
        sRgVersion++;
        OwLog("ball oil: %s set to %s", b->name.c_str(), BPCoverName(b->cover));
    }
}

// ---- the ball, as the model needs it (relative to the lane: x from its centre, y from the foul line, z above it)
static bool OwBallFrame(ow::Frame &f) {
    void *rb = BallBody();
    if (!rb || !N.RB_getAngVel || InvokeBool(N.RB_isKinematic, rb, nullptr, true)) return false;   // still in the hand
    BFVec3 p, v;
    if (!BpBallPos(p) || !BpBallVel(rb, v)) return false;
    bool ok = false;
    Il2CppObject *bw = Invoke(N.RB_getAngVel, rb, nullptr, &ok);
    if (!ok || !bw) return false;
    BFVec3 w = *(BFVec3 *)Unbox(bw);
    void *rpt = sRPT.get();
    void *go = (rpt && N.rpt_sphere >= 0) ? At<void *>(rpt, N.rpt_sphere) : nullptr;
    void *tr = (Alive(go) && N.GO_getTransform) ? (void *)Invoke(N.GO_getTransform, go, nullptr, &ok) : nullptr;
    Il2CppObject *bq = (ok && tr && N.Tr_getRot) ? Invoke(N.Tr_getRot, tr, nullptr, &ok) : nullptr;
    if (!ok || !bq) return false;
    const float *q = (const float *)Unbox(bq);
    float lx = sLaneRef ? sLaneX : 0, ly = sLaneRef ? sFoulY : 0, lz = sLaneRef ? sLaneZ : 0;
    f.pos[0] = p.x - lx; f.pos[1] = p.y - ly; f.pos[2] = p.z - lz;
    f.vel[0] = v.x; f.vel[1] = v.y; f.vel[2] = v.z;
    f.omega[0] = w.x; f.omega[1] = w.y; f.omega[2] = w.z;
    for (int i = 0; i < 4; i++) f.rot[i] = q[i];
    f.radius = kOwBallRadius;
    f.dt = 0;
    return true;
}

// ---- realistic oil, each frame
static ow::Frame sOwPrev;
static bool sOwHavePrev = false, sOwThrowing = false, sOwShotEnded = false;
static double sOwPrevT = 0;
static int sOwPrevLoc = -1;
static float sOwGripNow = 1;
static bool sOwGripActive = false;
static ow::Totals sOwThrow;                 // this throw so far
static int sOwThrows = 0, sOwWornFrames = 0, sOwNoGrid = 0;
static char sOwLastThrow[200] = "no throw yet";
static OwBall *sOwBall = nullptr;           // the ball in your hand (updated every frame in Practice)

static void OwWearTick() {
    int prevLoc = sOwPrevLoc;
    sOwPrevLoc = sLoc;
    sOwShotEnded = (prevLoc == LOC_THROWING || prevLoc == LOC_ON_PINDECK || prevLoc == LOC_REPLAYER) &&
                   (sLoc == LOC_START_POS || sLoc == LOC_BALL_RETURNER || sLoc == LOC_UPPER_SCREEN);
    sOwGripActive = false;
    if (!BpPractice()) { sOwHavePrev = false; sOwBall = nullptr; return; }
    double now = OwClock();
    sOwBall = OwCurrentBall();
    OwAsks(sOwBall);
    if (!gBF.oilReal || !sOwBall) { sOwHavePrev = false; return; }
    OwBall *b = sOwBall;
    ow::Frame f;
    if (sLoc == LOC_THROWING && OwBallFrame(f)) {
        if (!sOwThrowing) { sOwThrowing = true; sOwThrow = ow::Totals(); }
        OilGrid g;
        if (sOwHavePrev && OwLiveGrid(g)) {
            sOwPrev.dt = (float)(now - sOwPrevT);
            ow::Lane lane = { g.data, g.w, g.h, sOwLaneW, sOwLaneL };
            ow::Totals t = ow::Step(lane, b->oil, b->cover, kOwWearScale[gBF.oilWearX >= 0 && gBF.oilWearX <= 2 ? gBF.oilWearX : 0], sOwPrev, f);
            sOwThrow.picked += t.picked; sOwThrow.absorbed += t.absorbed; sOwThrow.laid += t.laid; sOwThrow.steps += t.steps;
            if (t.steps) sOwWornFrames++;
        } else if (sOwHavePrev) sOwNoGrid++;
        sOwPrev = f;
        sOwPrevT = now;
        sOwHavePrev = true;
        sOwGripActive = true;
        sOwGripNow = b->oil.grip;
    } else sOwHavePrev = false;
    if (sOwShotEnded && sOwThrowing) {
        sOwThrowing = false;
        ow::BetweenThrows(b->oil, b->cover);
        if (gBF.wipeAuto) ow::BallOilClear(b->oil);
        sRgVersion++;
        sOwThrows++;
        snprintf(sOwLastThrow, sizeof(sOwLastThrow), "last throw: picked up %.1f, soaked in %.1f, laid down %.1f (%d steps), on the ball now %.1f, grip x%.2f",
                 sOwThrow.picked, sOwThrow.absorbed, sOwThrow.laid, sOwThrow.steps, ow::BallSum(b->oil), b->oil.grip);
        OwLog("realistic oil: %s", sOwLastThrow);
        if (!gBF.oilInvisible && !gBF.oilBreakdown) {        // show the wear (Show oil breakdown redraws on its own)
            void *gen = OilGenerator();
            if (gen && N.OG_reloadCurrent) Invoke(N.OG_reloadCurrent, gen, nullptr);
        }
    }
}

// The one writer of InventaryData.rpmFactor: the RPM boost's grip (SpinTick's sSpinGripNow) times the oily-ball grip.
static void OwGripTick() {
    bool throwing = gBFStatus.offline && sLoc == LOC_THROWING;
    float want = throwing ? OwGripWant(sSpinGripNow > 1.001f, sSpinGripNow, sOwGripActive && gBF.oilReal, sOwGripNow) : 1.0f;
    void *inv = SpinInventary();
    if (!inv || N.inv_rpmFactor < 0) return;
    if (fabsf(want - 1.0f) > 0.001f) {
        if (sRpmFactorOrig < 0) sRpmFactorOrig = At<float>(inv, N.inv_rpmFactor);
        At<float>(inv, N.inv_rpmFactor) = sRpmFactorOrig * want;
    } else if (sRpmFactorOrig >= 0) SpinGripRestore();
}

// ---- oil rings on the ball you see: a see-through sphere a little bigger than the ball, its child (so it spins with it),
// wearing the ring picture (ow::RingTexture, as a PNG through the game's own LoadImage), redrawn after each throw, on a
// wipe and when you switch balls. Which see-through shader the game has and which object draws the ball are found at
// runtime (Copy debug info: "rings:"); without them the rings still work (the grip), they just aren't drawn.
static Ref sRgObj, sRgMat, sRgParent, sRgShader;
static GCHandle sRgTex = 0;
static const MethodInfo *sRgShFind = nullptr, *sRgMatSh = nullptr, *sRgSetParent = nullptr, *sRgLocPos = nullptr, *sRgLocRot = nullptr,
                        *sRgBounds = nullptr, *sRgLossy = nullptr;
static bool sRgLooked = false;
static char sRgWhy[140] = "not tried yet";
static int sRgDrawn = 0, sRgMade = 0;
static int sRgDrawnVersion = -1;            // the ring picture last drawn (sRgVersion)
static int sRgDrawnBall = -1;

static bool RgResolve() {
    if (sRgLooked) return sRgShader.get() && sRgMatSh && sRgSetParent;
    sRgLooked = true;
    if (!RoResolve() || !N.Texture2D || !N.T2D_ctor || !N.LoadImage || !N.Byte) { snprintf(sRgWhy, sizeof(sRgWhy), "Unity pieces missing (primitives or textures)"); return false; }
    Il2CppClass *sh = FindClass("UnityEngine", "Shader"), *tr = FindClass("UnityEngine", "Transform");
    sRgShFind = XM(sh, "Find", 1, "System.String");
    sRgMatSh = XM(X.Material, ".ctor", 1, "UnityEngine.Shader");
    sRgSetParent = XM(tr, "SetParent", 2, "UnityEngine.Transform", "System.Boolean");
    sRgLocPos = XM(tr, "set_localPosition", 1, "UnityEngine.Vector3");
    sRgLocRot = XM(tr, "set_localRotation", 1, "UnityEngine.Quaternion");
    sRgBounds = XM(sRoRenderer, "get_bounds", 0);
    sRgLossy = XM(tr, "get_lossyScale", 0);
    static const char *const kShaders[] = { "Sprites/Default", "UI/Default", "Legacy Shaders/Transparent/Diffuse", "Mobile/Particles/Alpha Blended",
                                            "Particles/Alpha Blended", "Transparent/Diffuse", nullptr };
    for (int i = 0; kShaders[i] && sRgShFind; i++) {
        void *a[] = { NewString(kShaders[i]) };
        void *s = (void *)Invoke(sRgShFind, nullptr, a);
        if (Alive(s)) { sRgShader.set(s); snprintf(sRgWhy, sizeof(sRgWhy), "shader %s", kShaders[i]); break; }
    }
    if (!sRgShader.get()) snprintf(sRgWhy, sizeof(sRgWhy), "%s", !sRgShFind ? "Shader.Find isn't in the game" : "no see-through shader found");
    else if (!sRgMatSh || !sRgSetParent) snprintf(sRgWhy, sizeof(sRgWhy), "a Unity method is missing (%s)", !sRgMatSh ? "Material(Shader)" : "Transform.SetParent");
    OwLog("oil rings: %s", sRgWhy);
    return sRgShader.get() && sRgMatSh && sRgSetParent;
}

static void *RgTransform(void *go) {
    bool ok = false;
    void *tr = (Alive(go) && N.GO_getTransform) ? (void *)Invoke(N.GO_getTransform, go, nullptr, &ok) : nullptr;
    return ok ? tr : nullptr;
}

// The ball you see: the one in your hand (sphere_render) when it's showing, else the rolling ball.
static void *RgBallGo() {
    void *rpt = sRPT.get();
    if (!rpt) return nullptr;
    void *vis = N.rpt_sphereRender >= 0 ? At<void *>(rpt, N.rpt_sphereRender) : nullptr;
    void *phys = N.rpt_sphere >= 0 ? At<void *>(rpt, N.rpt_sphere) : nullptr;
    bool visOn = Alive(vis) && X.go_activeSelf && InvokeBool(X.go_activeSelf, vis, nullptr, false) && GetCompInChildren(vis, N.tRenderer);
    if (visOn && sLoc != LOC_THROWING && sLoc != LOC_ON_PINDECK) return vis;
    if (Alive(phys) && GetCompInChildren(phys, N.tRenderer)) return phys;
    return visOn ? vis : nullptr;
}

static void RgDestroy() {
    void *o = sRgObj.get();
    if (o && X.obj_destroy) { void *a[] = { o }; Invoke(X.obj_destroy, nullptr, a); }
    sRgObj.set(nullptr);
    sRgParent.set(nullptr);
}

static void *RgTexture(const OwBall &b) {
    static unsigned char px[128 * 64 * 4];
    ow::RingTexture(b.oil, b.cover, px, 128, 64);
    std::vector<uint8_t> png = BPPngRGBA(px, 128, 64);
    Il2CppObject *tex = NewObject(N.Texture2D);
    int w = 2, h = 2;
    bool ok = false;
    void *ca[] = { &w, &h };
    if (tex) Invoke(N.T2D_ctor, tex, ca, &ok);
    Il2CppArray *bytes = ok ? NewArray(N.Byte, png.size()) : nullptr;
    if (!bytes) return nullptr;
    memcpy(Data(bytes), png.data(), png.size());
    void *la[] = { tex, bytes };
    if (!InvokeBool(N.LoadImage, nullptr, la, false)) return nullptr;
    DontUnload(tex);
    void *old = sRgTex ? Target(sRgTex) : nullptr;
    if (sRgTex) Release(sRgTex);
    sRgTex = Keep(tex);
    if (Alive(old) && X.obj_destroy) { void *a[] = { old }; Invoke(X.obj_destroy, nullptr, a); }
    return tex;
}

// The overlay sphere under ballGo: made once per ball object, centred on it and a hair bigger.
static void *RgEnsure(void *ballGo) {
    void *o = sRgObj.get();
    if (o && sRgParent.get() == ballGo) return o;
    RgDestroy();
    int type = 0;                                         // PrimitiveType.Sphere
    void *a[] = { &type };
    void *go = (void *)Invoke(sRoCreate, nullptr, a);
    if (!Alive(go)) return nullptr;
    if (sRoSetName) { void *na[] = { NewString("BowlingPlus oil rings") }; Invoke(sRoSetName, go, na); }
    void *col = sRoCollider ? GetComp(go, TypeOf(sRoCollider)) : nullptr;
    if (col && sRoColEnable) { bool off = false; void *ca[] = { &off }; Invoke(sRoColEnable, col, ca); }
    void *mat = sRgMat.get();
    if (!mat) {
        mat = NewObject(X.Material);
        bool ok = false;
        void *ma[] = { sRgShader.get() };
        if (mat) Invoke(sRgMatSh, mat, ma, &ok);
        if (!ok) { snprintf(sRgWhy, sizeof(sRgWhy), "couldn't make the material"); return nullptr; }
        DontUnload(mat);
        sRgMat.set(mat);
    }
    void *r = GetComp(go, N.tRenderer);
    if (r) { void *ra[] = { mat }; Invoke(sRoSetMat, r, ra); }
    void *tr = RgTransform(go), *ptr = RgTransform(ballGo);
    if (!tr || !ptr) { void *da[] = { go }; if (X.obj_destroy) Invoke(X.obj_destroy, nullptr, da); return nullptr; }
    bool worldStays = false;
    void *pa[] = { ptr, &worldStays };
    Invoke(sRgSetParent, tr, pa);
    BFVec3 zero = { 0, 0, 0 };
    void *za[] = { &zero };
    if (sRgLocPos) Invoke(sRgLocPos, tr, za);
    BPQuat id = { 0, 0, 0, 1 };
    void *qa[] = { &id };
    if (sRgLocRot) Invoke(sRgLocRot, tr, qa);
    float d = 0.216f, sc = 1;                             // the ball's size (its renderer's bounds) over its scale
    void *br = GetCompInChildren(ballGo, N.tRenderer);
    bool ok = false;
    Il2CppObject *bb = (br && sRgBounds) ? Invoke(sRgBounds, br, nullptr, &ok) : nullptr;
    if (ok && bb) {
        const float *e = (const float *)Unbox(bb);         // Bounds: centre, extents (world)
        float m = 2 * fmaxf(e[3], fmaxf(e[4], e[5]));
        if (m > 0.1f && m < 0.4f) {
            d = m;
            BFVec3 c = { e[0], e[1], e[2] };               // centred on the ball's mesh, wherever its object's origin is
            void *ca[] = { &c };
            if (sRoSetPos) Invoke(sRoSetPos, tr, ca);
        }
    }
    Il2CppObject *ls = sRgLossy ? Invoke(sRgLossy, ptr, nullptr, &ok) : nullptr;
    if (ok && ls) { float s0 = ((const float *)Unbox(ls))[0]; if (s0 > 1e-4f) sc = s0; }
    float k = d * 1.012f / sc;
    BFVec3 scale = { k, k, k };
    void *sa[] = { &scale };
    Invoke(sRoSetScale, tr, sa);
    if (sRoSetLayer && N.GO_layer) { int layer = InvokeInt(N.GO_layer, ballGo, nullptr, 0); void *la[] = { &layer }; Invoke(sRoSetLayer, go, la); }
    sRgObj.set(go);
    sRgParent.set(ballGo);
    sRgMade++;                                             // (the shared material already wears the picture)
    return go;
}

static void OwRingsTick() {
    bool want = gBF.oilReal && gBF.oilRings && BpPractice() && sOwBall && ow::BallSum(sOwBall->oil) > 0.5;
    if (!want) {
        void *o = sRgObj.get();
        if (o && X.go_setActive) { bool off = false; void *a[] = { &off }; Invoke(X.go_setActive, o, a); }
        if (!BpPractice()) RgDestroy();                    // nothing of BowlingPlus's stays outside Practice
        return;
    }
    if (sFrame % 6 != 0 || !RgResolve()) return;
    void *ballGo = RgBallGo();
    if (!ballGo) return;
    void *o = RgEnsure(ballGo);
    if (!o) return;
    if (X.go_setActive) { bool on = true; void *a[] = { &on }; Invoke(X.go_setActive, o, a); }
    if (sRgDrawnVersion == sRgVersion && sRgDrawnBall == sOwCurBallId) return;
    void *mat = sRgMat.get();
    void *tex = mat ? RgTexture(*sOwBall) : nullptr;
    if (!tex || !X.mat_setTex) return;
    void *ta[] = { tex };
    Invoke(X.mat_setTex, mat, ta);
    sRgDrawnVersion = sRgVersion;
    sRgDrawnBall = sOwCurBallId;
    sRgDrawn++;
}

// ---- don't re-oil
static std::vector<float> sKeepClean;       // the pattern's clean grid while its worn grid sits in _sourceOilMatrix
static ObjRef sKeepDesc;                    // ...the pattern (OilDescription) it belongs to
static std::string sKeepKey;                // ...and which pattern that was ("OIL_SELECTED|custom pattern id")
static std::atomic<bool> sKeepReoilAsk{ false };
static std::string sKeepFileTried;          // kept_oil.bin was looked at for this pattern this session
static int sKeepShots = 0, sKeepReoils = 0, sKeepReleases = 0, sKeepRestored = 0;

static std::string KeepKeyNow() {
    char b[24];
    snprintf(b, sizeof(b), "%d|", OilSelected());
    return std::string(b) + OwCustomKey();
}
static bool KeepGrids(void *d, OilGrid &src, OilGrid &live) {
    if (!d) return false;
    OilDescOffsets(d);
    return sOdSource >= 0 && sOdMatrix >= 0 && GridOf(At<void *>(d, sOdSource), src) && GridOf(At<void *>(d, sOdMatrix), live) &&
           src.w == live.w && src.h == live.h;
}
static void KeepRedraw() {
    int idx = OilSelected() - 1;
    if (idx >= 0) ReloadOilIndex(idx);
    void *gen = OilGenerator();
    if (gen && N.OG_reloadCurrent && !gBF.oilInvisible) Invoke(N.OG_reloadCurrent, gen, nullptr);
}
// The clean grid back into its pattern's _sourceOilMatrix (and the live grid too with fresh).
static void KeepRelease(bool fresh, bool forgetFile) {
    void *d = sKeepDesc.get();
    OilGrid src, live;
    if (d && !sKeepClean.empty() && KeepGrids(d, src, live) && (size_t)src.w * src.h == sKeepClean.size()) {
        memcpy(src.data, sKeepClean.data(), sizeof(float) * sKeepClean.size());
        if (fresh) memcpy(live.data, src.data, sizeof(float) * sKeepClean.size());
    }
    sKeepClean.clear();
    sKeepDesc.set(nullptr);
    sKeepKey.clear();
    if (forgetFile) remove(OwFilePath("kept_oil.bin").c_str());
}
// Custom oil calls this before it changes a pattern's grids, so it never takes the worn grid for the original.
static void KeepOilReleaseFor(void *desc) {
    if (sKeepClean.empty() || (desc && desc != sKeepDesc.get())) return;
    KeepRelease(false, false);
    sKeepReleases++;
    OwLog("don't re-oil: the clean oil is back before custom oil changes the pattern");
}

// kept_oil.bin: "BPKO" 1, the pattern key, the grid's size, its values.
static void KeepWriteFile(const std::string &key, const OilGrid &g) {
    std::string path = OwFilePath("kept_oil.bin"), tmp = path + ".tmp";
    FILE *f = fopen(tmp.c_str(), "wb");
    if (!f) return;
    int head[4] = { 0x4F4B5042, 1, (int)key.size(), 0 };
    int wh[2] = { g.w, g.h };
    bool ok = fwrite(head, sizeof(head), 1, f) == 1 && fwrite(key.data(), 1, key.size(), f) == key.size() &&
              fwrite(wh, sizeof(wh), 1, f) == 1 && fwrite(g.data, sizeof(float), (size_t)g.w * g.h, f) == (size_t)g.w * g.h;
    ok = fclose(f) == 0 && ok;
    if (ok) rename(tmp.c_str(), path.c_str());
    else remove(tmp.c_str());
}
static bool KeepReadFile(std::string &key, std::vector<float> &grid, int &w, int &h) {
    FILE *f = fopen(OwFilePath("kept_oil.bin").c_str(), "rb");
    if (!f) return false;
    int head[4] = { 0 }, wh[2] = { 0 };
    bool ok = fread(head, sizeof(head), 1, f) == 1 && head[0] == 0x4F4B5042 && head[1] == 1 && head[2] >= 0 && head[2] < 4096;
    if (ok) { key.resize(head[2]); ok = fread(&key[0], 1, key.size(), f) == key.size() && fread(wh, sizeof(wh), 1, f) == 1; }
    ok = ok && wh[0] > 0 && wh[1] > 0 && wh[0] <= 4096 && wh[1] <= 65536;
    if (ok) { grid.resize((size_t)wh[0] * wh[1]); ok = fread(grid.data(), sizeof(float), grid.size(), f) == grid.size(); }
    fclose(f);
    w = wh[0]; h = wh[1];
    return ok;
}

// After a shot: the worn grid becomes the pattern's clean grid (the game's new-game reset then puts it back).
static void KeepSave(void *d, const std::string &key) {
    OilGrid src, live;
    if (!KeepGrids(d, src, live)) return;
    size_t n = (size_t)src.w * src.h;
    if (sKeepClean.empty()) {
        sKeepClean.assign(src.data, src.data + n);
        sKeepDesc.set(d);
        sKeepKey = key;
        OwLog("don't re-oil: keeping this lane's oil from now on");
    }
    memcpy(src.data, live.data, sizeof(float) * n);
    sKeepShots++;
    KeepWriteFile(key, live);
}

// Practice opened with the same pattern as last time: the worn lane comes back from kept_oil.bin.
static void KeepTryFile(void *d, const std::string &key) {
    if (sKeepFileTried == key) return;
    sKeepFileTried = key;
    std::string fk;
    std::vector<float> grid;
    int w = 0, h = 0;
    OilGrid src, live;
    if (!KeepReadFile(fk, grid, w, h) || fk != key || !KeepGrids(d, src, live) || src.w != w || src.h != h) return;
    for (float &v : grid) if (!(v >= 0)) v = 0; else if (v > 99.99f) v = 99.99f;
    sKeepClean.assign(src.data, src.data + grid.size());
    sKeepDesc.set(d);
    sKeepKey = key;
    memcpy(src.data, grid.data(), sizeof(float) * grid.size());
    memcpy(live.data, grid.data(), sizeof(float) * grid.size());
    sKeepRestored++;
    KeepRedraw();
    OwLog("don't re-oil: the lane's oil from last time is back");
}

static void KeepOilTick() {
    bool practice = InPracticeOil();
    bool safe = sLoc == LOC_START_POS || sLoc == LOC_BALL_RETURNER || sLoc == LOC_UPPER_SCREEN;
    std::string key = KeepKeyNow();
    KeepIn in;
    in.on = gBF.keepOil;
    in.practice = practice;
    in.haveBackup = !sKeepClean.empty();
    in.keyChanged = in.haveBackup && key != sKeepKey;
    in.shotEnded = sOwShotEnded;
    in.reoil = safe && sKeepReoilAsk.load();
    void *d = CurrentOilDesc();
    switch (KeepOilDecide(in)) {
    case KEEP_SAVE: KeepSave(d, key); break;
    case KEEP_REOIL: {
        sKeepReoilAsk = false;
        if (!sKeepClean.empty()) KeepRelease(true, true);
        else {
            OilGrid src, live;
            if (KeepGrids(d, src, live)) memcpy(live.data, src.data, sizeof(float) * (size_t)src.w * src.h);
            remove(OwFilePath("kept_oil.bin").c_str());
        }
        sKeepReoils++;
        KeepRedraw();
        OwLog("don't re-oil: fresh oil");
        break;
    }
    case KEEP_RELEASE:
        KeepRelease(false, practice);                       // leaving Practice keeps the file for next time
        sKeepReleases++;
        OwLog("don't re-oil: the clean oil is back (%s)", !practice ? "left Practice" : !gBF.keepOil ? "switched off" : "a different pattern");
        break;
    default: break;
    }
    if (sKeepReoilAsk.load() && safe && practice && !gBF.keepOil) {   // Re-oil now with Don't re-oil off: fresh oil anyway
        sKeepReoilAsk = false;
        OilGrid src, live;
        if (KeepGrids(d, src, live)) memcpy(live.data, src.data, sizeof(float) * (size_t)src.w * src.h);
        sKeepReoils++;
        KeepRedraw();
    }
    if (gBF.keepOil && practice && safe && sKeepClean.empty() && d) KeepTryFile(d, key);
}

// ---- text for the menu and Copy debug info (built here, read from any thread)
static std::mutex sOwTextLock;
static std::string sOwBallText, sOwDebugText;

static void OwTextTick() {
    if (sFrame % 15 != 0) return;
    float lvl = 0;
    if (sOwBall && gBF.oilReal) {
        float cap = ow::Params(sOwBall->cover).capacity, mx = 0;
        for (int i = 0; i < ow::RING_CELLS; i++) mx = fmaxf(mx, sOwBall->oil.ring[i]);
        lvl = cap > 0 ? fminf(1.0f, mx / cap) : 0;
    }
    sOwBallLevel = lvl;
    std::string ball;
    if (sOwBall && !sOwBall->name.empty()) {
        char b[220];
        snprintf(b, sizeof(b), "%s: %s (%s)%s", sOwBall->name.c_str(), BPCoverName(sOwBall->cover),
                 sOwBall->how == OW_HOW_YOURS ? "set by you" : BPCoverHow(sOwBall->how),
                 ow::BallSum(sOwBall->oil) > 0.5 ? ", oil on it" : "");
        ball = b;
    }
    char d[1100];
    snprintf(d, sizeof(d),
             "1.7.7 realistic oil: on=%d wear x%.0f throws=%d frames=%d noGrid=%d | %s | push: %s, held at 0=%d | lane %s\n"
             "1.7.7 don't re-oil: on=%d kept=%d shots=%d reoils=%d releases=%d restored=%d key=%s | rings=%d (%s, made %d, drawn %d) wipeAuto=%d balls=%d grip x%.2f",
             gBF.oilReal, kOwWearScale[gBF.oilWearX >= 0 && gBF.oilWearX <= 2 ? gBF.oilWearX : 0], sOwThrows, sOwWornFrames, sOwNoGrid,
             sOwLastThrow, sOwDispWhere, sOwDispOrig >= 0, sOwLaneFrom,
             gBF.keepOil, !sKeepClean.empty(), sKeepShots, sKeepReoils, sKeepReleases, sKeepRestored, sKeepKey.c_str(),
             gBF.oilRings, sRgWhy, sRgMade, sRgDrawn, gBF.wipeAuto, (int)sOwBalls.size(), sOwGripNow);
    std::lock_guard<std::mutex> g(sOwTextLock);
    sOwBallText = ball;
    sOwDebugText = d;
}

static void Bp177Tick() {                          // after SpinTick and Bp175Tick
    OwDispTick();
    OwWearTick();
    KeepOilTick();
    OwGripTick();
    OwRingsTick();
    OwTextTick();
}

// Every ball in the store with its type (Copy debug info's "balls:" lines; paste them into a file for
// tools/dev/balls/list_balls.py). Read on the game's thread.
static std::string OwBallsList() {
    ListView lv;
    void *list = ShopItemsList();
    if (!list || N.shop_name < 0 || !ReadList(list, lv)) return "balls: the store isn't loaded yet\n";
    std::string out;
    int n = 0, counts[3] = { 0, 0, 0 }, unlisted = 0;
    OwYoursLoad();
    for (int i = 0; i < lv.size; i++) {
        void *it = lv.items[i];
        if (!it || TexcOff(it) < 0) continue;                // balls are the store entries with a texc field
        std::string name = OwStr(At<void *>(it, N.shop_name));
        if (name.empty()) continue;
        int how = BP_HOW_DEFAULT, c;
        auto y = sOwYours.find(name);
        if (y != sOwYours.end()) { c = y->second; how = OW_HOW_YOURS; }
        else c = BPBallCover(name.c_str(), &how);
        counts[c]++;
        if (how == BP_HOW_DEFAULT) unlisted++;
        out += "balls: " + name + "\t" + BPCoverName(c) + "\t" + (how == OW_HOW_YOURS ? "set by you" : BPCoverHow(how)) + "\n";
        n++;
    }
    char head[160];
    snprintf(head, sizeof(head), "balls in the store: %d (%d reactive, %d urethane, %d plastic; %d not in the table)\n", n, counts[0], counts[1], counts[2], unlisted);
    return head + out;
}

// ---- for the menus (any thread)
void BFOilBallText(char *out, size_t n) { std::lock_guard<std::mutex> g(sOwTextLock); snprintf(out, n, "%s", sOwBallText.c_str()); }
void BFOilWearText(char *out, size_t n) { std::lock_guard<std::mutex> g(sOwTextLock); snprintf(out, n, "%s", sOwDebugText.c_str()); }
void BFOilBallCoverSet(int cover) { sOwCoverAsk = cover < 0 ? -1 : cover > 2 ? 2 : cover; }
void BFReoilNow(void) { sKeepReoilAsk = true; }
void BFWipeBall(void) { sOwWipeAsk = true; }
float BFOilBallLevel(void) { return sOwBallLevel.load(); }

static void OilTick() {
    OilBreakdownTick();                           // every frame (it watches for the end of a shot)
    OilMirrorTick();                              // every frame (cheap texture check), full pass every 30
    if (sFrame % 30 != 0) return;
    OilThicknessTick();
    OilInvisibleTick();
    OilCustomTick();
}

// ---- platform bits for the 1.7.9 block below (Android): the camera cut-out's safe top and the screen's height in dp,
// sent by the Java side (BP.reportInsets) through Jni.cpp "insets"; 0 without a cut-out (or when the game doesn't
// draw under it)
static std::atomic<float> sNtTopDp{ 0 }, sNtHeightDp{ 0 };
void BFSetTopInset(float top, float height) { sNtTopDp = top; sNtHeightDp = height; }
static bool NtTopInset(float *top, float *height) {
    *top = sNtTopDp.load();
    *height = sNtHeightDp.load();
    return *height > 0;
}

// ---- 1.7.9: custom trajectory line, replay below the notch ----
// (shared by src/Game.mm and android/native/Game.cpp; NtTopInset is set just above this block.) Looks only, so they run
// everywhere (online too). The numbers are src/Trajectory.h (tools/tests/traj).
//  - Custom trajectory line (gBF.trajCustom): the game draws its aim line with two LineRenderers under TrajectoryHolder
//    (_ballThrow: release to pins, _ballRunUp: the run-up), in one of its two looks (_data: the purple "Simple" material
//    0.02 wide, the light blue "Star" 0.05). From the game's code (decompiled, 1.907): SetupNormalTrajectory sets a
//    look with set_material + set_startWidth / set_endWidth on both lines, ClearNormalTrajectory hides them with
//    set_material(null), the Show... calls only set points; there are no getters for width, points or texture mode,
//    the lines tile their picture once per meter, and the line materials draw at render queue 3100 (after the oil
//    overlay, 3000). So: while it's on, whenever a line wears the game's look (BPTrajDecide) it gets a material of ours
//    (Mobile/Particles/Alpha Blended, queue 3100) with a BPTrajPixels picture (color, opacity; on the throw line also
//    fade and length, tiled 1/18.3 so it spans the lane) and our width (start and end); a line the game hid stays
//    hidden; switching off puts back the game's material and its width from _data.
//  - Replay below the notch (gBF.replayNotch): in the replayer, the top of Panel/Main/Canvas (the scoreboard and
//    Select shot) and of Panel/Fullscreen/Table_main (the fullscreen scoreboard) comes down by the top safe area, but
//    only when that's taller than a status bar (BPNotchFraction; an iPhone 8 is left alone). Off: put back as it was.
#include "Trajectory.h"

static Il2CppClass *sTjHolderK = nullptr, *sTjLineK = nullptr;
static const MethodInfo *sTjGetMat = nullptr, *sTjSetMat = nullptr, *sTjSetW0 = nullptr, *sTjSetW1 = nullptr, *sTjShFind = nullptr,
                        *sTjMatSh = nullptr, *sTjQueue = nullptr, *sTjSetVec = nullptr;
static int sTjOff[2] = { -1, -1 };          // TrajectoryHolder._ballThrow, _ballRunUp
static int sTjDataOff = -1;                 // TrajectoryHolder._data: TrajectoryData[] { int Type; float Width; Material }
static bool sTjLooked = false;
static char sTjWhy[160] = "not tried yet";
static Ref sTjHolder, sTjShader, sTjMat[2];
static GCHandle sTjTex[2] = { 0, 0 };
static Seek sTjSeek;
struct TjLine { Ref gameMat; BPTrajLineState st; };
static TjLine sTjLine[2];                   // 0 the throw line, 1 the run-up line
static int sTjDrawn = -1;                   // the look the textures were made for (TjLook)
static int sTjPut = 0, sTjBack = 0, sTjHidden = 0;   // times our material went on / the game's went back / the game hid a line
static int sTjFails = 0;                    // looks that couldn't be made (it stops trying after a few)

// The Unity pieces the game still has (it has no line getters at all; Renderer.set_sharedMaterial is gone too).
static bool TjResolve() {
    if (sTjLooked) return sTjShader.get() && sTjSetMat && sTjGetMat && sTjOff[0] >= 0 && sTjMatSh;
    sTjLooked = true;
    ExtraResolve();
    sTjHolderK = FindClass("", "TrajectoryHolder");
    sTjLineK = FindClass("UnityEngine", "LineRenderer");
    Il2CppClass *rend = FindClass("UnityEngine", "Renderer"), *sh = FindClass("UnityEngine", "Shader");
    if (sTjHolderK) {
        sTjOff[0] = FieldOffset(sTjHolderK, "_ballThrow");
        sTjOff[1] = FieldOffset(sTjHolderK, "_ballRunUp");
        sTjDataOff = FieldOffset(sTjHolderK, "_data");
    }
    sTjGetMat = XM(rend, "get_sharedMaterial", 0);
    if (!sTjGetMat) sTjGetMat = N.R_getSharedMat;
    sTjSetMat = XM(rend, "set_sharedMaterial", 1, "UnityEngine.Material");
    if (!sTjSetMat) sTjSetMat = XM(rend, "set_material", 1, "UnityEngine.Material");   // (it assigns; it doesn't copy)
    sTjSetW0 = XM(sTjLineK, "set_startWidth", 1, "System.Single");
    sTjSetW1 = XM(sTjLineK, "set_endWidth", 1, "System.Single");
    sTjShFind = XM(sh, "Find", 1, "System.String");
    sTjMatSh = XM(X.Material, ".ctor", 1, "UnityEngine.Shader");
    sTjQueue = XM(X.Material, "set_renderQueue", 1, "System.Int32");
    sTjSetVec = XM(X.Material, "SetVector", 2, "System.String");
    if (!sTjHolderK || sTjOff[0] < 0) snprintf(sTjWhy, sizeof(sTjWhy), "no TrajectoryHolder._ballThrow in the game");
    else if (!sTjGetMat || !sTjSetMat || !sTjMatSh || !N.Texture2D || !N.T2D_ctor || !N.LoadImage || !N.Byte || !X.mat_setTex)
        snprintf(sTjWhy, sizeof(sTjWhy), "missing:%s%s%s%s%s%s%s%s", sTjGetMat ? "" : " get_sharedMaterial", sTjSetMat ? "" : " set_material",
                 sTjMatSh ? "" : " Material(Shader)", N.Texture2D ? "" : " Texture2D", N.T2D_ctor ? "" : " Texture2D()",
                 N.LoadImage ? "" : " LoadImage", N.Byte ? "" : " Byte", X.mat_setTex ? "" : " set_mainTexture");
    else {
        static const char *const kShaders[] = { "Mobile/Particles/Alpha Blended", "Particles/Alpha Blended", "Sprites/Default", "UI/Default", nullptr };
        for (int i = 0; kShaders[i] && sTjShFind; i++) {
            void *a[] = { NewString(kShaders[i]) };
            void *s = (void *)Invoke(sTjShFind, nullptr, a);
            if (Alive(s)) {
                sTjShader.set(s);
                snprintf(sTjWhy, sizeof(sTjWhy), "shader %s, queue %s, width %s, tiling %s", kShaders[i], sTjQueue ? "3100" : "(no setter)",
                         sTjSetW0 && sTjSetW1 ? "start/end" : "(no setter)", sTjSetVec ? "yes" : "(no setter)");
                break;
            }
        }
        if (!sTjShader.get()) snprintf(sTjWhy, sizeof(sTjWhy), "no see-through shader found");
    }
    OwLog("trajectory line: %s", sTjWhy);
    return sTjShader.get() && sTjSetMat && sTjGetMat && sTjOff[0] >= 0 && sTjMatSh;
}

// What the textures show: the settings that change the picture, in one number.
static int TjLook() {
    return gBF.trajColor + 16 * (int)lroundf(gBF.trajAlpha * 100) + 2048 * (gBF.trajFade ? 1 : 0) + 4096 * (int)lroundf(gBF.trajLength * 100);
}

// A texture from RGBA pixels (as a PNG through the game's own LoadImage), clamped at its ends.
static void *TjTexture(const unsigned char *px, int w, int h) {
    std::vector<uint8_t> png = BPPngRGBA(px, w, h);
    Il2CppObject *tex = NewObject(N.Texture2D);
    static const MethodInfo *noMips = XM(N.Texture2D, ".ctor", 4, "System.Int32", "System.Int32", nullptr, "System.Boolean");
    int a = 2, b = 2, rgba32 = 4;
    bool ok = false, mips = false;
    void *na[] = { &a, &b, &rgba32, &mips };              // no mipmaps where the game has that constructor: far down the
    if (tex && noMips) Invoke(noMips, tex, na, &ok);      // lane a thin line would otherwise blur into the boards
    void *ca[] = { &a, &b };
    if (tex && !ok) Invoke(N.T2D_ctor, tex, ca, &ok);
    Il2CppArray *bytes = ok ? NewArray(N.Byte, png.size()) : nullptr;
    if (!bytes) return nullptr;
    memcpy(Data(bytes), png.data(), png.size());
    void *la[] = { tex, bytes };
    if (!InvokeBool(N.LoadImage, nullptr, la, false)) return nullptr;
    DontUnload(tex);
    if (N.T_setWrap) { int clamp = 1; void *wa[] = { &clamp }; Invoke(N.T_setWrap, tex, wa); }   // past its end: its last column
    return tex;
}

// Our two materials (made once: queue 3100; the throw line's picture spans the lane) wearing the current look.
static bool TjMakeLook() {
    static unsigned char px[128 * 16 * 4];
    for (int i = 0; i < 2; i++) {
        if (i == 0) BPTrajPixels(gBF.trajColor, gBF.trajAlpha, gBF.trajFade, gBF.trajLength, px, 128, 16);
        else BPTrajPixels(gBF.trajColor, gBF.trajAlpha, false, 1.0f, px, 128, 16);
        void *mat = sTjMat[i].get();
        if (!mat) {
            mat = NewObject(X.Material);
            bool ok = false;
            void *ma[] = { sTjShader.get() };
            if (mat) Invoke(sTjMatSh, mat, ma, &ok);
            if (!ok) { snprintf(sTjWhy, sizeof(sTjWhy), "couldn't make the line's material"); return false; }
            DontUnload(mat);
            if (sTjQueue) { int q = BP_TRAJ_QUEUE; void *qa[] = { &q }; Invoke(sTjQueue, mat, qa); }
            if (i == 0 && sTjSetVec) {                    // _MainTex_ST: x tiling, y tiling, x offset, y offset
                float st[4] = { BPTrajTileX(0), 1, 0, 0 };
                void *va[] = { NewString("_MainTex_ST"), st };
                Invoke(sTjSetVec, mat, va);
            }
            sTjMat[i].set(mat);
        }
        void *tex = TjTexture(px, 128, 16);
        if (!tex) { snprintf(sTjWhy, sizeof(sTjWhy), "couldn't make the line's texture"); return false; }
        void *ta[] = { tex };
        Invoke(X.mat_setTex, mat, ta);
        void *old = sTjTex[i] ? Target(sTjTex[i]) : nullptr;
        if (sTjTex[i]) Release(sTjTex[i]);
        sTjTex[i] = Keep(tex);
        if (Alive(old) && old != tex && X.obj_destroy) { void *da[] = { old }; Invoke(X.obj_destroy, nullptr, da); }
    }
    sTjDrawn = TjLook();
    return true;
}

// A line's width: start and end (the game's own way; it has no multiplier setter).
static void TjWidth(void *lr, float w) {
    void *a[] = { &w };
    if (sTjSetW0) Invoke(sTjSetW0, lr, a);
    if (sTjSetW1) Invoke(sTjSetW1, lr, a);
}

// The game's width for one of its materials, from TrajectoryHolder._data; -1 if it isn't there.
static float TjGameWidth(void *holder, void *mat) {
    Il2CppArray *arr = sTjDataOff >= 0 ? At<Il2CppArray *>(holder, sTjDataOff) : nullptr;
    if (!arr || !mat) return -1;
    int n = (int)Len(arr);
    if (n > 8) n = 8;
    const void *mats[8];
    float widths[8];
    const uint8_t *e = (const uint8_t *)Data(arr);
    for (int k = 0; k < n; k++) {                        // TrajectoryData: Type at 0, Width at 4, Material at 8 (16 bytes)
        widths[k] = *(const float *)(e + 16 * k + 4);
        mats[k] = *(void *const *)(e + 16 * k + 8);
    }
    return BPTrajWidthFor(mats, widths, n, mat);
}

// One line while it's on: BPTrajDecide on what it wears now, then do what it says.
static void TjApply(int i, void *lr) {
    TjLine &L = sTjLine[i];
    void *mat = sTjMat[i].get();
    if (!mat) return;
    bool ok = false;
    void *cur = (void *)Invoke(sTjGetMat, lr, nullptr, &ok);
    if (!ok) return;
    bool hadOurs = L.st.ours;
    BPTrajPlan p = BPTrajDecide(L.st, !Alive(cur), cur == mat, BPTrajWidth(gBF.trajWidth));
    if (hadOurs && !L.st.ours) sTjHidden++;
    if (p.noteGame) L.gameMat.set(cur);
    if (p.putOurs) { void *a[] = { mat }; Invoke(sTjSetMat, lr, a); sTjPut++; }
    if (p.writeWidth) TjWidth(lr, L.st.ourWidth);
}

// Switching off: the game's material and its width back on a line wearing ours (a hidden line stays hidden).
static void TjRestore(int i, void *lr, void *holder) {
    TjLine &L = sTjLine[i];
    bool ok = false;
    void *cur = (void *)Invoke(sTjGetMat, lr, nullptr, &ok);
    void *g = L.gameMat.get();
    if (ok && cur && cur == sTjMat[i].get() && g) {
        void *a[] = { g };
        Invoke(sTjSetMat, lr, a);
        float w = TjGameWidth(holder, g);
        if (w > 0) TjWidth(lr, w);
        sTjBack++;
    }
    L.gameMat.set(nullptr);
    L.st = BPTrajLineState();
}

// Custom trajectory line: our look on the game's two aim lines while it's on, the game's back when it's switched off.
static void TrajTick() {
    bool want = gBF.trajCustom && sSettled;
    if (!want && !sTjLine[0].gameMat.get() && !sTjLine[1].gameMat.get()) return;
    if (!TjResolve()) return;
    void *h = sTjHolder.get();
    if (!h) {
        for (TjLine &L : sTjLine) { L.gameMat.set(nullptr); L.st = BPTrajLineState(); }
        if (!want) return;                                // the lines went with their holder
        h = SeekFirst(sTjSeek, TypeOf(sTjHolderK), 30, 900);
        if (!h) return;
        sTjHolder.set(h);
    }
    if (want && sTjDrawn != TjLook()) {               // a new look (a slider being dragged: every 6th frame)
        if (sTjFails > 3 || sFrame % 6 != 0) return;
        if (!TjMakeLook()) { sTjFails++; return; }
    }
    for (int i = 0; i < 2; i++) {
        if (sTjOff[i] < 0) continue;
        void *lr = At<void *>(h, sTjOff[i]);
        if (!Alive(lr)) continue;
        if (want) TjApply(i, lr);
        else TjRestore(i, lr, h);
    }
}

// ---- replay below the notch
static const MethodInfo *sNtGoFind = nullptr, *sNtGetPos = nullptr, *sNtSetPos = nullptr, *sNtGetSize = nullptr, *sNtSetSize = nullptr,
                        *sNtGetPivot = nullptr, *sNtGetRect = nullptr;
static bool sNtLooked = false;
struct NtSpot { const char *path; bool have; float pos, size, wantPos, wantSize; };
static NtSpot sNtSpot[2] = { { "Main/Canvas", false, 0, 0, 0, 0 }, { "Fullscreen/Table_main", false, 0, 0, 0, 0 } };
static float sNtInset = 0, sNtScreen = 0, sNtShift = 0;   // last read: top safe area, screen height (pt / dp), the move (canvas units)
static int sNtMoved = 0, sNtFound = 0;

// GameObject.Find and the RectTransform accessors.
static bool NtResolve() {
    if (sNtLooked) return sNtGoFind && sNtGetPos && sNtSetPos && sNtGetSize && sNtSetSize && sNtGetPivot && sNtGetRect && X.tr_find && N.GO_getTransform;
    sNtLooked = true;
    ExtraResolve();
    Il2CppClass *rt = FindClass("UnityEngine", "RectTransform");
    sNtGoFind = XM(X.GameObject, "Find", 1, "System.String");
    sNtGetPos = XM(rt, "get_anchoredPosition", 0);
    sNtSetPos = XM(rt, "set_anchoredPosition", 1, "UnityEngine.Vector2");
    sNtGetSize = XM(rt, "get_sizeDelta", 0);
    sNtSetSize = XM(rt, "set_sizeDelta", 1, "UnityEngine.Vector2");
    sNtGetPivot = XM(rt, "get_pivot", 0);
    sNtGetRect = XM(rt, "get_rect", 0);
    bool ok = sNtGoFind && sNtGetPos && sNtSetPos && sNtGetSize && sNtSetSize && sNtGetPivot && sNtGetRect && X.tr_find && N.GO_getTransform;
    if (!ok) OwLog("replay notch: a Unity method is missing (GameObject.Find or RectTransform)");
    return ok;
}

// n floats from a getter that returns a struct (Vector2: 2, Rect: 4).
static bool NtFloats(const MethodInfo *m, void *o, float *out, int n) {
    bool ok = false;
    Il2CppObject *b = Invoke(m, o, nullptr, &ok);
    if (!ok || !b) return false;
    memcpy(out, Unbox(b), sizeof(float) * n);
    return true;
}

// Replay below the notch: brings the replayer's top bar down below a notch / Dynamic Island, and back when it's off.
static void NotchTick() {
    if (sLoc != LOC_REPLAYER || !sSettled || sFrame % 10 != 0 || !NtResolve()) return;
    float frac = 0;
    if (gBF.replayNotch && NtTopInset(&sNtInset, &sNtScreen)) frac = BPNotchFraction(sNtInset, sNtScreen);
    if (frac <= 0 && !sNtSpot[0].have && !sNtSpot[1].have) { sNtShift = 0; return; }
    void *fa[] = { NewString("GUI/Replayer/Canvas/Panel") };
    void *go = (void *)Invoke(sNtGoFind, nullptr, fa);
    bool ok = false;
    void *panel = Alive(go) ? (void *)Invoke(N.GO_getTransform, go, nullptr, &ok) : nullptr;
    float r[4];
    if (!ok || !Alive(panel) || !NtFloats(sNtGetRect, panel, r, 4) || r[3] <= 1) return;
    sNtShift = BPNotchShift(frac, r[3]);
    for (int i = 0; i < 2; i++) {
        NtSpot &s = sNtSpot[i];
        void *ta[] = { NewString(s.path) };
        void *t = (void *)Invoke(X.tr_find, panel, ta);
        float p[2], z[2], pv[2];
        if (!Alive(t) || !NtFloats(sNtGetPos, t, p, 2) || !NtFloats(sNtGetSize, t, z, 2) || !NtFloats(sNtGetPivot, t, pv, 2)) continue;
        sNtFound |= 1 << i;
        if (!s.have) {
            if (sNtShift <= 0) continue;
            s.pos = p[1]; s.size = z[1]; s.have = true;
        } else if (fabsf(p[1] - s.wantPos) > 0.5f || fabsf(z[1] - s.wantSize) > 0.5f) {
            s.pos = p[1]; s.size = z[1];                  // set again by the game (or a new copy of the screen): its own values now
        }
        float wp = s.pos, ws = s.size;
        BPNotchApply(sNtShift, pv[1], &wp, &ws);
        s.wantPos = wp; s.wantSize = ws;
        if (fabsf(p[1] - wp) > 0.01f || fabsf(z[1] - ws) > 0.01f) {
            BFVec2 np = { p[0], wp }, nz = { z[0], ws };
            void *za[] = { &nz }, *pa[] = { &np };
            Invoke(sNtSetSize, t, za);
            Invoke(sNtSetPos, t, pa);
            if (sNtShift > 0) sNtMoved++;
        }
        if (sNtShift <= 0) s.have = false;
    }
}

static void Bp179Tick() {                          // after Bp177Tick
    TrajTick();
    NotchTick();
}

// Copy debug info's 1.7.9 line (the game's thread).
void BFTrajText(char *out, size_t n) {
    snprintf(out, n, "1.7.9 trajectory: on=%d (%s) holder=%d lines ours=%d/%d put=%d hidden by the game=%d back=%d | replay notch: on=%d inset %.0f of %.0f, shift %.1f, found %d, moved %d",
             gBF.trajCustom, sTjWhy, sTjHolder.get() != nullptr, sTjLine[0].st.ours, sTjLine[1].st.ours, sTjPut, sTjHidden, sTjBack,
             gBF.replayNotch, sNtInset, sNtScreen, sNtShift, sNtFound, sNtMoved);
}
// ---- 1.7.9 block (end)

// ---- 1.8.1: keep board, camera stays put ----
// (shared by src/Game.mm and android/native/Game.cpp.) The decisions are src/ShotKeep.h (tools/tests/shotkeep); this
// feeds them from the game and carries them out. From the game's code (decompiled, 1.907):
//  - GameParams._playerLocation (sLoc): START_POS while you set up; the static DragManager.dragging from your finger
//    going down on the ball or the shoes (OnBeginDrag) until it lifts (ReleaseBall, which for a throw turns the
//    location THROWING). src/ShotKeep.h has the whole order, and how the first two device builds got it wrong.
//  - RunPsycsTest._dragManager (DragManager): its transform is your shoes (get_Position / set_Position; checkPositionX
//    keeps a spot inside the lane, as RunPsycsTest.ResetDragger does before its own set_Position).
//  - The follow camera is one of two (the game turns one on and the other off, e.g. RunPsycsTest.playMultiplayerReplay):
//    RunPsycsTest.moveCamera1 (MoveWithBallAnimated), whose UpdateCall (each frame, from RunPsycsTest.Update_4) follows
//    the ball once its y + adjastment_y is past yStart; and RunPsycsTest.practiceCamera (MoveWithBall), whose own Update
//    leaves the camera where it is (only its field of view, and in one game mode its start view) while the ball's y is
//    at most goToNormal and dontMove. Those gates out of reach (1e9), the camera stays where it was. Nothing in the
//    game writes them while you play (they're set up in the scene).
//  - Tap to skip the pinsetter: RunPsycsTest.endThrought (the ball and pins settled) turns the location ON_PINDECK and
//    starts curTime2ShowMenu; Update_2 counts it down there and then goes on to the next shot. The game's tap (UI, no
//    code calls it) runs RunPsycsTest.tapToSkipPinspotterAnim, which cuts the countdown to 0.01 s, and with the
//    camera left at the line the tap no longer reaches it. So while frozen at ON_PINDECK a tap (BFShotKeepTap, from
//    the same tap listeners as BFPinTapAt) calls it here.
// Keep board only in Practice (where you stand changes play: AGENTS.md rule 1); the camera everywhere (looks only).
#include "ShotKeep.h"
#include <stdarg.h>
static_assert((int)LOC_UPPER_SCREEN == (int)BP_SHOT_LOC_UPPER && (int)LOC_START_POS == (int)BP_SHOT_LOC_START && (int)LOC_THROWING == (int)BP_SHOT_LOC_THROW &&
              (int)LOC_ON_PINDECK == (int)BP_SHOT_LOC_PINDECK && (int)LOC_REPLAYER == (int)BP_SHOT_LOC_REPLAYER,
              "ShotKeep.h's locations");

static Il2CppClass *sSkDragK = nullptr;
static int sSkOffDrag = -1;
static int sSkOffCam = -1, sSkOffYStart = -1, sSkOffPCam = -1, sSkOffDontMove = -1, sSkOffGoNormal = -1;
static FieldInfo *sSkDragging = nullptr;
static const MethodInfo *sSkGetPos = nullptr, *sSkSetPos = nullptr, *sSkCheckX = nullptr, *sSkTapSkip = nullptr,
                        *sSkCompGO = nullptr, *sSkCenter = nullptr;
static int sSkCenters = 0;                  // camera re-centred after a put back (as the game does after you move)
// The game's own saved spots (PositionSave: per ball, InventoryHelper._currentBallId, then per oil pattern and the ball's
// spin type). RunPsycsTest.endThrought saves one after each throw, ResetDragger puts the shoes on it when you pick the
// ball: keep board keeps it in step (src/ShotKeep.h BPShotOut.save), so the game puts you on your board itself.
static const MethodInfo *sSkAddSaved = nullptr, *sSkGetSaved = nullptr, *sSkCurBall = nullptr;
static FieldInfo *sSkBallIdF = nullptr;
static int sSkGameSaves = 0, sSkGameSaveFails = 0, sSkGameSaveId = 0;
static BFVec3 sSkGameHad = {0, 0, 0}, sSkGameSaved = {0, 0, 0};
static volatile bool sSkTapped = false;     // a tap on the screen since the last frame (BFShotKeepTap: any thread)
static int sSkSkips = 0, sSkOffCountdown = -1, sSkOffAnim = -1, sSkOffPosStart = -1;
static int sSkStartSaves = 0, sSkStartShot = -1;   // keep board, seamless: throws whose spot the game saved as yours
static float sSkStartGame = 0, sSkStartOurs = 0;   // ...the last one: the game's x, and yours
static const MethodInfo *sSkAnimItem = nullptr, *sSkAnimSample = nullptr, *sSkStEnabled = nullptr, *sSkStWeight = nullptr,
                        *sSkStTime = nullptr;
static bool sSkLooked = false;
static BPShotState sSk;
// A camera's follow gate while frozen: the camera, the field (a float), its own value to put back.
struct SkGate { Ref obj; int off = -1; float own = 0; };
static SkGate sSkGates[3];
static int sSkNGates = 0;
static int sSkFreezes = 0, sSkPosFails = 0, sSkSetFails = 0, sSkSnapsDone = 0, sSkHolds = 0, sSkHeldShot = 0;
static BFVec3 sSkCamAtLast = {0, 0, 0};       // where the camera froze last shot, and how far from it it ended up
static int sSkEndMeasure = 0;
static float sSkEndDist = -1;
static bool sSkCamKnown = false;            // where the main camera was when it froze, and how far it's gone since
static BFVec3 sSkCamAt = {0, 0, 0};
static float sSkCamMoved = 0, sSkCamMovedLast = -1;
static char sSkWhy[160] = "not tried yet";
static int sSkBall = -1, sSkShown = -1, sSkLastFrom = -1;   // for debug info: the ball, the shoes showing
static char sSkLast[120] = "none yet";      // the last put back

// Recent events (for Copy debug info: what happened around a ball pick, a put back, the shoes going missing).
static char sSkEv[12][80];
static int sSkEvHead = 0, sSkEvCount = 0;
static void SkEvent(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(sSkEv[sSkEvHead], sizeof(sSkEv[0]), fmt, ap);
    va_end(ap);
    sSkEvHead = (sSkEvHead + 1) % 12;
    sSkEvCount++;
}
static int sSkPrevLoc = -1, sSkPrevBall = -2, sSkPrevShown = -1, sSkPrevBallShown = -1, sSkHiddenFrames = 0, sSkHiddenSeen = 0;

static void SkResolve() {
    if (sSkLooked) return;
    sSkLooked = true;
    Il2CppClass *rpt = FindClass("", "RunPsycsTest");
    Il2CppClass *cam = FindClass("", "MoveWithBallAnimated"), *pcam = FindClass("", "MoveWithBall");
    sSkDragK = FindClass("", "DragManager");
    if (rpt) {
        sSkOffDrag = FieldOffset(rpt, "_dragManager");
        sSkOffCam = FieldOffset(rpt, "moveCamera1");
        sSkOffPCam = FieldOffset(rpt, "practiceCamera");
        sSkTapSkip = XM(rpt, "tapToSkipPinspotterAnim", 0);
        sSkOffCountdown = FieldOffset(rpt, "curTime2ShowMenu");
        sSkOffAnim = FieldOffset(rpt, "_animation");
        sSkOffPosStart = FieldOffset(rpt, "positionStart");
    }
    if (sSkDragK) sSkDragging = StaticField(sSkDragK, "dragging");
    if (Il2CppClass *ps = FindClass("", "PositionSave")) {
        sSkAddSaved = XM(ps, "AddSavedPosition", 4);
        sSkGetSaved = XM(ps, "GetSavedPosition", 3);
    }
    if (N.InvHelper) {                                      // what endThrought and ResetDragger pass: the ball's id, the ball
        sSkBallIdF = StaticField(N.InvHelper, "_currentBallId");
        sSkCurBall = XM(N.InvHelper, "get_CurrentBall", 0);
    }
    if (cam) {
        sSkOffYStart = FieldOffset(cam, "yStart");
        // What the game's DragManager.ReleaseBall calls on moveCamera1 when you lift your finger after moving your
        // shoes (not a throw): the camera slides over to the ball again (moveToBallX, MoveWithBallAnimated.UpdateCall).
        sSkCenter = XM(cam, "centerOnBall", 0);
    }
    if (pcam) { sSkOffDontMove = FieldOffset(pcam, "dontMove"); sSkOffGoNormal = FieldOffset(pcam, "goToNormal"); }
    sSkGetPos = XM(sSkDragK, "get_Position", 0);
    sSkSetPos = XM(sSkDragK, "set_Position", 1, "UnityEngine.Vector3");
    sSkCheckX = XM(sSkDragK, "checkPositionX", 1);
    sSkCompGO = XM(FindClass("UnityEngine", "Component"), "get_gameObject", 0);
    Il2CppClass *anim = FindClass("UnityEngine", "Animation"), *ast = FindClass("UnityEngine", "AnimationState");
    sSkAnimItem = XM(anim, "get_Item", 1);
    sSkAnimSample = XM(anim, "Sample", 0);
    sSkStEnabled = XM(ast, "set_enabled", 1);
    sSkStWeight = XM(ast, "set_weight", 1);
    sSkStTime = XM(ast, "set_normalizedTime", 1);
    bool shoes = sSkOffDrag >= 0 && sSkGetPos && sSkSetPos;
    snprintf(sSkWhy, sizeof(sSkWhy), "%s%s%s%s%s%s", shoes ? "shoes ok" : "no shoes (keep board can't work)",
             sSkOffCam >= 0 && sSkOffYStart >= 0 ? "" : ", no moveCamera1",
             sSkOffPCam >= 0 && sSkOffDontMove >= 0 && sSkOffGoNormal >= 0 ? "" : ", no practiceCamera",
             sSkCheckX ? "" : ", no checkPositionX", sSkCenter ? "" : ", no centerOnBall", sSkDragging ? "" : ", no dragging flag");
    if (!sSkTapSkip) snprintf(sSkWhy + strlen(sSkWhy), sizeof(sSkWhy) - strlen(sSkWhy), ", no tap to skip");
    OwLog("keep board / camera: %s", sSkWhy);
}

// Move one camera's follow gate out of reach, remembering its own value.
static void SkGateOut(void *obj, int off) {
    if (!Alive(obj) || off < 0 || sSkNGates >= 3) return;
    SkGate &g = sSkGates[sSkNGates++];
    g.obj.set(obj);
    g.off = off;
    g.own = At<float>(obj, off);
    At<float>(obj, off) = 1e9f;
}

// The cameras back to following (their own values, unless the game has set new ones meanwhile).
static void SkUnfreeze() {
    for (int i = 0; i < sSkNGates; i++) {
        void *o = sSkGates[i].obj.get();
        if (o && At<float>(o, sSkGates[i].off) > 1e8f) At<float>(o, sSkGates[i].off) = sSkGates[i].own;
        sSkGates[i].obj.set(nullptr);
    }
    sSkNGates = 0;
    if (sSkCamKnown) { sSkCamMovedLast = sSkCamMoved; sSkCamAtLast = sSkCamAt; sSkEndMeasure = 6; }
    sSkCamKnown = false;
}

// The ball in your hand (its item id, the game's cached InventoryHelper._currentBall; -1 not known).
static int SkBallId() {
    void *item = ReadStaticObj(N.inv_currentBall, N.InvHelper, "_currentBall");
    return item && N.item_itemId >= 0 ? At<int>(item, N.item_itemId) : -1;
}

// The game's camera trip back after a shot ("toScreenBackwards" on RunPsycsTest._animation) at its end, the way
// RunPsycsTest.ChangeBall puts it there: on, weight 1, time 1, Sample, off, time 0.
static bool SkSnapBack(void *rpt) {
    void *anim = sSkOffAnim >= 0 ? At<void *>(rpt, sSkOffAnim) : nullptr;
    if (!Alive(anim) || !sSkAnimItem || !sSkAnimSample || !sSkStEnabled || !sSkStWeight || !sSkStTime) return false;
    void *na[] = { NewString("toScreenBackwards") };
    bool ok = false;
    Il2CppObject *st = Invoke(sSkAnimItem, anim, na, &ok);
    if (!ok || !st) return false;
    bool on = true, off = false;
    float one = 1, zero = 0;
    void *a1[] = { &on }, *a2[] = { &one }, *a3[] = { &off }, *a4[] = { &zero };
    Invoke(sSkStEnabled, st, a1);
    Invoke(sSkStWeight, st, a2);
    Invoke(sSkStTime, st, a2);
    Invoke(sSkAnimSample, anim, nullptr);
    Invoke(sSkStEnabled, st, a3);
    Invoke(sSkStTime, st, a4);
    return true;
}

// Start the game's camera trip back already at its end (on, weight 1, time 1), so its own Play finishes it there.
static bool SkHoldEnd(void *rpt) {
    void *anim = sSkOffAnim >= 0 ? At<void *>(rpt, sSkOffAnim) : nullptr;
    if (!Alive(anim) || !sSkAnimItem || !sSkStEnabled || !sSkStWeight || !sSkStTime) return false;
    void *na[] = { NewString("toScreenBackwards") };
    bool ok = false;
    Il2CppObject *st = Invoke(sSkAnimItem, anim, na, &ok);
    if (!ok || !st) return false;
    bool on = true;
    float one = 1;
    void *a1[] = { &on }, *a2[] = { &one };
    Invoke(sSkStEnabled, st, a1);
    Invoke(sSkStWeight, st, a2);
    Invoke(sSkStTime, st, a2);
    return true;
}

// Where the main camera is (for debug info: did it stay put?).
static bool SkCamPos(BFVec3 &p) {
    if (!N.Cam_main || !N.Comp_getTransform || !X.tr_getPos) return false;
    bool ok = false;
    void *cam = Invoke(N.Cam_main, nullptr, nullptr, &ok);
    void *tr = ok && Alive(cam) ? (void *)Invoke(N.Comp_getTransform, cam, nullptr, &ok) : nullptr;
    Il2CppObject *b = ok && tr ? Invoke(X.tr_getPos, tr, nullptr, &ok) : nullptr;
    if (!ok || !b) return false;
    p = *(BFVec3 *)Unbox(b);
    return true;
}

// A tap on the screen (the tap listeners, before BFPinTapAt; any thread): the frame after, ShotKeepTick passes it to
// the game's tap to skip if the camera's frozen at the pins.
void BFShotKeepTap(void) { sSkTapped = true; }

// Each frame on the lane: what the game shows into BPShotStep, and what it says done.
// Your spot into the game's own save for the ball in your hand: PositionSave.AddSavedPosition(v, 0, _currentBallId,
// CurrentBall), the call endThrought makes after a throw. v is the game's saved Vector3 for the ball with x yours (the
// shoes' position if it has none: ResetDragger only uses one that isn't zero).
static void SkSaveForGame(BFVec3 pos, float x, int ball) {
    if (!sSkAddSaved || !sSkBallIdF || !sSkCurBall) { sSkGameSaveFails++; return; }
    int id = 0, player = 0;
    StaticRead(sSkBallIdF, &id);
    bool ok = false;
    void *bd = Invoke(sSkCurBall, nullptr, nullptr, &ok);
    if (!ok || !Alive(bd)) { sSkGameSaveFails++; return; }
    BFVec3 v = pos;
    sSkGameHad = {0, 0, 0};
    if (sSkGetSaved) {
        void *ga[] = { &player, &id, bd };
        bool gok = false;
        Il2CppObject *r = Invoke(sSkGetSaved, nullptr, ga, &gok);
        if (gok && r) sSkGameHad = *(const BFVec3 *)Unbox(r);
        if (sSkGameHad.x != 0 || sSkGameHad.y != 0 || sSkGameHad.z != 0) v = sSkGameHad;
    }
    v.x = x;
    void *a[] = { &v, &player, &id, bd };
    ok = false;
    Invoke(sSkAddSaved, nullptr, a, &ok);
    if (!ok) { sSkGameSaveFails++; return; }
    sSkGameSaves++; sSkGameSaveId = id; sSkGameSaved = v;
    SkEvent("f%d your spot into the game's save: ball %d (id %d) x %.3f (it had %.3f)", sFrame, ball, id, x, sSkGameHad.x);
}

static void ShotKeepTick() {
    bool tapped = sSkTapped;
    sSkTapped = false;
    void *rpt = sRPT.get();
    bool keep = gBF.keepBoard && BpPractice();
    bool skipOn = gBF.autoAdvance && !sInTutorial;
    if (!keep && !gBF.camStill && !skipOn && !sSkNGates) { sSk = BPShotState(); return; }
    if (!rpt || !sSettled) {                                // left the lane: nothing to carry over
        if (sSkNGates) SkUnfreeze();
        sSk = BPShotState();
        return;
    }
    SkResolve();
    BPShotIn in;
    in.loc = sLoc;
    void *rb = BallBody();
    in.ballInHand = !rb || InvokeBool(N.RB_isKinematic, rb, nullptr, true);
    in.keepBoard = keep;
    in.camStill = gBF.camStill;
    in.autoAdvance = skipOn;
    in.countdown = sSkOffCountdown >= 0 ? At<float>(rpt, sSkOffCountdown) : 0;
    void *drag = sSkOffDrag >= 0 ? At<void *>(rpt, sSkOffDrag) : nullptr;
    BFVec3 pos = {0, 0, 0};
    in.havePos = false;
    if (Alive(drag) && sSkGetPos) {                         // the shoes (for keep board, and debug info)
        bool ok = false;
        Il2CppObject *pb = Invoke(sSkGetPos, drag, nullptr, &ok);
        if (ok && pb) { pos = *(const BFVec3 *)Unbox(pb); in.havePos = true; }
        else sSkPosFails++;
        bool dragging = false;
        if (sSkDragging) StaticRead(sSkDragging, &dragging);
        in.dragging = dragging;
        bool gok = false;
        void *go = sSkCompGO ? (void *)Invoke(sSkCompGO, drag, nullptr, &gok) : nullptr;
        in.shown = !(gok && Alive(go) && N.GO_activeInHierarchy) || InvokeBool(N.GO_activeInHierarchy, go, nullptr, true);
        in.ball = SkBallId();
        sSkBall = in.ball;
        sSkShown = in.shown;
    }
    if (sLoc != LOC_START_POS) sSkLastFrom = sLoc;
    int ballShown = -1;                                     // the ball's renderer (RunPsycsTest's sphere render)
    if (N.rpt_sphereRender >= 0 && N.GO_activeInHierarchy) {
        void *br = At<void *>(rpt, N.rpt_sphereRender);
        if (Alive(br)) ballShown = InvokeBool(N.GO_activeInHierarchy, br, nullptr, true);
    }
    if (sLoc != sSkPrevLoc || in.ball != sSkPrevBall)
        SkEvent("f%d loc %d->%d ball %d shoes %d ball shown %d", sFrame, sSkPrevLoc, sLoc, in.ball, (int)in.shown, ballShown);
    else if ((int)in.shown != sSkPrevShown || ballShown != sSkPrevBallShown)
        SkEvent("f%d shoes shown %d, ball shown %d (loc %d ball %d)", sFrame, (int)in.shown, ballShown, sLoc, in.ball);
    if (sLoc != sSkPrevLoc) sSkHiddenFrames = 0;
    if (sLoc == LOC_START_POS && (!in.shown || ballShown == 0)) {   // at the start with no shoes or no ball: the glitch?
        if (++sSkHiddenFrames == 120) { sSkHiddenSeen++; SkEvent("f%d MISSING at the start: shoes %d ball %d (ball id %d)", sFrame, (int)in.shown, ballShown, in.ball); }
    }
    sSkPrevLoc = sLoc; sSkPrevBall = in.ball; sSkPrevShown = in.shown; sSkPrevBallShown = ballShown;
    in.x = pos.x;
    in.y = pos.y;
    BPShotOut o = BPShotStep(sSk, in);
    if (o.unfreeze) SkUnfreeze();
    if (o.freeze) {
        if (sSkNGates) SkUnfreeze();
        if (sSkOffCam >= 0) SkGateOut(At<void *>(rpt, sSkOffCam), sSkOffYStart);
        if (sSkOffPCam >= 0) {
            void *pc = At<void *>(rpt, sSkOffPCam);
            SkGateOut(pc, sSkOffDontMove);
            SkGateOut(pc, sSkOffGoNormal);
        }
        sSkFreezes++;
        sSkCamMoved = 0;
        sSkCamKnown = SkCamPos(sSkCamAt);
    } else if (sSkNGates && sSkCamKnown) {
        BFVec3 c;
        if (SkCamPos(c)) {
            float dx = c.x - sSkCamAt.x, dy = c.y - sSkCamAt.y, dz = c.z - sSkCamAt.z;
            sSkCamMoved = fmaxf(sSkCamMoved, sqrtf(dx * dx + dy * dy + dz * dz));
        }
    }
    if (o.writeStart && sSkOffPosStart >= 0) {             // keep board, seamless: the spot the game saves after the shot
        float &sx = At<float>(rpt, sSkOffPosStart);         // RunPsycsTest.positionStart.x
        if (sSkStartShot != sSk.releases) {
            sSkStartShot = sSk.releases;
            sSkStartSaves++;
            sSkStartGame = sx;
            sSkStartOurs = o.startX;
            SkEvent("f%d start spot for the game %.3f -> %.3f (ball %d)", sFrame, sx, o.startX, in.ball);
        }
        sx = o.startX;
    }
    if (o.snapBack) {                                       // the shot over: no trip back from the pins
        bool ok = SkSnapBack(rpt);
        if (ok) sSkSnapsDone++;
        SkEvent("f%d camera trip back snapped%s", sFrame, ok ? "" : " (failed)");
    }
    if (o.skip && sSkTapSkip) {                             // skip the pinsetter: the game's own tap to skip
        bool ok = false;
        Invoke(sSkTapSkip, rpt, nullptr, &ok);
        SkEvent("f%d skipped the pinsetter%s", sFrame, ok ? "" : " (failed)");
    } else if (tapped && sSkNGates && sLoc == LOC_ON_PINDECK && sSkTapSkip) {   // tap to skip, with the camera at the line
        bool ok = false;
        Invoke(sSkTapSkip, rpt, nullptr, &ok);
        if (ok) sSkSkips++;
    }
    float cdNow = sSkOffCountdown >= 0 ? At<float>(rpt, sSkOffCountdown) : 0;   // after any skip above
    if (BPHoldTripBack(sSk, in, cdNow) && SkHoldEnd(rpt)) {
        sSkHolds++;
        if (sSkHeldShot != sSk.releases) { sSkHeldShot = sSk.releases; SkEvent("f%d camera trip back held at its end", sFrame); }
    }
    if (sSkEndMeasure > 0 && --sSkEndMeasure == 0) {       // where the camera ended up after the shot
        BFVec3 c;
        if (SkCamPos(c)) {
            float dx = c.x - sSkCamAtLast.x, dy = c.y - sSkCamAtLast.y, dz = c.z - sSkCamAtLast.z;
            sSkEndDist = sqrtf(dx * dx + dy * dy + dz * dz);
        }
    }
    if (o.setX && Alive(drag) && sSkSetPos) {
        BFVec3 p = pos;
        p.x = o.x;
        if (sSkCheckX) { void *ca[] = { &p }; Invoke(sSkCheckX, drag, ca); }   // inside the lane, as ResetDragger does
        void *sa[] = { &p };
        bool ok = false;
        Invoke(sSkSetPos, drag, sa, &ok);
        if (!ok) sSkSetFails++;
        // The camera follows, as after your own move: without it the shoes and ball could end up off screen.
        void *c1 = sSkOffCam >= 0 ? At<void *>(rpt, sSkOffCam) : nullptr;
        if (ok && sSkCenter && Alive(c1)) {
            bool cok = false;
            Invoke(sSkCenter, c1, nullptr, &cok);
            if (cok) sSkCenters++;
        }
        snprintf(sSkLast, sizeof(sSkLast), "ball %d x %.3f -> %.3f (asked %.3f), %d frames after loc %d -> 3, frame %d",
                 in.ball, pos.x, p.x, o.x, sSk.stayFrames, sSkLastFrom, sFrame);
        SkEvent("f%d put back ball %d x %.3f -> %.3f", sFrame, in.ball, pos.x, p.x);
    }
    if (o.save) SkSaveForGame(pos, o.saveX, in.ball);
}

// ---- replay sound (a fix for the game; src/ShotKeep.h BPReplaySoundBack): in the replayer, a replay playing again
// after a pause gets its sound back (ReplayManager._isPlayed, playSound).
static Il2CppObject *sRsType = nullptr;
static int sRsOffPlayed = -1, sRsOffSound = -1, sRsBack = 0, sRsScanAt = -1000;
static bool sRsLooked = false;
static Ref sRsMgr[4];
static int sRsN = 0;
static void ReplaySoundTick() {
    if (sLoc != LOC_REPLAYER || !sSettled) { sRsScanAt = -1000; return; }
    if (!sRsLooked) {
        sRsLooked = true;
        if (Il2CppClass *k = FindClass("", "ReplayManager")) {
            sRsType = TypeOf(k);
            sRsOffPlayed = FieldOffset(k, "_isPlayed");
            sRsOffSound = FieldOffset(k, "playSound");
        }
    }
    if (!sRsType || sRsOffPlayed < 0 || sRsOffSound < 0) return;
    if (sFrame - sRsScanAt >= 60) {                         // the replayer's replays (a few), looked for once a second
        sRsScanAt = sFrame;
        Il2CppArray *all = FindAll(sRsType);
        sRsN = 0;
        for (size_t i = 0; i < Len(all) && sRsN < 4; i++) {
            void *m = Elem(all, i);
            if (Alive(m)) sRsMgr[sRsN++].set(m);
        }
    }
    for (int i = 0; i < sRsN; i++) {
        void *m = sRsMgr[i].get();
        if (m && BPReplaySoundBack(sLoc, At<bool>(m, sRsOffPlayed), At<bool>(m, sRsOffSound))) {
            At<bool>(m, sRsOffSound) = true;
            sRsBack++;
        }
    }
}

static void Bp181Tick() {                          // after Bp179Tick
    ShotKeepTick();
    ReplaySoundTick();
}

// Copy debug info's 1.8.1 lines (the game's thread).
void BFShotKeepText(char *out, size_t n) {
    void *rpt = sRPT.get();
    void *c1 = rpt && sSkOffCam >= 0 ? At<void *>(rpt, sSkOffCam) : nullptr;
    void *c2 = rpt && sSkOffPCam >= 0 ? At<void *>(rpt, sSkOffPCam) : nullptr;
    auto on = [](void *c) { return !Alive(c) ? -1 : N.Beh_enabled ? (int)InvokeBool(N.Beh_enabled, c, nullptr, true) : 2; };
    snprintf(out, n, "1.8.1 keep board: on=%d (practice %d) | %s | loc %d | throws %d, put back %d (set fails %d, camera re-centred %d), "
             "moved by you %d, lane changes %d, read fails %d | ball %d (spots for %d balls), shoes showing %d | spot %s "
             "x=%.3f y=%.3f, now %s | last put back: %s | the game's own spot set to yours %d times (last %.3f -> %.3f) | "
             "your spot into the game's save %d times (fails %d%s), last ball id %d (%.3f, %.3f, %.3f), it had (%.3f, %.3f, %.3f)\n"
             "1.8.1 camera stays put: on=%d | throws let go %d, frozen %d (gates now %d), taps to skip %d, trips back held "
             "%d frames, snapped %d of %d | moveCamera1 on=%d yStart %.2f, practiceCamera on=%d dontMove %.2f | camera moved "
             "%.2f m while frozen (last throw), %.2f now, ended %.2f m from where it froze\n"
             "1.8.1 replay sound: %s, replays seen %d, sound back on %d times\n"
             "1.8.1 skip the pinsetter: on=%d (tutorial %d), skipped %d | shoes or ball missing at the start %d times",
             gBF.keepBoard, BpPractice(), sSkWhy, sLoc, sSk.starts, sSk.sets, sSkSetFails, sSkCenters, sSk.userMoves, sSk.drops,
             sSkPosFails, sSkBall, sSk.nSpots, sSkShown, sSk.haveSpot ? "kept" : "none", sSk.spotX, sSk.spotY,
             sSk.stay == BP_SHOT_WAIT ? "waiting to put you back" : sSk.stay == BP_SHOT_WATCH ? "watching" : "yours", sSkLast,
             sSkStartSaves, sSkStartGame, sSkStartOurs,
             sSkGameSaves, sSkGameSaveFails, !sSkAddSaved ? ", no AddSavedPosition" : !sSkBallIdF ? ", no _currentBallId" :
             !sSkCurBall ? ", no get_CurrentBall" : "", sSkGameSaveId, sSkGameSaved.x, sSkGameSaved.y, sSkGameSaved.z,
             sSkGameHad.x, sSkGameHad.y, sSkGameHad.z,
             gBF.camStill, sSk.releases, sSkFreezes, sSkNGates, sSkSkips, sSkHolds, sSkSnapsDone, sSk.snaps, on(c1),
             Alive(c1) && sSkOffYStart >= 0 ? At<float>(c1, sSkOffYStart) : -1.0f, on(c2),
             Alive(c2) && sSkOffDontMove >= 0 ? At<float>(c2, sSkOffDontMove) : -1.0f, sSkCamMovedLast,
             sSkCamKnown ? sSkCamMoved : -1.0f, sSkEndDist,
             !sRsLooked ? "not in the replayer yet" : sRsType && sRsOffPlayed >= 0 && sRsOffSound >= 0 ? "ok" : "missing ReplayManager fields",
             sRsN, sRsBack, gBF.autoAdvance, sInTutorial, sSk.autoSkips, sSkHiddenSeen);
    size_t len = strlen(out);                               // the recent events, oldest first
    if (len + 30 < n) len += snprintf(out + len, n - len, "\n1.8.1 recent:");
    int k = sSkEvCount < 12 ? sSkEvCount : 12;
    for (int i = 0; i < k && len + 4 < n; i++) {
        int j = (sSkEvHead - k + i + 12) % 12;
        len += snprintf(out + len, n - len, "%s %s", i ? " |" : "", sSkEv[j]);
    }
}
// ---- 1.8.1 block (end)

// ---- the emulator trial's menu tools (Android only; TestBridge: "ui" lists the buttons on screen with their labels,
// "click <name or label>" presses one through its own onClick, as a tap on it would). Nothing calls them on a phone.
static struct {
    bool looked;
    Il2CppClass *btn, *txt, *tmp;
    const MethodInfo *go, *txtGet, *tmpGet, *onClick, *invoke, *interact;
} sTU;

static void TestUiLook() {
    if (sTU.looked) return;
    sTU.looked = true;
    sTU.btn = FindClass("UnityEngine.UI", "Button");
    sTU.txt = FindClass("UnityEngine.UI", "Text");
    sTU.tmp = FindClass("TMPro", "TMP_Text");
    sTU.go = Meth(FindClass("UnityEngine", "Component"), "get_gameObject", 0);
    sTU.txtGet = sTU.txt ? Meth(sTU.txt, "get_text", 0) : nullptr;
    sTU.tmpGet = sTU.tmp ? Meth(sTU.tmp, "get_text", 0) : nullptr;
    sTU.onClick = sTU.btn ? Meth(sTU.btn, "get_onClick", 0) : nullptr;
    sTU.invoke = Meth(FindClass("UnityEngine.Events", "UnityEvent"), "Invoke", 0);
    Il2CppClass *sel = FindClass("UnityEngine.UI", "Selectable");
    sTU.interact = sel ? Meth(sel, "IsInteractable", 0) : nullptr;
}

static Str TestUiLabel(void *go) {
    if (sTU.txt && sTU.txtGet) {
        void *t = GetCompInChildren(go, TypeOf(sTU.txt));
        Str s = t ? Text(Invoke(sTU.txtGet, t, nullptr)) : Str();
        if (!s.empty()) return s;
    }
    if (sTU.tmp && sTU.tmpGet) {
        void *t = GetCompInChildren(go, TypeOf(sTU.tmp));
        if (t) return Text(Invoke(sTU.tmpGet, t, nullptr));
    }
    return Str();
}

// Each active button on screen: "name | label" (one per line).
Str BFTestUi() {
    TestUiLook();
    if (!sTU.btn || !sTU.go || !N.GO_activeInHierarchy) return "no UnityEngine.UI.Button";
    Il2CppArray *all = FindAll(TypeOf(sTU.btn));
    Str out;
    int n = 0;
    for (size_t i = 0; i < Len(all) && n < 120; i++) {
        void *b = Elem(all, i);
        void *go = Alive(b) ? (void *)Invoke(sTU.go, b, nullptr) : nullptr;
        if (!Alive(go) || !InvokeBool(N.GO_activeInHierarchy, go, nullptr, false)) continue;
        bool can = !sTU.interact || InvokeBool(sTU.interact, b, nullptr, true);
        Str label = TestUiLabel(go);
        for (char &c : label) if (c == '\n' || c == '\r') c = ' ';
        out += NameOf(go) + " | " + label + (can ? "" : " (not interactable)") + "\n";
        n++;
    }
    return Fmt("%d buttons on screen\n", n) + out;
}

// The game's tutorial through its own methods (Bowling.GUI.TutorialManager.Instance): "state" (in it, stage, step),
// "popup" (PopupClick: Jason's "Tap to continue"), "close" (closeTutorial), "skip" (SkipTutorial).
Str BFTestTutorial(const Str &what) {
    Il2CppClass *k = FindClass("Bowling.GUI", "TutorialManager");
    if (!k) return "no TutorialManager";
    void *tm = nullptr;
    if (FieldInfo *inst = StaticField(k, "Instance")) StaticRead(inst, &tm);
    if (!Alive(tm)) return "no TutorialManager.Instance";
    auto state = [&]() -> Str {
        const MethodInfo *in = Meth(k, "IsInTutorial", 0), *sg = Meth(k, "get_Stage", 0), *sp = Meth(k, "get_Step", 0);
        int stage = -99, step = -99;
        bool ok = false;
        Il2CppObject *b = sg ? Invoke(sg, tm, nullptr, &ok) : nullptr;
        if (ok && b) stage = *(int *)Unbox(b);
        b = sp ? Invoke(sp, tm, nullptr, &ok) : nullptr;
        if (ok && b) step = *(int *)Unbox(b);
        return Fmt("in tutorial %d, stage %d, step %d", in ? (int)InvokeBool(in, tm, nullptr, false) : -1, stage, step);
    };
    const char *m = what == "popup" ? "PopupClick" : what == "close" ? "closeTutorial" : what == "skip" ? "SkipTutorial" : nullptr;
    if (!m) return state();
    const MethodInfo *mi = Meth(k, m, 0);
    if (!mi) return Str("no TutorialManager.") + m;
    bool ok = false;
    Invoke(mi, tm, nullptr, &ok);
    return Str(m) + (ok ? " done" : " failed") + "; " + state();
}

// Press the first active button with that name (or label).
Str BFTestClick(const Str &want) {
    TestUiLook();
    if (!sTU.btn || !sTU.go || !sTU.onClick || !sTU.invoke || !N.GO_activeInHierarchy) return "can't click: names missing";
    Il2CppArray *all = FindAll(TypeOf(sTU.btn));
    for (size_t i = 0; i < Len(all); i++) {
        void *b = Elem(all, i);
        void *go = Alive(b) ? (void *)Invoke(sTU.go, b, nullptr) : nullptr;
        if (!Alive(go) || !InvokeBool(N.GO_activeInHierarchy, go, nullptr, false)) continue;
        Str name = NameOf(go), label = TestUiLabel(go);
        if (name != want && label != want) continue;
        bool ok = false;
        void *ev = Invoke(sTU.onClick, b, nullptr, &ok);
        if (!ok || !Alive(ev)) return "no onClick on " + name;
        Invoke(sTU.invoke, ev, nullptr, &ok);
        return "clicked " + name + " (" + label + ")" + (ok ? "" : " - failed");
    }
    return "no button on screen called " + want;
}

// ---- for the pattern library UI ----
bool BFOilReady(void) { ListView lv; return N.ok && sSettled && OilList(lv); }

Json BFOilBuiltins(void) {
    Json out = Json::Arr();
    ListView lv;
    if (!OilList(lv)) return out;
    for (int i = 0; i < lv.size; i++) {
        void *d = lv.items[i];
        if (!d) continue;
        OilDescOffsets(d);
        Str nm = sOdName >= 0 ? Text(At<void *>(d, sOdName)) : Str();
        nm = StrStripTags(nm);                     // the game's names can carry rich-text tags: "<size=50>2011 USBC Masters</size>"
        Json e = Json::Obj();
        e.set("index", i);
        e.set("name", nm.empty() ? Fmt("Pattern %d", i + 1) : nm);
        e.set("feet", sOdDist >= 0 ? At<float>(d, sOdDist) : 0);
        e.set("ml", sOdVol >= 0 ? At<float>(d, sOdVol) : 0);
        out.push(e);
    }
    return out;
}

// fwd/rev nil: the game's own pattern at templateIndex (its steps, as the game reads them, and its drop).
// Otherwise: our copy of the engine draws the given steps.
Json BFOilCompute(int templateIndex, const Json *fwd, const Json *rev, int drop, bool exact, int feet, bool precise) {
    try {
        if (!fwd && !rev) {                        // one of the game's own patterns: its real Kegel file (microliters, exact ends)
            Json spec = BFOilBuiltinSpec(templateIndex);
            if (!spec.isNull()) return KegelDrawPattern(&spec["fwd"], &spec["rev"], spec["drop"].i(), true, true, spec["feet"].i(), true);
            return KegelRun(templateIndex, nullptr, nullptr, 0);
        }
        return KegelDrawPattern(fwd, rev, drop, exact, true, feet, precise);
    } catch (...) { return Json(); }
}



void BFOilSetCustom(const Json *pattern) { sCustomPattern = pattern ? *pattern : Json(); }

bool BFPracticeLobbyOpen(void) {
    if (!N.ok || !sSettled || !N.tFloatWnd) return false;
    static Ref lobby;
    static double lastSearch = 0;
    void *w = lobby.get();
    double now = BFNow();
    if (!w && now - lastSearch > 0.45) {          // called from the UI timer, so time-based, not frame-based
        lastSearch = now;
        Il2CppArray *all = FindAll(N.tFloatWnd);
        for (size_t i = 0; i < Len(all); i++) {
            void *x = Elem(all, i);
            if (Alive(x) && strcmp(ClassName(ClassOf(x)), "PracticeOil") == 0) { w = x; break; }
        }
        lobby.set(w);
    }
    return w && GOActive(GameObjectOf(w));
}

Str BFOilStatusLine(void) {
    std::vector<Str> parts;
    if (gBF.oilMirrorFix && sMirrorLanes) parts.push_back("oil drawn on the correct side");
    if (gBF.oilInvisible) parts.push_back("invisible oil " + (sInvisNote.empty() ? Str() : "(" + sInvisNote + ")"));
    if (!sCustomPattern.isNull()) {
        Str nm = sCustomPattern["name"].str();
        parts.push_back(!sCustomAppliedId.empty() && sCustomNote.empty() ? Fmt("custom \"%s\" on the lane", nm)
                        : Fmt("custom \"%s\" %s", nm, sCustomNote.empty() ? Str("(starts in practice)") : sCustomNote));
    }
    return StrJoin(parts, " \u00B7 ");
}

// ---- tap the game's pin layouts to pick pins (Practice) ----
// Holding the ball, the top-right pin layout (MainMenuButtonMan.pinObj) shows which pins stand; in the overhead
// view of the ball return, the little screen under it (the "MonitorCollider" box) does. A tap on either opens
// the pin picker for this shot only.
static Ref sMmbm, sMonCol;
static Str sTapNote = "no tap yet";

static uint16_t StandingMask() {
    void *rpt = sRPT.get();
    if (!rpt || N.rpt_kegsUp < 0) return BF_ALL_PINS;
    Il2CppArray *kegs = At<Il2CppArray *>(rpt, N.rpt_kegsUp);
    size_t n = Len(kegs);
    if (!n || n > 32) return BF_ALL_PINS;
    bool *k = (bool *)Data(kegs);
    uint16_t m = 0;
    for (size_t i = 0; i < 10 && i < n; i++) if (k[i]) m |= (uint16_t)(1u << i);
    return m ? m : BF_ALL_PINS;
}
uint16_t BFStandingMask(void) { return StandingMask(); }   // for the Quick bar's Pick pins (game thread)

static bool ScreenWH(float &w, float &h) {
    if (!N.Scr_w || !N.Scr_h) return false;
    w = (float)InvokeInt(N.Scr_w, nullptr, nullptr, 0);
    h = (float)InvokeInt(N.Scr_h, nullptr, nullptr, 0);
    return w > 1 && h > 1;
}

static bool ProjectPoint(void *cam, Vec3 p, float &x, float &y) {      // world -> screen pixels (y up); false when behind the camera
    if (!Alive(cam) || !N.Cam_w2s) return false;
    void *a[] = { &p };
    bool ok = false;
    Il2CppObject *b = Invoke(N.Cam_w2s, cam, a, &ok);
    if (!ok || !b) return false;
    Vec3 q = *(Vec3 *)Unbox(b);
    if (q.z <= 0) return false;
    x = q.x; y = q.y;
    return true;
}

static void *WorldCameraFor(int layer) {           // the enabled camera that draws this layer to the screen, highest depth
    Il2CppArray *cams = N.Cam_all ? (Il2CppArray *)Invoke(N.Cam_all, nullptr, nullptr) : nullptr;
    void *best = nullptr;
    float bestDepth = -1e9f;
    for (size_t i = 0; i < Len(cams); i++) {
        void *c = Elem(cams, i);
        if (!Alive(c)) continue;
        if (N.Beh_enabled && !InvokeBool(N.Beh_enabled, c, nullptr, true)) continue;
        if (N.Cam_target && Invoke(N.Cam_target, c, nullptr)) continue;                    // draws into a texture, not the screen
        int mask = N.Cam_mask ? InvokeInt(N.Cam_mask, c, nullptr, -1) : -1;
        if (layer >= 0 && layer < 32 && !((mask >> layer) & 1)) continue;
        Il2CppObject *db = N.Cam_depth ? Invoke(N.Cam_depth, c, nullptr) : nullptr;
        float d = db ? *(float *)Unbox(db) : 0;
        if (d > bestDepth) { bestDepth = d; best = c; }
    }
    if (!best && N.Cam_main) { void *m = Invoke(N.Cam_main, nullptr, nullptr); if (Alive(m)) best = m; }
    return best;
}

// a UI object's rectangle on screen, as 0..1 of the screen with y up: {minU, minV, maxU, maxV}
static bool UiRectOnScreen(void *go, float r[4]) {
    if (!Alive(go) || !N.GO_getTransform || !N.RT_corners || !N.Vec3Cls || !N.GO_activeH) return false;
    if (!InvokeBool(N.GO_activeH, go, nullptr, false)) return false;
    void *tr = Invoke(N.GO_getTransform, go, nullptr);
    float sw, sh;
    if (!Alive(tr) || !ScreenWH(sw, sh)) return false;
    Il2CppArray *arr = NewArray(N.Vec3Cls, 4);
    if (!arr) return false;
    void *a[] = { arr };
    Invoke(N.RT_corners, tr, a);
    Vec3 *c = (Vec3 *)Data(arr);
    int mode = 0;
    void *cam = nullptr;
    void *cv = nullptr;
    if (N.GO_inParent && N.tCanvas) { void *ca[] = { N.tCanvas }; cv = Invoke(N.GO_inParent, go, ca); }
    if (Alive(cv)) {
        void *root = N.Cv_root ? Invoke(N.Cv_root, cv, nullptr) : cv;
        if (Alive(root)) cv = root;
        mode = N.Cv_mode ? InvokeInt(N.Cv_mode, cv, nullptr, 0) : 0;
        cam = (mode != 0 && N.Cv_cam) ? Invoke(N.Cv_cam, cv, nullptr) : nullptr;
    }
    float mnx = 1e9f, mny = 1e9f, mxx = -1e9f, mxy = -1e9f;
    for (int i = 0; i < 4; i++) {
        float x = c[i].x, y = c[i].y;
        if (mode != 0 && Alive(cam) && !ProjectPoint(cam, c[i], x, y)) return false;      // overlay canvas: already pixels
        mnx = fminf(mnx, x); mxx = fmaxf(mxx, x); mny = fminf(mny, y); mxy = fmaxf(mxy, y);
    }
    r[0] = mnx / sw; r[1] = mny / sh; r[2] = mxx / sw; r[3] = mxy / sh;
    return r[2] > r[0] && r[3] > r[1];
}

// a collider's box on screen (the little screen under the ball return)
static bool ColliderRectOnScreen(void *col, float r[4]) {
    if (!Alive(col) || !N.Col_bounds) return false;
    void *go = GameObjectOf(col);
    float sw, sh;
    if (!Alive(go) || !ScreenWH(sw, sh)) return false;
    if (N.GO_activeH && !InvokeBool(N.GO_activeH, go, nullptr, false)) return false;
    bool ok = false;
    Il2CppObject *b = Invoke(N.Col_bounds, col, nullptr, &ok);
    if (!ok || !b) return false;
    const float *f = (const float *)Unbox(b);                       // Bounds: center xyz, extents xyz
    int layer = N.GO_layer ? InvokeInt(N.GO_layer, go, nullptr, -1) : -1;
    void *cam = WorldCameraFor(layer);
    if (!Alive(cam)) return false;
    float mnx = 1e9f, mny = 1e9f, mxx = -1e9f, mxy = -1e9f;
    for (int i = 0; i < 8; i++) {
        Vec3 p = { f[0] + ((i & 1) ? f[3] : -f[3]), f[1] + ((i & 2) ? f[4] : -f[4]), f[2] + ((i & 4) ? f[5] : -f[5]) };
        float x, y;
        if (!ProjectPoint(cam, p, x, y)) return false;
        mnx = fminf(mnx, x); mxx = fmaxf(mxx, x); mny = fminf(mny, y); mxy = fmaxf(mxy, y);
    }
    r[0] = mnx / sw; r[1] = mny / sh; r[2] = mxx / sw; r[3] = mxy / sh;
    return r[2] > r[0] && r[3] > r[1];
}

static bool Inside(const float r[4], float u, float v) {            // with a little extra room for a fingertip
    float mx = (r[2] - r[0]) * 0.12f + 0.012f, my = (r[3] - r[1]) * 0.12f + 0.012f;
    return u >= r[0] - mx && u <= r[2] + mx && v >= r[1] - my && v <= r[3] + my;
}

// u, v: the tap as 0..1 of the screen, v up. Returns true when it opened the pin picker.
bool BFPinTapAt(float u, float v) {
    BFShotKeepTap();                                                 // 1.8.1: tap to skip with the camera at the line
    if (!N.ok || !sSettled || gBFSafeMode || !gBFStatus.offline || sMode != MODE_FUN || sInTutorial) return false;
    if (BFMenuPickerVisible() || BFMenuVisible()) return false;
    const char *what = nullptr;
    float r[4] = {};
    if (sLoc == LOC_START_POS) {                                     // holding the ball: the top-right layout
        void *m = sMmbm.get();
        if (!m && N.tMMBM) { m = FirstAlive(FindAll(N.tMMBM)); sMmbm.set(m); }
        if (m && N.mmbm_pinBack >= 0 && UiRectOnScreen(At<void *>(m, N.mmbm_pinBack), r) && Inside(r, u, v)) what = "top-right pin layout";
        else if (m && N.mmbm_pinObj >= 0 && UiRectOnScreen(At<void *>(m, N.mmbm_pinObj), r) && Inside(r, u, v)) what = "top-right pin layout";
    } else if (sLoc == LOC_BALL_RETURNER || sLoc == LOC_BOTTOM_MONITOR) {   // overhead of the ball return: the screen under it
        void *c = sMonCol.get();
        if (!c && N.tBoxCollider) {
            Il2CppArray *all = FindAll(N.tBoxCollider);
            for (size_t i = 0; i < Len(all) && !c; i++) {
                void *o = Elem(all, i);
                if (Alive(o) && NameOf(o) == "MonitorCollider") c = o;
            }
            sMonCol.set(c);
        }
        if (c && ColliderRectOnScreen(c, r) && Inside(r, u, v)) what = "screen under the ball return";
    }
    sTapNote = Fmt("loc=%d tap u=%.3f v=%.3f rect=%.2f,%.2f-%.2f,%.2f -> %s", sLoc, u, v, r[0], r[1], r[2], r[3], what ? what : "not on a pin layout");
    if (!what) return false;
    BFLog("pin layout tapped (%s): opening the pin picker for this shot", what);
    BFMenuShowPinPickerOneShot(StandingMask());
    return true;
}

// ---------------------------------------------------------------------------
// Main loop + menu text
// ---------------------------------------------------------------------------
// How long BowlingPlus's own per-frame work takes (src/TickTime.h), for Copy debug info's "tick:" line.
#include "TickTime.h"
#include <time.h>
static BPTickWindow sTickTime;
static double TickNowUs() { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); return ts.tv_sec * 1e6 + ts.tv_nsec / 1e3; }

void BFEngineTick(void) {
    sFrame++;
    if (sStartTime == 0) sStartTime = BFNow();
    if (gBFSafeMode) return;
    if (!N.ok) {
        static int attempts = 0;
        // hands off for the first 5 seconds while the game boots
        if (sFrame < 300 || sFrame % 30 != 0 || attempts > 200) return;
        if (!Ready()) return;
        attempts++;
        try { N.ok = Resolve(); } catch (...) { N.ok = false; BFLog("error while connecting to the game"); }
        gBFStatus.engineReady = N.ok;
        if (!N.ok) return;
    }
    double tick0 = TickNowUs();
    {
        try {
            UpdateState();
            TutorialTick();
            StuckTick();
            SpinnerTick();
            DiagTick();
            OilTick();
            FpsTick();
            PinTurnTick();
            PinPhysTick();
            RateTick();
            NoTapTick();
            BgTick();
            BannerTopTick();
            PinImageTick();
            BallCCDTick();
            SpeedTick();
            SpinTick();
            Bp175Tick();
            Bp177Tick();
            Bp179Tick();
            Bp181Tick();
            SpareTick();
            CurrentBallTick();
            SkinDataTick();
            SkinRefreshTick();
            InHandFallbackTick();
            ArsenalTick();
        } catch (...) {
            BFLog("C++ exception in tick");
        }
    }
    sTickTime.Add(TickNowUs() - tick0);
    sPrevLoc = sLoc;
}

Str BFStatusLine(void) {
    if (gBFSafeMode) return "Safe mode: the game didn't finish starting twice in a row, so BowlingPlus paused itself to keep the game working.";
    if (!gBFStatus.engineReady || !sSettled) return "Waiting for the game to finish loading...";
    if (sInTutorial) return "Tutorial: use the Skip tutorial button at the top right";
    if (gBFStatus.offline) return "Practice (offline): everything is active";
    if (gBFStatus.gameMode == MODE_COMPETE) return "Online match: fun stuff is paused";
    if (gBFStatus.gameMode == MODE_TUTORIAL) return "Tutorial: fun stuff is paused";
    return "Menus / online: fun stuff is paused";
}

Str BFBallLine(void) {
    std::vector<Str> lines;
    if (!sBallLine.empty()) lines.push_back(sBallLine);
    if (!gBF.textureFix) {
        lines.push_back("Skin fix: off");
        return StrJoin(lines, "\n");
    }
    switch (sPearlFail) {
        case PF_OK:      lines.push_back("Match Up Pearl: fixed (its burgundy art, from the game's own Pearl/Hybrid skin file)"); break;
        case PF_WAITING: lines.push_back("Match Up Pearl: waiting for the store data..."); break;
        case PF_NO_PEARL:lines.push_back("Match Up Pearl: not in the store list"); break;
        case PF_NO_SHEET:lines.push_back("Match Up Pearl: its skin file isn't in the game's catalog, fixed in your hand only"); break;
        default:         lines.push_back("Match Up Pearl: couldn't change the game data, fixed in your hand only"); break;
    }
    if (sBPFixed) lines.push_back("Match Up BP: fixed (its Black Pearl art; the game pointed it at a file that isn't in the app)");
    else if (sCurSkin == SKIN_BP && !sBPHasSkin && sPearlFail != PF_WAITING)
        lines.push_back("Match Up BP: no working skin found, drawn look-alike in your hand");
    return StrJoin(lines, "\n");
}

Str BFArsenalLine(void) {
    if (sQuery.empty()) return "Type part of a ball name and tap Search, then open the Arsenal.";
    if (sShown >= 0) return Fmt("Showing %d of %d balls for \"%s\"", sShown, sTotal, sQuery);
    return Fmt("Searching for \"%s\" - open the Arsenal", sQuery);
}

static float InvokeFloat(const MethodInfo *m, void *obj, float fallback) {
    bool ok = false;
    Il2CppObject *r = Invoke(m, obj, nullptr, &ok);
    return (ok && r) ? *(float *)Unbox(r) : fallback;
}

static Str PathInfo(int id) {                // "123 Text_X_Y.png" for the debug info
    if (id < 0) return "none";
    Str p = DlcPath(id);
    if (p.empty()) return Fmt("%d (not in catalog)", id);
    return Fmt("%d %s%s", id, StrLastPath(p), Shipped(id) == 0 ? " (NOT in app files)" : "");
}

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
    s += Fmt("BowlingPlus v%s (%s) | %s\n", BF_VERSION, BF_PLATFORM_VERSION, BFDeviceLine());
    s += Fmt("engine=%d settled=%d safe=%d mode=%d loc=%d offline=%d tutorial=%d frame=%d\n",
        gBFStatus.engineReady, sSettled, gBFSafeMode, sMode, sLoc, gBFStatus.offline, sInTutorial, sFrame);
    s += Fmt("tick: BowlingPlus's own work each frame, avg %.0f us, slowest %.0f us (last %d frames), slowest since start %.0f us, %d frames timed\n",
        sTickTime.avgUs, sTickTime.maxUs, (int)BP_TICK_WINDOW, sTickTime.worstUs, sTickTime.frames);
    s += BPCfgLine(gBFCfg, true, false) + "\n";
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
    s += Fmt("arsenal: query=%s shown=%d total=%d\n", sQuery.empty() ? Str("-") : sQuery, sShown, sTotal);
    int tgt = live && N.App_getFps ? InvokeInt(N.App_getFps, nullptr, nullptr, -1) : -1;
    s += Fmt("fps: on=%d applied=%d target=%d table(orig)=%d/%d screenMax=%d panelCap=%d | %s\n",
        gBF.fps120, sFpsApplied, tgt, sOrigMenuFps, sOrigGameFps, BFScreenMaxHz(), sOverlayRestoreFps, BFPrivacyDebug());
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
    { char lanes[1024]; LaneDebug(lanes, sizeof(lanes)); s += lanes; s += "\n"; TurnDebug(lanes, sizeof(lanes)); s += lanes; s += "\n"; BgDebug(lanes, sizeof(lanes)); s += lanes; s += "\n"; PinPhysDebug(lanes, sizeof(lanes)); s += lanes; s += "\n"; RateDebug(lanes, sizeof(lanes)); s += lanes; s += "\n"; NoTapDebug(lanes, sizeof(lanes)); s += lanes; s += "\n"; Bp175Debug(lanes, sizeof(lanes)); s += lanes; s += "\n"; ArsSortDebug(lanes, sizeof(lanes)); s += lanes; s += "\n"; }
    s += OwBallsList();                           // every ball and its type (realistic oil)
    return s;
}
