// Settings store checks (tools/tests/config/run.py): runs the live Android BFLoadConfig / BFSaveConfig
// (android/native/Engine.cpp, Platform.cpp) against a real temporary folder, and the shared decision rules in
// src/BPConfigStore.h that iOS uses too. Nothing here may ever save the defaults over settings that exist.
#include "BFShared.h"
#include "BPConfigStore.h"
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

void BFSetDataDir(const Str &filesDir);
void BFLogEvent(const Str &, const Str &) {}
extern "C" int __android_log_print(int, const char *, const char *, ...) { return 0; }

static int gChecks = 0, gBad = 0;
static void Check(bool ok, const char *what) {
    gChecks++;
    if (!ok) gBad++;
    printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
}

static BFConfig kDefaults;
static std::string gDir;
static int gCase = 0;
static void Fresh() {                       // a new launch: default settings, nothing loaded, an empty folder
    gBF = kDefaults;
    gBFCfg = BPCfgState();
    gDir = "/tmp/bp_cfg_check_" + std::to_string(getpid()) + "_" + std::to_string(++gCase);
    std::string cmd = "rm -rf '" + gDir + "' && mkdir -p '" + gDir + "'";
    if (system(cmd.c_str()) != 0) exit(2);
    BFSetDataDir(gDir);                     // makes gDir/BowlingPlus
}
static std::string P(const char *name) { return gDir + "/BowlingPlus/" + name; }
static void Put(const char *name, const std::string &text) { FILE *f = fopen(P(name).c_str(), "wb"); fwrite(text.data(), 1, text.size(), f); fclose(f); }
static std::string Get(const char *name) {
    std::vector<uint8_t> d;
    return ReadFile(P(name), d) ? std::string(d.begin(), d.end()) : std::string("<none>");
}
static bool Exists(const char *name) { struct stat st; return stat(P(name).c_str(), &st) == 0; }

