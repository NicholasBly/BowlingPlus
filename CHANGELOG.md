# Changelog

Every change to BowlingFix, newest first.

## [2.0.4] - unreleased

### Changed
- **One less hitch every 5 seconds.** The oil mirror fix kept searching the whole scene for the replay screen, which is only there while a replay is open. It looks for it only then now, so a replay's oil is also on the right side from its first frame (it could take up to 5 s). Not tested on a device.

### Fixed
- **A pin that's touched softly by another pin now reacts like it should** (Practice, with Realistic pin physics on; seen on a device: the 4 pin fell against the 2 and the 2 hardly moved). It wasn't the double physics rate or the friction: the game puts every pin to sleep when it racks them, and the physics engine puts a sleeping pin that gets touched straight back to sleep, its movement thrown away, in any moment where it moves slowly. A softly touched pin barely rocked, and one that was rocking could stop dead, leaning. BowlingPlus now wakes a pin just before something reaches it and keeps it awake while it rocks. Tested on the game's own pins in the emulator (the real 4 pin toppled against the real 2: `tools/emu/pinwake.txt`) and in the PhysX copy of the game; the numbers are in `PIN_PHYSICS_STUDY.md`. Pins nothing comes near stay asleep, as before (kept awake, they'd shiver). Copy debug info has a "soft pin hits" line. Not tested on a device.
- **Pins left standing for your second ball got a new turn anyway, and the strike count was wrong, with the pinsetter running** (Practice; not with Skip the pinsetter). About 5 seconds after the game counts a throw, its sweeper knocks every real pin off the deck, the standing ones too, while you see the pinsetter holding copies of them. BowlingPlus looked at how the pins lay after that, so every pin looked knocked down: each one left for your second ball turned when it was put back, and the Pin physics menu counted your first ball as a strike (a gutter ball too). It now looks at the moment the game counts. Found and checked in the emulator, on the game's real pins (`tools/emu/pintrace.txt`). **The menu's strike counts from before this version were too high if you play with the pinsetter.** Not tested on a device.
- **iPhone: a rack preset with a long name in another alphabet or with emoji could empty the whole Racks list and the dial.** Names were cut to 24 bytes, sometimes in the middle of a letter, and iOS refuses a text with half a letter in it. They're cut to 24 whole characters now, a name that was already cut is mended, and one bad letter anywhere can't blank a list any more. Not tested on a device.

## [2.0.3] - 2026-12-17

### Added
- **A phone notification for each Android build** (README, "Android: a notification for each new build"). With a repository secret `NTFY_TOPIC` (a long random name you subscribe to in the free ntfy app), every Android build sends a push notification: tap it to download the new APK, then install it (it's signed with the repository's key, so it installs over the last one). A failed build notifies you too, with its page; a build cancelled by a newer push says nothing. The APK is also uploaded on its own, not zipped, named like the iPhone's IPA (BowlingPlus-2_0_3_MM_DD_YY_HHMM.apk, New York time), so the link downloads a file the phone can open. Test builds stay in the repository's Actions (only releases put the APK on a release page). Without the secret nothing changes.
- **A clear ball: Lane #1's Buzzsaw Crystal Bomb** (Custom balls, ready-made; docs/BALL_LIBRARY.md). A clear polyester shell with a blue diamond core inside, its yellow-green pin running from the core's top to the surface. The game has no see-through ball, so BowlingPlus draws one: the ball's shell goes on one of the game's own see-through shaders (its alley glass), with the BOMB logo from the ball's photo kept on it and the rest glass, and inside it our own core, a cut stone (flat top by the pin, a crown of facets, a long point the other way) with the pin's rod, turned with the pin if you move it. The shell is a frosted grey-blue glass in the game, so it shows on the lane (the first build's pale glass vanished against it, seen on a device), with BOMB and LANE #1 taken straight from the photo (the first build's lost LANE #1: the photo clean-up for one-colour balls had painted its bold letters out); the menu's picture keeps its lighter glass. A Crystal Bomb added with an earlier 2.0.3 test build: add it again from Ready-made for the new look (its drill and release settings stay). Everywhere the game draws the ball: in your hand, rolling, its reflection, the rack, replays, the "Set up release" window. The menu's spinning ball and the drill screen show the core through the shell too. Numbers from bowwwl.com (the ball is discontinued): polyester, polished, symmetric Diamond core, RG 2.665, differential 0.010 (15 lb), so it plays as a plastic spare ball. It starts drilled with its own pin on the game's pin and BOMB between the pin and the thumb; move it in Ball mods > Drilling. If the game's glass shader isn't found, the ball shows as a pale, opaque ball, and Copy debug info says so ("clear balls: shader ..."). Not tested on a device.

### Changed
- **Smoother frames** (an optimization pass from a device's timings). BowlingPlus's own work averaged well under a millisecond a frame, but a few frames took 4 to 7 ms. Two causes. First, a search of the game's scene for a window costs about 1 ms on a phone (4 ms on the emulator), and the 2.0.x rack and release checks searched on half-second timers for windows that usually weren't open: the home screen, the oil pattern screen, the "Set up release" window. They now look only in the 2 seconds after a tap (the game opens its windows on taps) and every few seconds besides, and a window once found is kept. The oil pattern screen check (older) had the same habit and got the same fix. Second, several every-half-second jobs all ran on the same frame. They now sit on different frames, and with 10 custom balls each ball's checks have their own frame too. The startup and connection log is written every 5 seconds once the game is up (it was 2). Copy debug info's tick line now also lists the parts that take the most time a frame on average (not only the slowest single frames), so a part that costs a little every frame shows up. The first trial with it found the biggest cost of all: Don't re-oil (1.7.7) read the oil pattern every frame even when it was off, and when the game's pattern data wasn't loaded that read searched everything in memory each time, 3.3 ms of every frame on the emulator (90% of BowlingPlus's work). It now does nothing while off with nothing to undo, and the search waits after finding nothing (half a second, doubling up to 5 s). Not tested on a device.

### Fixed
- **The menu said the wrong ball was in your hand** (iPhone, seen on a device: holding !Q Tour 78/U, it said BEAST). The menu kept its ball list from when it was last built; it's built fresh each time the menu opens now (Android already did). Not tested on a device.
- **The release window's Ball mods button was gone** (2.0.3's first test build, 0303, seen on a device). The new "look for windows after a tap" timing matched frame numbers to a pattern that the release window's own check (every 15th frame) never hit, so the window was never found after the tap. Each check now keeps its own "last looked" frame, and the timing has its own test (tools/tests/lookdue: callers at every frame, every 6th, every 15th and every 30th all look within a moment of a tap). The rack's check for the oil pattern screen had the same mismatch and is fixed with it. Not tested on a device.
- **The release window's Ball mods button sat on the Power dots** (seen on a device). It now measures the gap between the window's Axis rotation slider and its Power dots and sits in the middle of it, and hides while the game's own Apply button shows (Apply appears in that same gap once you change a setting). Copy debug info's release window line says whether the gap was measured. The platforms' own fallback button now only shows when the game-style one can't be made at all, not when it merely can't be measured, so the two never show together. A measure that doesn't make sense is ignored, the button never moves more than three of its heights from where Apply sits, and it goes back there if it ever ends up off the screen. Not tested on a device.
- **Android: the spinning custom ball in the menu could be drawn while its picture was being rewritten.** It now keeps three pictures and never writes one that's on screen or waiting for the screen. Not tested on a device.
- **The version number**: test builds after 2.0.1 still said 2.0.1 (2.0.2 was released with it). This is 2.0.3.

## [2.0.2] - 2026-12-14

The 2.0.1 test builds after 2.0.1's release (the code still calls these parts "2.0.1").

