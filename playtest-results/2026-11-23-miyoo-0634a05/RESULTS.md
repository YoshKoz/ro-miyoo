# Miyoo Mini Plus hardware run, 2026-11-23

Source: `0634a05413d79e7f2c83c50fc5e7be3aad8df490`. ARM game SHA-256: `c8060f441ef74da21a7eaf1d76cf18dd31948350a5cda6dacb365c491ec9e775`. The device ran an isolated app with the existing app-local EGL stub and RDE3 scenery. Its saves were disposable. The package contains two music tracks and lacks four tracks needed for the full content test.

## Device results

- **Packaging failed on the device.** The unchanged ZIP built from main leaves `libEGL.so` unresolved. With the existing stub present, the Miyoo video backend opened, presented its first frame, ran for five seconds and exited cleanly. See [loader error](stock-loader.log) and [startup checks](startup.json).
- **Shops passed 7/7.** The hardware harness verified shop opening, buying, potion use, selling, insufficient funds, full inventory and cold reload of the purchase save. See [transactions](transactions.csv).
- **Camera passed 24/24.** Eight angles each in Prontera, `prt_fild08` and `prt_in`. Across active windows the minimum was 50.9 FPS. Peak process high-water mark across all windows was 32,904 KiB (32.1 MiB). This measures the RDE3 package. See [timings](camera.csv).
- **Round trip failed twice.** The default driver reached the Weapon Dealer, bought two Bows instead of Red Potions and never returned to town. The waypoint retry entered the wrong room after `go 154 198` and the driver rejected `go 135 198` on `prt_in`. The round-trip reload had no valid source save. Shop cold reload passed independently.
- **Audio passed for the manual field test.** Yoshi heard the `prt_fild08` background music and hit/Bash effects. The device reported the Miyoo Mini audio backend at 44,100 Hz. The launcher log printed a `Mix_SetMusicCMD()` diagnostic while music remained audible.
- **HUD readability partially passed.** Yoshi could read HP and SP at normal viewing distance. A 640×480 framebuffer capture showed the Knight's Weight and Zeny text overlapping on the bottom HUD row with Weight 100 / 3100 and Zeny 10000. The capture remains local because it contains client art.
- **Manual combat worked, with a visual gap.** Normal hits defeated Porings and Jellopy and Sticky Mucus were picked up. Bash hit for 363 damage and reduced SP from 209 to 194. Yoshi heard combat effects and did not see a distinct Bash animation. See [manual device log](manual-device.log) and [combat trace](combat-trace.jsonl).
- **Character selection failed to load the fixture.** Choosing the slot with a valid Knight save entered character creation. Direct-slot launch with the same fixture loaded the Knight in `prt_fild08`. The game exited cleanly after 84 seconds. The original app launcher and config were restored, and the disposable saves were archived inside the isolated test app.

RDE4 hardware validation, visual scenery acceptance, and five separate Onion launch/quit cycles remain pending. The manual exit supplies one clean exit. QA-036 remains open. This is the hardware companion to #114 and is separate from the older `b48be28` physical report in #111.
