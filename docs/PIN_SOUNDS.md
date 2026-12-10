# Pin sounds: what was tried in the 1.8.2 test builds, and what was learned

BowlingPlus 1.8.2's test builds had new pin sounds. They were taken out before the release, to come back to later.
Everything is kept on the branch **`research-pin-sounds`** (from commit `b461a58`): `src/shared/PinSounds.inc`,
`src/PinAudio.h`, `src/PinSoundCfg.h`, `src/AudioOut.mm`, `android/native/AudioOut.cpp`, the menus' Sound card and
`tools/tests/pinaudio` (51 checks). The game facts are in `VERIFIED_NOTES.md` section 5j. The measuring tools stayed on
the main line: `tools/dev/audio_report.py` (the game's audio functions and clips), `tools/dev/sound_report.py`
(spectra of WAVs), `tools/dev/pinmodes.py`, and the emulator workflow's `sounds_only` box.

## What it did

- **The hook.** The pins' `KegelSoundManager.OnCollisionEnter` and the ball's `BallSoundManager.OnCollisionEnter`
  came to BowlingPlus first: their MethodInfo code pointer (offset 0, and offset 8 too when it's the same, IL2CPP 29+)
  pointed at BowlingPlus's function, which read the hit and then called the game's own. Works on an iPhone and in the
  Android emulator. The game's replays kept their sound events because its handler still ran.
- **Reading a hit** (`Collision`, only inside the callback, Unity reuses the object): `relativeVelocity`, the contacts
  (`ContactPoint` 0x30 bytes: point, normal, impulse), and what was hit by its tag: "Road" (lane and pin deck),
  "Table" (the pit's floor), "Wall" (kickbacks, the pit's walls), "Gutter", another pin. A pin in the pit rides the
  machine and hits something every few cm (emulator: 4-6 m behind the head pin, 0.4-0.55 m below the deck, at about
  0.6 m/s); those hits were told apart by where they happened and left silent.
- **Three packs.** *Real pins*: the game's own recordings, on every hit. The game plays a pin's clip only if that
  clip isn't already playing and skips the softest hits, so a strike gave only a handful of sounds; BowlingPlus played
  the matching clip itself with `AudioSource.PlayOneShot(clip, volume)` (which overlaps) whenever the game's handler
  played nothing for that pin. Emulator: with 3 pins pushed, the game played 4 hits and BowlingPlus 47 more, 0 fails.
  *Old wood lanes*: modal synthesis (`src/PinAudio.h`) through the phone's own audio output, with a room echo and
  other lanes in the distance. *The game's own*: untouched.
- **Ball into the pit**: the game's `ball_hit_table` / `ball_hit_wall` (a crack, then an 80 Hz boom fading in about
  0.44 s) could be replaced by a synthesized thud, or muted.

## Why it was taken out

On a phone (Surlyn pins with a wood core are what the user knows):
1. The first synthesized pins sounded like **rattly metal**: the tones were placed like a maple beam's modes, too high
   and too pure.
2. Retuned to the game's measured clips: **better but not perfect**, and the sound was gone after coming back to the
   app.
3. Still **like plastic tubes hitting each other**. Real pins (the game's recordings, just more of them) came next and
   worked in the emulator; then the feature was set aside.

## Measurements (CI, the game's files; never shipped)

- 41 AudioClips, mono 44.1 kHz, PCM, load type 1 (compressed in memory), not preloaded.
- Every pin clip rings at 1.05-1.12 kHz (peaks from 850 Hz to 1.17 kHz); 1-2 kHz holds 53-92 % of a pin-on-pin's
  energy and 2-16 kHz under 1 %. A pin on the deck is mostly 150-550 Hz. A ball on a pin has 26-40 % at 500 Hz-1 kHz
  (peaks 490-640 Hz) and a knock near 105 Hz. Spectral centroid 600-1100 Hz.
- A TV strike (a PBA telecast) rings at 1.2-1.27 kHz, with the ball's impact crack at 4-16 kHz and a rattle of
  250-500 Hz thuds afterwards.

## What the engine allows (Unity 6000.0.67f1, both builds)

- Only 14 audio functions are left: `AudioListener` set_pause / set_volume; `AudioSettings` Start / StopAudioOutput;
  `AudioSource` PlayHelper, PlayOneShotHelper, Stop, get_isPlaying, get/set_resource, get/set_volume, set_loop,
  set_velocityUpdateMode. **No** `AudioClip.Create`, `SetData` or `GetData` (no new clips, and a clip's samples can't
  be read), **no pitch, no pan**, no spatial settings.
- So new sounds can only come through the phone's own audio (iOS AVAudioEngine, Android AAudio from 8.0, loaded with
  dlopen), mixed beside Unity's output; the game's own clips can only be replayed as they are, louder or softer.

## Pitfalls found

- **iOS, coming back to the app**: AVAudioEngine can report running while making no sound after an interruption or a
  long time away. The output had to be started again when the app came back, and again whenever the sound went quiet
  while it should be playing (a stall watch); Android's AAudio stream got the same stall watch.
- Unity reuses `Collision` objects: read them only inside the callback.

## If it comes back

- Synthesis didn't get close; real recordings will. The game's own clips through `PlayOneShot` are the simplest
  (no extra audio output, the game's volume and Sound switch still apply). Recordings of our own (Surlyn over a wood
  core) mixed through the phone's audio are the other way.
- The hook, the hit reader, the surface tags and the machine-hit filter are reusable as they are.
- A mute switch for the ball-into-the-pit sound was asked for and is easy on its own (the game's `ball_hit_table`
  sources' volume).
