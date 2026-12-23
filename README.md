# FlagshipLite-A36

Author: **Tarnished-Af**

Inspired by [enderbk0/a36toflagship](https://github.com/enderbk0/a36toflagship) (v1.0.7) and [ducthoe/A56-To-Flagship](https://github.com/ducthoe/A56-To-Flagship)

A KernelSU module for the Samsung Galaxy A36 5G (`SM-A366E`, `A366EXXUCDZIF`, One UI 9 / Android 17) that enables Galaxy AI features (Photo Assist, Now Brief, Interpreter text translation, natural-language Gallery search), live blur, HighEnd launcher animations and AOD fullscreen. Each feature has its own on/off switch (see [Turning Features On and Off](#turning-features-on-and-off)). Version 2.0.0-dev: the switches have **not been tested on a phone yet**; the last phone-tested release is 1.11.3. Tested items are listed in [`docs/phone-tests.md`](docs/phone-tests.md).

> **No Samsung files are included in this repository.**
> This repository contains only the module scripts (`module/`), `build.sh`, `tests/`, documentation (`docs/`), `patch/floating_feature.patch.tsv`, and `manifest.json` describing the required external Samsung APKs and hash-verified donor firmware files.

## Device, Firmware & Requirements

| Component | Tested Configuration |
| --- | --- |
| **Device** | Samsung Galaxy A36 5G (`SM-A366E`), codename `a36xq`, Snapdragon `sm6475` |
| **OS / UI** | Android 17 / One UI 9 |
| **Firmware Build** | `A366EXXUCDZIF` (security patch `2026-09-05`) |
| **Kernel** | `6.6.118-android15-8` |
| **Bootloader / Knox** | Bootloader locked, Knox intact, SELinux Enforcing |
| **Root Stack** | `diabl0w/DFRoot v4.7` (temporary in-memory root) + KernelSU (`diabl0w` Samsung fork v2.2 / `32687`) + **Hybrid Mount** (OverlayFS) |

- **Firmware Scope:** Tested only on `SM-A366E` with `A366EXXUCDZIF`; other firmware may break.
- **Requirements:** `DFRoot` temporary root and `KernelSU` with **Hybrid Mount** (OverlayFS) enabled.
- **Disk Space:** Reserve **~10–12 GB** of free internal storage for copying/staging the ~0.7 GB module zip and the separate 3.13 GB `OfflineLanguageModel` APK, installing `PhotoEditor` (`3.9.09.16`) and `OfflineLanguageModel` (`4.0.01.19`) to `/data/app/`, and package extraction/cache overhead.

See [`docs/tested-on.md`](docs/tested-on.md) for the tested device and reboot environment details.

## Supplying External Inputs

Because no Samsung binaries are distributed here, you must supply two external inputs:

### 1. Donor firmware: Samsung Galaxy S25 Ultra (SM-S938B), build S938BXXUCDZIF

- **Model:** `SM-S938B`
- **Version:** `S938BXXUCDZIF/S938BOXMCDZIF/S938BXXUCDZIF/S938BXXUCDZIF`
- **Fingerprint:** `samsung/pa3qxxx/qssi_64:17/CP2A.260605.016/S938BXXUCDZIF:user/release-keys`
- **Security Patch:** `2026-09-05`

Download that firmware yourself with a tool of your choice (for example `samloader`):

```sh
samloader check-update -m SM-S938B -r INS --all
# pick version "S938BXXUCDZIF/S938BOXMCDZIF/S938BXXUCDZIF/S938BXXUCDZIF"
samloader download -m SM-S938B -r INS -v "S938BXXUCDZIF/S938BOXMCDZIF/S938BXXUCDZIF/S938BXXUCDZIF" -d <dir>
```

(Check `samloader download --help` if unsure.) Extract the 10 files below from the `system` partition and put them in any folder (nested subdirectories or arbitrary filenames are fine; `build.sh --donor-dir` finds them recursively by size and SHA-256). Samsung may remove old builds from its servers, so the hashes are the contract; any firmware that yields the same hashes works. See [`docs/donor-firmware.md#extracting-the-10-files-linux`](docs/donor-firmware.md#extracting-the-10-files-linux) for the Linux extraction steps and [`docs/donor-firmware.md`](docs/donor-firmware.md) for donor comparison details.

| Module Path | Size (bytes) | SHA-256 |
| --- | --- | --- |
| `system/lib64/libC2paDps.camera.samsung.so` | `10556560` | `25c8265fa1419ca446fdf52d114a430b870bdb38d8617b3a3215e66941a63d6e` |
| `system/lib64/libandroid_runtime.so` | `3271472` | `94426b4178088372552ecbb35905bd4ebfe3ce726cbe751690b72c618e1c3125` |
| `system/lib64/libgui.so` | `2135728` | `fdb8022f3534febf7347d326ad7f970ce0040e4ab5e01dd0738e90b8e2240383` |
| `system/lib64/libui.so` | `444088` | `30fc07ae3cb609b17c011675b18c862b20eed3fd20be8a50e539cb5ecf509958` |
| `system/etc/permissions/privapp-permissions-com.samsung.android.aicore.xml` | `508` | `2869c5b76787f90c5b3c12a6780912bc20b0541602694c8fd0fc8ae4c029a18b` |
| `system/etc/permissions/privapp-permissions-com.samsung.android.app.interpreter.xml` | `622` | `d08fe8d6b9134c4c694c0205fc86cb1617aba12f11218d1cc415b537ffa2b742` |
| `system/etc/permissions/privapp-permissions-com.samsung.android.hwresourceshare.xml` | `2760` | `f533373ad897ba844be71273ea74cf1b826c6ccf0f446048498a8f3e609db6ab` |
| `system/etc/permissions/privapp-permissions-com.samsung.mediasearch.xml` | `1616` | `0e1981b706b25cf5c20eda8b7691e08eeaefa47ae6103f529baea8ffd89212ef` |
| `system/etc/permissions/signature-permissions-com.samsung.android.app.interpreter.xml` | `870` | `32ef516780a5d071f14c299dc3972964a12cb57491182499b49824bb5e21ed7f` |
| `system/etc/sysconfig/preinstalled-packages-com.samsung.android.hwresourceshare.xml` | `436` | `11cff3228125df48fa4f8f5d99e0f8175899400404261da7cd301bdc97bff6cf` |

### 2. Required Samsung APKs

Place all 8 Samsung APKs below in a directory (nested subdirectories or symlinks are fine; `build.sh` matches recursively by package name and `versionCode`):

| App Name | Package | versionName | versionCode | sha256 |
| --- | --- | --- | --- | --- |
| Bixby Interpreter | `com.samsung.android.app.interpreter` | `1.2.15.14` | `121514000` | `e8a9dc63adf81c4f19e86c638bde0ea7cca62a5438cd7d9680bc3648b91078d3` |
| HW Resource Share | `com.samsung.android.hwresourceshare` | `1.9.00.13` | `190001013` | `669f8b75ee873e88185edeaffcd28444a1a6dd913d919451f6f511bd9e15f325` |
| Media Search | `com.samsung.mediasearch` | `9.0.00.11` | `900000011` | `c27313210c0e81101a83545e521aa3d3e79dc1d5b9ca27bd96ffb0802214ebc3` |
| Samsung AI Core | `com.samsung.android.aicore` | `2.1.09.57` | `210957300` | `8b23504d5ae6e48f3b5a44e035dee99c6996422baa16b5b09b763f455ab2d546` |
| Samsung Smart Suggestions | `com.samsung.android.smartsuggestions` | `7.3.30.7` | `733007000` | `b9e83520c23a492f03c2973a0505dd27046a1fa45748dacb74c966e9f4ab0da1` |
| Semantic Search Core | `com.samsung.android.ssco` | `1.0.00.1` | `100001000` | `1f6c227721706779bc8ff1ef61c96fdf477ed29d0e03562d6bd954c7827b4c2c` |
| Photo Editor | `com.sec.android.mimage.photoretouching` | `3.9.09.16` | `390916100` | `0fcf05f0f79c1cea1ca5871d6b22a0b3966c458529e22b37584153f026c39486` |
| Offline Language Model | `com.samsung.android.offline.languagemodel` | `4.0.01.19` | `400119000` | `56efb95e93b31201447e0348c323e7138962e2e673ada282d4311e4668f889b2` |

`OfflineLanguageModel` is optional for the build (see [Release files](#release-files)); the other 7 are required. Download each from APKMirror by searching the package name and version. The file name can differ; only the sha256 and the Samsung signing certificate matter, and build.sh refuses anything that does not match.

All 8 APKs verify under APK Signature Scheme v3 with Samsung signing certificate SHA-256:
`34:DF:0E:7A:9F:1C:F1:89:2E:45:C0:56:B4:97:3C:D8:1C:CF:14:8A:40:50:D1:1A:EA:4A:C5:A6:5F:90:0A:42`

## Release files

A build produces two files plus a checksum list in the `--out` folder:

- `FlagshipLite-A36-<version>.zip` is the KernelSU module (about 0.7 GB). It bundles `PhotoEditor` (`3.9.09.16`) but not `OfflineLanguageModel`.
- `OfflineLanguageModel_4.0.01.19.apk` (3.13 GB) is the unchanged APKMirror file, copied next to the zip. It is needed only for offline Interpreter translation. Put it in the phone's Download folder and the module installs it, or install it yourself (tap the file, or `adb install OfflineLanguageModel_4.0.01.19.apk`). It then survives cold reboots. It is not available from Galaxy Store for the A36 ("This content isn't compatible").
- `SHA256SUMS` lists the sha256 of both files (`sha256sum -c SHA256SUMS`).

Whether Interpreter text translation works without `OfflineLanguageModel` has **not been tested**.

## Building the Module Zip

Developed and tested on Linux; requires POSIX `sh`, `python3`, `aapt2` (or `aapt`), and `apksigner` (or `openssl`). Options: `--apks <dir> --donor-dir <dir> --out <dir> [--force]`. The zip is written to `--out` as `FlagshipLite-A36-<version>.zip` (with the separate `OfflineLanguageModel` APK and `SHA256SUMS` next to it) (`FlagshipLite-A36-2.0.0-dev.zip` for this version).

```sh
./build.sh --apks /path/to/apks --donor-dir /path/to/donor --out /path/to/output
```

To leave the APKs out and download them from the module screen instead:

```sh
./build.sh --no-apks --donor-dir /path/to/donor --out /path/to/output   # firmware files included
./build.sh --no-apks --out /path/to/output                              # no Samsung files at all
```

See [`docs/toggles.md`](docs/toggles.md#zips-without-samsung-files) for how the module picks up the files.

`build.sh` verifies every APK's `package`, `versionCode`, byte size, SHA-256, and `apksigner` certificate against [`manifest.json`](manifest.json), extracts and SHA-256 verifies the 4 `MediaSearch` `.so` libraries from `MediaSearch.apk`, generates the 4 reproducible XMLs with `aapt2`, verifies the 10 donor files inside `--donor-dir` against [`manifest.json`](manifest.json), refuses to overwrite an existing output zip unless `--force` is passed, and creates a Zip64-enabled module archive without modifying any input files. See [`docs/manifest-schema.md`](docs/manifest-schema.md) and [`docs/xml-generator.md`](docs/xml-generator.md) for schema and XML generation details.

## Installation & Reboot Workflow

1. **Take a backup first** before flashing or modifying system overlays.
2. Build the module zip using `./build.sh` as shown above, then copy the resulting zip to your phone's internal storage.
3. Ensure temporary root is active (`DFRoot -> Run`), then open **KernelSU Manager > Modules > Install from storage** and select the built zip.
4. After flashing completes, perform a **Soft Reboot** (**KernelSU Manager -> Soft Reboot**) to activate the module mounts while keeping `DFRoot` loaded.

### Soft Reboot vs. Cold Reboot (Action Button)

- **Soft Reboot** (**KernelSU Manager -> Soft Reboot**): Keeps `DFRoot` temporary root and KernelSU OverlayFS mounts active across the UI restart. Use this for normal reboots after module updates or configuration changes.
- **Cold Reboot**: Clears `DFRoot` and all KernelSU mounts, booting back to stock `/system` (while `/data` changes persist).
  - **Before a planned cold reboot:** Open **KernelSU Manager > Modules**, tap the module's **Action** button, and press **Volume Down** to confirm. This runs `module/action.sh`, which disables `com.samsung.android.smartsuggestions` for user 0, waits 11 seconds for `PackageManager` to flush `package-restrictions.xml`, syncs, and reboots cleanly without triggering the stock `Resources$NotFoundException` crash.
  - **After a cold reboot:** Run **DFRoot -> Run**, then perform **KernelSU Manager -> Soft Reboot**. `module/boot-completed.sh` will automatically re-enable `com.samsung.android.smartsuggestions` for user 0 on the rooted boot.

### Troubleshooting

- A cold reboot always returns the device to stock `/system` (clearing `DFRoot` and KernelSU mounts).
- The module can be disabled or removed in **KernelSU Manager > Modules** if an issue occurs.

## Turning Features On and Off

Everything is on after a fresh flash, which matches 1.11.3. To change that, open the module's screen in **KernelSU Manager > Modules**, or use a root shell:

```sh
F=/data/adb/modules/a36_flagship_clean/bin/a36ff
su -c "$F list"
su -c "$F off live_blur"
su -c "$F check"      # after the soft reboot: does the phone match your choices?
```

Changes take effect after a **soft reboot**, which you start yourself. Choices are kept in `/data/adb/a36flagship/features.conf` and survive flashing a new version. Photo Editor and the language model are installed and removed with their features; after a factory reset, follow [these steps](docs/toggles.md#setting-up-after-a-factory-reset). See [`docs/toggles.md`](docs/toggles.md) for what each feature contains and what turning it off does to app data.

## KernelSU Umount-OFF Package List

Keep global **Umount modules = ON** in KernelSU Manager, and set **Umount modules = OFF** in **KernelSU Manager > Superuser** for these **8 packages** (see [`docs/umount-off.md`](docs/umount-off.md)):

- `com.samsung.android.aicore`
- `com.samsung.android.hwresourceshare`
- `com.samsung.mediasearch`
- `com.samsung.android.ssco`
- `com.samsung.android.app.interpreter`
- `com.samsung.android.smartsuggestions`
- `com.sec.android.mimage.photoretouching`
- `com.samsung.android.visual.cloudcore`

## What This Edition Changes

- **34 AI-model files dropped (`system/etc/{ailasso,ailassomatting,inpainting,objectremoval,reflectionremoval,shadowremoval,style_transfer}`):**
  - 30 `.tflite`/`.info` files are byte-identical to stock `A366EXXUCDZIF` and do not need to be overlaid.
  - 2 `objectremoval` files (`12-12_PhotoEditor_ObjectEraser_v6.2.tflite`, `objecteraser.info`) and 2 `ailassomatting` files (`12-31_PhotoEditor_AILassoMatting_v7.0.tflite`, `ailassomatting.info`) are omitted; verified on SM-A366E (A366EXXUCDZIF): Object Eraser (stock v6.3) and the AI selection tool work as before.
- **`MediaSearch` native libraries extracted from APK:** The 4 `.so` libraries (`libmediasearch.so`, `libsentencepiece.so`, `libsse_semantic.so`, `libtensorflowlite_jni.so`) are extracted directly from `lib/arm64-v8a/` inside the user's `MediaSearch.apk` into `system/priv-app/MediaSearch/lib/arm64/` and SHA-256 verified rather than pulled from a separate archive.
- **4 XMLs generated from APKs:** `default-permissions-com.samsung.mediasearch.xml` and `preinstalled-packages-com.samsung.{android.aicore,android.app.interpreter,mediasearch}.xml` are generated by `build.sh` using `aapt2` and fixed AOSP templates.
- **On-device `floating_feature.xml` patching:** No Samsung `floating_feature.xml` is stored in the repo or module zip. At flash time, `module/customize.sh` patches the phone's own `/system/etc/floating_feature.xml` using `patch/floating_feature.patch.tsv` (36 keys differing from stock `A366EXXUCDZIF`), checks that the result is well-formed with every patched key present exactly once, sets `u:object_r:system_file:s0`, and aborts the flash instead of installing a broken file.
- **Stock-identical XMLs dropped:** 6 XML overlays identical in content to stock `A366EXXUCDZIF` (`smartsuggestions` x4, `photoretouching` x2) are omitted; only the 10 active XMLs (`4` generated + `6` donor) are included.
- **Updated `PhotoEditor` bundled via `assets/apks/`:** `PhotoEditor` (`3.9.09.16`) is staged at `assets/apks/PhotoEditor_3.9.09.16.apk` and installed to `/data/app/` on rooted boot by `module/boot-completed.sh` (never downgrading). The full `OfflineLanguageModel` (`4.0.01.19`, 3.13 GB) is a separate release file, see [Release files](#release-files).
- **Safe cold-reboot automation, properties & SELinux setup:** `module/action.sh` disables `com.samsung.android.smartsuggestions` for user 0 before planned cold reboots so stock boot stays clean, and `module/boot-completed.sh` re-enables it on the next rooted boot and also grants missing `MediaSearch` runtime permissions (added in 1.11.2; verified by running the script by hand, boot-time execution after a cold-reboot re-root is not yet verified). `module/system.prop` is byte-identical to the upstream file (5 property lines) and enables surface blur and wide color properties, and `module/customize.sh` sets `system_file` / `system_lib_file` SELinux contexts.

## Known Issues

- **Donor firmware dependency:** 10 files come from the Galaxy S25 Ultra (`SM-S938B`, `S938BXXUCDZIF`) donor firmware, hash-verified (4 `system/lib64/*.so` libraries confirmed required in on-device phone tests + 6 XML configs).
- **Lockscreen clock water-drop blur:** Enabling the water-drop glass blur toggle blurs the full lockscreen wallpaper instead of clipping to clock glyphs; keep the water-drop toggle OFF (general system blur works normally).
- **Call Screening kept OFF:** Live Call Screening TTS produces silence on the remote call leg due to Qualcomm audio HAL mode handling (Direct Voicemail and Text Call work normally).
- **Interpreter live audio translation:** does not work (text translation works); not yet investigated.
- **Uneven blur strength:** Background blur strength is uneven across surfaces: lockscreen keypad too strong, home-screen edit too strong, notification shade too weak.
- **SmartSuggestions cold-reboot crash:** Booting unrooted to stock while `SmartSuggestions` `7.3.30.7` is enabled triggers a `Resources$NotFoundException`; use KernelSU Manager's **Action** button before planned cold reboots.
- **Cold reboot resets `MediaSearch`:** it does not exist in stock, so a cold reboot removes it and its data and it is installed fresh at the next rooted boot. Natural-language Gallery search then finds only photos taken after the reset; existing photos were not re-indexed during testing; runtime permissions are re-granted by `boot-completed.sh` (verified by running the script by hand; execution at boot not yet verified). See [`docs/known-issues.md`](docs/known-issues.md), section 8.
- **Bundled APK auto-install testing scope:** Auto-install of the bundled `PhotoEditor` (`assets/apks/PhotoEditor_3.9.09.16.apk` via `module/boot-completed.sh`) was only tested on a phone that already had it installed.
- **OfflineLanguageModel is a separate APK:** it is not in the module zip and must be installed by hand once; whether Interpreter text translation works without it has not been tested. See [Release files](#release-files).

See [`docs/known-issues.md`](docs/known-issues.md) for technical details and [`docs/phone-tests.md`](docs/phone-tests.md) for on-device test results.

## Disclaimer

- **Use at your own risk.** Flashing root modules and system overlays carries a risk of bootloops, data loss, or soft-bricking; no warranty is provided.
- **Not affiliated with Samsung.** Samsung and Galaxy are trademarks of Samsung Electronics Co., Ltd. All third-party trademarks, product names, and APKs belong to their respective owners.
- **Do not redistribute the zip you build.** It contains Samsung APKs and libraries and is for your own device only.

## Credits

Inspired by [enderbk0/a36toflagship](https://github.com/enderbk0/a36toflagship) (v1.0.7) and [ducthoe/A56-To-Flagship](https://github.com/ducthoe/A56-To-Flagship)

See [`NOTICE.md`](NOTICE.md) for details.
