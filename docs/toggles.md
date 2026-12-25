# Feature Toggles

**Status:** tested on a computer with stand-in files (`tests/toggles.sh`). On the phone, Animations, Live blur, Now Brief and Photo Assist were switched off and Animations, Now Brief and Photo Assist back on; the other switches have not been tried there one by one.

## Features

| Name | Files | Flags |
| --- | --- | --- |
| `animations` | none | launcher animation type |
| `aod_wallpaper` | none | the 3 AOD flags |
| `live_blur` | our `libcompiler_rt.so`, `system.prop` | 3D surface transition, Relumino, wide color |
| `galaxy_ai_core` | `SamsungAiCore` and its 2 XMLs | AI version, native AI switch |
| `photo_assist` | `PhotoEditor` (installed to `/data`) | none |
| `now_brief` | `SamsungSmartSuggestions` | Now Brief, Now Nudge, personalized data |
| `nl_search` | `MediaSearch` with 4 libraries and 3 XMLs, `SemanticSearchCore` | the 2 search flags |
| `interpreter` | `BixbyInterpreter` and its 3 XMLs | interpreter |
| `offline_llm` | none (the model is a separate APK) | the 3 language model flags |
| `camera_share` | `HWResourceShare` and its 2 XMLs | none |
| `camera_gallery` | none | 13 camera, Gallery and media flags |
| `dex` | our `DexButton` app (installed to `/data`) | DeX mode |
| `extras` | none | battery health, app casting, voice memo, transition sound |

File assignments are in `manifest.json` and flag assignments in `patch/feature_flags.tsv`. Files are certain, because each belongs to a named app or library. Some flags are grouped by name only: `camera_gallery`, `extras`, and `PERSONALIZED_DATA_CORE` under `now_brief`.

`SEC_FLOATING_FEATURE_GRAPHICS_SUPPORT_3D_SURFACE_TRANSITION_FLAG` belongs to `live_blur` on purpose. It switches the phone from still-image blur to live blur, which is empty in the stock libraries. So it must never be on without our blur code.

No feature is known to strictly require another. `recommends=` in a feature file only prints a note.

## How it works

1. The zip carries all files under `payload/`. Nothing there is mounted.
2. `bin/a36ff apply` builds a new `system/` folder from hard links to the enabled files, writes `floating_feature.xml` and `system.prop`, sets owner and SELinux labels, and swaps the folder in. Any failure before the swap leaves the module as it was.
3. The old folder may still be mounted, so it is moved to `.old/` and deleted only after a full reboot.
4. The flag file is always built from a stock copy made at flash time, with all 37 known keys set to either the feature value or the stock value. Stock values are those of `A366EXXUCDZIF`.

Nothing reboots by itself.

## What turning a feature off does

- **Apps that stock does not have** (AI Core, MediaSearch, Semantic Search Core, Interpreter, HW Resource Share): Android deletes a system app's data when the app is missing at boot. This is Android's own behavior and also happens at every cold reboot; see [Known Issues](known-issues.md), section 8.
- **Smart Suggestions:** disabled for user 0 before the folder is swapped, because the older stock version can crash if it comes back enabled. Stock ships it disabled.
- **Photo Editor:** goes back to the stock version after the soft reboot.
- **OfflineLanguageModel:** is uninstalled after the soft reboot, together with its data.
- **Samsung DeX:** the DeX button app is uninstalled after the soft reboot.
- **Live blur:** its `system.prop` values stay in memory until a cold reboot.

## Zips without Samsung files

`build.sh --no-apks` packs none of the 7 APKs. The zip then holds no Samsung files at all.

- A feature with missing files stays switched on but waits, and the rest of the module works. Animations, AOD wallpaper, Camera and Gallery extras, Small extras and the language model flags need no system files.
- The module screen shows a **Download** button for each missing APK. It opens an APKMirror search for the exact version. If the page offers several variants, take the arm64-v8a one with the size shown on the module screen.
- Leave the files in Download (or one folder inside it) under any name, then tap **Add found files**. Files already there when you flash the zip are added right away. Size and SHA-256 must match `features/needs.tsv`; anything else is refused.
- The 4 MediaSearch libraries are taken out of its APK.
- Files are kept when you flash a newer version, including files from version 1.x.

Commands: `a36ff files` lists what is missing, `a36ff import` adds what is in Download.

## Apps in `/data`

`photo_assist`, `offline_llm` and `dex` each have an app that lives in `/data`. `build.sh` writes the list to `features/apps.tsv` from `manifest.json`.

- **Install:** `boot-completed.sh` installs the app after the soft reboot if the feature is on and the app is missing or older. The DeX button is our own app and always comes from the zip. Photo Editor comes from the zip, or from Download with a `--no-apks` zip such as the release. The language model is 3.13 GB, so the module looks for it in the phone's Download folder under any file name, and checks its size and SHA-256 before installing. After that the file in Download can be deleted.
- **Buttons:** the module screen shows **Download** (opens an APKMirror search for the exact version) when the file is missing, and **Install now** when it is there. The command is `a36ff install offline_llm`.
- **Remove:** happens only when you switch the feature off, once, after the next soft reboot. Switching it back on before the reboot cancels it. An app you later install by hand is left alone.

## Setting up after a factory reset

These steps have not been tested on a freshly reset phone. The setup screens may also offer or force a firmware update, which the module does not support.

Before the reset, keep these on your PC: the module zip, the 8 Samsung APKs (with a `--no-apks` zip), and the DFRoot, KernelSU Manager and Hybrid Mount files. Make sure you know your Google and Samsung account passwords; the phone can ask for them after the reset.

1. Finish the phone's setup with internet on, and keep the firmware at `A366EXXUCDZIF`. Turn off automatic system updates.
2. Copy the module zip and all APKs to the phone's Download folder first. The module takes the APKs from there while it is being flashed, so one soft reboot is enough.
3. In DFRoot tap the gear icon, set **Auto Soft Reboot** and **Start at Boot** to off, go back and tap **Launch Root**.
4. In KernelSU Manager install Hybrid Mount and choose **OverlayFS**, not Magic. Then flash the module zip. Everything is on by default.
5. Soft reboot, and do not touch the screen until "Phone is starting" is gone. Photo Editor and the language model install by themselves; the language model can take a few minutes. Progress is in `/data/local/tmp/a36flagship.log`.
6. In KernelSU Manager > Superuser, turn **Umount modules** off for the apps listed on the module screen. The module cannot do this step, because KernelSU has no command for it.
7. Run `a36ff check`. If you do not want a feature, switch it off on the module screen, tap **Apply**, and soft reboot once more.

## Phone test order

Change one feature per soft reboot. After each: `a36ff check`, `adb logcat -b crash -d`, and the permission comparison.

1. Flash with everything on. `a36ff check` must report no differences, and all features must work.
2. `animations` off, then on. This proves that toggling works at all with your mount module.
3. `aod_wallpaper`, `extras`, `camera_gallery`, `offline_llm`.
4. `camera_share`, `interpreter`, `nl_search`, `photo_assist`, `galaxy_ai_core`.
5. `now_brief`, then `live_blur`.

If `check` prints `LEFTOVER` after a soft reboot, the mount module kept an old mount; do a cold reboot and re-root.

To go back, flash the 1.11.3 zip over this one.
