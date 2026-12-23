# Feature Toggles

**Status:** tested on a computer with stand-in files (`tests/toggles.sh`), not yet on a phone.

## Features

| Name | Files | Flags |
| --- | --- | --- |
| `animations` | none | launcher animation type |
| `aod_wallpaper` | none | the 3 AOD flags |
| `live_blur` | `libgui`, `libui`, `libandroid_runtime`, `system.prop` | 3D surface transition, Relumino, wide color |
| `galaxy_ai_core` | `SamsungAiCore` and its 2 XMLs | AI version, native AI switch |
| `photo_assist` | `PhotoEditor` (installed to `/data`), `libC2paDps` | none |
| `now_brief` | `SamsungSmartSuggestions` | Now Brief, Now Nudge, personalized data |
| `nl_search` | `MediaSearch` with 4 libraries and 3 XMLs, `SemanticSearchCore` | the 2 search flags |
| `interpreter` | `BixbyInterpreter` and its 3 XMLs | interpreter |
| `offline_llm` | none (the model is a separate APK) | the 3 language model flags |
| `camera_share` | `HWResourceShare` and its 2 XMLs | none |
| `camera_gallery` | none | 13 camera, Gallery and media flags |
| `extras` | none | battery health, app casting, voice memo, transition sound |

File assignments are in `manifest.json` and flag assignments in `patch/feature_flags.tsv`. Files are certain, because each belongs to a named app or library. Some flags are grouped by name only: `camera_gallery`, `extras`, and `PERSONALIZED_DATA_CORE` under `now_brief`.

`SEC_FLOATING_FEATURE_GRAPHICS_SUPPORT_3D_SURFACE_TRANSITION_FLAG` belongs to `live_blur` on purpose. With the stock libraries this flag removed all blur, so it must never be on without the donor libraries.

No feature is known to strictly require another. `recommends=` in a feature file only prints a note.

## How it works

1. The zip carries all files under `payload/`. Nothing there is mounted.
2. `bin/a36ff apply` builds a new `system/` folder from hard links to the enabled files, writes `floating_feature.xml` and `system.prop`, sets owner and SELinux labels, and swaps the folder in. Any failure before the swap leaves the module as it was.
3. The old folder may still be mounted, so it is moved to `.old/` and deleted only after a full reboot.
4. The flag file is always built from a stock copy made at flash time, with all 36 known keys set to either the feature value or the stock value. Stock values are those of `A366EXXUCDZIF`.

Nothing reboots by itself.

## What turning a feature off does

- **Apps that stock does not have** (AI Core, MediaSearch, Semantic Search Core, Interpreter, HW Resource Share): Android deletes a system app's data when the app is missing at boot. This is Android's own behavior and also happens at every cold reboot; see [Known Issues](known-issues.md), section 8.
- **Smart Suggestions:** disabled for user 0 before the folder is swapped, because the older stock version can crash if it comes back enabled. Stock ships it disabled.
- **Photo Editor and OfflineLanguageModel:** stay installed in `/data`. Remove them yourself if you want.
- **Live blur:** its `system.prop` values stay in memory until a cold reboot.

## Phone test order

Change one feature per soft reboot. After each: `a36ff check`, `adb logcat -b crash -d`, and the permission comparison.

1. Flash with everything on. `a36ff check` must report no differences, and all features must work as in 1.11.3.
2. `animations` off, then on. This proves that toggling works at all with your mount module.
3. `aod_wallpaper`, `extras`, `camera_gallery`, `offline_llm`.
4. `camera_share`, `interpreter`, `nl_search`, `photo_assist`, `galaxy_ai_core`.
5. `now_brief`, then `live_blur`.

If `check` prints `LEFTOVER` after a soft reboot, the mount module kept an old mount; do a cold reboot and re-root.

To go back, flash the 1.11.3 zip over this one.
