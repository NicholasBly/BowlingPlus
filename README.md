# BowlingPlus 🎳

A tweak for **Bowling by Jason Belmonte** (made for v1.907) that fixes two long-running bugs and adds a fun menu for offline Practice. Works on a normal, non-jailbroken iPhone.

Nothing shows up on screen until you **shake your phone**. Shake again (or tap outside the menu) to close it.

## What's in it

| Feature | What it does | Where it works |
|---|---|---|
| Match Up skin fix | Match Up Pearl and Match Up BP get their real skins on the rack, in the Arsenal, previews, your hand and replays | Everywhere (looks only) |
| Realistic pin physics | A pin that another one touches softly reacts like it should (the game keeps standing pins asleep, and the physics engine threw soft hits away), and the pins' friction is set (0.40, or 0.25 with the double physics rate). In a PhysX copy of the game, checked spot by spot against the bowling congress's 30,360 robot throws at real pins, the game as it comes is about 24 points off, this 22, and with the double physics rate 17 (PIN_PHYSICS_STUDY.md). Counts first-ball strikes with it on and off | Practice only |
| Ball speed | Slider from 1x to 5x | Practice only |
| Loft | A LOFT slider on the right edge of the screen while you hold the ball (it gets out of the way as you swipe): 0 to 16 ft, kept until you change it. The ball comes down that far past your release, without bouncing. It can stay tucked at the edge until you swipe it in | Practice only |
| Quick bar | A bar on the right edge while you hold the ball, with the buttons you pick in the menu: the LOFT slider, ball stats on or off, left or right hand, Re-oil now, Wipe ball (shows how oily your ball is) and Pick pins (for this shot). It gets out of the way as you swipe, and can stay tucked at the edge until you swipe it in | Practice only |
| Left-handed | The game's own left or right hand (the same switch as its Settings), to throw the ball the other way: menu, or the Quick bar's HAND button | Everywhere |
| Ball spin (RPM) | Slider from 0.5x to 17x, or tap the number and type the rpm you want (100 to 10,200: a 300 rpm stroker, a 450 rpm tweener, past the game's ~600 rpm cap up to about 10,000), with the grip (hook) that spin gives | Practice only |
| Realistic oil | Your ball wears the lane like a real ball: it picks oil up where it rolls, soaks it in and carries some down the lane, by its type (reactive, urethane or plastic, from the real ball it's based on), your speed and your revs (the RPM setting included). Over 3-4 games the track dries into your ball's curve, like the colored oil on TV. Wear speed Real, 2x or 4x | Practice only |
| Don't re-oil | A new game keeps the worn lane, for as long as you like (even after closing the app), until you pick a different pattern or tap Re-oil now | Practice only |
| Oil rings on the ball | The oil your ball picks up shows on it in rings that follow its spin and flare, and an oily ball slides a little more until the oil soaks in or you wipe it (Wipe button, or wipe after every throw) | Practice only |
| Spare shooting mode | Pick which pins are standing at the start of every frame, or auto-rack the same pins every frame | Practice only |
| Tap the pin layout | Tap the top-right pin layout (holding the ball) or the little screen under the ball return (overhead view) to pick pins for just that one shot, without turning on Spare mode. The picker has an X to leave without changes | Practice only |
| Arsenal search | Filter your Arsenal by ball name | Everywhere |
| Arsenal order | Sort your Arsenal by name or by power, hook, length, RPM or condition, high to low or low to high, every time you open it | Everywhere |
| Hide ball stats | Hides the stat circles on the ball in your hand and on the ball rack (menu, or the STATS button under the LOFT slider) | Everywhere (looks only) |
| Skip tutorial | A button during the first-launch tutorial that runs the game's own skip, so you can log in right away | Tutorial only |
| High frame rate | Menus and gameplay at your screen's top refresh rate: 120 Hz on ProMotion iPhones, up to 144 Hz on Android (the game normally uses 30/60). Off by default | Everywhere |
| Privacy popup, once | Accept the My.Games privacy page yourself one time. From then on it is hidden the moment it appears and its Sign up button is pressed for you, so you never see it again. Updated-terms pages are never pressed and are left for you to read | Startup |
| Don't get stuck connecting | Shows the game's gray offline button after 30 s stuck connecting, and hides a loading circle that's been up 30 s. On by default | Everywhere |
| Game server over IPv4 | The game always picks its servers' IPv6 addresses, which don't answer (hangs with NextDNS). Uses IPv4 instead. On by default | Everywhere |
| Fix oil display side | The game draws oil mirrored, so breakdown/carrydown showed on the wrong side. On by default | Everywhere (looks only) |
| Show oil breakdown | Redraws the lane oil after every shot | Practice |
| Invisible oil | Hidden oil, random unlocked game pattern each game | Practice |
| Custom oil patterns | Real Kegel-style forward/reverse steps, drawn by BowlingPlus's copy of the game's oil engine; share via QR | Practice |
| Real-life oil | Your custom patterns are drawn from real Kegel-style data, not the game's simplified engine: exact distances on the lane's quarter-foot rows, microliters per step, reverse oil adding on top, the brush carrying oil back to the foul line, and Kegel's brushed film over the whole lane (details below). Automatic: the game's own patterns (Taj Mahal, Big Ben...) are played as the game draws them, the same oil as online | Practice |
| (how it works) | Custom patterns lay oil like the sheet: exact distances on the lane's quarter-foot rows, microliters per step, reverse oil adding on top, the brush carrying oil back to the foul line, and Kegel's brushed film over the whole lane. Checked against four Kegel charts (99.9% of cells). On by default | Practice |
| Kegel pattern import | Pick a pattern downloaded from the Kegel Pattern Library app or website (the .pdf data sheet, or a .zip / .Pattern / .txt) and it's added: steps, distances and drop brush | Practice |
| BowlingPlus collection | Real Kegel patterns ready to play: Baton Rouge (2012 USBC Open), PBA Regional 37 (2026) | Practice |
| Oil color | Pick the color the lane shows oil in, or keep the game's | Everywhere (looks only) |
| Custom pins | A library of pin pictures: Brunswick Max Crown built in, plus as many of your own as you like (draw on the 2:1 wrap template: one sheet that wraps around the pin, so no seams). Each one turns in 3D before you choose it | Everywhere (looks only) |
| Custom balls | Bring a real ball into the game: pick one of the ready-made balls, pick the maker and the ball from a built-in list of about 1,200 (Storm, Roto Grip, 900 Global, Hammer, Ebonite, Track, Columbia 300, Motiv), type its name, or paste its page. BowlingPlus reads its specs (cover, finish, core, the 15 lb ball's RG and differential), works out the Hook and Length the game's developers would give it (urethane and plastic included), and makes its look from the maker's photos, with a shine that follows the finish. A library of your imports, one in your arsenal at a time; balls the game already sells can't be imported | Practice only |
| Real core | Every ball whose real specs BowlingPlus knows (your custom balls and 107 of the game's Storm and Roto Grip balls) rolls with its real RG and differential, and an asymmetric core with its third axis (the game gives every ball the same core). Off by default | Practice only |
| Sound with the ringer off | The game's sound plays while the iPhone is on silent, mixed with your music; the volume buttons control it. On by default | Everywhere (iPhone) |
| Alley background | Your own picture behind the lanes instead of the room's (Orange Tenpin Bowl...): fill, fit, stretch or tile, with or without the alley name | Everywhere (looks only) |
| Game mode button | A 🎲 Mode button on the practice pattern screen (under Custom oil): Normal, Invisible oil, 9-pin no-tap, or Ramps & obstacles. Picking one starts the game again at frame 1 | Practice only |
| 9-pin no-tap | Game mode: 9 or more on a full rack is a strike; the game scores it itself | Practice only |
| Ramps & obstacles | Game mode: every frame gets a random lane (56 layouts): roll over a ramp, miss the Brunswick pin barstools, or get through the gates (one or two barriers across the lane), or the shot scores 0 (a ball that hits a stool or a gate bounces off into the gutter). Switch ramps, barstools or gates off to leave them out. In the 10th frame a ramp may slide across the lane. Replays show the lane each shot was bowled on. Your best game is kept | Practice only |
| Double physics rate (experimental) | The game's physics runs every 3.75 ms instead of 7.5, with a speed check on every throw that undoes it if anything's off. In the model it halves the error of every hit and brings the pins closest to real ones | Practice only |
| Sweeper banner fix | The blue banner on the pin sweeper no longer goes black at the back of the lane or gets its ends cut off | Everywhere (looks only) |
| Copy debug info / Copy log | Copies what the tweak sees, plus a log of loading, the connection and network checks, for bug reports | Menu |

The Practice-only stuff turns itself off in online matches, tournaments, and the tutorial, so it never messes with other players.

## Install (no jailbreak)

Prerequisites:
Enable Developer Mode on your iDevice (Settings -> Privacy and Security, scroll to the bottom to find Developer Mode, turn it on)
After sideloading the app, you will need to trust the developer (me). Settings -> General -> VPN and Device Management, find developer and click trust.

**Option A: Sideloadly**
1. Download the latest .ipa (prepackaged iOS app with the tweak applied) from Releases.
2. Open Sideloadly and pick the app.
3. Connect your iDevice to your PC/Laptop/Mac via USB data cable.
4. Under the "iDevice" dropdown, your device should show.
5. In settings, select local/remote and Apple ID Sideload.
6. Start. It should proceed to install the app onto your device.

**Option B: Sideloadly (inject it yourself)**
1. Open Sideloadly and pick your game IPA.
2. Click **Advanced options**.
3. Find **Inject dylibs/frameworks** and add `BowlingPlus.dylib`.
4. Hit **Start** like normal.

Note: this way the game keeps iOS's 60 Hz cap (its Info.plist says so, and injecting a dylib doesn't change that), so **120 FPS mode runs at 60**. For 120 FPS use Option A or C (the patched IPA). Copy debug info shows `plist120=0` when the cap is still in place.

**Option C: Signulous (or any app that just signs IPAs)**
Use an IPA that already has the tweak inside (see "Make a patched IPA" below), then install it like any other app.

## How to use it

- **Shake** to open the menu. It has four tabs (Play, Oil, Look, Setup) and remembers the last one; each tab is grouped into cards (tap a card's title to fold it). Descriptions are hidden to keep it short: tap the **ⓘ** at the top to show them all, or tap a row's title to show just that one.
- **Arsenal search:** type part of a name (like `match up`) and tap **Search**. Open the Arsenal and only matching balls show up. **Clear** brings everything back.
- **Ball speed:** drag the slider. The boost kicks in right after you let go of the ball. **Reset to 1x** turns it off.
- **Ball spin (RPM):** same idea for spin. 17x takes a 600 rpm throw to about 10,000 rpm, and the extra revs add grip, so expect big hook.
- **Preview a pin picture on your PC:** open `pins/BowlingPlus-pin-preview.html` in a browser and drop the picture on it.
- **Custom pins:** in the menu, tap **Choose pins…**. Tap a pin to see it turn, then **Use this pin**. To add your own, tap **Get the wrap template + guide**, draw your design on the 2048 x 1024 template (left to right = once around the pin; the left and right edges meet), then **+ From Photos** or **+ From Files**. The switch turns custom pins on and off.
- **Spare shooting mode:** turn it on and start a Practice game. At the start of each frame a pin picker pops up. Tap pins on/off (or use a preset like 7-10), then hit **Rack 'em**. **Full rack** skips it for that frame.
- **Pick pins for one shot:** in Practice, tap the pin layout in the top right while you hold the ball, or the little screen under the ball return in the overhead view. The pin picker opens, starting from the pins that are standing now. Tap pins, hit **Rack 'em**, and they're set up right now. It only lasts until you throw: the next frame is a normal full rack unless Spare shooting mode is on. The **X** closes the picker without changing anything (this works in Spare mode too).
- **Auto-rack:** in the pin picker, tap **Auto (every frame)** instead of Rack 'em. Those pins get set up every frame without asking. Shake for the menu and turn off **Auto-rack** to get the picker back.
- **Skip tutorial:** on a fresh install, a **Skip tutorial** button shows at the top right during the tutorial. It uses the game's own skip, then you can log in.
- **High frame rate:** shake for the menu, turn on **High frame rate** under Display & startup. The line under the switch tells you if it's working. It needs the patched IPA from this repo (it allows 120 Hz in Info.plist); a dylib-only install stays at 60 Hz.
  - Heads up: pins you removed count as already knocked down, so the scoreboard will look weird (clearing your pins can show up as a strike). Scores in this mode are just for fun.
- Your settings are saved.

## How the fixes work (short version)

- **Pins:** every pin uses Unity's cheapest collision check ("Discrete"), and the game's collision padding is 20x thinner than Unity's default. A fast pin can move several centimeters between physics checks and skip right through another pin's skinny neck. The fix switches the pins (and the ball) to "Continuous Dynamic", which checks the whole path between steps.
- **Match Up Pearl:** each ball's store entry links to a skin file in the game's own asset bundles, and a flag called `texc` picks which half of that file to show (most files hold two balls). The Pearl's entry points at the wrong file, the same black look as the BP. Its real art is the left half of `Text_MatchupPearl_MatchupHybrid`, the file the Match Up Hybrid uses. The tweak checks that file's name in the game's skin catalog, points the Pearl at it (in memory only), and picks the half the Hybrid doesn't use. After that, the game's own code draws it right everywhere. Turning the switch off puts the game's original data back.
- **Pin physics:** the pins on the lane are the scene's kegels, and the game rebuilds their Rigidbodies at every rack, so 1.7.0 sets the friction on their colliders' materials instead (it stays). The numbers come from a PhysX 4.1 copy of the game's own pins and lane, checked against USBC's Bowlscore tests of real pins: `PIN_PHYSICS_STUDY.md`.
- **Arsenal search:** the game rebuilds the list with `ResetScroll()`, which re-counts the balls. v1.0 used `ReloadData()`, which only redraws what's on screen, so the scroll area kept its old size.
- **Match Up BP:** its store entry points at `black_pearl2_dif_x512.jpg`, a file that isn't in any of the game's asset bundles, so it never loads (white on the rack, or the last ball's skin in your hand). The real Black Pearl art does ship, as the left half of `tex_blackpearl_flameturquoise.png` (the file the game had put on the Pearl), so the tweak points the BP there. A drawn look-alike is only a last resort if no working skin can be found.
- **Speed:** the game launches the ball with one push, and the hook comes from friction with the oil. The tweak waits for the launch and multiplies the speed once.
- **Pins keep their turn:** every time the game racks (after each throw, and on every ball pickup or switch) it gives each pin a random turn with `Random.Range(0, 16)`. That call reads the engine's random function from a pointer in the game's data; the tweak points it at its own function, which hands back the pin's kept turn for that one call site and passes every other call through. A standing pin keeps its turn; a pin that fell gets a new one. The pinsetter shows its own pin models while it lifts or sets pins, so those get the same turns too (each model is twisted about its own axis while it's hidden).
- **Spare mode:** the game already re-racks from a 10-pin "standing" list for your second ball. The tweak edits that list at the start of a frame and re-racks.

Everything is found by name while the game runs (no hard-coded memory addresses), so small game updates usually keep working.

## Android: a notification for each new build

The Android build (**Build BowlingPlus (Android)**) can send a push notification to your phone each time it finishes,
through [ntfy](https://ntfy.sh) (free, no account):

1. Install the **ntfy** app on your Android phone and subscribe to a topic with a long random name only you know
   (anyone who knows a topic's name can read it), e.g. `bowlingplus-k3v9q2x7m`.
2. In the repository's **Settings -> Secrets and variables -> Actions**, add a secret **`NTFY_TOPIC`** with that name.
3. Each build then notifies you: tap it (or **Download APK**) to download the APK (sign in to GitHub in your phone's
   browser once), then open it to install. A failed build notifies you too, with a link to its page.

Each build is signed with the repository's own key, so it installs over the one before. Test builds stay in the
repository's Actions (only releases attach the APK to a release page). `NTFY_SERVER` (optional) points it at your own
ntfy server.

## Build it yourself on GitHub

1. Make a new GitHub repo and upload everything in this folder. **Don't upload the game IPA** (it's the developer's app).
2. Go to the **Actions** tab, pick **Build BowlingPlus**, and hit **Run workflow** (it also runs on every push).
3. When it's done, open the run and download the **BowlingPlus** artifact. It has `BowlingPlus.dylib` (plus a `.deb`).

## Make a patched IPA (for Signulous)

The iOS workflow makes it for you if you give it a direct link to the decrypted game IPA: the repository secret `GAME_IPA_URL`, or the `ipa_url` box when you start the workflow by hand. The artifact then has `BowlingPlus-<version>.ipa` too, already checked for the 120 Hz setting. Add your device's UDID as the repository secret `SIGNULOUS_UDID` and each branch build also sends the IPA to Signulous, signed for your device and ready to install from the Signulous app. Or make it yourself; you just need Python 3:

```
python3 tools/inject_ipa.py YourGame.ipa BowlingPlus.dylib BowlingPlus.ipa
```

Then sign/install `BowlingPlus.ipa`.

## If something's off

- **Updates:** tap **Check for updates** at the bottom of the menu. It asks GitHub for the release marked **Latest**.
- **Menu won't open:** give the phone 2-3 quick, firm shakes, a few seconds after the game finishes loading.
- **See what the tweak is doing:** on a Mac, open the Console app, pick your iPhone, and search for `BowlingPlus`.
- **Reporting a problem:** tap **Copy debug info** in the menu and paste it into your message.
- **After a game update:** the log may say "class not found" or "field not found". That means the game renamed something.
- **Safe mode:** if the game fails to finish starting twice in a row, BowlingPlus pauses itself so the game still works. Shake to open the menu and tap **Turn BowlingPlus back on**.
- **A Korean "약관 및 개인정보 취급방침" screen on first launch:** that's the game's own privacy consent screen (from its publisher's SDK), not BowlingPlus. It shows on any brand-new install, including Signulous "duplicate app" installs.
- **"Duplicate app" installs** start as a fresh player with their own separate save data. Your normal copy of the game isn't touched.

## Changes

Short version below. Full list in [CHANGELOG.md](CHANGELOG.md).

- **2.0.4:** Pins react to soft hits from other pins (they were asleep, and the physics engine threw the hit away); pins left for your second ball keep their turn with the pinsetter running too, and the strike counts match the scoreboard; a long rack name can't empty the Racks list on iPhone.
- **2.0.3:** A clear ball: Lane #1's Buzzsaw Crystal Bomb (a see-through shell, a blue diamond core inside); a phone notification for each Android build; smoother frames (no scene searches on timers; the half-second jobs on different frames); the release window's Ball mods button centred in the gap under Axis rotation, hidden while Apply shows.
- **2.0.2:** Rack presets: up to 10 sets of balls (your game balls, your custom balls) swapped onto the rack with a dial at the rack (the Quick bar's RACKS), Practice only; several custom balls at once; Drill and RG / diff inside the game's "Set up release" window; grit (500 to 4000, or polished) for a custom ball, changing its Length, the game's friction, its shine and its oil pickup; the menu shows the custom ball in your hand first. Ready-made balls list (Zero Mercy Solid and Tour, Motiv Venom Shock, Storm Lucid), Motiv balls. Venom Shock from photos of its front and back. Drill a custom ball: its design under the finger holes, the pin anywhere (pin down, pin up or in between, and Hook follows), no thumb hole for two-handed bowlers. The menu's pop-ups in the menu's own look. Fixed: the rack dial over the oil pattern screen and slow to go; Storm Lucid had no shine; a bold logo was mirrored onto the back; Venom Shock's pale arch on its back, and its plain sides; the menu's spinning ball turned on its side; Android's gaps in the Custom balls section; the oil screen's buttons over the menu (iPhone).
- **2.0.1:** Fixed: a custom ball froze at the line after the game came back from the background.
- **2.0.0:** Custom balls (find a real ball by maker and name, or paste its page: its numbers worked out the way the game's developers did, its look from the maker's photos or 360° view; Practice), Real core, sound with the ringer off (iPhone). The release of the 1.8.2 test builds.
- **1.8.1:** Keep my board (the next shot starts on the board you started from), Camera stays at the line (no following the ball down the lane), Skip the pinsetter, and replay sound after a pause.
- **1.8.0:** The release of 1.7.6-1.7.9 (below): realistic oil, oil rings and Don't re-oil, typed RPM, the custom trajectory line, the replay scoreboard below the notch, the Quick bar and menu tabs, settings that no longer reset.
- **1.7.9:** A trajectory line drawn your way (color, opacity, width, length toward the pins, fade); in replays the scoreboard and Select shot come down from under the notch or Dynamic Island (iPhones without a notch are left alone; Android: the camera cut-out).
- **1.7.8:** The Quick bar (the LOFT panel, renamed): pick its buttons (LOFT slider, ball stats, backup ball, Re-oil now, Wipe ball with how oily your ball is, Pick pins); the menu has tabs (Play, Oil, Look, Setup) and remembers the last one; builds on GitHub's newer Node 24 actions.
- **1.7.7:** Realistic oil: your ball wears the lane like a real one, by its type (every ball looked up: reactive, urethane or plastic), speed and revs, so the track dries into your curve over 3-4 games and oil is carried down the lane; Don't re-oil keeps the worn lane across games (and after closing the app) until you change patterns or re-oil; oil rings on the ball (and an oily ball slides a little more until you wipe it); tap the RPM number to type the rev rate you want (100 to 10,200, under 600 too); settings no longer reset on launch; a code map for developers and AI agents (`CODEMAP.md`, `AGENTS.md`), and builds that only run once every check passes.
- **1.7.6:** High frame rate uses the screen's top rate (144 Hz on Android phones that offer it); BowlingPlus's panels scroll at full refresh on Android; obstacles only change with a new rack (no more re-rolls by throwing off the lane); barstools bounce every ball off into the gutter, head-on too, and the sweeper's banner no longer draws over them; the ball leaves the hand where the game lets go of it; loft allows for the release height and lands without hopping; the menu button goes up to the top and slides round the Dynamic Island or camera cutout; fewer crowns on the barstool seats; lighter background work; builds can go straight to Signulous; a test plan and checks that run on every push (`TEST_PLAN.md`).
- **1.7.5:** Ramps & obstacles mode (ramps, Brunswick pin barstools and gates, each can be switched off), a game mode button that restarts at frame 1, a loft slider (can tuck away at the edge), backup ball, Arsenal order, hide ball stats; the pin physics study corrected (the game's materials multiply), so the recommended pin friction is now 0.40 (0.25 with the double rate); real-life oil is automatic (custom patterns only).
- **1.7.4:** Real-life oil can be turned off, so Practice can use the same oil as online play; a `Port/` folder for the game's team.
- **1.7.2:** Game modes category (invisible oil, new 9-pin no-tap); double-rate replays play at normal speed; invisible oil no longer flashes up when you pick a ball.
- **1.7.1:** double physics rate (experimental); pattern and pin library rows line up; the Android APK is signed with BowlingPlus's own key from now on.
- **1.7.0:** a new Pin physics category: realistic pin physics (pin friction 0.25, tested in a PhysX copy of the game against real-pin data), with first-ball counts on and off; the old pin fix (which never reached the lane pins) is gone.
- **1.6.9:** your own alley background; the pin library's "Off" shows the game's own pins (Gold...); the sweeper's banner shows its B and O.
- **1.6.8:** a pin library with Brunswick Max Crown built in, your own pictures, and a 3D preview of each; the sweeper's banner no longer goes black or gets cut off.
- **1.6.7:** the pinsetter now lifts and sets pins showing their own turns (in 1.6.6 every lifted pin showed the same face).
- **1.6.6:** pins no longer turn when you pick up or switch balls: BowlingPlus now decides each pin's turn inside the game's own rack (a standing pin keeps its turn; pins that fell get new ones), instead of turning pins back afterwards.
- **1.6.5:** a re-racked pin's turn is put back within a frame (it twitched for up to 50 ms on iOS); the experimental other-lane switch is gone again (the game doesn't set that lane up in Practice).
- **1.6.4:** pins keep their turn when you pick up balls (1.6.2 and 1.6.3 watched the wrong set of pins), and a new experimental switch to bowl on the game's other lane in Practice.
- **1.6.3:** pins really keep their turn for the whole frame now (1.6.2's version never kicked in), and BowlingPlus starts the moment the game's main menu is up.
- **1.6.2:** pins keep the same turn for the whole frame (they no longer spin each time you pick up a ball), no more thin oil line behind the pins with the oil mirror fix, and the oil, colors and ball fixes are ready much sooner after the game starts.
- **1.6.1:** Android fixes: menu no longer scrolls at a crawl (the game drops to 30 FPS while a panel is open), the oil library and pin picker are centered, the footer is centered, the on-screen button stays out from under panels and now remembers its setting, plus fewer freezes and a fixed build error. iOS: fixes the build (broken since the on-screen menu button and backup were added), so both appear on iPhone for the first time, and the button no longer gets lost in the privacy page's invisible window.
- **1.6.0:** redesigned shake menu (cards, descriptions on demand), privacy popup remembered after one accept, Kegel-accurate oil everywhere in Practice (also the game's own 48 patterns), tap the pin layouts to pick pins for one shot, an X on the pin picker, and the footer no longer cuts off "Check for updates".
- **1.5.3:** custom oil now matches Kegel's charts: exact distances (no more overlapping rectangles), film on every board (no more bare strips), and no oil inflation.
- **1.5.2:** Kegel-accurate oil carries reverse oil back to the foul line like a real machine (the front of the lane was too thin).
- **1.5.1:** Kegel-accurate oil for custom patterns (microliters per step), a PC pin picture preview page, and a guide to the pin picture system.
- **1.5.0:** the RPM boost now adds hook (extra grip), and pin pictures use the one-piece wrap sheet.
- **1.4.9:** ball spin (RPM) boost up to about 10,000 rpm.
- **1.4.8:** wrap layout for pin pictures (seams always match), no crack near the base, the IPv4 fix actually attaches now, safe mode only counts real crashes, and "Pins face random ways" removed (the game already does it).
- **1.4.7:** your pin image no longer pops in at each new rack, and no crack down the side of the pins.
- **1.4.6:** use your own pin image, with a layout guide and a template.
- **1.4.5:** pins face random ways when set (like real life) and spin around their own axis in flight.
- **1.4.4:** Kegel PDF import (what the Kegel app and website download), and skipped parts of a pattern get a thin film instead of full oil.
- **1.4.3:** Kegel pattern file import (.zip/.Pattern/.txt), PBA Regional 37 in the collection, custom patterns on the correct side of the lane with no bare gaps, Check for updates, and menu layout fixes.
- **1.4.2:** custom patterns drawn correctly (BowlingPlus copy of the game's Kegel engine, using the sheet's distances), the original oil look by default, and an oil color picker.
- **1.4.1:** replays keep your custom oil, patterns carry their reverse brush drop, Show oil thickness, and an oil report in debug info.
- **1.4.0:** renamed to BowlingPlus, the BowlingPlus collection (Baton Rouge), thickness-colored previews, working ⋯ and Start from panels, and custom-oil overlay and replay fixes.
- **1.3.1:** no more blank flash when swiping patterns, the custom pattern ⋯ menu works, and a Baton Rouge (2012 USBC Open) pattern QR.
- **1.3.0:** oil: fixed the mirrored oil display, show breakdown, invisible oil, and custom Kegel patterns with QR sharing.
- **1.2.3:** fixed NextDNS hangs (game servers don't answer on IPv6, and the game always picked IPv6), plus a time limit for the loading circle.
- **1.2.2:** diagnostics log with **Copy log** and **Run connection test**, to track down the NextDNS loading hang.
- **1.2.1:** fixed the ball jumping over the pins (1.2.0), added a fix for endless loading with NextDNS, and made spinning-pin hits a pins-only experiment (off by default).
- **1.2.0:** 120 FPS mode, privacy-popup auto-accept, better spinning-pin hits, and no more kick back to the menu after skipping the tutorial.
- **1.1.2:** Match Up BP skin fixed (it pointed at a file that isn't in the app). Skin lookups use the game's real catalog. Added `VERIFIED_NOTES.md`.
- **1.1.1:** Match Up Pearl skin actually fixed (its store entry pointed at the BP's black skin; v1.1.0 mistook that for "already fixed"). One Match Up skins switch instead of two. Skip tutorial button no longer sticks around after skipping. Debug info lists the skin files.
- **1.1.0:** speed max 5x, spare mode auto-rack, skip tutorial button, Arsenal search scrolling fixed, pins can tip when hit low (spin limit 7 -> 50), copy debug info, BP look-alike checked every frame.
- **1.0.1:** fixed the freeze on the loading screen (game handles were stored in 32 bits instead of 64). BowlingPlus now waits until the game has fully loaded before doing anything, never calls game code that creates things, and has a crash guard (safe mode).
- **1.0.0:** first version.

## Files

| File | What it is |
|---|---|
| `Tweak.xm` | Starts the tweak + catches the shake |
| `src/Il2Cpp.*` | Talks to the game's code by name |
| `src/shared/` | All the fixes and fun features: one copy of the game code that iPhone and Android both run |
| `src/Game.mm` | The iPhone-only parts the shared code asks for (folders, the screen) |
| `src/Menu.mm` | The shake menu, the pin picker, and the tap listener for the pin layouts |
| `src/Theme.mm` | The menu's look: blue frosted glass and the Poppins font |
| `src/Privacy.mm` | Remembers the privacy page once, then hides it and presses it for you |
| `src/KegelParse.h` | Reads Kegel's text pattern files (the game's 48 patterns and `.txt` imports) |
| `src/Shake.mm` | Backup shake detector (accelerometer) |
| `src/OilUI.mm` | Custom oil: pattern library, editor, QR share, Kegel file import, oil color picker |
| `src/OilCollection.mm` | The BowlingPlus collection of real Kegel patterns |
| `src/RampLayouts.h` | Ramps & obstacles: the 42 lane layouts and their textures (generated by `tools/dev/ramps/make_ramps.py`, which checks every ramp in the PhysX model) |
| `patterns/README.md` | How to add a pattern from a Kegel data sheet |
| `pins/` | Pin picture guides and templates (wrap and game layout), 3D checks, and `BowlingPlus-pin-preview.html` (preview your pin picture on a 3D pin on your PC) |
| `tools/oil_verify/` | Checks the oil model against Kegel's PDF charts, cell by cell |
| `CODEMAP.md` | How the code fits together and an index of every function (for developers and AI agents; kept current by a check) |
| `AGENTS.md` | The rules for changing the code (for developers and AI agents) |
| `PIN_TEXTURE_SYSTEM.md` | How the pin picture system works, in detail (for developers and AI agents) |
| `src/Engine.mm` | Runs things every frame + saves settings |
| `tools/inject_ipa.py` | Puts the dylib inside an IPA |
| `CHANGELOG.md` | Everything that changed, version by version |
| `VERIFIED_NOTES.md` | Verified facts about the game (names, offsets, how skins load) for future work |

For personal use. Not affiliated with the game's developers or Jason Belmonte.


## Links

- Project: https://github.com/NicholasBly/BowlingPlus
- Support development: https://github.com/sponsors/NicholasBly