### Added
- **Rack presets** (Play tab, Racks; Practice only): up to 10 sets of balls to swap onto your ball rack, for example all your in-game balls on one and all your custom balls on another. At the rack, the Quick bar shows a **RACKS** button (only there); it turns on a dial at the right of the screen that turns through them: a ball seen from its grip, the grip pointing at one of ten pin-shaped notches round it (tap it for the next rack, or drag round it to pick one), with a plain "Rack 2/3" label over it (and the rack's own name under that, small, if you named it). The Racks card has the same switch ("Dial at the rack"). The rack fills straight away. Rack 1 ("Your rack", the game's own) is always the first position, and new racks are named to match the dial ("Rack 2", "Rack 3"...), and leaving Practice puts it back; BowlingPlus never asks the game's server to change your rack. Make a rack from the one you have ("Save this rack as...") or pick its balls (up to your rack's slots); a rack with more balls than your slots fills them in order and says how many were left off, and a ball you no longer own is skipped. If you change the rack in the game's own Arsenal while one is on, your change wins until you turn the dial again. Not tested on a device.
- **Several custom balls at once**: a rack's custom balls are all in your arsenal together in Practice (up to 10), each with its own look, numbers, release settings and drill. With a rack on, a custom ball's Use button in the menu reads "Add to rack". Not tested on a device.
- **Drill and RG / diff for every custom ball** in the menu's Your balls list (not only the one in use), and **inside the game's "Set up release" window**: for a custom ball, two more of the window's own buttons, "Drill / grit" and "RG / diff", open BowlingPlus's drill screen and RG panel for that ball. If the game's buttons can't be copied there, BowlingPlus puts two of its own buttons just above the window's Apply button instead. The window is now looked for anywhere in Practice (it opens from the Arsenal's ball card; the first build only looked at the rack). The window's 3D ball shows the drill too. Not tested on a device.
- **Grit (surface) for a custom ball** (the drill screen: **Surface**): the box finish, 500, 1000, 1500, 2000, 3000 or 4000 grit, or polished. Like a pro shop resurfacing a ball, it changes how the ball plays and looks. A rougher ball (lower grit) grabs the lane sooner: less Length, and the game's own friction table for that grit (the game already has one per grit: 500 grit has the most friction on dry boards, 4000 grit and polished keep the least, down to none in heavy oil), so it reads the dry part earlier and smoother and keeps going through oil; a smoother one (higher grit, polished) skids further and turns harder at the back. With Realistic oil it also soaks up oil faster and loses grip sooner as it gets oily when it's rough, and sheds oil when it's shiny. The look follows: a sanded ball is duller, a polished one shines. The drill screen's line says what it does (Length, the game's grit column, shine). How grit changes a ball is what Storm, the National Bowling Academy and the USBC describe: lower grit means earlier, smoother friction for heavy oil; polish delays the hook for light oil and dry lanes (the same ball in the NBA's test broke at board 7 polished, 9 at 1000 grit, 10 at 500, 12 at 360). Not tested on a device.
- **The menu shows the custom ball in your hand first** (Play tab, Custom balls): with several custom balls in Practice, the one you're holding is the spinning ball at the top, marked "in your hand" in the list, so its Drill, grit and RG are right there. Not tested on a device.
- **Ready-made balls, four of them** (Play tab, Custom balls, "Ready-made balls"): Hammer Zero Mercy Solid and Tour, Motiv Venom Shock and Storm Lucid. Tapping the button opens a list (the same kind as Find a ball's; a first build's dropdown menu didn't open on a device), and picking one imports it. Not tested on a device.
- **Drill a custom ball** (Play tab, Custom balls, the ball in use: **Drill**). The game draws its finger holes and its pin dot itself, the same on every ball (the pin just below the fingers: pin down). The drill screen shows the ball with those holes and the pin on it, from the grip's side and the other side. **Move: Ball** drags the ball's design under them (twist it round the pin too); **Move: Pin** drags the red pin dot instead, so it can sit on the ball's own pin wherever that is (a ball's pin isn't always under its logo: seen on a device with Venom Shock). **Pin down** and **Pin up** put the pin at the usual spots. Where the pin sits sets how much the ball hooks: drilling pin up raises a core's effective differential (Storm's layout model: 0.051 to about 0.057 for a 15 lb core), and a pin in between gets a share of that, so the ball's Hook follows from the differential, the way the import works it out; Length doesn't change (Storm found pin up and pin down no longer differ in length with everything else the same). The game's pin dot on that ball (in your hand and on the rack) is turned to where you put it. Saved with the ball; Real core uses the same differential. Not tested on a device.
- **No thumb hole** (the drill screen: "No thumb hole (two-handed)"): two-handed bowlers usually don't drill one. The ball in your hand and on the rack then shows only the finger holes: a patch of the ball's own surface covers the thumb (the game cuts its holes with a mask drawn before the ball; the patch is drawn before that), and the game's thumb insert is turned off. The first test build cut the thumb out of the game's hole meshes instead, which the phone can't do, and still turned the insert off: the thumb was a hole you could see the lane through (seen on a device). Now the insert only goes off when the patch is there. The pin and the thumb follow the ball wherever the game draws it (in your hand, rolling, on the rack, its reflection, and replays: the first build left the replay with the game's pin and thumb, seen on a device), and everything is put back on a ball that isn't yours. It doesn't change how the ball rolls (the game doesn't model the holes). Not tested on a device.
- **Every custom ball starts with its logo just above the finger holes** (away from the thumb), as balls are usually drilled; before, its photo's front was on the far side from the grip, so a photo of a ball's back (Venom Shock's Motiv logo) came out under the holes (seen on a device). Balls already in your library are moved there once. Not tested on a device.
- **Venom Shock from photos of its front and back**: Motiv's page gives its numbers, and bowling.com's two studio photos give its look: the snake and VENOM on the front, Motiv's orange M and green MOTIV on the back (the real ball's back; before, the front was seen through the ball), with its purple swirls all the way round between them. The phone downloads the two photos itself; if they don't come, it's made from Motiv's photo as before. Not tested on a device.
- **Storm Lucid** (2012, retired; Storm's site has no page for it): its numbers are bowlingball.com's spec table, the same as the 15 lb ball's box (RG 2.52, differential .050, mass bias .017: Hook 8.5, Length 7 in the game), and its look is stitched from a seller's four photos of its sides (the LUCID, ERG and STORM logos and the swirl side, each a quarter turn apart), so the whole ball is the real one. The phone downloads the photos itself; if they ever stop loading (an old listing's pictures can go), it falls back on bowlingball.com's product photo. Typing "Lucid" in the import box or finding it under Storm works too. Not tested on a device.
- **Motiv balls**: Motiv's own pages import (motivbowling.com: cover, finish, core, the 15 lb RG and differential, an asymmetric ball's intermediate differential, the product photo), and Find a ball lists Motiv's 204 balls, retired ones included (its spare balls left out, as the other makers'). Venom Shock comes out at Hook 5.5, Length 6. Not tested on a device.

- **A tidier Custom balls menu** (after a device test: the list got daunting). **Your balls** is folded until you tap it. Each ball has two buttons: **Add to rack / Remove from rack** (it follows whether the ball is on the rack: the rack preset that's on, or the ball in use) and **Ball mods…**. The ball in your hand shows one line about it, with its page's full details behind "All its details", and two buttons: **Ball mods** and **Picture…** (your own, or back to the website's). Each rack has **Put on** and **Edit…** (change its balls, rename, delete). The search boxes' hints are short enough to read. Not tested on a device.
- **Ball mods**: drilling, surface (grit) and RG / differential on one screen (it was Drill and RG / diff, two buttons). Deleting a ball from your library moved there too, and now asks first (the old Remove deleted it straight away). The "Set up release" window gets one **Ball mods** button, centred just under the Apply button's spot (the two buttons covered the game's own label). Not tested on a device.

### Fixed
- **The rack dial showed on the home screen** (seen on a device, over the King of the Week offer): the game keeps Practice's mode and place when you go back to the home screen, so the dial thought it was still at the rack. It now checks for the home screen's own window (and that you're in Practice). Not tested on a device.
- **The "Set up release" buttons never showed on iPhone** (seen in a device's debug info: "class not found: .ReleaseManager"): the window is now found by its class name among the game's open windows, the way debug info already lists them. Not tested on a device.
- **Debug info and the menu say which build is running** ("v2.0.1 build 1a2b3c4"), so an old copy still installed is easy to spot. Not tested on a device.
- **The rack dial showed over the oil pattern screen and was slow to go** (seen on a device, the first test build: over the Oil Manager's pattern card). It now only shows at the rack itself (not with the pattern screen over it), it's looked at four times a second (not twice), and a finger down anywhere but the dial hides it at once (picking a ball, opening a screen), coming back half a second after if you're still at the rack. The dial's red pin dot is gone, it sits higher (it covered the game's orange replay button), and the name bar to its left is gone. Not tested on a device.
- **Storm Lucid had no shine** (seen on a device). Its box finish is 4000-grit Abralon (bowlingball.com, Bowling This Month and sellers agree), and BowlingPlus made a sanded finish nearly matte: the shine (the game's reflection, scaled by the sheet's alpha) was 0.55 at 4000 grit. The game's own balls all reflect fully, whatever their grit. Sanded finishes now keep most of their shine, more for a pearl, the way a fresh 4000-grit pearl still looks glossy: Lucid is 0.87, a 2000-grit solid 0.65, 500 grit 0.45, a polished ball 1. Balls already in your library are updated once. Not tested on a device.
- **The spinning ball in the Custom balls menu turned on its side** (seen on a device, from the logo change below): it spun round the sheet's own axis, which the drill had turned. It now spins round the ball's design upright, with the finger holes and pin drawn on it as the game shows them. Not tested on a device.
- **Android: big gaps in the Custom balls section** (seen on a device; iOS was fine): the buttons under the spinning ball (own picture, website's picture, RG / diff, Drill) and their hint were in one row, each as wide as the screen allowed. They're now in rows of two with the hint under them, as on iOS. Not tested on a device.
- **iPhone: the oil pattern screen's buttons (Custom oil, game modes) stayed on top of the BowlingPlus menu** (seen on a device): they're put in front every half second, and that now waits while the menu or one of its pop-ups is open. Android already hid them. Not tested on a device.
- **A bold logo was copied, mirrored, onto the back of a ball made from one photo** (Motiv's solid snake and lettering: the logo finder looked for thin strokes only). A bold mark is now found too: a strong colour far round the colour wheel from the cover's, gathered in the middle of the photo; a second colour that runs all over the ball stays part of its pattern. Not tested on a device.
- **Venom Shock had a pale upside-down U on its back** (seen on a device). A ball made from one photo has the photo copied through to its back, so the photo's washed-out edge, the studio's light and a dark halo that evening the light round the bright logo had left all showed there: the edge as a pale ring where the two halves meet, an arch from behind. A ball that reads as one colour but keeps its faint pattern (Venom Shock's swirls) is now the cover's colour with only the photo's fine detail on it: the broad light isn't evened but left out, the studio's white light and the logo's place take the pattern from beside them, and the detail fades out towards the edge. Not tested on a device.
- **Venom Shock's sides were plain purple, with a join where its swirls stopped** (seen on a device). A ball made from one photo has only its front; the back was the front seen through the ball, and the swirls faded out towards where the two halves meet to hide the join. A ball kept for its faint pattern now has it wrapped all round: the photo's pattern seen along each of the ball's three axes and blended by how squarely each faces, keeping its strength where they blend, so there's no plain band and no join. Where the logo was (under it on the front, and the source of the sides' pattern), the hole is filled piece by piece with matching bits of the pattern round it, not one copied block (which showed as a stripe and a mirrored shape). Not tested on a device.
- **The menu's pop-ups looked like the system's, not like the menu** (seen on a device: the Ready-made list). Every pop-up the menu opens is now BowlingPlus's own panel in the menu's look (frosted glass, a cyan edge, cyan pill buttons, the current choice filled, a grey Cancel): Ready-made balls, Find a ball and a maker's list, Sort the Arsenal, Wear speed, Ball type, Ball spin, RG and differential, Skip the tutorial? and Backup failed, on iOS and Android (Android used the system's dialogs for all of them). The oil editor keeps its own look. Not tested on a device.

### Testing
- **The emulator trial sends the game to the background and back** (`background` in `tools/emu/scenario.txt`): the game reloads to its main screen there, so the trial goes back into Practice, checks the custom ball is back in the arsenal and throws it. Its checks (`nolog`, `expect`, `expectbp`) print `===== CHECK ok|FAIL` lines, show a failed one as a warning on the run's page and list them all at the end; `bp press` presses BowlingPlus's own buttons, so the trial also photographs the new pop-ups. What the checks found: no ball is in the hand on the trial's new guest account before the game reconnects (debug info's `ball -1`), so none of its throws had ever happened, 2.0.1's freeze included; each throw is now checked for a ball in the hand first. After the background the game reconnects, and back in Practice the custom ball does come to the hand: the trial threw it (9 pins), with no stuck-ball errors, so 2.0.1's freeze is now tested end to end there. The trial also drills a ball pin up with no thumb hole and checks, after the background, that the ball in the hand has the game's pin turned and the thumb hole's meshes swapped (debug info's drill line), and photographs the Custom balls section on Android (`bp show` scrolls to it).

## [2.0.1] - 2026-12-10

### Fixed
- **A custom ball froze at the line after the game came back from the background** (seen on a device: the game didn't freeze, the ball did). Coming back, the game reconnects and replaces its whole store with a fresh list from its server (`ItemHolder.SetShopItems`), which doesn't have the custom ball, while the ball stays in your hand; every physics step then looks the ball up in the store (`RunPsycsTest.setBallPhysParams`), finds nothing and throws (`BallDescription.getCenterMass`), so the ball never moves. BowlingPlus now checks the game's store (and its inventory) four times a second while a custom ball is in Practice and puts it back the moment it's gone. Copy debug info's custom balls line counts the put-backs. Real core re-applies to the rebuilt store too. Not tested on a device.

## [2.0.0] - 2026-12-10

The release of the 1.8.2 test builds (below, as they were written: the code still calls these parts "1.8.2"). Release notes for players: custom balls (find a ball by maker and name or paste its page, the game's Hook and Length worked out from its specs, its look from the maker's photos and 360° view, shine by finish, a library), Real core, and sound with the ringer off.

## [1.8.2] - 2026-12-04

### Added
- **Sound with the ringer off** (iPhone, Setup tab, Fixes; on by default): the game's sound plays while the iPhone is on silent. Unity's audio session is the Ambient kind, which the Ring/Silent switch mutes; BowlingPlus puts it in Playback, mixed with other apps (music keeps playing), and the volume buttons control it. Checked every 2 s in case the game sets its own again; off brings the game's own back. Copy debug info: `ringer:` line.

- **Custom balls** (Play tab, Custom balls; Practice only). Paste the link to a ball's page on its maker's site and tap Import: Storm, Roto Grip and 900 Global pages, and the Brunswick family's stores (Hammer, Brunswick, DV8, Radical, Track, Ebonite...). BowlingPlus reads the spec sheet (cover, finish, core, RG, differential and intermediate differential for each weight), works out the numbers the game's own developers would have given it, and makes its look from the product photo. In Practice it's in your arsenal like any other ball, kept on this phone only and never on the game's server (it leaves your arsenal when you leave Practice). How the numbers are worked out: the game's balls really differ only in Hook (grip on the dry part), Length (how far it slides in oil), Power (weight and speed) and grit; matching 107 of the game's own Storm and Roto Grip balls with their spec sheets showed the developers' Hook follows the core (differential and asymmetry; less for urethane) and their Length the surface (pearl and polished go longer, so does a higher RG), so an imported ball gets the same fit (Hook usually within a point of what the developers would pick); Power 7 like every ball the game added since 2021; grit from the box finish. Hammer Zero Mercy Solid comes out at Hook 9.5, Length 6 (1500 grit, so the 2000 column), the Zero Mercy Tour at Hook 6.5, Length 5.5 (1000 grit). Its look: the studio light in the photo is evened out, the logo found and painted out, and the whole ball covered: a one-colour ball (the Tour) in that colour all over, a patterned one (the Solid's pour) from the photo with its back mirrored so there's no seam; the logo goes back once, on the front. Its arsenal picture is the product photo. Realistic oil uses its real cover type. The research and the fit: `docs/BALL_IMPORT.md`, `VERIFIED_NOTES.md` 11c.
- **Real core** (Play tab, Custom balls; Practice only, off by default). The game gives every ball the same core (RG 2.53, differential 0.04: the hidden numbers are there and used by its physics, but the same for all 284 store balls, and it never uses the third axis an asymmetric core has). With Real core on, every ball whose real specs BowlingPlus knows (your custom balls, and 107 of the game's Storm and Roto Grip balls) rolls with its real RG and differential (the game builds the ball's inertia from them on every reset), and an asymmetric core gets its intermediate axis too. Off puts the game's numbers back. Copy debug info: `custom balls:` line.

### Changed in the 1.8.2 test builds (from testing on a device)
- **Storm, Roto Grip and 900 Global balls use the 15 lb ball's RG and differential.** Their pages' spec table shows just one weight's (for !Q Tour 78/U the 12 lb ball's, RG 2.65 / 0.035, which made it Hook 5.5, Length 7); the weight carousel lower on the page gets every weight's from Storm's store, and the import now asks the store the same way: the 15 lb ball's numbers (2.49 / 0.029 for the 78/U: Hook 4, Length 5.5, next to the game's own Rubicon UC3 with the same core at 4.5 / 5.5), and an asymmetric ball's PSA as its intermediate differential. If the store doesn't answer, the page's numbers stay and, when they're for a ball under 14 lb, the RG / diff panel opens to type the 15 lb ones (the details say which weight they're for). Storm's "Tour-ethane" cover (Rubicon UC3) now counts as urethane. Not tested on a device.
- **Urethane and plastic balls come out as what they are.** The type now also comes from the ball's name when the page doesn't say (Hammer's Black Pearl Urethane was imported as reactive: its page splits "COVERSTOCK" from "Urethane Pearl 78D" with a no-break space, which wasn't read; that's fixed too, along with Columbia 300's and Ebonite's label-then-value lines). Plastic (polyester) balls get the game's own spare-ball numbers, Hook 1 and Length 10 like its Ice Storm, instead of a hook worked out from their RG. Urethanes keep the fit's urethane hook. Balls already in your library are recalculated when it loads. Not tested on a device.
- **A page without RG / differential no longer stops the import** (Columbia 300, Ebonite): the ball comes in with the game's usual 2.530 / 0.040 and the menu asks you for the real 15 lb numbers (from the box or a review), or you can keep those. An RG / diff button by the ball in use changes them any time; Hook and Length follow. Not tested on a device.
- **Fixed: after switching custom balls, the oil menu showed the previous one** (for example Phaze II Pearl while you used Purple Pearl Urethane). A removed ball's number in your library was being given to the next import, and the game and the oil model remember a ball by that number, so the new ball got the old one's name, type and oil. Numbers are never reused now, and a custom ball's name and type are always taken from the ball itself. Seen on a device (the bug); the fix not yet.
- **Leftover custom balls from a crash are found by any number**, not just the first 64 (numbers keep going up now).
- **A ball's name with a slash** (Identity B/C/P) typed in the import box is searched as a name, not read as a link.
- **Find a ball without a browser.** The Custom balls section has a Find a ball button: pick the maker (Storm, Roto Grip, 900 Global, Hammer, Ebonite, Track, Columbia 300), then the ball from a list you can narrow by typing, and it's imported. You can also type a ball's name in the box (for example "Storm Concept") instead of a link: one match is imported right away, several show the list. Balls with Storm's 360° view are marked 360°, checked ones ✓; balls the game already has aren't listed. About 1,000 balls are built in (names and links only; the pictures still come from the maker's site). Not tested on a device.
- **The top and bottom of a 360° ball carry on its pattern** instead of one flat colour (the dark and light blue of !Q Tour Sapphire reach over the top), smoothing out only right at the pole. Re-import to get it. Not tested on a device.
- **Balls imported before the shine change get it now**: a ball whose saved picture was still fully shiny (imported with an earlier test build) gets its finish's shine the next time it's used or shown, without re-importing. Copy debug info's custom balls line now says the shine the game loaded and the shader the ball is drawn with (to check on a phone). Not tested on a device.
- **Storm 360 balls look like the real ball: no ghosted logos, no grey circles.** Storm's 30 pictures were being put together wrongly: the camera is close to the ball (so the middle moves faster than the edges), but the import treated it as far away, read each picture 10% too small, and painted the studio's lights onto the ball (a white softbox reflection on the rim and the grey floor reflection under it, which became the grey circles on the top and bottom). Now each ball's camera is worked out from its own 30 pictures, the studio's lighting is taken out (it stays put while the ball turns, so it can be measured), and the top and bottom take the colour of the ball next to them. Checked on Ion Max Pearl's and !Q Tour Sapphire's real pictures (logos and swirls land where the photos have them); not tested on a device yet. Re-import a ball to get the new look.
- **Shine follows the ball's finish.** The game's ball shader takes how much it reflects from the ball picture's see-through channel, and the game's own balls all reflect fully. A polished ball still does; a sanded one (500 to 4000 grit) reflects much less, finer sanding a bit more. The menu's details say the ball's shine, and the spinning preview's highlight follows it. Re-import a ball to get it. Not tested on a device.
- **The menu's spinning ball is smoother** (the picture is blended between pixels, as the game draws it).
- **A ball the game already has can't be imported** (for example Storm Pitch Black or Phaze II): you might not have it unlocked, so the import says it's already in the game instead. It compares the page's ball with every ball in the game's store (Storm's and Roto Grip's, including colour versions the store names by their colours' first letters, like Hustle B/R/Y), using a built-in list and the store as the game loads it. A ball like that already in your library can't be picked. Not tested on a device.
- **Test builds are named by date and time**: the iPhone file is BowlingPlus-<version>_<date>_<time>.ipa in Eastern time (for example BowlingPlus-1_8_2_12_08_26_1007.ipa: underscores, no dots, since the first build named with dots never showed in the Signulous app), so each test build is told apart. Release builds keep BowlingPlus-<version>.ipa. The build log now shows Signulous's whole reply. Not confirmed yet that Signulous lists it.
- **Custom balls: one slot, a library to pick from.** The balls you import stay in a library on this phone; the one you pick (Use) takes one slot in your arsenal in Practice, like a custom pin picture. No more removing one import to add another.
- **Ready-made balls**: Hammer Zero Mercy Solid and Zero Mercy Tour (checked on a device) are one tap. Their pages are still read from Hammer's site when you tap them; nothing of theirs ships with BowlingPlus.
- **A spinning 3D preview** of the ball in use in the menu (drag to turn it), with everything read from its page (cover, finish, core, RG / differential / intermediate differential, durometer, flare, lane condition) and the numbers the game gets.
- **Use my own picture** for a ball, like custom pins: a ball photo goes through the same look as a website's photo; any other picture is wrapped round the ball. Website's picture puts the made one back.
- **Storm's 360-degree view**: on a Storm page with the spinning viewer (Ion Max Pearl, for one), its 30 frames are fetched and every side of the ball comes from them (frames facing the camera count most), so the back of the ball is the real back, not a mirror of the front. Pages without it use the photo as before.
- Fixed: **the ball flashed white** on its way back to the rack and when picked up, and **was white on the release screen** (stroker / two-handed). Its look now goes through the game's own skin loading: its sheet and picture are entries in the game's skin catalog and already-loaded texture cache (ids 991000 and up, which the game never uses), and its store entry lists them as its skins, so everything that draws a ball finds ours already loaded. The old way repainted the rack and the hand every few frames, after the game had drawn them white.
- Fixed: **the ball went back to stroker**: the device-only ball is made again each time you enter Practice, so its release settings (style, axis tilt and rotation, RPM) are now kept with it on the phone and put back.
- Fixed: **a new import needed a restart** to reach the rack, and nothing said why. If the rack has no room, the ball waits in your arsenal (off the rack) and the menu says your rack is full; there's no restart needed either way.
- **Lighter**: no searching the whole scene for arsenal cells (up to 4 ms every half second before); the loading screen isn't searched for once the game is up (`StuckTick` / `DiagTick` did a 4 ms search every 10 s for the rest of the session), and the log of open game windows looks every 20 s instead of every 2 s once the game is up; field lookups are cached.
- Not changed: every ball in the game looks glossy (the game's ball shader). A matte / shiny finish to match the spec sheet could come later.

### Removed before the release
- **New pin sounds and Ball into the pit**, tried in the 1.8.2 test builds (Real pins, Old wood lanes, BowlingPlus's thud): taken out to come back to later. The whole feature is kept on the branch `research-pin-sounds`; what was learned (the game's clips measured, what Unity 6 left of its audio, the hook into the game's collision handlers, why the made-up sounds didn't sound like pins) is in `docs/PIN_SOUNDS.md` and `VERIFIED_NOTES.md` section 5j.

### Not tested on a device when this was written
Custom balls and Real core: checked on a computer (`tools/tests/ballimport`: Storm and Hammer pages read, the mapping against the fit; `tools/tests/balltex`: the look on drawn photos, the 360-degree view on drawn frames, the preview; the Zero Mercy photos and four of Ion Max Pearl's real frames turned into sheets by hand) and in the emulator trial (the device-only ball on the rack, the import from Hammer's and Storm's sites); not on a phone yet: check the import from both platforms' menus, the ball in your arsenal in Practice and gone outside it, its look in your hand and on the rack (which side the logo faces), a throw with it, and Real core's debug line. Not on a phone yet either: the skin catalog and cache entries (no white flash), the rack-full message, the kept release settings, the preview and your own picture on both platforms. Whether the game reports anything about a device-only ball to its server couldn't be checked (the emulator's game is offline).

## [1.8.1] - 2026-12-03

### Added
- **A new look for the menu** ("frosted glass", based on nickbly.com/Portfolio): the Poppins font, cyan `#00aced` on dark see-through glass with a soft cyan glow and a cyan edge, the title centred with "Plus" in glowing cyan, the version line and a short cyan bar under it, tabs as plain words with a cyan line under the open one, each card's title (cyan) inside its card, cyan pill buttons (outlined when they aren't the main one), switches that glow while on. The oil library and editor, the pin picker and the on-screen menu button follow it. On iPhone the game shows blurred behind the menu; Android has no blur behind a panel, so its glass is a little darker. Poppins (SIL Open Font License) is built in, cut down to Latin letters (about 47 KB). Menu text revised: Arsenal order, Spare shooting mode, Keep my board, Camera stays at the line, Skip the pinsetter, Force IPv4, Replay scoreboard placement fix (was Replay below the notch), the Match Up textures fix, On-screen menu button, the Quick bar's tuck-away, Back up my data, the Arsenal sort's "Original" (was "The game's order"), the typed spin's limit.
- **Keep my board** (Play tab, Your shot; Practice). The next shot starts on the board you started this one from: the spot is where your shoes stood the moment your finger went down to throw (the same moment the Quick bar hides). Why it moved before: from the game's code (decompiled, 1.907), the swipe and the walk-up move your feet sideways toward where you throw, and the game sets up the next shot (`RunPsycsTest.ResetDragger`) where your swipe line crossed the start line (`positionStart`, kept by `DragManager.updateDragger`), not where your shoes stood, so a shot aimed right started the next one a board or two right. The game keeps a saved spot per ball (`PositionSave`): after each shot it saves `RunPsycsTest.positionStart`, the shoes as your finger lifted, already moved by the swipe (`RunPsycsTest.endThrought`), and sets the shoes on it next time (`RunPsycsTest.ResetDragger`, `ChooseBall`). So while the ball rolls BowlingPlus makes that `positionStart` your board: the game saves your board and puts your feet there itself, with nothing moving afterwards (and it's kept with the game's own data). For anything else that moves the shoes, BowlingPlus still puts them back on your board (through the game's own `checkPositionX` and `set_Position`, like `ResetDragger`, then the camera follows them: `MoveWithBallAnimated.centerOnBall`, what the game's `DragManager.ReleaseBall` calls when you lift your finger after moving), and again if the game moves them a moment later (a ball switch). Dragging your shoes still moves you, and the next shot keeps the new spot. Each ball keeps its own board, the way the game keeps a spot per ball: picking another ball at the rack gives it its own spot, not the last ball's. Practice only: where you stand changes play. The finger-down moment is the game's own `DragManager.dragging` (on from `OnBeginDrag` until `ReleaseBall`). The first two 1.8.1 test builds got the moment wrong: one waited for the walk-up (never seen on a device), the next took the spot as your finger lifted, after the swipe had moved the shoes (so it kept the game's spot); the third kept one spot for every ball, and a different ball picked at the rack lost its hands, feet and ball until you picked a ball again. The shoes are now only moved while they're showing. The hands, feet and ball that still went missing with some balls (Match Up BP, Fight) were off screen, not gone (found on a device): the put back moved the shoes and ball but not the camera, which the game only moves after your own move; the camera now follows a put back. Picking a ball no longer makes the shoes jump a moment later (seen on a device: Chichen Itza to Red Square, and every pick of a ball whose spot you'd changed without throwing): the game keeps its own saved spot per ball and only updates it after a throw, so keep board now also writes your spot into the game's save (`PositionSave.AddSavedPosition`, the call the game makes after a throw) whenever you're settled at the start. The game then puts your feet there itself.
- **Camera stays at the line** (Play tab, Your shot). When the ball leaves your hand the camera stays where it is, behind the foul line, instead of following the ball down the lane; it's back to normal for the next shot. The game has two follow cameras and uses one at a time: `RunPsycsTest.moveCamera1` (`MoveWithBallAnimated`) follows the ball once it's past `yStart`, `RunPsycsTest.practiceCamera` (`MoveWithBall`) once it's past `dontMove` / `goToNormal`. BowlingPlus moves those out of reach from release until the shot's over, then puts them back. The game's camera trip back from the pins after a shot (the clip `toScreenBackwards`, seen as a jump to the pinsetter and a ride back at the end of a game) is skipped too: just before the game plays the clip, BowlingPlus starts it already at its end, so the game's own `Play` (which doesn't start a playing clip over) finishes it there, and then stops it the way the game's `RunPsycsTest.ChangeBall` does. (A test build snapped it to its end only after the game had started it, which still flashed a frame or two at the pins.) Tapping to skip the pinsetter still works: the game's tap didn't reach its skip with the camera at the line, so BowlingPlus passes your tap to the game's own `RunPsycsTest.tapToSkipPinspotterAnim` while the pinsetter runs. Looks only, so it works everywhere.
- **Skip the pinsetter** (Play tab, Your shot). After each shot, straight on to your next ball instead of waiting for the pinsetter: the game's own tap to skip (`RunPsycsTest.tapToSkipPinspotterAnim`), done for you as soon as its countdown starts. The pins are already counted by then (`RunPsycsTest.endThrought` checks each pin before the pinsetter starts), so it changes nothing about the score. Everywhere but the tutorial.
- **Replay sound after a pause** (a fix for the game, always on). Pausing a replay in the replayer, then playing on (or scrubbing back and playing), was silent until you started the replay over: the game's pause button turns the replay's sound off (`ReplayerInterfaceManager.play_pause`: `ReplayManager.playSound`) and only starting a replay from the beginning (`switchReplay`) turns it on again. BowlingPlus turns it back on whenever a replay is playing in the replayer.
- Emulator trial (`.github/workflows/emulator.yml`, `tools/emu/`): the patched Android game in an Android 14 emulator on GitHub's machines, playing a list of steps (`tools/emu/scenario.txt`: taps, swipes, waits), with screenshots, BowlingPlus's Copy debug info and the game's logs in the job log, to check features without a phone. On an emulator only, BowlingPlus answers the trial's commands from adb (`TestBridge`: debug info, settings); a phone never listens.
- `tools/dev/dump_classes.py` and `Class$$Method` targets for `tools/dev/disasm_report.py`: the build's "game report" can print any of the game's classes in full and decompile single methods with their callers.


### Changed
- **Backup ball is now Left-handed**: the game's own left or right hand, the same switch as its Settings (one call to the game; BowlingPlus no longer mirrors the spin itself). Throw the ball the other way by switching hands, from the menu (Play tab, Practice fun) or the Quick bar's HAND button. The game saves it, so it stays until you switch back (here or in the game's settings), and it works everywhere, as the game's own setting does.
- **Hide ball stats uses the game's own switch**: the game shows ball stats only from a player level up, so while it's on BowlingPlus puts that level out of reach (in memory) and the game hides the stats itself, on the rack and in your hand; off puts the game's level back. Before, BowlingPlus searched for the stat panels every few seconds and shrank them to nothing.
- **One copy of the game code**: iPhone and Android now run the very same game logic (`src/shared`): the two copies that were kept in step by hand (about 3,400 lines each) are one, so a fix lands on both at once and the two can't drift apart. Each platform keeps only what it does differently (folders, the screen's safe area and refresh rate). The drawn Match Up BP skin (the last resort) is one copy too, made with BowlingPlus's own PNG writer instead of each phone's. On iPhone, Copy debug info's first line now reads like Android's (`BowlingPlus v1.8.1 (ios) | iOS 17.2 | iPhone14,2`) and the high frame rate status says what the screen can do.
- **Lighter**: iOS no longer runs the connection test on every launch (it's on the menu's Run connection test, as on Android), two settings that did nothing are gone, and Copy debug info's new `tick:` line shows how long BowlingPlus's own work takes each frame.

### Fixed
- **The on-screen menu button jumped back to the top** after being signed out of Facebook (iPhone). Its spot was kept in `NSUserDefaults`, the game's own store, which is emptied when the game signs you out; now it's in BowlingPlus's own folder (`menu_button.json`), with the old copy kept as a fallback. Android already kept it in its own file.
- **Facebook sign-outs after a few sessions (iPhone): a watch, not a fix yet.** The button resetting at the same time shows the game's whole saved-data store being emptied between sessions (the game's saved login and the Facebook SDK's keys live there too). BowlingPlus doesn't write to that store before the app's data can be read, and never clears it. New `src/SavedDataWatch.mm` counts the store's keys (all, Facebook's, login-like) each time you leave the game and again the moment the app starts (before the game runs), and logs `saved data: ... was emptied` with whether that launch was an iOS prewarm or happened before the phone's first unlock. Copy debug info has a `saved data:` line. It only reads the store.

### Not tested on a device when this was written
Left-handed (the game's own switch, called the way its Settings screen calls it; 1 = left read from its screens). Hide ball stats through the game's level (check the board number on your shoes still shows: the game turns off the whole in-hand stats canvas). One copy of the game code: both builds compile and every check passes, but the shared code on iPhone (it was Android's copy) wasn't run on a device yet: check the menu's status lines, Copy debug info, the oil library and editor (patterns draw, the built-in list), the pin picture and the alley background. Keep my board, camera and skip the pinsetter were device-tested; the save into the game's own spot (no jump on picking a ball) wasn't yet. Earlier: Checked without a device: `tools/tests/shotkeep` drives the logic through a throw the way the game moves the shoes, the ball and the camera; both platforms compile; every check passes.

## [1.8.0] - 2026-11-28

The release of everything since 1.7.5: 1.7.6 to 1.7.9 below were test builds (the code still names its parts after the version that added them, like "the 1.7.9 block"). Release notes for players: realistic oil, oil rings and Don't re-oil, typed RPM, the custom trajectory line, the replay's scoreboard below the notch, the Quick bar and menu tabs, settings that no longer reset, the screen's top refresh rate, and the obstacle, loft and menu button fixes.

## [1.7.9] - 2026-11-28

### Added
- **Trajectory line** (its own card on the Look tab). The aim line the game shows before a throw (purple or light blue, the two looks you can pick in the game's settings) can be drawn your way: **Color** (red, orange, yellow, green, cyan, blue, purple, pink, white), **Opacity** (10-100 %), **Width** (0.25x-3x, 1x as wide as the game's light blue line), **Length** (how far toward the pins it goes, 25-100 %: shorter to aim at the arrows like a real bowler) and **Fade toward the pins**. Off: the game's own line, exactly as it was. Looks only, so it works everywhere. How it's done: the game draws the line with two LineRenderers under `TrajectoryHolder`; with it on they get a material of ours (the game's own Mobile/Particles/Alpha Blended shader) wearing a picture drawn from your settings, stretched once along the line (`src/Trajectory.h`, checked by `tools/tests/traj`). When the game puts its own look back (you change the trajectory in its settings, a new game) it's replaced again; switching it off puts the game's back.
- **Replay scoreboard placement fix** (Setup tab, Fixes; on). In replays the scoreboard and Select shot sit at the very top of the screen, under the notch or Dynamic Island on newer iPhones. They now come down by the height of the top safe area so all of it can be seen and tapped (the fullscreen scoreboard too). Only when that area is taller than a status bar: an iPhone 8 or SE (20 pt) is left exactly as it was. Android does the same with the camera cut-out, when the game is drawn under it (phones without one are left alone). Switching it off puts the bar back where the game had it.
- `tools/dev/game_report.py`: lists the game's classes and fields (from its IL2CPP metadata), its scene and prefab objects with their UI positions, and its line renderers and their materials, shaders and textures (from the IPA's Unity files, with UnityPy). It's how the trajectory line and the replay's top bar were found. The build can print it into its log (run the build workflow by hand with "game report" ticked).

### Fixed (after the first device test)
- The trajectory line settings did nothing: the method that swaps a line's look (`Renderer.set_sharedMaterial`) isn't in the game (Unity strips what the game never calls), so the feature switched itself off ("a Unity method is missing"). It now uses `Renderer.set_material`, which is there (the oil rings use it), and the debug line names any method still missing.
- The trajectory line's width followed the game's look (thin with the purple one, wide with the light blue) instead of your Width: the game sets each look's width through the line's start and end width (it has no width multiplier setter). BowlingPlus now sets start and end.
- The custom line disappeared under the oil colors (the far half missing in some shots, a gap while the camera followed the ball): the game's own line materials draw at render queue 3100, after the oil overlay, but ours used the shader's 3000, the same as the overlay, so which one was on top depended on the camera. Ours now use 3100 too. Found by decompiling the game's `TrajectoryHolder` and its callers in the build (`tools/dev/disasm_report.py`, the build's "game report").
- The game has no getters for a line's width, so the custom width was only written when it looked different, which it never could: the width now goes on every time the game puts its look back (it sets its width at the same moment) and when you move the slider. Off: the game's width comes from its own table.
- Fade and Length only covered the first meter of the line (the game repeats a line's picture every meter, and its texture mode can't be changed): the picture is now stretched over the lane through the material's tiling.
- A line the game hides (it does when you change its settings) stays hidden instead of getting the custom look put back on.
 its picture was soft across most of its width and had mipmaps, so far away it blurred into the boards. It's now solid over the middle 75 % of its width like the game's own, without mipmaps where the game allows.

### Changed
- The build workflows use `actions/upload-artifact@v6` (Node 24; v5 still ran on Node 20).

### Changed after the device tests
- **Trajectory line: 0.25x is the default width** (the slider now goes from 0.1x to 3x). The game's own line pictures are mostly see-through round a thin core, while ours is solid, so 0.25x is what looks as wide as the game's line.
- The color dots are a little smaller (24 pt / dp), so the row of nine fits the card on the narrowest phones (iPhone SE).

### Checked
- **Every game name BowlingPlus looks up checked against the game itself**: `tools/dev/verify_names.py` reads each FindClass / Meth / XM / FieldOffset / Off / StaticField in the iOS, Android and Engine code (755 lookups) and looks for it in Il2CppDumper's dump of the game (1.907, built in the iOS workflow's "game report"). 745 are in the game; the 10 that aren't (the same 5 on both platforms: `Rigidbody.get_maxAngularVelocity`, `Camera.get_allCameras`, `Collider.get_bounds`, `RenderTexture.Release`, `Renderer.set_sharedMaterial`) are stripped from the game, and each is checked before use with a fallback (no spin cap, the main camera, one fewer tap target for the pin picker, the texture destroyed anyway, `set_material`).
- Tested on a device (iPhone 17 Pro, iOS 27.2): the trajectory line (color, width, length, fade, on top of the oil in every camera position) and the replay's scoreboard below the Dynamic Island.

## [1.7.8] - 2026-11-28

### Added
- **Quick bar** (was the LOFT panel and "Loft slider on screen"). The bar on the right edge while you hold the ball in Practice now has the buttons you pick, in its own card in the menu (Play tab), from things that work just before a throw: the **LOFT slider**, **STATS** (ball stats on or off), **BACKUP** (backup ball), **RE-OIL** (fresh oil on the lane now; it says DONE for a moment), **WIPE** (wipes the ball in your hand and shows how oily it is, its oiliest stripe from 0 to 100 %; only with Realistic oil, since there's no oil on the ball without it) and **PINS** (the pin picker for this shot only, starting from the pins standing, as tapping the pin layout does). Coming from 1.7.7 you get LOFT, STATS, BACKUP, RE-OIL and WIPE; PINS is off until you turn it on. Nothing chosen that can show: no bar. "Swipe in from the right" is now **Tuck it away** and works as before. Which buttons show is decided in one place both platforms use (`src/QuickBar.h`, checked by `tools/tests/quickbar`). Settings: `quickItems` (new); `loftHud` (the Quick bar on or off) and `loftSwipe` (tuck it away) keep their 1.7.7 keys, so nothing you set changes.
- **Menu tabs**: **Play** (Arsenal, Practice fun, Quick bar, Game modes), **Oil** (Oil, Realistic oil), **Look** (Pin physics, Pins & display) and **Setup** (Fixes, Help & diagnostics, Menu button, Account & login on Android, Backup), under the status line. The menu opens on the tab you left it on (`menuTab`). Every card and setting is the same as in 1.7.7; only where it lives changed.

### Changed
- The build workflows use GitHub's Node 24 actions (`actions/checkout@v5`, `actions/setup-java@v5`, `actions/upload-artifact@v5`); GitHub had flagged the Node 20 ones as deprecated.

### Not tested on a device when this was written
The Quick bar's new buttons and the menu tabs. Checked without a device: both platforms compile (iOS with Theos and the iPhoneOS 16.5 SDK, Android native with the host check, the Android Java against API 35); every check in `tools/tests/run_all.sh` passes.

## [1.7.7] - 2026-11-27

### Added
- **Realistic oil** (Realistic oil card, Practice). Your ball wears the lane like a real one. The game's own rule moves 20 % of the oil the ball rolls over one cell further down the lane, the same for every ball: oil is pushed back but the thick oil never thins out, so the lane only showed a small worn patch near the release. Now (`src/OilWear.h`), every frame of a throw, the ball picks oil up where it touches the lane, soaks it into its cover and lays some of it back down where the lane is drier: past the end of the pattern (carrydown) and on dry boards. How much depends on the ball's type (below), your speed (a slower ball takes more) and your revs (more revs drag more fresh ball surface across the oil, the RPM setting included). Over 3-4 games the track dries into your ball's curve, like the colored oil on TV (`docs/realistic-oil-model.png` shows the model after 0-4 games for each ball type). The game's own push is off while it's on and comes back when it's off or you leave Practice. The lane's oil drawing is refreshed after each shot. **Wear speed**: Real, Faster (2x) or Fastest (4x).
- **Ball types.** Every ball is reactive, urethane or plastic, from the real ball it's based on (the game's balls are Storm, Roto Grip and 900 Global products): `src/BallCovers.h`, with the sources in `tools/dev/balls/BALL_TYPES.md`. Most are reactive; the urethane lines (Pitch Black, Pitch Purple, Pitch Blue, Fast Pitch, Fever Pitch, Storm Mix, Rubicon UC3, Honey Badger Urethane, Zen U, IQ Tour 78/U...) and the plastic ones (Ice / Ice Storm, Clear Storm, Polar Ice, Onyx, Honey Badger Yellow Poly, Spare Tire, any "spare" or "poly" ball...) are listed by name. Look-alikes that are reactive: Rubicon UC2 ("UC" is Ultimate Concept), Honey Badger, Match Up. Reactive soaks up the most oil (the track dries fastest), urethane less and carries more down, plastic barely takes any and pushes what it takes down the lane. The card shows the ball in your hand and its type; **Change** sets it for that ball (kept in `ball_covers.txt`). Copy debug info lists every ball in the store with its type (`balls:`), and `tools/dev/balls/list_balls.py` checks the game's whole ball list against the table.
- **Oil rings on the ball.** Each ball keeps the oil it picked up, in rings on its surface that follow its spin axis and move across with flare (so they come out as separate stripes), like a real ball coming back. They show on the ball (a see-through sphere a hair bigger than the ball, wearing a picture of the rings, redrawn after each throw), and an oily ball grips a little less where the oily ring touches, until the oil soaks in (reactive soaks it fastest) or you wipe it: **Wipe**, or **Wipe after every throw**. Switching balls keeps each ball's oil.
- **Don't re-oil** (Practice). A new game keeps the lane as you left it, for as long as you like, even after closing the app (`kept_oil.bin`): fresh oil only when you pick a different pattern or tap **Re-oil now**. After each shot the worn oil becomes the pattern's "fresh" copy, so the game's own new-game reset puts the worn lane back; the real fresh copy is kept and goes back when you pick another pattern, switch it off, re-oil or leave Practice (online always gets fresh oil). With invisible oil, the hidden pattern stays too.
- **Typed RPM.** Tap the Ball spin number and type the rev rate you want for a full-spin throw ("450", "300 rpm") or a multiplier ("1.5x"), 100 to 10,200 rpm. Under 600 slows the spin down (300 rpm is 0.5x, a stroker); the slider now runs from 0.5x. Both menus read it with the same code (`src/SpinInput.h`).
- **A code map for developers and AI agents.** `CODEMAP.md`: how BowlingPlus fits together (start-up, the per-frame tick and the order its parts run in, every subsystem, the patterns used everywhere, who may write what) and an index of every function on both platforms, with each tick's caller and every setting. `tools/codemap/gen.py` rebuilds the index; `--check` (in the checks) fails if the map is out of date or a tick or public function isn't described. `AGENTS.md` has the rules for changing the code (`CLAUDE.md` points to it).
- New checks (`tools/tests/`): `config` (settings), `spin` (typed RPM), `oil` (the oil model over whole games), `balls` (ball types), `keepoil` (Don't re-oil, the oil push and the grip owner, run from the live code), `rings` (the ring picture and its PNG). With `THEOS` set, `run_all.sh` also builds the iOS tweak.

### Fixed
- **Settings could reset to the defaults on launch.** On iPhone every setting lived only in `NSUserDefaults`, the store the game's own preferences and the Facebook SDK share, and nothing stopped BowlingPlus from saving before it had loaded them: one launch that couldn't read them (iOS can start the app in the background, or before the phone's first unlock, while its data is still locked) followed by one of the saves that happen on their own at start-up (the privacy page, invisible oil, the best ramps game) wrote the defaults over everything. Now the settings have a file of their own (`config.json`, iOS: `Library/Application Support/BowlingPlus`), written safely (a temporary file, then a rename; on Android flushed to disk first), with the last good copy kept (`config.bak.json`); **nothing is saved until the settings have been read**, and settings that are there but can't be read yet are never saved over (`src/BPConfigStore.h`). iOS starts BowlingPlus only once the app is in front and its data is readable, still keeps a copy in `NSUserDefaults` (so 1.7.6 reads them if you go back), and keeps file copies of your oil patterns and pin library too (`oil_patterns.json`, `pin_library.json`), used if `NSUserDefaults` loses them. A broken `config.json` is kept aside as `config.bad.json`. Copy debug info's `settings:` line says where the settings came from.

### Changed
- **Builds wait for the checks.** The iOS and Android build workflows run the checks first (`checks.yml` is callable) and only build if every one passes, so no IPA or APK is made, or sent to Signulous, from code that fails a check. To block merges too, require "Checks" in the branch protection for `main` and `test` (GitHub settings).
- The RPM boost's extra grip and the oily ball's grip are written to the game's `rpmFactor` by one function (`OwGripTick`), multiplied.

### Not tested on a device when this was written
All of 1.7.7. Checked without a device: both platforms compile (iOS with Theos and the iPhoneOS 16.5 SDK on Linux, Android native with the host check, the Android Java against the API 35 `android.jar`); the shared blocks are identical on both platforms; every check in `tools/tests/run_all.sh` passes (the settings checks run the live Android load/save code against real folders and fail 7 times on 1.7.6's code; the oil model is checked over whole games; the Don't re-oil decisions run from the live code). Not yet seen in the game: that `displacement_percent` is found by name (debug info says where it was found, or that it wasn't); the lane's size statics (it falls back to the scene's lane, 1.054 x 18.288 m); that the cells the model wears are the ones the game reads its friction from; how the wear numbers feel over 3-4 real games (they're tuned to a model, `tools/tests/oil`); the oil rings' shader (`Sprites/Default` first) and which object draws the rolling ball; that `ItemHolder`'s store names are the real product names the ball table expects; the iOS start-up wait (protected data, background launches) and the settings file on a phone.

## [1.7.6] - 2026-10-15

### Changed
- **High frame rate** (was "120 FPS mode") runs at your screen's top refresh rate: 144 Hz on a 144 Hz Android phone (the fastest display mode at the screen's resolution, read from the display), 120 Hz on ProMotion iPhones. It was always 120. Android asks the window for that mode and its refresh rate.
- **BowlingPlus's panels scroll at the screen's top refresh rate on Android**, with or without High frame rate. While a panel (the menu, the pattern library, the editor...) is open, the game behind it is capped to 30 FPS, and Unity's frame pacing then let the screen drop to a slow refresh rate, so the menu scrolled at about 30-60 Hz. The window now asks for the fastest mode and its rate while a panel is open, and on Android 15 and up the panels ask for a high frame rate themselves (`View.setRequestedFrameRate`, category high).
- **Barstool seats: fewer, wider-spaced crowns**, like the real stool (five across the front, ten round the seat). Unity's cylinder wraps the picture round its side twice, so the ten crowns drawn for 1.7.5 made twenty; they were also drawn too narrow for that.
- `.github/workflows/build.yml`: with the repository secret `SIGNULOUS_UDID`, a branch build that makes the IPA sends it to Signulous (`tools/signulous_upload.py`, the same upload as GlowRedux), signed for that device and ready in the Signulous app, under the game's own name, version and bundle ID, with push notifications on. Tag builds don't upload, a newer push to the same branch cancels a build still running, and a Signulous problem doesn't fail the build. Changes to `Port/` alone don't start an iOS build.

### Fixed (1.7.6 test build)
- **A ball could roll through a barstool** (or a gate, or past a ramp's edge without counting). The obstacles are placed from the head pin's spot, and BowlingPlus kept re-reading that spot whenever the head pin stood, so a first ball that pushed the head pin aside without knocking it down moved the reference: the throw checks then looked for the stools a few cm to a few dm away from where they were drawn. The spot is now only read from a full rack, may only move a few cm unless three readings in a row agree, and doesn't change at all while obstacles are on the lane. Also: a ball is only taken as "in the gutter" (and left alone) once its centre is 5 cm past the lane's edge and it's past the foul line (it was any time its centre crossed the edge), and a ball found already inside a stool's reach is put back outside and counted as a hit instead of being let through. Copy debug info counts any ball that still comes within reach without a bounce (`stool passes`), with a log line.
- **The sweeper's blue banner was drawn over barstools and gates** when the sweeper came down behind them. BowlingPlus draws that banner without the depth test while the sweeper is down (so the bar's frame can't cut its ends, 1.6.9); the obstacles' materials are now drawn after it (render queue 3100, still depth-tested), so they cover it where they stand in front.
- **On-screen menu button (iPhone): it can go up to the top of the screen.** It was held below the whole safe area (about 85 points on an iPhone 17 Pro); now only the middle of the top edge, where the Dynamic Island or the notch is, keeps it lower. Android does the same with the camera cutout (only where the button would be under it) and a visible status bar.
- **Loft, reviewed:**
  - The upward speed now allows for how high the ball is let go: vz = g d / (2 v) - h0 v / d, with h0 the ball's height above its rolling height at release. Before, a ball let go above the lane flew further than the setting, most at small lofts (at 8 m/s and 15 cm up, 4 ft became about 7 ft).
  - The flight's top is held to 1 m above the lane: a slow ball asked for a long loft went up 1.5 m or more. Such a ball now comes down short of the setting; Copy debug info counts it (`capped`).
  - Landing: the damper that stops the bounce looked for a ball going up within 2 cm of the lane, and at 60 looks a second a bounce can already be past that, so some landings hopped (more likely at lower frame rates, which may be why it wasn't seen at 120 Hz). It now also catches a ball that was coming down at the last look and is going up now, up to 10 cm, and puts it back on the lane (2 mm above its rolling height) with no upward speed.

### Fixed after the second 1.7.6 test build
- **Obstacles: a bad layout could be thrown away.** A ball thrown off the far edge onto the next lane (the game gives the shot back) re-rolled the layout, so you could keep doing it until a good one came up; a first ball into the gutter did too. Up to now any throw followed by a full rack made a new layout. Now only a new rack does: the game's next frame or a new game, or, in the 10th frame, the full rack the pinsetter sets after a strike or a spare. After a strike the game racks all ten again directly, so the pins' "up" list never shows them down; in the 10th frame BowlingPlus watches the pins themselves during the throw (a pin leaning 30 degrees, moved 5 cm or dropped, until 2 s after the ball reaches them). A layout taken off the lane by something else (leaving for the pattern screen or the menu) comes back the same for the same rack, even with pins down for the second ball (it used to stay off until the next full rack). Copy debug info: `same rack` (throws that kept the layout), the rack's frame and `last-frame pins knocked`.
- **The hand let go of the ball in the wrong place, and a replay could show the ball floating behind the foul line for a frame.** With Ramps & obstacles on, the throw was taken as started while the ball was still in the hand (any swing faster than 1 m/s), which started the landing damper; the second test build's damper (catching bounces up to 10 cm) then took the swing coming up near the lane for a bounce and moved the ball, which the replay also recorded. The throw now starts when the ball leaves the hand (it's no longer kinematic), and the damper never touches a ball in the hand. The replay frame is very likely the same moved ball; not confirmed on a phone.
- **The sweeper's banner could still be drawn over a barstool's pin.** The later render queue for the obstacles (the first 1.7.6 test build) didn't help, so it's gone again; instead the banner isn't drawn on top while there are obstacles on the lane. In that mode the bar's frame may cut the banner's ends again, as before 1.6.9.
- **Barstools, found by the new barstool check (`tools/tests/stools`, below):**
  - A ball that met a stool nearly head-on went into it again every frame (the bounce always kept a third of the speed going down the lane, which on the stool's front is into it), slower each time, until it was too slow to bounce and rolled through it. Run against the second test build's code, the check found 1,251 of 83,423 simulated hits rolling on through the stool, and 36,188 bouncing more than once (stuck to a stool's front, or between a pair). The ball now goes down the lane only as fast as keeps it moving out of the stool, sideways at least as fast as what bounced back off it, and may go back up the lane a little (no more steeply than 1 in 2): a head-on hit bounces back and off to the side, into the nearer gutter.
  - A ball sent across the lane from the inside of a pair of stools side by side bounced between the two. It now goes behind the other stool or in front of it when one of those is clear; a second stool in one throw sends the ball straight into the gutter (3 of 83,768 simulated hits).
  - A fast ball at a low frame rate could cross a stool's reach and the lane's edge in one frame and was taken as in the gutter, through the leg (132 simulated throws at 30-60 Hz). The stools are now looked at first.
  - After a stool, once the ball is over the gutter (or 2.5 s after the hit), it goes down the gutter at half its speed (at least 3 m/s), like after a gate: a ball sent along the stool's front had little speed down the lane and could sit in the gutter until the game's time-out.
- **On-screen menu button, again:** on iPhone it still stuck about 86 points down across most of the top edge (the space kept clear for the Dynamic Island was 280 points wide; the island is about 126), so it only went higher near the corners, by trial and error. Now the area kept clear is the island's (or the notch's) width plus the button's, and a dragged button slides round it: under it or beside it, whichever is nearer, and a saved spot comes back exactly where it was left. Android does the same round the camera cutout, and the cutout's position is now taken in the content view's own coordinates (it was compared in window coordinates, which held the button too low if the content starts below the top of the window).

### Added
- **`TEST_PLAN.md` and `tools/tests/`:** checks that run on a computer, on every push and pull request (`.github/workflows/checks.yml`) or locally with `sh tools/tests/run_all.sh`, plus a list to go through on a phone. The checks run the live code against fake games and screens: the shared native blocks identical on both platforms, every setting saved, read and known on both platforms, the version everywhere, the workflows, the Android native compile and the iOS declaration order, the pin turns (41 checks), obstacle racks through whole games (strikes, open frames, redos, gutters, the 10th frame, scene changes, restarts), every barstool layout at 30-144 Hz with straight and hooking balls (187,488 throws), every loft from 1 to 16 ft, landings at 30-144 Hz, and the menu button's spot on six iPhones and six Android screens. The rack, loft, damper and menu button logic were split into small functions with plain arguments for this (`RoRackDecide`, `LoftVz`, `DampBounced`, `BFButtonSpot`, `ButtonSpot.clamp`) and the barstool checks into `RoStoolsTick`; what they do is unchanged except for the fixes above.
- `tools/dev/ios_order_scan.py` now fails (exit 1) on anything but its one known false positive, so it can run in CI.
- `tools/dev/android_offline_build.sh` uses JDK 17 when the `javac` on the path is another version: its d8 (R8 8.2.2) fails with an internal error on a class javac 21 compiles, even with `--release 11`. A `.gitignore` for the Theos and simulator build output.

### Performance
- Scene searches back off: an object that isn't there (the tutorial, the loading window once the game has started...) was searched for every 1-2 seconds for as long as the game ran, each search a scan of the scene; now each miss waits twice as long as the last, up to 5-10 seconds.
- The replay screen's oil texture is checked every frame only in the replayer (it was every frame everywhere).
- The sweeper banner's "draw on top" check runs every frame only around a throw (until 10 s after); otherwise 6 times a second.
- The startup and connection log is built every 2 s once the game is up (it was twice a second all the time).
- The privacy-page watcher checks 30 times a second for the first 90 s, then 4 times a second until it stops at 5 minutes (it was 30 a second for 5 minutes).
- Android: the loft panel / pattern-screen poll slows to every 0.6 s when nothing of BowlingPlus's can be on screen (not in Practice, no pattern screen, no ball in hand).

### Removed
- The code that drew the game's own patterns from their Kegel files, unused since 1.7.5 made real-life oil custom-only (the editor's "Start from" still reads those files), and the other-lane experiment, switched off since 1.6.5 (its settings `realOil` and `laneOther` are ignored if they're still in a saved config). About 150 lines fewer on each platform.

### Not tested on a device when this was written
The fixes after the second test build (checked on a computer only: `tools/tests`, which run the live code against fake games whose behaviour is taken from the game's decoded code, not from the game itself; in particular that the pins' transforms really show a 10th-frame strike, and that a ball the game gives back leaves the pins' "up" list alone, are assumptions until seen on a phone). All of 1.7.6 except High frame rate on the Vivo X300 Ultra (the FPS counter stayed at 120: the phone doesn't seem to offer apps its 144 Hz mode; the menu's line under the switch shows the top rate the phone reports). Checked without a device: both platforms compile (iOS with Theos and the iPhoneOS 16.5 SDK, Android with the offline build and the host check; the Android Java also checked against the public Android 15 API list, since the first push used a hidden field, `preferredMinDisplayRefreshRate`, that the offline build's full framework jar has and the SDK doesn't, and failed in GitHub Actions); the shared native blocks are identical on both platforms; the pin simulation passes all 41 checks; the Signulous step was run locally against a 1.7.5 IPA with the upload itself stubbed out (the real upload runs in GitHub Actions); the APK is signed with the BowlingPlus key and the IPA has the 120 Hz key.

## [1.7.5] - 2026-10-11

### Added
- **Game mode button** on the practice pattern screen, under Custom oil: **Normal**, **Invisible oil**, **9-pin no-tap** or **Ramps & obstacles**. Picking one starts the game again at frame 1, the way the game does when you apply a pattern (the session's AddMode, `RunPsycsTest.restartGame(true)`, `StartFun(true, true, false)`, then the window closes). The menu's switches still work on their own, without a restart.
- **Ramps & obstacles** (game mode, Practice). Every new rack gets a random lane: 28 ramp layouts (1 to 3 ramps, 0.26-1.0 m wide, 8-32 cm high, 8-22 degrees, 1.9-11.5 m from the foul line), 14 barstool layouts (1 or 2 stools) or 14 gate layouts (see below), one kind at a time; every barstool layout leaves a straight roll that misses every stool by 5 cm or more, with the ball's centre within 36 cm of the lane's centre. Roll over a ramp, or the shot scores 0; touch a barstool and it scores 0 (the ball bounces off its legs and away into a gutter). In the 10th frame a ramp has a 45 % chance of sliding slowly across the lane. Your best game in the mode (played from frame 1) is kept and shown in the mode picker and the menu. The ramps and stools are built from Unity primitives with a copy of the pins' material and BowlingPlus's own textures, on the lane's layer (Default); each barstool is a Brunswick-style pin stool whose post is a copy of the game's own pin model wearing the Brunswick Max Crown picture. The ramps are "oiled": their collider has its own material with no friction and no bounce, so a hooking ball goes straight over them and the lane's oil takes over again where it lands. Every ramp was simulated in the PhysX model (`tools/dev/ramps/make_ramps.py`, pinlab's new `ramp` experiment) at 5.5 to 10 m/s, aimed at its centre and near both edges: the ball climbs it, stays on the lane and is rolling again before the pins.
- **Loft** (Practice): a LOFT slider on the right edge of the screen while you hold the ball (it hides the moment a finger goes down to swipe a throw, like the game's own buttons), 0 to 16 ft in half feet (double-tap for Off), kept until you change it; also in the menu (Practice fun), with a switch to hide the on-screen slider. At release the ball gets the upward speed that brings it down that far on: vz = g d / (2 v). The lane is bouncy for a falling ball (0.65 x 0.65), so after a loft or a ramp BowlingPlus takes away the ball's upward speed when it touches the lane again (before the pins only).
- **Hide ball stats** (Arsenal in the menu, and a STATS button under the LOFT slider): hides the style name ("Belmo" and the others), the dots, the condition bar and the tilt / RPM / rotation arcs on the ball in your hand (`BallManager/Canvas/Hook`) and on the balls in the ball rack (`ball1..ball10/OBJ_arc_all_120x90`), by shrinking them to nothing (the rack's script switches its own stats on every frame, so switching them off wouldn't stick). Looks only, everywhere.
- **Arsenal order** (menu, Arsenal): name A-Z or Z-A, or power, hook, length, RPM or condition, high to low or low to high. Applied every time the Arsenal builds its list, together with the search. Everywhere (it only orders the list).
- `tools/dev/ramps/make_ramps.py` (the layouts, their checks, `src/RampLayouts.h`); pinlab's `ramp` and `gutter` experiments; pin friction configurations by name (`stock_pf04`, `dt375_pf025`...).

### Changed
- **Pin physics study corrected, and the recommended pin friction with it.** The game's physics materials combine by **Multiply**, not Minimum: Unity's `PhysicsMaterialCombine` value 1 is Multiply (the game's metadata: Average 0, Multiply 1, Minimum 2, Maximum 3). The study and pinlab used Minimum. Rerun with each material's own mode (1,012 Bowlscore shots each, real pins 41.9-44.3 %): the game as shipped strikes **46.5 %** (not 25 %); 1.7.0-1.7.4's friction 0.25 at the game's physics rate gave **38.4 %**, fewer strikes than real pins; **0.40** gives 44.0 %, and **0.25 with the double physics rate** also 44.0 % (the double rate alone: 50.0 %). Entry angle makes little difference in any of them, and restitution does matter (not settable). So **Realistic pin physics now uses 0.40, or 0.25 with Double physics rate**, and follows that switch. If you had 0.25 (the old recommended value), you're moved to the recommended value; any other value you chose is kept. The menu's descriptions say what the model now shows. `PIN_PHYSICS_STUDY.md`, the charts and `Port/pin-physics` were redone (`Port/pin-physics/results/CORRECTION.md` lists old against new).
- `Port/`: the porting guide covers 1.7.5 (items 21-25: ball stats, Arsenal order, the mode button and its restart, loft, ramps & obstacles) and the corrected pin friction.
- The Arsenal search box's menu group is now "Arsenal" (search, order, hide ball stats).

### Fixed after the first 1.7.5 test build
- Hide ball stats didn't hide anything: the in-hand stats are under `BallManager/Canvas/Hook` (the script is on BallManager, so it looked for `Hook` one level too high), and the rack's `BallOnReturnerInfo.Update` switches its stats back on every frame.
- Ramps had grip (Unity's default material, 0.18 against the ball), so a spinning ball hooked hard as it climbed. They're oiled now (no friction): in the model a ball spinning 40 rad/s about its path came off 0.15-0.31 m to the side before, and dead straight now.
- A barstool layout ("Diagonal": four stools across the lane) and others ("Slalom", "Triangle", "Chicane", "Squeeze") couldn't be bowled around. The check now asks for a straight roll that misses every stool; those were redrawn ("Chicane" became "Offset pair", "Back row" became "Back gate").
- The LOFT slider sat over the game's blue tab on the left; it's on the right now, and hides as soon as a swipe starts instead of up to a quarter second later.

### Changed after the second 1.7.5 test build
- **Barstools redesigned** as Brunswick pin stools: four chrome legs in an X, a bowling pin as the post (a copy of the lane's own pin model, `PinsRender/PinsRender/candlepin_graphicsN/pin_graphics/polySurface60`, 1.15 x size, with the built-in Brunswick Max Crown picture; a chrome post if the pin can't be found), a chrome foot ring round the pin on four rods, and a round seat on the pin's head with royal-blue sides, white crowns and a grey top. Up to 22 pieces a stool, none with a collider.
- **A ball that hits a barstool bounces off it** instead of jumping into the gutter. Where the ball's path first comes within 0.24 m of the stool's middle (the legs' reach plus the ball), it's put at that point and its velocity is reflected off the contact (restitution 0.45, 15 % lost along the leg), most of its spin is taken off (so the hook can't bring it back), it keeps going down the lane (at least 35 % of its speed forward) toward the side the contact points to, fast enough to reach the gutter before the pins (worked out from where it is). It can bounce off a second stool. If a ball that hit a stool is somehow still on the lane 1.2 m before the head pin, it's put in the gutter then. The shot still scores 0. A model of the bounce over 2,106 hits (6 stool spots, the whole leg width, 5-9 m/s, -3 to 3 degrees) put every ball in a gutter before that point.
- **Real-life oil is automatic**, and its switch is gone: the game's own patterns (Taj Mahal, Big Ben...) are played as the game draws them, the same as online; your custom patterns always use the real-life drawing.
- **A ball riding off the side of a ramp counts** as over it: the ball's centre can be just past the ramp's edge (up to 10 cm) while the ball sits on the edge, lifted off the lane, and that scored 0 before.
- The menu's descriptions say what each setting does, without notes about earlier versions (Realistic pin physics, Invisible oil, Fix oil display side), and Hide ball stats lists what it hides.

### Changed after the third 1.7.5 test build
- **Replays show the lane each shot was bowled on.** A new rack gets its layout as soon as the pins are reset, so a replay showed the next rack's ramps or stools (and a sliding ramp didn't slide). Every shot bowled in the mode now keeps a snapshot of its layout (the last 24 shots), keyed by the game's own recording: the replay's frame and throw numbers and where the ball crossed the foul line and its breakpoint, compared across the lane only since a saved replay may keep fewer frames (`ReplayManager.get_Data`, `ReplayData.get_FrameIndex` / `get_ThrowIndex`, `GetBallPositionAfterFoulFrame`, `GetBallPositionAtBreakpointFrame`, read from `RunPsycsTest.replayManager` after the throw). In the replayer, the playing `ReplayManager` (`ReplayerInterfaceManager.replayManagers[curRecordId]`) is asked the same, and the matching layout goes on the lane; a replay with no matching snapshot (bowled before this build, or not in the mode) shows a clear lane. A sliding ramp follows the ball: its position was sampled every 20 cm the ball travelled, and the replay puts it where it was when the ball was at the same spot. The rack's own layout comes back when the replayer closes. Copy debug info's `1.7.5:` line has a `replays:` part.
- **Barstool, closer to the Brunswick stool:** the seat's grey top has the Brunswick logo (cut from the pin library's Brunswick Max Crown picture, words in white and the B in royal blue) and three ball holes, and reads upright from the approach (Unity's cylinder maps its top as u = 0.5 - x, v = 0.5 - z, read from the game's built-in cylinder mesh); the foot ring is round (28 tubes instead of 10) and 5 cm lower, held by four struts from the foot of the pin out and up to the ring (instead of upright rods from the legs); the base is a flat X (2.5 cm drop instead of 6) on a lower hub, so the pin stands 3.5 cm lower. Up to 40 pieces a stool. The bounce reach is 0.245 m (the ring is lower now).

### Changed after the fourth 1.7.5 test build
- **Gates** (new obstacle, 14 layouts): one or two striped barriers on one line across the lane, as in Wii bowling, from 4 to 15.5 m. Two gates leave at least 0.40 m between them (the ball is 0.216 m), and every layout leaves an opening that wide a ball can roll straight through within 0.36 m of the lane's centre (`make_ramps.py` checks it). A gate is a red-and-white striped panel (20 cm tall, 4.5 cm off the lane) on two chrome posts with feet; one at the lane's edge stops 2.7 cm short of it. No colliders: a ball that reaches a panel (not flying over it) is put against its face, bounces back a little and runs along it, spin mostly gone, toward the nearer gutter, then goes down the gutter (at 60 % of its speed, at least 3 m/s). The shot scores 0. The picture on the panel reads upright from the approach (Unity's cube maps its +z face u = 0.5 - x, v = 0.5 + y, read from the game's built-in cube).
- **Pick the obstacles**: Ramps, Barstools and Gates switches under Ramps & obstacles (menu, Game modes), all on by default; at least one stays on. Each rack picks one kind among those on, in proportion to their number of layouts (28, 14, 14); the 10th frame's sliding ramp only comes up with Ramps on. Copy debug info shows `gates hit` and the kinds on.
- **The barstool's pin is turned half round**, so its Brunswick side faces the bowler (the USBC side faced forward).

### Changed after the fifth 1.7.5 test build
- **Barstools: at most 2 a lane, none closer than 13.5 m to the foul line** (4.76 m before the head pin), and gates no closer than 14 m. A layout of four stools on a diagonal ended with one 2 m before the head pin and left no way to hit it. `make_ramps.py` now also checks every barstool and gate layout for a way to the head pin: straight from the foul line to a breakpoint (6 to 15 m), then straight to within 10 cm of the head pin's middle, each leg and the turn at most 6 degrees, missing every stool by 5 cm (3 cm clear of a gate's opening). The stool layouts with 3 or 4 stools were redrawn with 2 ("Slalom", "Right pair", "Left pair", "Diagonal", "Cross-over" for "Triangle"), and the late ones moved up ("Back gate" 13 m, "Late stool" 13 m, "Offset pair" 12.5 m; the gates "Late keyhole" 13.5 m, "Pocket door" 14 m).
- **Backup ball** (Practice fun in the menu, and a BACKUP button under the LOFT slider's STATS button): the ball spins the other way while you throw with the same hand. Once per throw, as soon as the released ball spins (within a third of a second), its angular velocity is mirrored across the lane's line, (x, y, z) -> (x, -y, -z): the forward roll stays, the side roll and the spin turn round, so it hooks the other way. Speed, line and RPM stay as thrown. Copy debug info's `1.7.5:` line shows the last spin it mirrored.
- **Swipe in from the right** (Practice fun, under Loft slider on screen): the LOFT panel stays tucked away at the right edge, with a small grip where it hides (24 points wide, as tall as the panel, so the pin rack and ball rack aren't covered). Swipe in from the edge, or tap the grip, to bring it out; swipe it back to the right to put it away. It also goes away when you throw, and comes back tucked for the next ball. The grip takes its own touches, so the game doesn't see that swipe.
- The menu's Loft slider on screen description says what the STATS button is (the same as Hide ball stats: the style name and the arcs on your ball and the rack).

### Changed after the sixth 1.7.5 test build
- **The barstool's pin faces the bowler with its Brunswick logo, every time.** Its turn was copied from the head pin, and BowlingPlus sets the lane's pins at random turns, so the logo pointed anywhere (half-turning that in the fifth build didn't help). The pin is now turned on its own: the mesh (`polySurface60`, 0.38 m along its own y, centred) wears the logo toward its own -z (found by running a picture that encodes the wrap's position through the app's wrap-to-layout converter and reading it back at the mesh's UVs: the Brunswick side at -z, USBC at +z), so it gets a half turn about (0, 1, 1)/sqrt(2): y up, -z to the bowler.
- **Putting the LOFT panel away is easier** ("Swipe in from the right"): a » button at the top of the panel puts it away, and dragging it to the right now moves it with your finger and lets go past 36 points (or a quick flick). A drag only counts when it starts sideways, so the slider's up-and-down drags stay the slider's, and a slider move or button press the drag started on is undone (the loft goes back to what it was). On Android the slider no longer blocks the panel from seeing the drag.

### Not tested on a device when this was written
The pin's new turn and the panel's » button and drag are new in this build. The barstool limits, backup ball and the swipe-in LOFT panel came in the sixth. Gates, the obstacle switches and the turned pin came in the fifth build. Three test builds were played: the mode button, ramps and stools on the lane, the LOFT slider and the pin barstool were seen working (the third build's stool on the lane, from a screenshot). Not yet on a device: the replay snapshots, the stool's new seat, ring, struts and base, the bounce off a stool, the ramp edge rule and automatic real-life oil. Checked without a device: both platforms compile (iOS with Theos and the iPhoneOS 16.5 SDK, Android with the offline build and the host check); the shared native blocks are identical on both platforms; the pin simulation passes all 41 checks; the ramp layouts pass the PhysX model, and a ball put in the gutter stays there without knocking pins; the Unity calls the ramps use (`CreatePrimitive`, `AddComponent`, `set_layer`, `set_material`, `BoxCollider.set_size`, `Rigidbody.set_position`...) are registered in both libunity.so and UnityFramework; the APK is signed with the BowlingPlus key and the IPA has the 120 Hz key.

## [1.7.4] - 2026-10-10

(1.7.3 was a test build and isn't part of the releases: its error-reporter stop, DNS warm-up and startup timeline were left out.)

### Added
- **Real-life oil can be turned off** (Oil, on by default). The game's own patterns (Big Ben, Statue of Liberty...) are drawn differently in online play, where the game's own engine draws them, so practicing on the Kegel-accurate drawing can throw off your game. Off: Practice uses the game's own drawing of its patterns, the same oil as online. Your custom patterns always use the real-life drawing. Turning it off during a game puts the game's patterns back right away (a custom pattern on the lane goes back on once you're holding the ball or at the ball return).

### Changed
- `android/tools/patch_apk.py` no longer prints signing passwords when it echoes the `apksigner` command (`pass:****`).
- `tools/dev/pinlab/build_physx.sh` exports the PhysX CMake paths as environment variables (CMake reads them from the environment; the build failed without them).
- **`Port/`**: a folder for the game's team: native (Unity) instructions for each feature, Practice gating, the IPv6 loading fix, startup and connection (with timings and findings from an iPhone 17 Pro log), and the pin physics study with a rerun of the Bowlscore grid.

### Removed
- The stray `CHANGES.txt` at the repo root.

### Not tested on a device when this was written
The switch. Checked without a device: both platforms compile (iOS with Theos and the iPhoneOS 16.5 SDK, Android with the offline build); the changed oil code is identical on both platforms; the pin simulation passes all 41 checks; the APK is signed with the BowlingPlus key and the IPA has the 120 Hz key.

## [1.7.2] - 2026-10-07

### Added
- **Game modes** (new menu category, Practice):
  - **Invisible oil** moved here from the Oil category.
  - **9-pin no-tap**: 9 or more on a full rack counts as a strike. The game counts the pins 1.5 s after they all settle (`RunPsycsTest.end`, `_curTimeout`); when the first ball leaves exactly one pin standing, BowlingPlus pushes it back toward the pit right as they settle, so the game counts 10 and scores its own strike and moves on (no score editing). If it somehow stays up, it's put under the deck (where the game keeps down pins) 0.4 s before the count. Logged with which pin went over; Copy debug info has a `9-pin no-tap:` line.

### Fixed
- **Replays of double-rate throws played at half speed.** A replay plays one recorded frame per physics step (`ReplayManager.FixedUpdateCall`), and BowlingPlus put the normal rate back on the replay screen (its Practice check excluded the replayer). A replay now runs at the rate its throw was recorded at. The pin friction also stays on through replays (it was being removed and put back around every replay).
- **Invisible oil: the oil flashed on the lane for a moment after picking a ball.** The game's ball selection redraws the oil and shows it, and BowlingPlus hid it a frame later. Now, while invisible oil is on, the game's own "show oil pattern" setting is 0 in memory only (`GameSettings.SetSetting`, not saved), so the game never shows it; turning invisible oil off restores and saves it (`GameParams.SetSetting`, as the game's menu does). The original is kept in BowlingPlus's settings in case the app is closed mid-game.

### Not tested on a device when this was written
All three. Checked without a device: both platforms compile; the shared native blocks are identical on both platforms; the pin simulation (41 checks) and the engine-lookup check pass; the game's code paths were read in the Android binary (endThrought timing, the settings dictionary, the replay's per-step playback).

## [1.7.1] - 2026-10-07

### Added
- **Double physics rate (experimental)** in Pin physics (Practice, with Realistic pin physics): the game's physics runs every 3.75 ms instead of 7.5. Unity doesn't let apps change this (the setter is stripped from the engine itself), so BowlingPlus changes the engine's own fixed-step setting in memory: found through the engine's surviving step getter, written only after checking the values are laid out exactly as read from both builds, and read back through the game's own getter. During every throw it checks the ball moves at its real speed; if physics ever runs fast or slow (twice in a row), it puts the engine back and stays off until restart. In the PhysX model (1,012 Bowlscore shots each): 37.5 % -> 40.5 % strikes (real pins 42-44 %), pocket throws 37 % -> 46 %, entry angle matters more (33 % at 0-3 degrees, 44 % at 6-10), and the 10 pin stays the most common single-pin leave. Friction stays 0.25: higher friction with the double rate made the 5 pin the most common leave.
- First-ball counts get a third group, **Realistic + double rate**; Copy debug info gets a `physics rate:` line (the step, why it's on or off, and the speed checks, with the normal-rate check as a baseline).
- **Android signing key.** The APK is now signed with BowlingPlus's own key (SHA-256 `8E:B1:67:00:A8:33:D9:60:CE:F7:10:D1:80:08:29:BC:59:B8:98:20:A5:EC:5A:35:24:7F:AA:80:FF:BB:8A:59`), so future versions install over it without uninstalling. Installing this one over an older BowlingPlus APK still needs one last uninstall (the old ones used throwaway keys).
- `tools/dev/physrate/check.py`: checks the engine lookup against the game's libunity.so and UnityFramework.

### Fixed
- **Pattern and pin libraries:** rows didn't line up (the radio dot stretched in short rows, pushing the thumbnail right, and was squeezed into a "(" in long ones). The dot, thumbnail and menu button now keep their size and only the text column grows or wraps (iOS); Android's dot gets the same fixed column.

### Not tested on a device when this was written
The double rate, the row layout and the signed APK. Checked without a device: both platforms compile; the shared native blocks are identical on both platforms; the engine lookup finds the TimeManager getter in both real binaries and refuses a lookalike (`tools/dev/physrate`); the pin simulation passes all 41 checks; the APK verifies with the new key.

## [1.7.0] - 2026-10-07

### Added
- **Pin physics** (new menu category, Practice only):
  - **Realistic pin physics**: every pin on the lane gets friction 0.25 (sliding and starting) instead of the game's 0.5 / 0.3, and the ball uses continuous collision. Turning it on sets the recommended values; off, outside Practice or on a new scene, the pins get their own values back.
  - **Pin friction** slider, 0.10 to 0.50 (Reset = 0.25).
  - **Counts**: first balls from a full rack with it on and with it off (strikes, strike %, average pins), shown under the switch and in Copy debug info (`pin physics:` line, with the most common single-pin leave). Every first and second ball is logged with what it left, so you can compare by feel and by numbers.
- **`PIN_PHYSICS_STUDY.md`** and **`tools/dev/pinlab`**: the game's pin physics rebuilt on PhysX 4.1 (the engine Unity 6 embeds) with the game's own pins, materials, lane, rack and settings, checked against the US Bowling Congress's Bowlscore tests of real pins. In that model the game strikes 25 % of the time on Bowlscore's grid where real pins strike 42-44 %, and entry angle makes no difference; with pin friction 0.25 it strikes 37 %, entry angle matters again (31 % at 0-3 degrees, 40 % at 6-10), and the 10 pin is the most common single-pin leave in pocket throws. Restitution barely matters (as USBC found), and the coarse physics step, larger contact offsets or more solver iterations aren't reachable or don't help.

### Removed
- **"Pin physics fix"**: it changed the `PinHolder` pins, which never move; the lane's pins are the scene's kegels, and the game rebuilds their Rigidbodies at every rack anyway. It never reached a pin you bowl at.
- **"Improve spinning pin collision (experimental)"**: speculative collisions give spinning and head-first pins huge spurious impulses in the model (speed errors up to 20x).

### Changed
- The ball's continuous collision now follows "Realistic pin physics" (or a speed boost, as before) instead of the old pin fix.
- `VERIFIED_NOTES.md`: section 5 corrected (the 7 rad/s spin cap and "project defaults" were about the PinHolder pins), new section 5f with the lane pins' real setup, what the engine still lets BowlingPlus change, and the study's results.

### Not tested on a device when this was written
All of it. Checked without a device: both platforms compile; the shared native blocks are identical on both platforms; the pin simulation passes all 41 checks, including four new ones for the first-ball counts (a first ball with pins left, a spare, a strike, a gutter ball); the settings' effect was measured in the PhysX 4.1 model, not in the game.

## [1.6.9] - 2026-10-07

### Added
- **Alley background.** "Alley background" in the menu (Pins & display) puts your own picture behind the lanes instead of the room's (Orange Tenpin Bowl and the others), from Photos or Files. Choose how it fits the wall: **Fill** (covers it, cutting the edges off), **Fit** (all of it, on a soft, darker blur of itself instead of black bars), **Stretch** or **Tile**. The room's name is hidden while it's on; **Show the alley name** keeps it. Read from the game's scene: the background is three panels side by side on a world-space canvas (2820 x 850), plus a copy for the floor reflection; BowlingPlus puts a third of your picture on each as the panel's override sprite, so the game's own picture is untouched underneath and comes straight back when you turn it off. Everywhere (looks only).

### Fixed
- **Pin library, "Off": the preview showed the plain white pin with red stripes even when the game's own pins are something else (Gold...).** It now shows the game's current pins. Their pictures are compressed and not readable, and this build of the game has no `Graphics.Blit`, so BowlingPlus draws the picture into a small render texture itself (GL immediate mode) and reads it back. If that fails it still shows the plain pin (Copy debug info says why).
- **The sweeper's banner still had both ends cut off (the B and the O).** Measured from the device screenshots: the banner already spans the whole bar, but both ends were hidden by the same straight lines in 1.6.7 and 1.6.8, although 1.6.8 had moved it. Nothing in the scene explains it (no mask, clip material, camera viewport, other mesh or animation), and the bar is drawn before the banner, so it can only hide it through the depth test. So while the sweeper is down in front of the pins (the banner at 0.10 m above the lane; raised it's at 0.77 m), the banner draws without the depth test (a copy of the UI material with `unity_GUIZTestMode` = Always). Raised, it goes back to the game's own material.

### Changed
- **The built-in pin is now called "Brunswick Max Crown"** (it was "Brunswick Crown Max").
- **Copy debug info** adds an `alley background:` line (on, picture size, panels and title canvases found, applied, fails, and how reading the game's pin picture went).

### Not tested on a device when this was written
All of it. Checked without a device: both platforms compile (iOS with Theos, Android Java against API 35, native with clang 18 and on the host); the two shared native blocks are byte-identical on both platforms; the 37-check simulation and the pin-hook checks still pass; the engine methods used were checked against the game's code (all present: `RenderTexture(int, int, int, RenderTextureFormat)`, `GL` immediate mode, `Material.SetPass`, `Texture2D.ReadPixels`, `ImageConversion.EncodeToPNG`, `Sprite.Create`, `Image.overrideSprite`, `Material(Material)`, `Material.SetInt`); the banner heights were read from the sweeper's clips. Not checked anywhere: that GL drawing outside Unity's own rendering produces the pin picture on these phones, and that the banner's depth test is really what hides its ends.

## [1.6.8] - 2026-10-06

### Added
- **Pin library.** "Custom pins" in the menu now opens a library, like Custom oil: **Off** (the game's own pins), the **BowlingPlus collection** (Brunswick Crown Max, built in) and **My pins** (as many of your own pictures as you like, from Photos or Files; rename, share or delete them with the ⋯ button). Tap one to see it, then **Use this pin**. The switch still turns custom pins on and off and remembers the last one. The picture you already had becomes "My pin".
- **3D preview.** The pin you tap turns at the top of the library (drag it to turn it yourself). It's the game's own pin mesh with the exact picture the game will get, drawn by a small renderer shared by iOS and Android (`src/PinPreview.h`), so it matches the lane.
- **Brunswick Crown Max** (`pins/BrunswickCrownMax.png`, 4096 x 2048 wrap) is built in and converted the first time it's needed. More can be added with `tools/dev/make_pin_presets.py`.

### Fixed
- **The sweeper's blue "BELMO" banner going black at the back of the lane, and its ends cut off.** Read from the game's scene: the banner is a world-space canvas with layers at different depths, sitting recessed inside the sweeper bar, a hollow frame with a dark back panel that bends during the sweep (two bones). On a device the bar covered both ends of the banner (B and O cut by straight lines, letters and blue alike), and at the back of the lane the back panel covered the whole blue layer while the letters, a little further forward, stayed. BowlingPlus now moves the banner (and the head-to-head timer bar) in front of every part of the bar and sizes it to the bar's window. Everywhere (looks only).

### Changed
- **Copy debug info** adds `sweeper banner: found= moved= fails=` to the `pin turns:` line.
- **`HANDOFF.md` removed** from the source.

### Not tested on a device when this was written
All of it. Checked without a device: both platforms compile (iOS with Theos, Android Java against API 35 and native with clang 18); the preview renderer was run on the host with the app's own conversion code (Crown Max and a text test sheet: text reads correctly, seams meet, 15 ms a frame at 540 x 900 on one core); the banner's new position was checked against the sweeper mesh posed through its animation and rendered from three viewpoints. Whether the banner fix covers everything seen on the device can only be told there: the cause of the cut-off ends isn't fully reproduced by the mesh model, so the fix puts the banner in front of all of it.

## [1.6.7] - 2026-10-06

### Fixed
- **The pinsetter turned every pin to the same face when it lifted the standing pins for your second ball (seen on a device with 1.6.6; the pins were back to their own turns once racked).** The pinsetter doesn't carry the real pins: `PinSetterManager.Update` hides their visible models and shows its own pin models (`InventaryData.pinseterKegelRenderer`), which hang from the animated pinsetter joints with one fixed orientation, and it copies them onto the pin-deck models every frame. Read from the game's scene and its animation clips: at the pick-up and at the placing pose every one of those models stands upright, turned -3.544 degrees, and only the joints are animated. So BowlingPlus now gives each model an extra twist about its own long axis (turn + 3.544 degrees) while it's hidden, and the pinsetter shows each pin with the turn it really has.
- **Setting a new rack showed the same mismatch the other way round:** the pinsetter lowered unturned pins and the real pins then appeared with new turns. Pins that fell now get their next turn decided in advance (a random turn of BowlingPlus's own; the game's random draw still happens and is set aside), so the pinsetter already carries each pin with the turn it will get.
- **The pinsetter's reflection** (an upside-down copy of the machine, `PinSetterManager.mirrorOnPinsetter`) gets the matching twist (3.544 degrees - turn).

### Changed
- **Copy debug info, `pin turns:`** adds `pinsetter: found= mirrors= sets= busy= fails=` (`found=1 mirrors=1` once the models are reached; `busy` counts times a model was being shown and was left alone).
- **`tools/dev/pinsim`** now also simulates the pinsetter with the real model rotations and joint poses from the game's scene and clips, and checks what you'd see: every lifted or lowered pin (and its reflection) faces exactly like the real pin standing there afterwards (worst seen: 0.001 degrees; 176 degrees with the fix switched off). 33 checks.

### Not tested on a device when this was written
All of it. Checked without a device: the model rotations, joint poses and twist constants come from the game's scene and clips (UnityPy, with Il2CppDumper's DummyDlls for the stripped type trees); the simulation passes all 33 checks and fails 7 with the pinsetter fix switched off; iOS and Android build.

## [1.6.6] - 2026-10-06

### Fixed
- **Pins turned to a new angle every time you picked up a ball (or switched balls) without throwing.** Read straight from the game's code this time (iOS and Android, 1.907): the pins on the lane are `InventaryData.kegels`, and `RunPsycsTest.UpdatePinPositions` gives every one of them a new random turn, `Random.Range(0, 16)` x 22.5 degrees about the vertical axis, each time it racks. It racks after every throw and on every ball pickup or switch (`ChangeBall`), with the same pins standing. 1.6.2 to 1.6.5 all let that happen and then tried to turn the pins back afterwards, so the new turn could always show for at least the frame it was racked in, and 1.6.2 to 1.6.5 also measured the turn about the wrong axis (the game turns pins about world Z, its up axis).
  - **How it's fixed now:** the game's `Random.Range(int, int)` doesn't call the engine directly. It reads the engine's random function from a pointer in the game's data and jumps to it with the caller's return address intact. BowlingPlus points that pointer at its own function, which always draws the game's random number as usual and, only when the call comes from that one spot in `UpdatePinPositions`, hands back the pin's kept turn instead. It happens inside the rack, before the game sets the rotation, so a kept turn is never drawn differently, not even for one frame. No game code is changed (a data pointer is all a non-jailbroken iPhone allows), and the pointer and call site are found by reading the game's code at startup, not from hard-coded addresses.
  - **When a pin gets a new turn:** a pin keeps its turn as long as it stands. It gets a new random turn (the game's own draw) when it comes back after being knocked over or after being off the lane. So pickups, ball switches, the rack for your second ball and spare-mode racks never turn a standing pin; strikes and the pins you knocked down come back with fresh turns. Practice only (its replays included); online and in the tutorial the game's own turns are used, and remembered so nothing jumps when you come back to Practice.

### Removed
- **iOS: the second, full-rate timer (1.6.5)** that existed only to put pin turns back quickly. Nothing needs to react within a frame any more. (It also used `@available`, which the Linux iOS toolchain can't link.)
- **The old pin-turn watcher** (polling every pin's rotation every frame on both platforms).

### Changed
- **Copy debug info, `pin turns:`** now shows the new mechanism: `hook=in place sites=1` (found and installed; anything else says why not), `keep=1` in Practice, the kegel count, and counters: `racks`, `kept` (standing pins that kept their turn), `new` (fresh turns), `knocked` (pins that got a fresh turn because they had fallen), `offLane`, `other` (Random.Range(0, 16) calls from anywhere else, left alone), and `maxStandLean` (how far a kept pin leaned when racked).
- **`tools/dev/pinsim`** rewritten for the new mechanism (25 checks, against a fake lane that racks exactly like the decoded `UpdatePinPositions`); **`tools/dev/pinhook/`** runs the shipped decoders against the real game binaries and runs the game's own `Random.Range` machine code in an ARM64 emulator; **`tools/dev/android_offline_build.sh`** builds the APK without Google's or Maven's servers (toolchain pieces from GitHub and Ubuntu).

### Found (no change in behavior)
- **The other lane is switched off in the game's own code.** `RoadChanger.shiftToLaneNumber(int i)` never reads `i` (checked in both binaries): it always moves to lane `laneNum > 1 ? laneNum : 1`, which is lane 1 here, and does nothing if you're already there. So 1.6.4's "Bowl on the other lane" calls did nothing at all; the "moved back" count was BowlingPlus misreading a no-op. Making the other lane playable would mean doing that function's work from BowlingPlus (and redoing it each time the game calls it). Details in `VERIFIED_NOTES.md`.

### Not tested on a device when this was written
All of it. Checked without a device: the game's own `Random.Range` code from both binaries, run in an ARM64 emulator, reaches BowlingPlus's function with the `UpdatePinPositions` return address and the right arguments; the shipped decoders, run against both real game binaries, find the right pointer and exactly one call site; the shared pin code passes all 25 checks of the lane simulation (and 15 of them fail with the fix switched off); iOS builds with Theos (Linux toolchain, iOS 16.5 SDK) and Android builds with an NDK r29 sysroot and clang 18; in both compiled builds the function saves its return address before anything else.

## [1.6.5] - 2026-10-06

### Fixed
- **Pins still visibly turned when you picked up a ball.** 1.6.4 found the right pins and put their turns back (Copy debug info: `kept=66`), but on iOS it only looked 20 times a second (every 3rd tick of BowlingPlus's 60-per-second timer), so a re-racked pin showed its new turn for up to 50 ms, 6 frames at 120 FPS: a visible twitch. It now runs on its own timer at the screen's full rate (a second display link on iOS; on Android it already ran with every frame), so a new turn can show for at most the one frame it was racked in. It also follows the kegels' models (`kegels_renderers_h` / `_l`) in case those ever don't move with the pins, and skips the PinHolder pins when the game says it uses the kegels (`UsePinHolder=0`).
  - Why not stop the turn from happening at all: the pinsetter takes it from Unity's random numbers, and this game has no way left to fix them (`Random.InitState` and `Random.state` are stripped from both the game code and the engine).

### Removed
- **"Bowl on the other lane (experimental)"** (added in 1.6.4). The game moved you straight back every time (5 of 5 tries) and, as a screenshot showed, the other lane has no pins, oil or lights in Practice: the game doesn't set it up there. Making it playable needs the game's own code read (what turns that lane on, and what moves you back), which needs a disassembler. The code is kept, switched off; a saved "on" from 1.6.4 does nothing.

### Changed
- **Copy debug info, `pin turns:`** now shows `checks/s` (how often the pin check runs: should be your screen's rate), `usePinHolder`, and the kegel models (`models=`).

### Not tested on a device when this was written
The pin change. It was run against the simulated lane (all 12 checks pass, at 120 checks a second); Android compiles and links.

## [1.6.4] - 2026-10-06

### Fixed
- **Pins still turned every time you picked up a ball.** 1.6.2 and 1.6.3 watched the wrong pins. The game has two pin systems, `PinHolder` and the older `InventaryData.kegels` (it picks one with `InventaryData.UsePinHolder`), and on this game the PinHolder pins are a set that never moves: Copy debug info showed them with no turn on any pickup. The pins on the lane are the kegels, and those are now watched too (watching both is harmless: a pin that never turned has nothing to put back). A simulation of exactly that (kegels on the lane, PinHolder pins still) reproduced the 1.6.3 debug line character for character; the new code passes all 12 checks there, including repeated pickups and pickups before a spare shot.
- **Picking up a ball counted as a throw** (Copy debug info: `ball=3` with no throws), because the game passes through its "throwing" location when you pick one up. A throw now means the ball was actually launched (moving faster than 1 m/s), the same test the speed boost uses.

### Added
- **Bowl on the other lane (experimental)**, in Practice fun. The game still has two lanes: dragging your shoes at the ball rack moves you over, but it snaps back when you let go. With this on, BowlingPlus asks the game to move you (its own `RoadChanger.shiftToLaneNumber`) while you're at the ball rack; turn it off to go back. If the game keeps moving you back, BowlingPlus stops after 5 tries and Copy debug info says `GAVE UP`. How the other lane plays (its oil and pins) isn't checked yet: try it and send Copy debug info.

### Changed
- **Copy debug info:** `pin turns:` now lists both pin sets (`holderPins`, `kegels` and the kegels' type), real throws, and which set turned between checks. `lanes:` adds `UsePinHolder` and the other-lane state (`home`, `now`, `tries`, `reverts`).

### Not tested on a device when this was written
All of it. The pin-turn and lane code are identical on iOS and Android; both were run against simulated games (the lane one also with a game that keeps snapping back), and Android compiles and links.

## [1.6.3] - 2026-10-06

### Fixed
- **Pins still turned every time you picked up a ball** (1.6.2's fix never kicked in: Copy debug info showed `kept=0 knocked=0` after 4 throws). Two reasons, both reproduced in a simulation that then gave the same numbers:
  - **It only accepted a pin leaning less than 1 degree from its saved pose.** A pin at rest on the deck leans a little, and a fresh rack stands it exactly upright, so the difference was over 1 degree and nothing was put back. Now up to 6 degrees counts as standing (15+ is knocked), and only the turn is undone: the pin keeps whatever lean it has, so this can't move it in any other way.
  - **Saved turns were thrown away about once a second.** They were kept by pin-holder slot, and the holders were looked up again every 120 frames (1 s at 120 FPS) in whatever order Unity returned them, which also hid every pin that fell during a throw. They're now kept per pin.
- **Practice could still be reached before the oil, colors and ball fixes.** 1.6.2 started 1.5 s after the game's main menu came up; now it starts the moment it's up (the main menu is when loading is finished, and it's the first screen Practice can be reached from). The plain 4 s wait is only used if the main menu can't be seen.

### Changed
- **Copy debug info:** a `pin turns:` line (pin holders, pins read, read failures, turns put back, new frames, the biggest lean seen during a throw, and how often a pin's physics body or its visible model turned between checks), so if pins ever turn again it shows where. The `lanes:` line now reads static fields from the right place (1.6.2 showed `currentLane=475208576`, which was the object's header), lists `shiftBy`, and checks that `shiftToLaneNumber` takes a whole number.

### Not tested on a device when this was written
All of it. The pin-turn code (identical on iOS and Android) was run against a simulated lane with settling pins and pin holders returned in a different order every time; the old code gave your device's numbers there, the new code passes all 9 checks. Android compiles and links.

## [1.6.2] - 2026-10-06

### Fixed
- **Pins turned to a new random angle every time you picked up a ball** (easy to see with your own pin image). The game's pinsetter gives each pin a random turn whenever it racks, and the game racks again for things that aren't a new frame: picking up or switching a ball, a spare-mode pick. BowlingPlus now remembers each pin's turn when a frame is racked and puts it back on every re-rack until the next frame. A new frame is a full rack after the frame's 2nd ball or after a pin went down (a strike); a full rack after a 1st-ball miss is the same frame, and pins left standing for the 2nd ball keep their turns too. Practice only; only standing pins in their spot are touched, never during a throw or replay. (Pins are round, so their turn doesn't change how they play.)
- **A thin line of oil, in the oil color, at the very back of the lane behind the pins.** The oil mirror fix needs the oil picture to wrap across the lane, and this game only has Unity's one wrap setting for both directions (the across-only and along-only setters are stripped from it), so the far end of the lane also wrapped around to the heavy oil at the foul line for the last half row. The picture is now stretched a hair along the lane (0.25% for the game's 240-row maps, the drawing ending about an inch early at 40 ft) so the far end stops inside the last row. Looks only: the oil you bowl on is unchanged.
- **Right after the game started you could reach Practice before the Match Up ball fix, the oil color and custom oil were on.** BowlingPlus waited a fixed 4 s after the lane appeared before doing anything. It now starts 1.5 s after the game's main menu is up (its startup is done then), and keeps the 4 s wait only if it can't see the main menu. Copy log shows when it settled.

### Added
- **Copy debug info: a `lanes:` line.** The game still has its two-lane system (bowling on the lane to your right by dragging your shoes): `RoadChanger` (current lane, number of lanes, a one-lane switch, how far the lanes are apart, and a "move to lane N" function), the shoe-drag gesture `SwitchLaneDrag`, and a `CHANGE_LANE` game setting. This line reports what the game has live, with each value's real type, so lane switching (and alternating lanes with their own oil) can be built on facts. It changes nothing. The same line also shows the pin-turn and oil-edge fixes at work.

### Not tested on a device when this was written
All of it. The pin-turn logic was run against a simulated lane in 9 scenarios (pickups, a gutter 1st ball, strikes, spares, pins left for the 2nd ball, online), the oil-edge margin was checked against how the GPU picks rows for 60 to 480-row maps, and the Android build compiles and links. iOS can't be compiled where this was written; it was checked for the declaration-order mistake that broke the 1.6.1 iOS build.

## [1.6.1] - 2026-10-05

Android fixes, and the iOS build fix.

### Fixed (iOS)
- **The iOS build failed** (`src/MenuButton.mm`: "use of undeclared identifier 'BFMenuButtonClampedCenter'" and "'BFMenuButtonSavePosition'"). The on-screen menu button's touch code called two helpers defined further down the file; Objective-C++ needs a function declared before its first use. They are declared at the top now. This had broken every iOS build since the button and Backup were added after 1.6.0, so **the iOS on-screen menu button and Back up my data appear for the first time in this version.**
- **The iOS menu button could end up invisible.** It went into whichever window was "key" at startup, and every launch the game shows its privacy page, which BowlingPlus hides by making the SDK's own window invisible; a button put there was invisible too, and gone once that window closed (until a shake opened and closed the menu). It now lives in the game's own window (the same one the privacy code treats as the game), looks again whenever the app comes to the front, and only comes to the front when it is added, so a panel opened over it (the oil library) stays on top.

### Fixed (Android)
- **The Android build failed to compile.** `BP.java` called `FbLogin.inspectIntent`, which didn't exist. It does now: it logs what Facebook's browser login sends back (that a token arrived, or Facebook's own error text such as "Invalid key hash"; the token itself is never logged), once per redirect, and can't throw out of a lifecycle callback.
- **The menu scrolled at a crawl.** While any BowlingPlus panel is open the lane behind it isn't being played, but the game kept drawing it at 60 or 120 FPS, which took the GPU the panel's scrolling needs. The game is now capped to its own 30 FPS menu rate while a panel is open and put back to what it was (or 120 if 120 FPS mode is on) the moment the last one closes. Also: the menu had two scroll containers inside each other (the inner one never scrolled but sat in every touch), and its twice-a-second refresh re-set labels whose text hadn't changed, each of which can re-measure the whole menu. Both are gone. "Copy debug info" has a new `panelCap=` value on the `fps:` line (the rate the game goes back to, or -1 when not capped).
- **The Custom oil library and the pin picker were pushed against the left edge.** Cards that gave only a vertical position got no horizontal one; every card is now centered.
- **The footer's first line (logo, BowlingPlus, Donate) sat at the left** while "Check for updates" and the version were centered. All centered now.
- **The on-screen menu button drew on top of panels** (it covered the "Custom oil" title). It now steps aside while any panel is open.
- **"On-screen menu button" and "Browser Facebook login" didn't stick.** The native side didn't know either setting, so they weren't saved and the menu's refresh reset them (the button switched itself back off). Both are saved now.
- **Screen freezes.** The UI no longer waits on the game for: every step of the oil-color slider and the pin/spare/arsenal/skip commands, the pattern editor's preview, "Start from" list and first load, Copy debug info / Copy log, and reading a picked photo or file. A late "Start from" answer can't overwrite steps you've already edited.
- **Settings file rewritten on every slider step.** It is written once, 300 ms after you stop.
- **Privacy page.** It could hide the whole game when shown over it (the hide climbed past the screen's content frame); it now stops there and never touches Unity's own view, and only MRGS's own page is hidden on sight (other web views stay visible until confirmed). First time, it is remembered only if you pressed Sign up; closing the page any other way is logged and it shows again.
- **Memory protection after the DNS patch** is put back exactly as it was instead of always read-only.
- **Crash guards:** every activity lifecycle callback is wrapped; the start-up code can't run twice; each JNI method lookup checks for an exception before the next call.
- **Kegel PDF import** deleted its temporary copy only when it worked; it now always does. **Backup** keeps only the newest earlier zip instead of piling up 40 MB files.
- **"Check for updates"** said it couldn't reach GitHub when the repo simply has no release yet; it now says so.

### Changed
- **The iOS workflow can build the patched IPA** (`BowlingPlus-<version>.ipa`) when it has a link to the game IPA (secret `GAME_IPA_URL`, or the `ipa_url` box), using `tools/inject_ipa.py`, and checks the result has the 120 Hz setting. Only the patched IPA can run above 60 Hz: the game's Info.plist sets `CADisableMinimumFrameDurationOnPhone` to NO, and injecting the dylib with Sideloadly's own option (or installing the .deb) leaves it that way, so 120 FPS mode then runs at 60 (`plist120=0` in Copy debug info). The README's Sideloadly inject option now says so.
- The Backup card now warns that the file contains a logged-in Facebook session and should be kept private.
- The Android README's Facebook section matches the code: the browser login's result on a re-signed build is not confirmed yet, and Copy log now shows an `[fb]` line with what Facebook sent back.

### Not tested on a device when this was written
iOS: the on-screen menu button and Back up my data have never run on an iPhone (they could not be built until now); the fixes above were checked by reading the code, not compiled here (no iOS SDK in the environment), so the CI build is the first compile. Android: the 30 FPS cap while panels are open (its logic was run against a fake game in 7 scenarios, including turning 120 FPS on or off while a panel is open, but the speed-up itself is unmeasured), the centered cards and footer, the button hiding under panels, the Sign-up detection (it needs the WebView to report the page's title, and if it doesn't, the page just keeps showing as before), and signing in `patch_apk.py`.

## [1.6.0] - 2026-10-04

### Added
- **Tap the pin layouts to pick pins** (Practice). Tap the pin layout in the top right while you hold the ball, or the little screen under the ball return in the overhead view, and the pin picker opens for that one shot, starting from the pins that are standing. Rack 'em sets them up right away and the pick lasts until you throw (it survives switching balls); the next frame is a normal rack. Spare shooting mode in the menu is still the way to get it every frame.
- **An X on the pin picker.** It closes the picker without changing anything, in both modes. In Spare mode it also won't ask again that frame.
- **The game's own 48 oil patterns are now drawn like real life in Practice.** Each pattern carries its real Kegel file; BowlingPlus draws the lane from it with the Kegel-accurate model (exact distances, microliters, reverse oil adding up, brush carry-down, brushed film over the whole lane, Kegel's left on the bowler's left) instead of the game's simplified engine. All 48 are switched at once so the pattern carousel shows them right away, and they go back to the game's own the moment you're not in Practice (online matches, tournaments and the tutorial always use the game's oil). Checked on all 48 files: no gaps in the film, nothing past the pattern's distance, and total oil between 0.72x and 1.19x of what the game's engine makes from the same file.
- **"Start from" in the pattern editor** copies a game pattern's real file data (microliters, exact distances, drop brush, length).
- **`.txt` pattern import** also reads the second file layout the game uses for some patterns.

### Changed
- **Shake menu redesign.** Grouped into cards (Arsenal search, Practice fun, Oil, Fixes, Pins & display, Help & diagnostics), each foldable by tapping its title. Descriptions are hidden: the ⓘ in the header shows all of them, tapping a row's title shows just that one, and your choice is remembered.
- **Privacy popup: accept it once, never see it again.** The menu option is gone. The first time, you accept the My.Games page yourself; BowlingPlus notices it went away and remembers. From then on the page is hidden as soon as it appears and its Sign up button is pressed for you. Pages that aren't the first-time Sign-up page (like updated terms) are shown normally and never pressed, and a page that doesn't load within 8 seconds is shown again. If auto-accept was on before, it counts as already accepted.
- **Kegel-accurate oil is no longer a setting.** It is always used for custom and imported patterns (and now the game's, in Practice).

### Fixed
- **"Check for updates" was cut off** ("Check...pdates") on narrower layouts. The footer is now two lines: logo, BowlingPlus and Donate on the first, Check for updates on its own line.

### Not tested on a device when this was written
The menu layout, hiding the privacy page, and the pin-layout tap detection were built and compiled, but not seen on a phone. "Copy debug info" now has a `pin tap:` line (what the last tap hit) and a `privacy:` line to help if anything misbehaves.

## [1.5.3] - 2026-10-03

### Fixed
- **Custom patterns now match Kegel's charts.** Compared cell by cell with the charts of four patterns (23,088 cells), the oil lands where the sheet says in 99.90% of them; the rest are the arrow triangles drawn on the chart. Causes of the old mismatch (found on the 2025 U.S. Open #4):
  - **Rounded rows.** Steps were placed on whole-foot rows from the sheet's rounded numbers, so neighboring left and right rectangles overlapped by a full foot. Kegel's sheet numbers are rounded for display ("10→14" is really 9.80→13.72, because each load travels speed × 0.14 ft). Oil is now placed on the lane's real quarter-foot rows with exact distances. Only the true overlaps remain.
  - **Bare boards.** The game's oil engine only carries oil on boards the oil head crossed, so boards 6–7 and 33–34 had nothing (zero oil between the arrows). Kegel's chart has a brushed film over every board out to the pattern distance, in two tiers split at the reverse brush drop. Now every board from 2 to 38 has it.
  - **Inflated oil.** 1.5.2 rescaled each pattern to the game's own total, which made every pass up to 1.8× too heavy. Oil is now in the game's own single-pass units, with no rescaling.
- **Import accuracy:** end distances are recomputed from loads and speeds when a sheet only has rounded numbers (PDFs, text), and used as they are from Kegel's `.Pattern` files and the collection.

### Added
- **`tools/oil_verify/`:** the script that checks the oil model against Kegel's charts.

## [1.5.2] - 2026-10-03

### Fixed
- **Kegel-accurate oil left the front of the lane too thin.** After its last reverse oil load, a lane machine travels back to the foul line with the brush still down, and that brush wipes oil onto the front of the lane. The sheet lists that step as 0 oil because the pump doesn't fire, not because no oil lands. 1.5.1 treated it as laying no oil; it now carries the oil down like the machine does. 2017 SEA Games Long now looks like its sheet: heavy front, darkest center at 10–19 ft with lighter outside boards, the pyramid, and light outside past 19 ft.

## [1.5.1] - 2026-10-03

### Added
- **Kegel-accurate oil** (Oil section, on by default). Custom patterns lay oil the way the sheet describes it instead of the game's simplified way:
  - each step's microliters (the MICS column) count
  - reverse oil adds on top of forward oil instead of doubling it
  - travel steps (0 loads) lay no oil
  - past the oiled area, only a thin brushed film carries forward

  The total amount of oil stays the same as the game's own model, so patterns aren't drier or slicker overall; it's just placed like the sheet. Patterns like 2017 SEA Games Long now show several oil levels on the lane instead of two.
- **Microliters per step:** imported from PDFs (MICS), `.Pattern` files and `.txt` headers, editable in the pattern editor ("MICS"), and kept in share codes.
- **Pin picture preview for your PC** (`pins/BowlingPlus-pin-preview.html`). Drop in a picture and see it on a spinning 3D pin, processed exactly like BowlingPlus does. You can drag to spin and tilt, right-drag to move, zoom, use quick views (Side A / Side B / seams), download the processed picture, and download the wrap template and guide.
- **`PIN_TEXTURE_SYSTEM.md`:** how the pin picture system works, for whoever works on it next.

### Note
- A Kegel sheet's lane chart shades the lane by which pass oiled it (forward, reverse-only, brushed), not by how thick the oil is, so its colors won't line up exactly with the lane's thickness colors.

## [1.5.0] - 2026-10-03

### Fixed
- **The RPM boost didn't add hook.** The game works out the ball's grip on the lane from its spin, but caps the spin at the ball's maximum, so extra revs past that did nothing. Boosted throws now also get the extra grip the uncapped formula would give, so more revs means more hook. It's only for that throw, and the game's value comes back right after.
  - Very fast spin can look slow or even backwards on screen (like car wheels in videos). That's the frame rate, not the physics.

### Changed
- **Pin pictures:** the wrap sheet is now the way to design a pin: one piece that wraps around the pin like paper, so there are no seams. "Get the wrap template + guide" gives the wrap template and its guide. Square pictures in the game's layout still work.

## [1.4.9] - 2026-10-03

### Added
- **Ball spin (RPM) boost** (Practice fun, under Ball speed). Multiplies your throw's spin right after release, 1x to 17x. The game's controls cap spin near 600 rpm; 17x takes that to about 10,000. The game's physics allows far more (100,000 rad/s), so nothing gets cut off.
  - **Same spin direction:** the hook side stays the same.
  - **More spin = more hook**, worked out by the game's own lane friction and oil.
  - **The scoreboard** shows the boosted rpm.
  - **Practice only**, like the speed boost.

## [1.4.8] - 2026-10-03

### Added
- **Wrap layout for pin pictures.** A 2:1 picture that's the pin's surface unrolled evenly: left to right once around the pin (the edges meet), top to bottom from head to base.
  - **Converted on your phone:** BowlingPlus maps it onto the game's layout using the pin's actual 3D shape, so seams always match, and evenly spaced designs (like a band of spikes) stay even all the way around.
  - **Guides:** "Get the layout guide" now also gives a wrap guide and a wrap template (the game's pin unrolled).
  - **Square pictures** still use the game's own layout.

### Fixed
- **A crack near the base** with hand-drawn pictures whose pin outline sits a little inside the real one. Background-colored slivers near the shape edges, and the blended pixels right at the edges, are now refilled from inside. Your picture is reprocessed automatically from now on when processing improves (BowlingPlus keeps the original).
- **The "Game server over IPv4" fix was never actually switched on.** The game loads its main code slightly after BowlingPlus starts, so the fix found nothing to attach to (debug info: `dnsSlots=0`). It now attaches as soon as the game's code loads.
- **Safe mode paused BowlingPlus for players whose game was just stuck loading** (for example, when the game's server can't be reached). Only crashes count now: a launch still running after 60 seconds clears the counter, so "Fix connection" can offer the offline button.

### Removed
- **"Pins face random ways"** (1.4.5). The game already shows each pin's random turn. Its standard pins just look the same from every side. BowlingPlus's version never activated.

## [1.4.7] - 2026-10-02

### Fixed
- **Your pin image popped in at the start of every frame.** The pinsetter lowers its own set of pin models (plus pin-deck and reflection copies), and those still showed the game's pins. They now show your image too, and BowlingPlus re-checks every frame instead of every half second.
- **A crack down the side of the pins**, where the two halves of the picture meet. The GPU blends in whatever is just outside the pin shapes, so a picture with another color or transparency there showed a line. BowlingPlus now fills the area around the shapes with the colors at their edges, and makes the picture fully solid like the game's. Your current picture gets this automatically on the first launch.

## [1.4.6] - 2026-10-02

### Added
- **Use your own pin image** (new "Pin look" section in the shake menu):
  - **Picking:** choose a picture from Photos or Files and it's wrapped onto the pins on every lane, reflections included. A non-square picture is stretched to square so it lines up.
  - **The layout guide:** "Get the layout guide" saves or sends a guide showing exactly where each part of the picture lands (head, neck, body, base, the two sides and the underside), plus a clean template of the game's own pin to paint over.
  - **Switching:** turning it off brings the game's pins back. If you change pins in the Pin Arsenal, your image stays on.
  - **Looks only.**

## [1.4.5] - 2026-10-02

### Added
- **Pins face random ways** (Display, on by default). The pinsetter already sets every pin turned a random way, but the game always drew them facing the same way. BowlingPlus shows each pin's real turn, so racks look like real life, and flying pins now visibly spin around their own axis. Works on the neighboring lanes and in the lane reflection too. Looks only: the physics is exactly the game's.

## [1.4.4] - 2026-10-02

### Added
- **Import Kegel PDFs.** The Kegel Pattern Library app and website download a pattern as its PDF data sheet. **Import a Kegel pattern file** now reads it: steps, distances, drop brush and name. Zips that only hold a PDF work too.

### Fixed
- **Skipped stretches of a board got too much oil.** 1.4.3 blended the oil across them, which merged patterns like Kegel's "Start 5 and Stop 15" calibration pattern (alternating 2 ft bars) into solid blocks. They now get a thin buffed film, the way Kegel draws them, so the bars stay bars.

## [1.4.3] - 2026-10-02

### Added
- **Import Kegel pattern files:**
  - **What to pick:** in the pattern library, tap **Import a Kegel pattern file** and pick a pattern downloaded from the Kegel Pattern Library: the `.zip` itself, or the `.Pattern` / `.txt` inside.
  - **What you get:** the exact steps, distances and drop brush. No typing by hand.
- **2026 PBA Regional 37** in the BowlingPlus collection, from the official Kegel file.
- **Check for updates** at the bottom of the menu, next to Donate. It asks GitHub for the release marked Latest and tells you if there's a newer one (tap to open it).

### Fixed
- **Custom patterns had bare spots.** When a pattern narrows and then widens again (Regional 37 does), the game's oil engine leaves the boards in between completely dry. BowlingPlus now fills them with carried-forward oil, like a real lane and Kegel's chart.
- **Lopsided custom patterns were on the wrong side.** The game draws Kegel's left boards on the bowler's right. Custom patterns now match the sheet: left is left. Previews are drawn the same way (the top edge is the bowler's left).
- **Typing in Arsenal search squeezed the Clear button away.**
- **The menu's ✕ wasn't at the right edge.**
- **Pattern names in "Start from"** showed the game's formatting codes (`<size=50>…</size>`).
- **Step distances are kept to two decimals** (were rounded to 0.1 ft), so imported patterns are exact.

## [1.4.2] - 2026-10-02

### Fixed
- **Custom patterns were drawn in the wrong place** (your Baton Rouge staircase sat at the far end of the lane). The game's own step-adding code (from a pattern editor hidden in the game):
  - silently dropped forward travel steps, so the pattern ended at 28 ft instead of 39
  - put the first reverse step at a setting borrowed from another pattern, which pushed all the reverse oil 16 ft down the lane

  BowlingPlus now draws custom oil with its own copy of the game's Kegel engine, checked against the oil report from your phone (every value matched), using each step's distance straight from the sheet.
- **The oil looks like the game's again.** "Show oil thickness" is now off by default (your 1.4.1 setting is reset).

### Added
- **Oil color** (Oil section of the shake menu): a color slider, presets, and "Use the game's color" to go back.
- The oil report in "Copy debug info" now includes a self-check: BowlingPlus draws the current game pattern with its own engine and reports any difference from the game's drawing.
- Patterns copied from the game or the collection keep their exact step distances until you change a step's loads or speed. Share codes carry this too.

## [1.4.1] - 2026-10-02

### Fixed
- **Replays showed the original pattern instead of your custom oil** (and invisible oil showed the real pattern). While a replay plays, BowlingPlus thought you'd left practice and put the original oil back. A replay now counts as part of your practice game.
- **Custom patterns could lose their reverse oil.** The game's engine only lays a reverse step's oil if it ends short of the pattern's **reverse brush drop**, and custom patterns were inheriting that number from whatever pattern they were built from. Patterns now carry their own brush drop:
  - Baton Rouge uses 34 ft, from its sheet.
  - The editor has a stepper for it.
  - Share codes include it.

### Added
- **Show oil thickness** (on by default; Oil section of the shake menu). The game's lane colors look the same for any oil thicker than a thin film. This shades oil by thickness in your oil color: darker = more oil. Looks only; the ball feels exactly the same oil.
- **Oil report in "Copy debug info":**
  - The brush drop used and the engine's end distance for every step.
  - Oil every 5 ft on an outside, mid and center board.
  - What the engine computed next to what's on the lane right now.

## [1.4.0] - 2026-10-02

### Changed
- **BowlingFix is now BowlingPlus.** Your settings and saved oil patterns carry over automatically.
- The shake menu ends with the BowlingPlus logo, a link to the GitHub project, and a donation link.

### Added
- **BowlingPlus collection:** real Kegel patterns from their data sheets, playable right away by everyone. The first is **Baton Rouge (2012 USBC Open Championships)**. Collection patterns can be shared, or copied to make your own edits.
- **Oil thickness you can see:**
  - Pattern previews now color oil by thickness, light cyan = thin to navy = thick, like a Kegel sheet, with a legend.
  - The game's own lane colors barely change above a few units of oil, which is why every pattern looked one color. The ball still feels the real thickness.

### Fixed
- **The ⋯ button on a pattern did nothing**, and neither did **"Start from"** in the editor. iOS pop-up menus don't open inside the game. Both now use BowlingPlus panels:
  - **⋯:** Edit, Share / export QR code, Copy code, Duplicate, Delete (tap twice to confirm).
  - **Start from:** pick any game pattern or collection pattern.
- **Custom oil looked different depending on which pattern it replaced.** It was built on top of that pattern's machine settings. It's now always built the same way, so it looks and plays the same over any pattern.
- **Custom oil stayed on a pattern's preview after you turned it off or swiped away.** The game keeps a cached picture of every pattern's oil, and only the current pattern's picture was being redrawn. Now the exact pattern that changed gets redrawn, both when custom oil goes on and when it comes off.
- **Shot replays didn't show the oil.** The replay draws the recorded oil into its own picture, which the oil-side fix wasn't preparing. It now is, so replays show the oil your ball actually rolled through, custom or not.
- The 1.3.1 "prepare every oil picture" step looked pictures up by the wrong number. It now uses the list position, like the game.
- The share sheet and photo picker now open from a small window of BowlingPlus's own, so they don't depend on the game's screens.

## [1.3.1] - 2026-10-02

### Fixed
- **Blank oil flash when swiping the pattern carousel.** The oil-side fix needs each pattern's oil texture set to Repeat, but the game creates a texture (on Clamp) the first time it shows a pattern, and it stayed blank until BowlingFix's next check. Now every pattern's texture is prepared once in the background, and the lane's texture is checked every frame.
- **The ⋯ button on a custom pattern did nothing.** The row's "tap to select" handler swallowed the tap. The button now opens Edit / Share QR code / Duplicate / Delete, uses the standard ⋯ icon, and the library says what it's for.
- Editor: a travel-only step can now travel back to 0 ft (needed for reverse passes), and only forward steps get a 40 ft starting value.

### Added
- **Baton Rouge (2012 USBC Open Championships)** as a ready-made custom pattern (QR image + text code), read from the Kegel data sheet. Its 10 forward and 7 reverse steps match the sheet's 385/119 boards crossed and 25.2 mL.

## [1.3.0] - 2026-10-02

### Fixed
- **Carrydown and breakdown shown on the wrong side of the lane.** The lane's oil shader draws the oil grid mirrored left/right compared to the physics. The physics itself was always right: the ball reads and moves oil where it really rolls. **Fix oil display side** (on by default) flips the drawing back, so the ball track, breakdown and carrydown show up where your ball went.

### Added (practice)
- **Show oil breakdown:** the game really does break down oil every shot (the ball drags 20% of the oil along its path) and only resets it each new game. This redraws the lane after every shot so you can watch it happen.
- **Invisible oil:** hides the oil and plays a random **unlocked** built-in pattern each game (never custom ones). Turning it off puts your pattern back.
- **Custom oil patterns:**
  - **Opening:** a "Custom oil ▾" tab at the top of the practice pattern screen (tap or swipe down), or from the shake menu.
  - **Real Kegel steps:** patterns use the same forward/reverse load steps as a real Kegel lane machine (start/stop board in L/R notation, loads, speed, and travel-only steps). They're built by the game's own Kegel engine, so they behave exactly like the built-in patterns.
  - **Editor:** start from any of the game's 48 patterns, with a live preview in the game's oil colors and the distance each step reaches.
  - **Sharing:** export as a QR code or text code; import with the camera, a screenshot, or paste.
  - **Practice only:** your pattern replaces the one you start, and it's undone the moment you leave practice.
- The patched IPA now has a correct camera permission message (the game's said "photo library"), used for scanning pattern QR codes.

### Changed
- Adopted your reworded menu (concise descriptions) as the new baseline.

## [1.2.3] - 2026-10-01

### Fixed
- **Hangs with NextDNS (and any DNS that returns IPv6 addresses).** The 1.2.2 log found the cause:
  - The game's network library (Photon) always connects to the **first IPv6 address** it gets for a server, and only uses IPv4 if there is no IPv6 at all.
  - The game's servers **don't answer on IPv6** (tested: no answer over IPv6, instant answer over IPv4).
  - NextDNS returns IPv6 addresses, so connections hung, timed out and retried forever.
  - New **Game server over IPv4** switch (on by default): the game's lookups for its own servers return IPv4 only. It works by filtering the game's DNS calls in memory, the "fishhook" technique, which only changes data, never code. If a server has no IPv4 address, the normal lookup is used.
- **Loading circle that never goes away** (seen after tapping play in the practice lobby). The game waits for a server answer with no time limit. **Don't get stuck connecting** now also hides a circle that's been up for 30 s, so you can try again.

### Added
- Diagnostics: the log now shows whether the game connection uses IPv6, how many loading circles are up, whether the DNS filter got installed, and connection tests for the actual game servers (`w1`/`p1.wannaplay.studio:4056` and the raw IPv4 relay).

## [1.2.2] - 2026-10-01

### Added
- **Copy log** (shake menu, Help). It copies a diagnostics log recorded from the moment the game starts:
  - **Game state changes:** startup stage, loading screen sections, the server connector's state, server address, protocol, relays and reconnect flags, the reconnect manager's state and retry count, iOS reachability, and which game windows are open.
  - **Network status:** Wi-Fi or cellular, IPv4/IPv6, and DNS available.
  - **The game's own console output.** Its logger is turned up to show everything for the first 2 minutes.
- **Run connection test** (shake menu, Help), which also runs automatically 3 s after launch. It runs:
  - DNS lookups with timing and addresses for the game's server (`s1.wannaplay.studio`), its API and a control site.
  - A direct connection to the game server's port 4055 over IPv4 and IPv6.
  - A web request to the game's API.
  This is to find out why loading gets stuck with NextDNS (DNS over HTTPS).

## [1.2.1] - 2026-10-01

### Fixed
- **Ball jumping over the pins** (1.2.0 bug). "Better spinning-pin hits" also put the ball on Unity's speculative collision checks. The ball spins at ~600 rpm, so those checks reached far ahead of it and made "ghost" contacts with the pin deck and pins that launched it into the air. The ball is back on the v1.1 collision checks for good.
- **Endless loading with NextDNS** (or any connection that neither works nor cleanly fails). The game only offers its gray "play offline" button once the connection gives up for good; otherwise it keeps reconnecting forever. Its startup wait for the privacy SDK also has no time limit. The new **Don't get stuck connecting** switch (on by default) adds the missing time limits: after 30 s stuck on "connecting", it shows the game's own offline button, and a privacy-SDK wait silent for 20 s (with no privacy page on screen) moves on, just like with no internet.

### Changed
- "Better spinning-pin hits" is now **"Spinning-pin hits (experimental)"**: pins only, **off by default**. It uses a new saved setting, so everyone starts on the v1.1 pin fix again.

## [1.2.0] - 2026-10-01

### Added
- **120 FPS mode** (Display & startup, off by default). The game picks its frame rate from its own table: 30 FPS for menus and 60 FPS for gameplay on phones (the PC / Facebook GameRoom build used 200). The tweak changes that table to 120, so the game applies 120 itself everywhere. The patched IPA now also sets `CADisableMinimumFrameDurationOnPhone = YES`; without it, iOS keeps every app at 60 Hz on iPhone. Uses more battery.
- **Auto-accept the privacy popup** (off by default). Presses "Sign up" for you on the My.Games privacy page that a sideloaded copy shows on every launch, by calling the page's own button function. It never presses pages about updated terms.
- **Better spinning-pin hits** (part of the pin fix, on by default). Pins and the ball use Unity's speculative collision checks, which also predict spin. The v1.1 sweep checks only follow straight-line motion, so a tumbling pin's top could end up inside the 10 pin before the hit was noticed, and the 10 pin barely moved. Turn it off to get the v1.1 behavior back.

### Fixed
- **Kicked back to the main menu after skipping the tutorial.** The game's own `SkipTutorial()` leaves the current tutorial stage behind; on your first throw that stage "finished" and restarted the lane. The tweak now cleans the stage up right after skipping, the same way the game does when a stage ends normally.

### Changed
- `VERIFIED_NOTES.md` now covers: the frame-rate table, the pin's real physics values (mass, balance point, inertia, friction, bounce), the privacy-popup flow, the bundled SDKs and network setup, and which fixes were confirmed on device (Match Up BP, Arsenal search, Skip tutorial button).

## [1.1.2] - 2026-10-01

### Fixed
- **Match Up BP skin.** The BP's store entry points at `black_pearl2_dif_x512.jpg`, a file that isn't in any of the game's asset bundles, so it never loaded. It showed plain white on the rack, or the last ball's skin in your hand. The real Black Pearl art does ship: it's the left half of `tex_blackpearl_flameturquoise.png`, the file the game had wrongly put on the Pearl. The BP now points there.
- **Skin file lookups.** v1.1.1 looked skin files up in `DLCManager.all_server_dlc`, which turned out to be empty on device ("not in catalog" for every ball). Now it uses `ItemsVisualData`, the catalog the game itself uses. It also checks the game's asset manifests to see whether a file really ships with the app.

### Added
- `VERIFIED_NOTES.md`: everything verified about the app (names, offsets, physics settings, how skins load, the tutorial, the Arsenal list), for whoever works on the tweak next.
- **Copy debug info** shows the catalog size and marks skin files that aren't in the app.

## [1.1.1] - 2026-10-01

### Fixed
- **Match Up Pearl skin is actually fixed now.** The Pearl's store entry points at the wrong skin file (the same black look as the Match Up BP). v1.1.0 saw that the Pearl had *a* skin and wrongly assumed the game had fixed it, so it changed nothing. Now the tweak points the Pearl at its real art: the left half of the Pearl/Hybrid skin file, checked by its file name in the game's skin catalog. The game then draws it burgundy everywhere: the rack, Arsenal, previews, your hand and replays.
- **Skip tutorial button got stuck on screen after skipping.** The game's `IsInTutorial()` keeps saying "yes" even after its own skip, because the skip never clears the active tutorial stage. Now the button hides the moment you tap Skip, and the game's "tutorial completed" flag keeps it hidden.

### Changed
- **One "Match Up skins" switch** instead of two. The "Real Match Up Pearl colors" switch is gone; the Pearl always gets its real burgundy art.
- **Match Up BP keeps the game's own black skin.** The drawn look-alike only shows up if the BP has no skin at all. Before that, a BP with no skin first gets the black skin the Pearl had.
- Turning the skin fix off puts the game's original skin links back right away.
- **Copy debug info** now lists the skin file each Match Up ball uses, and whether that file ships with the app.

## [1.1.0] - 2026-10-01

### Added
- **Auto-rack** for Spare shooting mode: pick your pins once, tap **Auto (every frame)**, and they get set up every frame without asking. Turn it off from the shake menu.
- **Skip tutorial** button during the first-launch tutorial. It runs the game's own built-in skip, so you can log in to your account right away.
- **Copy debug info** button in the menu, for bug reports.

### Changed
- **Ball speed** now goes from 1.0x to 5.0x in 0.1 steps (it used to go up to 500x). Saved values above 5x drop to 5x.
- **Pin physics fix:** pins can now spin up to 50 rad/s instead of Unity's old default of 7, so a pin clipped low at the base can tip over instead of just rocking in place. Only while the pin fix is on (Practice only).
- **Match Up BP look-alike** is checked every frame, so the wrong skin doesn't flash first.
- First try at fixing the Match Up Pearl in the game's data. It didn't work in testing, and was fixed for real in 1.1.1.

### Fixed
- **Arsenal search scrolling:** after a search, scrolling down showed empty space and the rest of the Arsenal disappeared. The game resizes the list with `ResetScroll()`, but v1.0 used `ReloadData()`, which only redraws what's already on screen.

## [1.0.1] - 2026-10-01

### Fixed
- **Game froze on the loading screen** and got closed by iOS. Unity 6 uses 64-bit handles for game objects, but the tweak stored them as 32-bit numbers, which broke the game while it was loading.

### Changed
- BowlingFix keeps its hands off for the first 5 seconds, then waits until the bowling lane has been up for a few seconds before doing anything.
- It never calls game code that creates things just by being asked. It reads the game's own saved values instead.

### Added
- **Safe mode:** if the game doesn't finish starting twice in a row, BowlingFix pauses itself so the game still works. A **Turn BowlingFix back on** button shows up in the menu.
- Version number at the bottom of the menu.

## [1.0.0] - 2026-10-01

First version.

### Added
- **Shake menu:** shake your phone to open it. A backup accelerometer detector catches shakes the game swallows.
- **Match Up skin fix:** the Match Up Pearl gets a skin from the game's own files instead of the last ball's skin or plain white, and the Match Up BP gets a drawn look-alike. (Both were reworked later.)
- **Pin physics fix:** pins and the ball use Unity's "Continuous Dynamic" collision checks, so fast pins can't pass through other pins. Practice only.
- **Ball speed** slider. Practice only.
- **Spare shooting mode:** a pin picker at the start of every frame, with presets (10 pin, 7 pin, 7-10, Bucket) plus All, None and Full rack. Practice only.
- **Arsenal search:** filter your Arsenal by ball name.
- The fun features only run in offline Practice and pause in online matches and tournaments.
- Settings are saved between launches.
- `tools/inject_ipa.py` to put the tweak inside an IPA, a GitHub Actions build, and a README.