int main() {
    kDefaults = gBF;

    printf("decision rules (BPConfigStore.h):\n");
    {
        bool ok = false;
        Check(BPCfgPick(BPCFG_MISSING, BPCFG_MISSING, BPCFG_MISSING, &ok) == BPCFG_NONE && ok, "nothing saved yet: first launch, saving allowed");
        Check(BPCfgPick(BPCFG_GOOD, BPCFG_GOOD, BPCFG_GOOD, &ok) == BPCFG_FILE && ok, "the file wins when it's good");
        Check(BPCfgPick(BPCFG_BAD, BPCFG_GOOD, BPCFG_MISSING, &ok) == BPCFG_BACKUP && ok, "a file that doesn't parse: the backup");
        Check(BPCfgPick(BPCFG_MISSING, BPCFG_MISSING, BPCFG_GOOD, &ok) == BPCFG_OLD && ok, "only the old store: moved over from it");
        Check(BPCfgPick(BPCFG_UNREADABLE, BPCFG_MISSING, BPCFG_MISSING, &ok) == BPCFG_NONE && !ok, "a file that can't be read (locked): not loaded, so never saved over");
        Check(BPCfgPick(BPCFG_UNREADABLE, BPCFG_GOOD, BPCFG_MISSING, &ok) == BPCFG_BACKUP && ok, "unreadable file but a good backup: the backup");
        Check(BPCfgPick(BPCFG_BAD, BPCFG_BAD, BPCFG_MISSING, &ok) == BPCFG_NONE && ok, "everything corrupt: defaults, and saving is allowed again");
        BPCfgState s;
        Check(!BPCfgMaySave(s) && s.early == 1, "a save before the load is refused and counted");
        s.loaded = true;
        Check(BPCfgMaySave(s), "a save after the load goes through");
    }

    printf("live Android load/save (Engine.cpp):\n");
    Fresh();
    BFLoadConfig();
    gBF.speedMult = 2;
    BFSaveConfig();
    Check(gBFCfg.loaded && gBFCfg.source == BPCFG_NONE && Get("config.json").find("\"speed\":2") != std::string::npos,
          "cfg_first_launch: no settings yet -> loaded, a save writes config.json");

    Fresh();
    Put("config.json", "{\"spe");
    Put("config.bak.json", "{\"speed\":3,\"spin\":4}");
    BFLoadConfig();
    Check(gBF.speedMult == 3 && gBF.spinMult == 4 && gBFCfg.source == BPCFG_BACKUP, "cfg_corrupt_uses_backup: a broken config.json loads the backup");

    Fresh();
    Put("config.json", "{\"spe");
    BFLoadConfig();
    gBF.spinMult = 5;
    BFSaveConfig();
    Check(gBFCfg.loaded && Exists("config.bad.json") && Get("config.json").find("\"spin\":5") != std::string::npos,
          "cfg_corrupt_no_backup: kept aside as config.bad.json, defaults, saving works again");

    Fresh();
    Put("config.json", "{\"speed\":3}");
    gBF.spinMult = 4;
    BFSaveConfig();                          // before the load (an automatic save at start-up)
    Check(Get("config.json") == "{\"speed\":3}" && gBFCfg.early == 1, "cfg_early_save_refused: a save before the load writes nothing");
    BFLoadConfig();
    Check(gBF.speedMult == 3, "cfg_early_save_refused: ...and the saved settings load afterwards");

    Fresh();
    mkdir(P("config.json").c_str(), 0700);   // exists but can't be read (as when the phone's data is locked)
    BFLoadConfig();
    gBF.speedMult = 4;
    BFSaveConfig();
    struct stat st;
    Check(!gBFCfg.loaded && gBFCfg.early == 1 && stat(P("config.json").c_str(), &st) == 0 && S_ISDIR(st.st_mode) && !Exists("config.bak.json"),
          "cfg_locked_no_write: settings that exist but can't be read are never saved over");

    Fresh();
    Put("config.json", "{\"speed\":3}");
    BFLoadConfig();
    Check(Get("config.bak.json") == "{\"speed\":3}", "cfg_backup_written: a good load keeps that file as config.bak.json");

    Fresh();
    BFLoadConfig();
    Json before = BFConfigJson();
    for (auto &kv : before.o) {               // every key to a value that isn't its default
        double v = kv.second.num();
        if (kv.second.t == Json::Bool || kv.first == "pinFricV2") BFConfigSet(kv.first, v != 0 ? 0 : 1);
        else if (kv.first == "mask") BFConfigSet(kv.first, 0x155);
        else if (kv.first == "oilHue") BFConfigSet(kv.first, 0.25);
        else BFConfigSet(kv.first, v + 1);
    }
    Str want = BFConfigJson().Dump();
    BFSaveConfig();
    gBF = kDefaults;
    gBFCfg = BPCfgState();
    BFLoadConfig();
    Check(BFConfigJson().Dump() == want, "cfg_roundtrip_all_keys: every key saved and read back the same");

    Fresh();
    BFLoadConfig();
    BFConfigSet("spin", 0.5);
    Check(fabsf(gBF.spinMult - 0.5f) < 1e-6f, "spin under 1x is kept (typed RPM: 300 rpm is 0.5x)");
    BFConfigSet("spin", 0.01);
    Check(fabsf(gBF.spinMult - BF_MIN_SPIN) < 1e-6f, "spin is held at BF_MIN_SPIN (100 rpm)");

    Fresh();
    BFLoadConfig();
    Check(gBF.quickItems == 31 && gBF.menuTab == 0, "1.7.8: no saved quickItems / menuTab: the Quick bar's default buttons, the Play tab");
    BFConfigSet("quickItems", 0xFFFF);
    BFConfigSet("menuTab", 9);
    Check(gBF.quickItems == 63 && gBF.menuTab == 0, "quickItems keeps only the six known buttons; a menuTab out of range opens Play");

    Fresh();
    BFLoadConfig();
    Check(!gBF.trajCustom && gBF.trajColor == 0 && fabsf(gBF.trajAlpha - 0.85f) < 1e-6f && fabsf(gBF.trajWidth - 0.25f) < 1e-6f &&
          !gBF.trajFade && fabsf(gBF.trajLength - 1) < 1e-6f && gBF.replayNotch,
          "1.7.9: no saved trajectory settings: the game's own line (red 85 %, 0.25x, full length when switched on); replay notch fix on");
    BFConfigSet("trajColor", 99);
    BFConfigSet("trajAlpha", 5);
    BFConfigSet("trajWidth", 0);
    BFConfigSet("trajLength", 0.1);
    Check(gBF.trajColor == 0 && fabsf(gBF.trajAlpha - 1) < 1e-6f && fabsf(gBF.trajWidth - 0.1f) < 1e-6f && fabsf(gBF.trajLength - 0.25f) < 1e-6f,
          "trajectory settings held in range (color, opacity 10-100 %, width 0.1x-3x, length 25-100 %)");
    BFConfigSet("trajAlpha", 0);
    BFConfigSet("trajWidth", 9);
    BFConfigSet("trajLength", 2);
    Check(fabsf(gBF.trajAlpha - 0.1f) < 1e-6f && fabsf(gBF.trajWidth - 3) < 1e-6f && fabsf(gBF.trajLength - 1) < 1e-6f, "...from the other side too");

    Fresh();
    BFLoadConfig();
    Check(!gBF.keepBoard && !gBF.camStill && !gBF.autoAdvance, "1.8.1: keep board, camera stays put and skip the pinsetter are off until switched on");
    BFConfigSet("keepBoard", 1);
    BFConfigSet("camStill", 1);
    BFConfigSet("autoAdvance", 1);
    Check(gBF.keepBoard && gBF.camStill && gBF.autoAdvance, "...and switch on");

    system(("rm -rf /tmp/bp_cfg_check_" + std::to_string(getpid()) + "_*").c_str());
    printf("settings store: %d/%d passed\n", gChecks - gBad, gChecks);
    return gBad ? 1 : 0;
}
