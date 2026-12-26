# Notice

This repository contains no Samsung software, Samsung APKs or proprietary binaries.
Samsung and Galaxy are trademarks of Samsung Electronics Co., Ltd. This project is not affiliated with or endorsed by Samsung Electronics.

## Credits

- Inspired by `enderbk0/a36toflagship` (`v1.0.7`) and `ducthoe/A56-To-Flagship`.

## Module scripts

- All five module scripts (`module/action.sh`, `module/boot-completed.sh`, `module/customize.sh`, `module/module.prop`, `module/uninstall.sh`) are written for this project. Compared with the upstream `v1.0.7` files, they define no functions or variables with the same names, apart from the standard module-template variable `MODDIR`. The only identical lines are generic shell syntax and three standard module-template or API lines (`MODDIR=${0%/*}`, and in `customize.sh` the payload-exists check and one `set_perm_recursive` call).
- Releases up to and including v1.11.2 shipped an earlier `action.sh` derived from upstream; it was rewritten for v1.11.3.
- `module/features/live_blur.system.prop` has the same 5 property lines as the upstream `system.prop`. The upstream `v1.0.7` archive (`a36toflagshipdev10007.zip`) does not include a `LICENSE` file.
- The GNU General Public License v3.0 (`LICENSE`) applies to the original contributions of Tarnished-Af (versions up to v2.1.0 were released under the MIT license).

## Permission XML files

- `build.sh` generates the permission and sysconfig XML files from the entries in `manifest.json`. No XML file is copied from Samsung firmware. Versions before 2.0.0 took them from the Galaxy S25 Ultra firmware.

## Libraries and Samsung files

- No Samsung library, APK or built zip is stored in this repository or in its history.
- Zips built with `--no-apks` contain no Samsung files. Zips built with the APKs contain unmodified Samsung apps, which belong to Samsung; do not redistribute them.
- Versions before 2.0.0 needed libraries from the Galaxy S25 Ultra firmware. Since 2.0.0 none are used.

The live blur file `native/prebuilt/libcompiler_rt.so` contains our own code and the builtins from
LLVM compiler-rt (Apache-2.0 with LLVM exception). `native/include/jni.h` is from AOSP (Apache-2.0).

`native/prebuilt/DexButton.apk` is our own app, built from `native/dexbutton`.
