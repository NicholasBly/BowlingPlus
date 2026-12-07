# Developer checks (no device needed)

`sh tools/tests/run_all.sh` runs the everyday ones (and GitHub Actions runs it on every push): see `TEST_PLAN.md`.
The checks in `tools/tests/` run live code against fake games: obstacle racks (`rack/`), barstools (`stools/`),
loft and landing (`ball/`), the menu button's spot (`button/`), and `static_checks.py`.

| File | What it does |
|---|---|
| `host_check.sh` | Compiles and links all Android native code on the host with stub headers (`stubs/`). Only `JNI_OnLoad` may be exported. |
| `ios_order_scan.py` | Finds static functions used before they're declared in the iOS sources (what broke the 1.6.1 iOS build). `Backup.mm crc32` is a known false positive. |
| `pinsim/run.py` | Runs the live pin-turn block from `android/native/Game.cpp` against a fake lane that racks exactly like the game's decoded `RunPsycsTest.UpdatePinPositions` (one `Random.Range(0, 16)` per kegel, through the engine-function pointer) and a fake pinsetter with the real model rotations and joint poses from the game's scene and clips: 41 checks (pickups, gutter, spare, strike, open frame, back-to-back racks, spare-mode racks, online, failed reads, what the pinsetter shows, and the sweeper banner fix). |
| `pinhook/check.py` | Checks the pin-turn mechanism against the real game binaries: runs the game's own `Random.Range` code in an ARM64 emulator (`pip install unicorn`) and runs the shipped decoders (`RandSlotIn`, `FindTurnSites`) on both binaries mapped at their own layout. `--so libil2cpp.so --ios UnityFramework`. Addresses are for 1.907; see the script for updating them. |
| `android_offline_build.sh` | Builds `libmain.so`, `bowlingplus.dex` and (given the game's `.apks`) the signed APK when Google's and Maven's servers are blocked: toolchain pieces from GitHub and the Ubuntu archive. Output is byte-identical to the manual build used for 1.6.6. |
| `pinpreview/run.py` | Renders the pin library's 3D preview on the host from any picture, through the app's own conversion (`PinWrap.h`) and renderer (`PinPreview.h`): 8 frames side by side. |
| `make_pin_presets.py` | Regenerates `src/PinPresets.h`, the built-in pin pictures (the library's BowlingPlus collection), from `pins/`. |
| `physrate/check.py` | Checks the double physics rate's engine lookup (the native fixed-step getter, its TimeManager call and the step's layout) against the game's libunity.so and UnityFramework, including that it refuses a lookalike. Rerun when the game updates its engine. |
| `pinlab/` | The game's pin physics on NVIDIA PhysX 4.1 with the game's own pins, lane and settings (`build_physx.sh` builds PhysX from GitHub). Experiments for `PIN_PHYSICS_STUDY.md`: ball into a pin, pin into pin, full racks, and USBC's Bowlscore grid; plus the 1.7.5 ramps and the gutter move. Each material uses its own combine mode (the game's are Multiply; 1.7.0-1.7.4 used Minimum, which was wrong). |
| `ramps/make_ramps.py` | The Ramps & obstacles layouts (1.7.5): checks every ramp in pinlab (`ramp` experiment: 5.5-10 m/s, aimed at the centre and both edges), every row of barstools for a ball-sized gap and every gate line for a 0.40 m opening, at most 2 stools a lane and none too near the pins, and for every stool and gate layout a way to the head pin, then writes `src/RampLayouts.h` with the layouts and the pieces' PNG textures (the ramp, the seat's side and top, chrome, and the stool's pin: the Brunswick Max Crown wrap from `pins/` turned into the game's pin layout by `pinlayout.cpp`). `--pinlab PATH` for a pinlab built elsewhere, `--check-only` to only check. |
| `il2cpp_meta.py` | Reads the game's `global-metadata.dat` (v31: types 88 bytes, methods 36, fields 12): class, field and method names. |
| `dex_classes.py` | Reads the game's `classes*.dex`: which classes/methods/fields exist (to check Java reflection targets). |
| `field_scan.py` | Which game methods read a float field at given offsets (`ldr s` / `ldp s` in the code, numpy, no disassembler): groups of a class's offsets (`0x68+0x6c`) find that class's real users. Run by the Research workflow. |
| `balls/ball_pages.py` | Reads bowling ball product pages the way the custom ball import would (Storm's HTML with its `S_` spec values and turntable frames, Shopify stores' `.json`): specs, pictures, downloads. Run by the Research workflow (GitHub's machines can reach the sites). |
| `balls/ball_assets.py` | The game's balls measured from its files (numbers only): how a texture sheet wraps the ball mesh (UV against direction), the sheets' sizes, the ball-on-oil friction tables, the half-sheet offsets. Run by the Research workflow. |
| `balls/ball_specs.py` | Finds the spec sheets (maker's page) and bowlingthismonth.com reviews of the game's real balls, by in-game name, from the sites' sitemaps, and prints only their spec and rating lines. Run by the Research workflow (`specs` in the request). |
| `balls/image_peek.py` | Small copies of pictures (product photos, performance badges, turntable frames) printed as base64 in the run's log, to look at them from a machine that can't reach the sites. Run by the Research workflow (`images` in the request). |
| `balls/fit_balls.py` | Reads the research runs' logs back here (`images LOG DIR` cuts the pictures out, `specs LOG` the spec lines as JSON) and fits the game's Hook and Length of its real balls against their spec sheets (`fit`, `predict COVER FINISH RG DIFF [INT_DIFF]`). Standard library only. |
| `balls/real_balls.csv` | The 107 store balls with a review found: their game Hook / Length / Power / grit and their published cover, finish, RG, differential and intermediate differential (what `fit_balls.py fit` reads; `docs/BALL_IMPORT.md`). |

The iOS code compiles on Linux too: Theos from GitHub, L1ghtmann's `iOSToolchain-x86_64` release and `iPhoneOS16.5.sdk`
from `theos/sdks` (see `VERIFIED_NOTES.md` section 10). Shared game logic still goes into `android/native/Game.cpp`
and `src/Game.mm` as byte-identical blocks (per-platform bits through macros just above a block, e.g.
`PIN_TURN_CLOCK` / `PIN_TURN_LOG`).

For reading the game's code: Il2CppDumper's net6 release runs on Ubuntu's `dotnet8` with `DOTNET_ROLL_FORWARD=Major`;
disassemble with `pip install capstone`. On Android, metadata pointers in code resolve through the `.so`'s RELA
relocations (the file holds zeros there).
