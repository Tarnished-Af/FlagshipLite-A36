<p align="center">
  <img src="docs/images/banner.jpg" alt="FlagshipLite A36: quick panel, lock screen and glass clock on a Galaxy A36 5G" width="100%">
</p>

# FlagshipLite A36

A KernelSU module that brings Galaxy S features to the Samsung Galaxy A36 5G: live blur, wireless Samsung DeX, Galaxy AI, Call Screening, Now Brief and smoother animations. Every feature has its own switch.

**Version 2.1.0** · by **Tarnished-Af** · [Download](https://github.com/Tarnished-Af/FlagshipLite-A36/releases) · [Install](#install) · [Known issues](#known-issues)

> [!WARNING]
> - **Only for `SM-A366E` with firmware `A366EXXUCDZIF`** (One UI 9, Android 17). The blur code is made for this exact build.
> - **Use Hybrid Mount in OverlayFS mode, not Magic Mount.** Magic Mount makes the phone start very slowly.

The repository and the release zip contain **no Samsung files**. You download the Samsung apps yourself, and the module checks each one before using it.

## Screenshots

| Quick panel blur | Recents blur | App drawer blur | Home screen edit blur |
| :---: | :---: | :---: | :---: |
| <img src="docs/images/quick-panel.webp" alt="Quick panel with live blur" width="200"> | <img src="docs/images/recents.webp" alt="Recent apps screen with live blur" width="200"> | <img src="docs/images/app-drawer.webp" alt="App drawer with live blur" width="200"> | <img src="docs/images/home-edit.webp" alt="Home screen edit with live blur" width="200"> |

| Glass clock | Stretched glass clock | Always On Display |
| :---: | :---: | :---: |
| <img src="docs/images/glass-clock.webp" alt="Lock screen with a glass clock over a wallpaper" width="200"> | <img src="docs/images/lock-screen.webp" alt="Lock screen with a tall glass clock over a sunset wallpaper" width="200"> | <img src="docs/images/always-on.webp" alt="Always On Display with the wallpaper character on black" width="200"> |

| Call Screening | Galaxy AI settings | Module screen | A36 Optimiser |
| :---: | :---: | :---: | :---: |
| <img src="docs/images/call-screening.webp" alt="Call Screening playing its greeting" width="200"> | <img src="docs/images/galaxy-ai.webp" alt="The Galaxy AI settings menu on the phone" width="200"> | <img src="docs/images/module-screen.webp" alt="Module screen with a switch for each feature" width="200"> | <img src="docs/images/optimiser.webp" alt="A36 Optimiser screen with its Optimise button and switches" width="200"> |

The Galaxy AI menu also shows features that FlagshipLite may not add or that were not tested. [What works](#what-works) is the list to go by.

### Wireless DeX working

<img src="docs/images/wireless-dex.jpg" alt="Wireless Samsung DeX desktop with taskbar, app icons and a blurred folder" width="100%">

Wireless Samsung DeX cast from the A36 to an external screen, with live blur. Setup steps are under [Samsung DeX](#samsung-dex).

## What works

Tested on the maintainer's phone with Hybrid Mount 6.3.0:

| Feature | What you get |
| --- | --- |
| **Live blur** | Real-time blur in the notification shade, quick panel, PIN pad, app drawer, Recents and home screen edit |
| **Samsung DeX** | A computer-like desktop on a wireless screen, with the phone as touchpad. Tested on a Redmi Fire TV and a Windows laptop. [How to use it](#samsung-dex) |
| **Glass clock** | The lock screen clock blurs and tints what is behind it, also over a live wallpaper |
| **Call Screening** | The caller hears the greeting on mobile and Wi-Fi calls |
| **Photo Assist** | Generative edit, object eraser and AI selection, with the "edited with AI" record kept in the photo |
| **Interpreter** | Text and live audio translation |
| **Now Brief** | Now Brief, Now Nudge and the newer Smart Suggestions |
| **Gallery search** | Find photos by describing them |
| **Launcher animations** | The HighEnd animation set |
| **Always On Display** | Full-screen wallpaper with the clock transition |

These are switched on too, but have no separate test result yet:

| Feature | What it adds |
| --- | --- |
| **Camera Share** | Share the camera with nearby Galaxy devices |
| **Camera and Gallery extras** | Best Face, face restoration, AI upscaler, star trails and other flags |
| **Small extras** | Battery health, Smart View app casting, voice memo mode, transition sound |
| **Offline language model** | Lets apps use the on-device model; needs a separate 3.13 GB app |

Call Screening, Interpreter live audio and AI photo edits need **Live blur on**, because their fixes are in the same library.

## What you need

| | Tested with |
| --- | --- |
| **Phone** | Galaxy A36 5G (`SM-A366E`), firmware `A366EXXUCDZIF` |
| **Root** | [DFRoot by diabl0w](https://github.com/diabl0w/DFRoot) v4.7 |
| **KernelSU** | [KernelSU by diabl0w](https://github.com/diabl0w/KernelSU/releases) v2.2 (32687), the Samsung version |
| **Mount module** | [Hybrid Mount](https://github.com/Hybrid-Mount/meta-hybrid_mount) 6.3.0 in OverlayFS mode |
| **Free storage** | About 3 GB, or 10 GB with the offline language model (estimate) |

DFRoot is temporary root. The bootloader stays locked, and a normal restart brings back the stock system until you run DFRoot again. More in [`docs/tested-on.md`](docs/tested-on.md).

**Have another phone or firmware?** If you want FlagshipLite on it, [open an issue](https://github.com/Tarnished-Af/FlagshipLite-A36/issues/new) with your model and build number (**Settings > About phone > Software information**), and I can try to port it. That is not a promise: parts such as live blur are tied to one firmware. Please don't flash the current zip on an untested phone.

## Install

> A first install on a freshly reset phone has not been tested. Back up your data first.

1. **Get the files.** Download the module zip from [Releases](https://github.com/Tarnished-Af/FlagshipLite-A36/releases) and the [Samsung apps](#samsung-apps) from APKMirror. Put the apps in the phone's **Download** folder. Any file name is fine.
2. **Root.** Install [DFRoot](https://github.com/diabl0w/DFRoot) and KernelSU Manager from [diabl0w's KernelSU releases](https://github.com/diabl0w/KernelSU/releases). In DFRoot, tap the gear icon and turn **Start at Boot** and **Auto Soft Reboot** off. Go back and tap **Launch Root**.

   <img src="docs/images/step-dfroot.webp" alt="DFRoot main screen with the gear icon and Launch Root outlined" width="420">

   <img src="docs/images/step-dfroot-settings.webp" alt="DFRoot settings with Start at Boot and Auto Soft Reboot switched off" width="420">
3. **Mount module.** In KernelSU Manager, install [Hybrid Mount](https://github.com/Hybrid-Mount/meta-hybrid_mount), open it, and on the **Config** tab choose **OVERLAYFS** under **Default Backend**. Tap the save button at the bottom right.

   <img src="docs/images/step-hybrid-overlayfs.webp" alt="Hybrid Mount Config tab with OVERLAYFS and the save button outlined" width="420">

   Once FlagshipLite is installed and you have soft rebooted, its card should show **Magic Mount: 0**.

   <img src="docs/images/step-hybrid-mount.webp" alt="Hybrid Mount card showing OverlayFS 2 and Magic Mount 0" width="420">
4. **Flash.** In KernelSU Manager, open **Module**, tap the blue **+** button and pick the FlagshipLite zip. It takes the apps from Download.

   <img src="docs/images/step-flash.webp" alt="The blue plus button on the KernelSU Module tab" width="420">
5. **Soft reboot.** In KernelSU Manager, tap the power button on the **Home** tab and choose **Soft restart**, not Reboot. Do not touch the screen until "Phone is starting" is gone.

   <img src="docs/images/step-soft-restart.webp" alt="KernelSU power menu with Soft restart outlined" width="300">
6. **Umount setting.** In KernelSU Manager, under **Superuser**, turn **Umount modules** off for [these 8 apps](#umount-list), or turn it off for all apps at once as described there.
7. **Check.** Open the module's screen. It shows every switch, and a **Download** button for any app that is still missing.

If you add an app later, tap **Add found files** on the module screen and soft reboot again. The rest of the module works in the meantime.

### Samsung apps

Search APKMirror for the package name and exact version. If there are several variants, take arm64-v8a with the size below. The module refuses a file whose size or SHA-256 differs.

<details>
<summary><b>Show the 8 apps</b> (about 0.7 GB, plus the optional 3.13 GB language model)</summary>

| App | Package | Version | versionCode | Size | SHA-256 |
| --- | --- | --- | --- | --- | --- |
| Bixby Interpreter | `com.samsung.android.app.interpreter` | `1.2.15.14` | `121514000` | 30 MB | `e8a9dc63adf81c4f19e86c638bde0ea7cca62a5438cd7d9680bc3648b91078d3` |
| HW Resource Share | `com.samsung.android.hwresourceshare` | `1.9.00.13` | `190001013` | 7 MB | `669f8b75ee873e88185edeaffcd28444a1a6dd913d919451f6f511bd9e15f325` |
| Media Search | `com.samsung.mediasearch` | `9.0.00.11` | `900000011` | 216 MB | `c27313210c0e81101a83545e521aa3d3e79dc1d5b9ca27bd96ffb0802214ebc3` |
| Samsung AI Core | `com.samsung.android.aicore` | `2.1.09.57` | `210957300` | 25 MB | `8b23504d5ae6e48f3b5a44e035dee99c6996422baa16b5b09b763f455ab2d546` |
| Samsung Smart Suggestions | `com.samsung.android.smartsuggestions` | `7.3.30.7` | `733007000` | 342 MB | `b9e83520c23a492f03c2973a0505dd27046a1fa45748dacb74c966e9f4ab0da1` |
| Semantic Search Core | `com.samsung.android.ssco` | `1.0.00.1` | `100001000` | 54 KB | `1f6c227721706779bc8ff1ef61c96fdf477ed29d0e03562d6bd954c7827b4c2c` |
| Photo Editor | `com.sec.android.mimage.photoretouching` | `3.9.09.16` | `390916100` | 67 MB | `0fcf05f0f79c1cea1ca5871d6b22a0b3966c458529e22b37584153f026c39486` |
| Offline Language Model | `com.samsung.android.offline.languagemodel` | `4.0.01.19` | `400119000` | 3.13 GB | `56efb95e93b31201447e0348c323e7138962e2e673ada282d4311e4668f889b2` |

Offline Language Model is optional. Whether Interpreter text translation works without it has not been tested.

All 8 are signed with the Samsung certificate whose SHA-256 is
`34:DF:0E:7A:9F:1C:F1:89:2E:45:C0:56:B4:97:3C:D8:1C:CF:14:8A:40:50:D1:1A:EA:4A:C5:A6:5F:90:0A:42`.

</details>

### Umount list

Set **Umount modules = off** for these 8 apps, or they crash because they cannot see their files. The reason is in [`docs/umount-off.md`](docs/umount-off.md).

- `com.samsung.android.aicore`
- `com.samsung.android.hwresourceshare`
- `com.samsung.mediasearch`
- `com.samsung.android.ssco`
- `com.samsung.android.app.interpreter`
- `com.samsung.android.smartsuggestions`
- `com.sec.android.mimage.photoretouching`
- `com.samsung.android.visual.cloudcore`

Or turn off **Umount modules by default** in KernelSU's settings, which covers all apps without their own profile. Every app, including banking apps, can then see the modules.

<img src="docs/images/umount-default.webp" alt="KernelSU settings with Umount modules by default switched off" width="420">

## Restarting the phone

| | What happens | When |
| --- | --- | --- |
| **Soft reboot** (**Soft restart** in KernelSU Manager) | Root and the module stay active | After flashing or changing a switch |
| **Normal restart** | Root is gone and the stock system comes back | Tap the module's **Action** button first |

- **Before a normal restart:** tap **Action** in KernelSU Manager and press **Volume Down**. It turns off Smart Suggestions, whose stock version can crash otherwise, and then restarts the phone.

  <img src="docs/images/action-button.webp" alt="The Action button, a play icon, on the FlagshipLite card" width="420">

  <img src="docs/images/action-screen.webp" alt="Action screen asking for Volume Down to reboot" width="420">

- **After a normal restart:** tap **Launch Root** in DFRoot, then soft reboot from KernelSU Manager. The module turns Smart Suggestions back on.
- Leave a few minutes between soft reboots.

If something goes wrong, a normal restart always starts the stock system. You can then turn the module off in KernelSU Manager. If a module crashes the phone as soon as root starts, turn on **Disable KSU Modules** in DFRoot's settings first: the next run starts with all modules disabled.

## Turning features on and off

Everything is on after the first flash. Use the switches on the module screen, or a root shell:

```sh
F=/data/adb/modules/a36_flagship_clean/bin/a36ff
su -c "$F list"
su -c "$F off live_blur"
su -c "$F check"      # after the soft reboot: does the phone match your choices?
```

Changes take effect after a soft reboot, which you start yourself. Your choices survive updates. Turning some features off also deletes the data of their app; see [`docs/toggles.md`](docs/toggles.md).

## Samsung DeX

DeX shows a desktop with app windows on another screen, over Wi-Fi. The screen needs Miracast. DeX over a cable is not supported.

1. Turn on Wi-Fi on the phone. On a Windows laptop, open the **Wireless Display** app; Windows offers it under **Settings > System > Projecting to this PC**. On a Fire TV, hold the **Home** button on the remote and choose **Mirroring**. On other TVs, open the screen mirroring input.
2. Tap **DeX** in the quick panel or in the app drawer. The module installs this button after the soft reboot. If it is not in the quick panel, add it from the panel's edit screen. The module screen has a **Connect a screen** button too.
3. Pick your screen in the list. The phone turns into a touchpad by itself. To open the touchpad again, tap **DeX**, then **Open touchpad**.

**Laptop as screen:** its keyboard types in DeX, but its mouse does not work in the Wireless Display window, because Samsung's software only accepts the keyboard. To use both, connect the phone with USB debugging and run [scrcpy](https://github.com/Genymobile/scrcpy) on the laptop:

```sh
scrcpy --no-video --no-audio --mouse=uhid --keyboard=uhid
```

Press **Alt** to get the mouse back.

Smart View still mirrors the normal phone screen; the DeX button opens the desktop. If you try another TV or monitor, [tell us](https://github.com/Tarnished-Af/FlagshipLite-A36/issues/new) the model and whether it worked.

## Separate module: A36 Optimiser

[`optimiser`](optimiser/README.md) is a small extra module that makes the quick panel stutter less and optimises your apps with one tap. Its zip is in the same [release](https://github.com/Tarnished-Af/FlagshipLite-A36/releases) as FlagshipLite, and you flash it separately. It does not need FlagshipLite and only fits the same phone and firmware.

## Known issues

- **Big clock:** on the first wake after a soft reboot it can still be invisible for a moment while it stretches.
- **Samsung DeX:** use the module's own **DeX** button. Samsung's own quick panel button stays hidden on this phone. After a normal restart, the DeX button and the screen list still work, but the touchpad needs root and the module again.
- **Good Lock Home Up:** keep **Background blur control** off, or the home screen blur is weakened twice.
- **Glass clock on a live wallpaper:** its colors follow about half a second behind.
- **Blur look:** small differences from Galaxy S phones remain.
- **Call Screening button:** soon after a soft reboot a call may offer only Text Call.
- **Gallery search:** a normal restart clears its index. Older photos were not indexed again in our tests.

Details and causes are in [`docs/known-issues.md`](docs/known-issues.md). Test results are in [`docs/phone-tests.md`](docs/phone-tests.md).

## How it works

- **Own library:** the blur, Call Screening, Interpreter and Photo Assist fixes are our own code, in [`native/a36blur`](native/a36blur/README.md). No library from another Galaxy phone is used.
- **Feature flags:** the module changes 37 keys in a copy of the phone's own `floating_feature.xml` while flashing. It stops if the result is not valid.
- **DeX button:** a small app of our own, in [`native/dexbutton`](native/dexbutton). It opens the screen list and touchpad that are already on the phone.
- **Samsung apps:** they are used unchanged. 10 small XML files are generated from public Android formats; see [`docs/xml-generator.md`](docs/xml-generator.md).
- **AI models:** the phone's own models are used.

## Build it yourself

You need Linux with `sh`, `python3`, `aapt2` (or `aapt`) and `apksigner` (or `openssl`).

```sh
./build.sh --no-apks --out /path/to/output                  # like the release, no Samsung files
./build.sh --apks /path/to/apks --out /path/to/output       # Samsung apps packed in, about 0.7 GB
```

The second form checks every app against [`manifest.json`](manifest.json) (format: [`docs/manifest-schema.md`](docs/manifest-schema.md)). That zip contains Samsung apps, so keep it for your own phone and do not share it. The language model is copied next to the zip instead of into it.

## Disclaimer

Use this at your own risk. Root modules can cause boot loops or data loss, and there is no warranty. This project is not affiliated with Samsung. Samsung and Galaxy are trademarks of Samsung Electronics Co., Ltd. Wallpapers in the screenshots belong to their artists.

## Credits

Inspired by [enderbk0/a36toflagship](https://github.com/enderbk0/a36toflagship) (v1.0.7) and [ducthoe/A56-To-Flagship](https://github.com/ducthoe/A56-To-Flagship). See [`NOTICE.md`](NOTICE.md) and [`LICENSE`](LICENSE).
