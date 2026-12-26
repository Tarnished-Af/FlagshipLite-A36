# On-Device Phone Test Results (User-Reported)

> **Verification note:** The hardware test results below were **reported by the device owner / maintainer** on physical hardware and were **not re-verified in this build environment**.

## Test Environment (User-Reported)
- **Device:** Samsung Galaxy A36 5G (`SM-A366E`)
- **Firmware:** `A366EXXUCDZIF` (One UI 9 / Android 17)
- **Root / Mount Stack:** `DFRoot` + KernelSU **Hybrid Mount**
- **Iteration method:** Soft reboot is sufficient when testing changes to `system/lib64/*.so` module-mounted libraries.

## Library Ablation Results (User-Reported, version 1.x)

Version 2.0.0 no longer uses any of these Galaxy S25 Ultra libraries.

| Test | Change Tested | Observed Result (User-Reported) | Build Decision |
| --- | --- | --- | --- |
| **Test 1 — Graphics / Runtime libs** | Remove `system/lib64/libui.so`, `system/lib64/libgui.so`, or `system/lib64/libandroid_runtime.so` | **Live blur disappears** when any of these three libraries is removed. | **Keep all 3** (`libui.so`, `libgui.so`, `libandroid_runtime.so`) from the Galaxy S25 Ultra (`SM-S938B`, `S938BXXUCDZIF`) donor firmware. |
| **Test 2 — C2PA library** | Remove `system/lib64/libC2paDps.camera.samsung.so` | **Visual Cloud Core (`com.samsung.android.visual.cloudcore`) crashes.** | **Keep** `libC2paDps.camera.samsung.so` from the Galaxy S25 Ultra (`SM-S938B`, `S938BXXUCDZIF`) donor firmware. |

## 2026-11-29 (Maintainer On-Device Test — SM-A366E `A366EXXUCDZIF`)

- **Built zip flash:** Passed; the patcher-generated `floating_feature.xml` has the same keys and values as before (only a trailing newline differs).
- **Features verified:** Blur, AOD, Photo Assist (AI Erase, Move, Object Eraser), AI selection, Now Brief, and natural-language search all work.
- **Interpreter:** text translation works; live audio translation does not work (not yet investigated; unknown whether it also fails on stock).
- **Dropped AI-model files:** Verified on `SM-A366E` (`A366EXXUCDZIF`): Object Eraser (stock `v6.3`) and the AI selection tool work as before.
- **Visual Cloud Core:** No Visual Cloud Core dialog.
- **Crash buffer:** Only contains the known stock `sem_daemon` message.
- **Action cold-reboot cycle:** Passed (`SmartSuggestions` disabled then re-enabled, version `7.3.30.7`, no crash).

## 2026-11-30 (Maintainer On-Device Test — SM-A366E `A366EXXUCDZIF`)

- **Built zip flash (`1.11.2`):** Passed.
- **Replaced XMLs & permissions:** All 4 replaced XMLs are active (sizes `622`, `1616`, `870`, and `436` bytes), with no "privileged permission" messages.
- **Crash buffer:** Clean.
- **Natural-language search:** After the cold-reboot reset the index was empty and MediaSearch had no media permissions (re-granted by hand in this test). With permissions granted, a newly taken photo was encoded and found by a Gallery search for its content (keyboard). Existing photos were not re-indexed during the test.
- **`boot-completed.sh` permission grant:** With the three media permissions revoked, running the script by hand logged three 'Granted ... to com.samsung.mediasearch for user 0' lines and all three showed `granted=true`. Execution at boot after a cold-reboot re-root has not been verified yet.
- **Interpreter:** Text translation works; live audio translation is still not working (unchanged; microphone permission is granted).

## 2026-12-24 (Own blur code — SM-A366E `A366EXXUCDZIF`, Magic Mount rs)

