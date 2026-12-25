# Smoother Quick Panel for the A36

A small, separate KernelSU module that removes wasted work from System UI, so the quick panel stutters less when it opens. It does not change animations or their speed, and it does not need FlagshipLite.

> [!WARNING]
> - **Only for `SM-A366E` with firmware `A366EXXUCDZIF`.** The installer stops on any other firmware.
> - **Do not use it on a phone that is still being paid off.** A slow or failed soft reboot can trigger the finance lock. See [known issues, section 11](../docs/known-issues.md).
> - **Tested on one phone, together with FlagshipLite.** Its effect on battery life has not been measured.

## What it does

Measured on one A36 with FlagshipLite, three runs of eight openings each, after a soft reboot:

| Quick panel | Stock | Module |
| --- | --- | --- |
| Slowest 1% of frames | 73 to 85 ms | 48 ms |
| Late frames | 13.2% | 11.9% |
| Main thread work per opening | 817 ms | 755 ms |

It changes five places in System UI's code:

- **Tiles stay ready.** Stock drops the tile icons and marks the tiles inactive each time the panel closes, then loads and redraws them on the next swipe. (`QuickSettingSceneViewModel.isPresenting`)
- **No call traces for debug notes.** Four methods worked out "who called this" only to write it into a log. (`QuickPanelLoggerHelper`, `QSAnimView`, `SecPanelSplitHelper`, `SecQSPanel`)

## Install

You need root with [DFRoot](https://github.com/diabl0w/DFRoot), KernelSU and [Hybrid Mount](https://github.com/Hybrid-Mount/meta-hybrid_mount) in OverlayFS mode, as in the [main README](../README.md#what-you-need), and 2 GB of free space.

1. Flash the zip in KernelSU Manager. Keep the screen on: it compiles System UI on the phone, which can take a few minutes.
2. When it says "Ready", soft reboot from KernelSU Manager.
3. Do not restart the phone in the first 90 seconds, or the module counts the start as failed.

After a normal restart the phone runs stock System UI. Run DFRoot, then soft reboot, to get the module back.

To flash a newer version, turn the module off and soft reboot first.

## When it switches itself off

The next soft reboot is then stock, and the module's description in KernelSU Manager says why:

- a start did not finish, or System UI restarted in its first minute;
- Android was updated, or no longer uses the compiled code: flash the module again.

If the screen stays black, hold **Power + Volume Down** until the phone restarts with stock System UI.

## How it works

The zip has no Samsung app in it. `patch.txt` lists the positions and bytes to change, with the original bytes only as a check. While flashing, the module copies the phone's own `SystemUI.apk`, checks the SHA-256 of the code before and after the change, and compiles the copy with the phone's own `dex2oat64`. It installs only if Android confirms that it would use the compiled code.

The copy no longer matches Samsung's signature. The tested firmware accepts that for an app on the system partition.

## Build

```sh
./quick-panel/build.sh --out DIR      # needs zip
sh quick-panel/tests/switch_off.sh    # tests the start scripts on a computer
```

`prebuilt/tool.dex` is compiled from [`src/Tool.java`](src/Tool.java); set `R8_JAR` to build it again. [`src/make_patch.py`](src/make_patch.py) writes `patch.txt` from your own copy of System UI's code.
