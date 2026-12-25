# Tested Device & Environment

Module version 2.1.0, 26 December 2026. Its code is the same as 2.1.0-dev3, the build that ran on the phone; only the version number differs. What was checked in each build is in [`phone-tests.md`](phone-tests.md).

| Component | Tested Configuration |
| --- | --- |
| **Device** | Samsung Galaxy A36 5G (`SM-A366E`), codename `a36xq`, Snapdragon `sm6475` |
| **OS / UI** | Android 17 / One UI 9 |
| **Firmware Build** | `A366EXXUCDZIF` (security patch `2026-09-05`) |
| **Kernel** | `6.6.118-android15-8` |
| **Bootloader / Knox** | Bootloader locked, Knox intact, SELinux Enforcing |
| **Root Stack** | [`diabl0w/DFRoot`](https://github.com/diabl0w/DFRoot) v4.7 (temporary in-memory root) + [KernelSU](https://github.com/diabl0w/KernelSU/releases) (`diabl0w` Samsung fork v2.2 / `32687`) + **Hybrid Mount 6.3.0** (OverlayFS) |
| **DeX screen** | Redmi Fire TV, and a Windows laptop with the Wireless Display app |

## Reboot Behavior Notes
- **Cold reboot** clears DFRoot and all KernelSU mounts, returning `/system` to stock (though `/data` changes persist). Use the module **Action** button before planned cold reboots so `com.samsung.android.smartsuggestions` is disabled cleanly before returning to stock.
- **Soft reboot** (KernelSU Manager -> Soft Reboot) preserves DFRoot and module mounts.
- To re-enable root and mounts after a cold reboot: run **DFRoot -> Launch Root**, then **KernelSU Manager -> Soft Reboot**.