- **Own code, no Samsung libraries:** test module 0.3 and 0.4 started without new crashes. The log shows SystemUI and the launcher drawing blur through it.
- **Look:** same as with the three S25 Ultra libraries. `debug.a36blur.scale` visibly changes the strength.
- **Still wrong:** too strong in places, and wrong colors on the PIN pad (see [Known Issues](known-issues.md)).
- **2.0.0-dev2, 2.0.0-dev3:** installed and running. The gray layer of dev3 makes large blurs flatter, but too dark behind the PIN pad; with `debug.a36blur.tint 0` that background looks right. PIN buttons still show stray colors.
- **2.0.0-dev4:** PIN pad matches the stock look with the default settings. White notification text is unreadable over a bright video.
- **2.0.0-dev5: failed, do not use.** Black screen instead of blur, and no wallpaper: the new blur layer kept Android's default solid black fill. Fixed in 2.0.0-dev6.
- **2.0.0-dev6:** wallpaper and blur are back, and notifications look right over bright content. `debug.a36blur.cards 60` looked most natural and is the default since 2.0.0-dev7.
- **2.0.0-dev8:** blur follows the clock digits (321 boxes). Turning Animations and Now Brief back on, Photo Assist off and on, and a planned cold reboot with Action passed.
- **2.0.0-dev9:** the clock digits are bright and smooth, but paler than the stock preview.
- **2.0.0-dev10:** the light on the clock stayed white; `color` changed nothing.
- **2.0.0-dev11:** still white with a layered live wallpaper, for which Android has no colors; a fixed color (`rgb`) works.
- **2.0.0-dev12:** clock in the colors of a layered live wallpaper, purple to orange like the stock preview; the picture took under half a second.
- **2.0.0-dev12:** PIN buttons look good. The home screen edit look is the same as on S series phones. While the big clock stretches on the lock screen it is invisible until the animation ends.
- **2.0.0-dev12:** good with a still wallpaper; with a moving live wallpaper the clock keeps its first colors.
- **2.0.0-dev14:** Interpreter live audio works. The clock follows a moving live wallpaper, but its colors change in visible jumps. The big clock is still invisible while it stretches (still wallpaper): the log shows that One UI sends no clock shape for 0.5 to 0.9 seconds after waking.
- **2.0.0-dev15:** the clock colors follow a live wallpaper about half a second behind, which the maintainer accepts.
- **2.0.0-dev16:** Call Screening on a Wi-Fi call with `screening 1`: the greeting stays silent and stuck at its first words. On a call over the mobile network the greeting works; the caller also hears the microphone.
- **2.0.0-dev17:** one "system isn't responding" message right after the soft reboot, while the phone was at 97% CPU; no thread was in our code and it did not come back. In a screened mobile call the log shows the microphone muted, the whole greeting played, and the mute button working after the call was answered. Text Call works on Wi-Fi calls.
- **2.0.0-dev18:** Call Screening works on mobile and Wi-Fi calls: the caller hears the greeting and nothing of the room, and both sides hear each other after answering. A few calls soon after the soft reboot offered only Text Call; after that, 8 of 8 calls (4 locked, 4 unlocked) offered Call Screening.
- **2.0.0-dev21:** AI edits work with the A36's own C2PA library: a Generative edit saved as a copy contains the record. "Process system isn't responding" appeared after the soft reboot; the logs show the same message after 3 earlier soft reboots that day (Known Issues, last section).
- **2.0.0-dev21 on Hybrid Mount 6.3.0 (OverlayFS):** `a36ff check` reports no differences, our library is loaded in SystemUI and `system_server`, and the maintainer reports that all features work. The soft reboot is fast and shows no message.
- **2.0.0:** same code as 2.0.0-dev21; only the version number differs.
- **2.0.1-dev1:** the clock no longer disappears on waking: it comes plain and then fills with color, best with `waiting 35`. The app drawer has real blur again without Good Lock Home Up, but it and the home screen edit looked too heavy; `scale 25`, `tint 55` and `cards 0` look right there, `cards 60` for notifications.
- **2.0.1:** installed and running. In stacked notifications the edge of the card behind is visible through the front card.
- **2.0.2-dev1:** stacked notifications look right and everything else works. 2.0.2 has the same code.
- **2.1.0-dev2:** Samsung DeX on a Windows laptop: **Connect a screen** on the module screen opens Samsung's list, and picking the laptop starts DeX. Apps open in windows and the touchpad works.
- **2.1.0-dev3:** the DeX button works and the touchpad opens by itself after connecting. The laptop's keyboard types in DeX, and scrcpy passes on its mouse and keyboard. DeX also works with Android's freeform windows setting (`enable_freeform_support`) removed. DeX also works on a Redmi Fire TV, and Smart View still mirrors the normal phone screen there. Not tested: turning DeX off again.
- **2.1.0:** same code as 2.1.0-dev3; only the version number differs.
- **2.1.0 after a normal restart without root:** the DeX button and the screen list still work, but the touchpad does not open.
- **2.0.0-dev:** flash over 1.11.2, and turning Animations, Live blur and Now Brief off, passed.

## Summary
- `libC2paDps.camera.samsung.so` from the S25 Ultra was required until 2.0.0-dev20; see [Known Issues](known-issues.md), section 1, for the reason and the fix.
- 34 AI-model files are not shipped. 30 are byte-identical to stock A366EXXUCDZIF. The other 4 differ from stock: 2 objectremoval files (v6.2; the phone's stock model is v6.3) and 2 ailassomatting files (not present in stock). The phone uses its own models. Verified on SM-A366E (A366EXXUCDZIF): Object Eraser and the AI selection tool work as before.
