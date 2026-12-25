# Known Issues & Limitations

## 1. Visual Cloud Core and Its C2PA Library
- **What it is:** `com.samsung.android.visual.cloudcore` (stock app) writes the "edited with AI" record into photos with `system/lib64/libC2paDps.camera.samsung.so`.
- **Symptom before the fix:** with the module on and the phone's own library, the app crashed: `C2paLib.getVersion() UnsatisfiedLinkError`. Until 2.0.0-dev20 the module replaced the library with the one from the Galaxy S25 Ultra (`S938BXXUCDZIF`).
- **Cause (read from the app's code):** the app supports both libraries and picks by `SEC_FLOATING_FEATURE_COMMON_CONFIG_AI_VERSION`. From 20261 it uses the newer code, which calls functions that the A36's library (8,002,920 bytes) lacks. Stock has no such flag; the module sets 20263 for other apps.
- **Fix:** since 2.0.0-dev21 our library (`libcompiler_rt.so`, part of the Live blur feature) takes that flag out in the Visual Cloud Core process only, before the app's code runs. The app then uses its code for the A36's own library. Nothing about the record is changed or skipped by us.
- **Status:** works on the phone since 2.0.0-dev21: a Generative edit saved as a copy contains the C2PA record, written by the A36's own library. Reverting the edit also removes the record. With Live blur off there is no fix, and AI edits may crash the app. `logcat -d -s a36blur | grep "Visual Cloud"` shows that it ran; `logcat -d | grep DPS:` shows which code the app picked (`C2paLibV1Adapter`).

## 2. Lockscreen Clock "Water-Drop" Glass Blur Bug
- **Symptom:** Enabling the water-drop glass blur toggle next to clock colors in Lockscreen customization blurs the entire lockscreen wallpaper (`[0, 0, 1080, 2340]`) instead of clipping the blur to the clock glyph paths.
- **Technical context:**
  - `SEC_FLOATING_FEATURE_GRAPHICS_SUPPORT_3D_SURFACE_TRANSITION_FLAG=TRUE` enables `ClockBlurManager` in Always On Display / Lockscreen (`SemBlurInfo.Builder.setBackgroundClipPath(Path)`).
  - Live `SurfaceFlinger` inspection shows `BlurRegion #3` with `rect=[0, 0, 1080, 2340]` and `pathData=6028` under `RE GLES (Ganesh)` / `KawaseDualFilterV2`.
  - Cause: the stock `surfaceflinger` draws each blur as a rounded rectangle and has no code that uses the path. Our library draws the shape itself.
- **Status:** Fixed by our Live blur library; the glass clock looks right on the phone since 2.0.0-dev12 (details in section 5). In 2.0.0 the big clock is invisible while it stretches after waking, because One UI sends no clock shape for 0.5 to 0.9 seconds and a clock color of 0% makes the digits transparent. 2.0.1-dev1 puts color under such digits until the glass is there; on the phone they now come plain and then fill with color. The first wake after a soft reboot is not covered, because the library has to see the clock once. `debug.a36blur.waiting` (35, chosen on the phone) sets how strong that color is, in percent; 0 turns it off.

## 3. Silent Call Screening
- **Symptom:** without our fix, the caller hears nothing of the Call Screening greeting.
- **Technical context:**
  - `incallui` transitions Call Screening to `AUDIO_PROCESSING` (`AudioMode::CALL_SCREEN == 4`).
  - Disassembly of the Qualcomm vendor audio HAL (`/vendor/lib64/libaudiocorehal.qti.so`, `Telephony::switchAudioMode`) shows it only opens `PAL_STREAM_VOICE_CALL` for `mode == 2` (`IN_CALL`), leaving `mode == 4` without an active voice call stream.
  - **Direct Voicemail** and **Text Call** (once a call is answered) both use `mode == 2` and work normally.
- **Fix:** our library (`libcompiler_rt.so`, part of the Live blur feature) changes what the audio server gets during screening, while apps still see mode 4. On calls over the mobile network it gets mode 2. On Wi-Fi calls, whose sound does not pass the modem, it gets mode 3 and `l_screen_call=on`, as Text Call does. The microphone is muted until the call is answered; if muting fails, the call's sound is not connected.
- **Status:** Works on the phone with 2.0.0-dev18 on mobile and Wi-Fi calls: the caller hears the greeting but not the room, and both sides hear each other after answering. On by default since 2.0.0-dev19. `setprop debug.a36blur.screening 0` turns it off until the next cold reboot, `debug.a36blur.screening_wifi 0` only for Wi-Fi calls. With Live blur off there is no fix. `logcat -d -s a36blur` shows every mode change.
- **Seen a few times:** soon after a soft reboot the ringing screen offered only Text Call. Later 8 of 8 calls offered Call Screening. The cause is not known.

## 4. SmartSuggestions Cold-Boot Crash (`Resources$NotFoundException`)
- **Symptom:** Because `com.samsung.android.smartsuggestions` (`7.3.30.7`) must be overlaid in `/system/priv-app/` (cannot install to `/data/app/`), booting unrooted back to stock (`7.3.21.9`) while enabled causes a `Resources$NotFoundException` (`#0x7f180050`).
- **Mitigation:** Use KernelSU Manager's **Action** button (`module/action.sh`) before planned cold reboots. It disables `com.samsung.android.smartsuggestions` for user 0, waits 11 seconds for `PackageManager` to flush `package-restrictions.xml`, syncs, and reboots; `module/boot-completed.sh` automatically re-enables it on the next rooted boot.

## 5. Uneven Blur Strength (Keypad, Shade, Home-Screen Edit)
- **Symptom:** Live background blur strength is uneven across surfaces: lockscreen keypad too strong, home-screen edit too strong, notification shade too weak.
- **Cause:** One UI sends color settings (brightness range, contrast, saturation, gradient) with each blur. The stock `surfaceflinger` ignores them: `BlurFilter::drawBlurRegion` takes only shape, radius and alpha, and the program has no shader for the rest. The S25 Ultra libraries only passed the settings along, so they looked the same.
- **Status:** Our library imitates the color settings with flat gray layers. 2.0.0-dev4 matches a stock photo on the PIN pad, but notification cards stayed white over bright content. Since 2.0.0-dev6 the blur is on its own layer behind the window with the gray layers between it and the text, and small cards get one too; confirmed on the phone with 2.0.0-dev6. Live settings, in percent: `setprop debug.a36blur.tint` (100, backgrounds), `debug.a36blur.cards` (60), `debug.a36blur.keys` (24, light on PIN buttons), `debug.a36blur.scale` (100, strength). A shaped blur (the lock screen clock with 0% color) is cut into at most 500 boxes; seen working on the phone with 2.0.0-dev8, but dull and jagged. Since 2.0.0-dev9 a picture of the digits on top adds the brightness One UI asks for and smooths the edges (works on the phone, but pale). Since 2.0.0-dev12 the digits are drawn in the colors that the stock preview makes of the wallpaper behind them, and the PIN buttons take the color of the wallpaper there (both confirmed on the phone). Since 2.0.0-dev13 the colored clock is drawn without blur boxes under it, so a shape that needs too many boxes no longer disappears, and `debug.a36blur.trace 1` logs every change of the blur. Since 2.0.0-dev14 the module keeps taking pictures while the clock is on screen, up to a few per second while the wallpaper moves and one per second otherwise, so the colors follow live wallpapers (seen working on the phone, but in visible jumps; `debug.a36blur.live 0` turns that off). Since 2.0.0-dev15 each new set of colors fades in over the last one, about half a second behind the wallpaper (accepted on the phone). It stops when the screen or the clock is off, or 40 seconds after One UI last updated the clock. For this, System UI takes a picture of only the wallpaper (`IWindowManager.screenshotWallpaper`), keeps a blurred 54x117 copy in memory and stores nothing; `debug.a36blur.color` (100) sets how rich, 0 = white light, and `debug.a36blur.rgb` (such as `c03060`) replaces the wallpaper's color. `debug.a36blur.shape` is the box limit (0 = no clock blur) and `debug.a36blur.glow` (38) the added brightness (0 = off). `debug.a36blur.behind 0` puts the blur back on the window, without gray layers. In 2.0.0 the app drawer and Recents are flat gray, unless "Background blur control" of Good Lock Home Up weakens the blur: the launcher asks for a strength of 3 where 1 is full, which made the gray layer opaque. 2.0.1-dev1 limits it to 1; the blur is back on the phone, but it looked too heavy. Since 2.0.1-dev2 the launcher (app drawer, Recents, home screen edit) has strengths of its own, chosen on the phone: `debug.a36blur.home_scale` (25), `debug.a36blur.home_tint` (55) and `debug.a36blur.home_cards` (0). `scale`, `tint` and `cards` no longer change it. In 2.0.1 the card behind a stack of notifications shows through the front card, because two gray layers add up there. 2.0.2-dev1 draws the gray of the card behind only below the front one, which fixes it on the phone; `debug.a36blur.stack 0` turns that off.

## 6. Photo Editor Auto-Install Testing Scope
- **Limitation:** The automatic install of Photo Editor `3.9.09.16` (`module/boot-completed.sh`) was only tested on a phone that already had that APK installed; fresh installation when absent has not been verified on-device.

## 7. Interpreter Live Audio Translation
- **Symptom:** Interpreter live audio translation did not work on the maintainer's phone before 2.0.0-dev13; text translation worked.
- **Cause (seen in the phone's log):** when it listens, Interpreter sets the audio parameter `g_interpreter_mode=2`. The audio HAL then picks the microphone tuning `interpreter_listen_spk`, which this phone seems not to have: `pal_stream_start` failed with -131 all 493 times, and speech recognition got only zeros.
- **Status:** Since 2.0.0-dev13 our library (`libcompiler_rt.so`, part of the Live blur feature) drops that one request, so the ordinary microphone is used. Live audio works on the phone with 2.0.0-dev14. `setprop debug.a36blur.interpreter 0` lets the request through again. With Live blur off there is no fix.

## 8. Cold Reboot Resets Module-Provided Apps
- **Cause:** Any cold reboot boots into stock `/system`, where `MediaSearch` (`com.samsung.mediasearch` under `/system/priv-app/MediaSearch`) does not exist. Android removes the missing package and wipes its app data; on the next rooted boot it is installed fresh.
- **Effects:**
  - After the reset, new photos are indexed right away. Existing local photos were not re-indexed during testing, so natural-language Gallery search finds only photos taken after the reset until the app indexes the rest.
  - The on-device search covers only photos stored on the phone; photos removed by a cloud "free up storage" cannot be indexed.
  - Runtime permissions (`READ_MEDIA_IMAGES`, `READ_MEDIA_VIDEO`, `ACCESS_MEDIA_LOCATION`) are granted again automatically on rooted boot by `module/boot-completed.sh`. The grants were verified by running the script by hand (all three showed `granted=true`); execution at boot after a cold-reboot re-root is not yet verified.
  - Settings stored by the app are lost.
  - `Interpreter` is not affected (its data survived).
- **Unplanned cold-reboot note:** An unplanned cold reboot occurred once (boot reason `reboot,rollback_staged_install(vendor.fingerprint-default)`) after four soft reboots within about 15 minutes. It happened again on 2026-12-24. The reason text matches Android's own recovery, which rolls back a pending update and restarts when a service (here the fingerprint service) stops four times within minutes. Leave a few minutes between soft reboots.

## 9. OfflineLanguageModel Is a Separate APK
- **Change:** From 1.11.3 the 3.13 GB `OfflineLanguageModel` (`com.samsung.android.offline.languagemodel` `4.0.01.19`) is not packed into the module zip. `build.sh` copies the unchanged APK next to the zip and lists both files in `SHA256SUMS`.
- **Use:** it is needed only for offline Interpreter translation. Put it in the phone's Download folder and the module installs it after the soft reboot, or install it yourself (tap the file, or `adb install`). It survives cold reboots. It is not available from Galaxy Store for the A36 ("This content isn't compatible").
- **Not tested:** whether Interpreter text translation works without it.

## 10. "Process system isn't responding" After a Soft Reboot
- **Symptom:** the message can appear while the phone shows "Phone is starting". It was logged 4 times on 24 December 2026, after soft reboots, first with 2.0.0-dev17. **Close app** restarts the system again.
- **What the logs show:** `init` uses almost a full CPU core, mostly in the kernel. `servicemanager` waits for `init` to start services, and the system threads `android.fg` and `android.display` wait for those services (Knox Guard, apexd). A touch is then not answered for 10 seconds. No stuck thread is in our code.
- **Likely cause:** Magic Mount. Our module adds new names to large folders (`system/priv-app`, `system/etc/permissions`, `system/lib64`), so Magic Mount mounts every stock file in them one by one: 1,420 mounts. `init` watches `/proc/mounts` and, for each new mount from a block device, searches `/sys/block` for its disk (`GetRootDisk` in AOSP `init/mount_handler.cpp`). A recording of one soft reboot shows `init` busy for about 2.5 minutes, with stacks in `newfstatat` on `/sys` paths. Samsung's own `init` was not read, so this is a strong match and not proof.
- **Not the cause:** mounts do not pile up over soft reboots; each target is mounted once.
- **Fix:** use Hybrid Mount in OverlayFS mode, not Magic Mount. It needs one mount per folder, and its mounts do not come from a block device. Measured on the phone on 24 December 2026:

  | Soft reboot with | Mounts | `init` CPU time |
  | --- | --- | --- |
  | Magic Mount rs, module on | 1,420 | 137 s |
  | no mount module, module off | 205 | under 7 s |
  | Hybrid Mount 6.3.0 (OverlayFS), module on | 208 | about 3 s |

- **Status:** fixed by the switch in the first soft reboot tested; the message did not appear.

## 11. Phone Lock (Knox Guard) After a Soft Reboot
- **Symptom:** on 24 December 2026, after a soft reboot with 2.0.0-dev21, the phone was locked with "Your phone is locked because Device Services was uninstalled without authorisation".
- **What the log shows:** the app (`com.samsung.android.kgclient`) was installed and enabled. The Knox Guard hardware service took 63 seconds to answer, and the lock was set within a second of the answer. At the soft reboot before, the same check passed. The likely reason is the busy `init` of section 10. A recorder for `init` was running at the time and may have made it slower.
- **What helped:** one normal restart (`adb reboot`), which starts the original system without root or module. The lock was gone. This is a single case; if the lock stays, contact whoever manages the lock.
- **Status:** with Hybrid Mount the start is fast again (section 10) and the lock did not come back in the first test.

## 12. Samsung DeX
- **Samsung's own button stays hidden:** SystemUI on this phone always treats the DeX tile as not available (`TileFeatureChecker.isAvailableCustomTile`), and no setting or flag changes that. Showing it would need changed copies of SystemUI and the launcher. The module has its own button instead, which opens the same screen list.
- **Wireless only:** the module turns on wireless DeX. DeX over a cable is not supported.
- **Laptop mouse in the Wireless Display window:** Windows offers a mouse, but Samsung's `libremotedisplay_wfd.so` accepts only the keyboard, and we found no setting for it. scrcpy with `--mouse=uhid --keyboard=uhid` works instead.
- **Smart View during DeX:** One UI says that Smart View cannot be opened while DeX is in use.
- **Not tested:** other wireless screens than a Redmi Fire TV and a Windows laptop.
