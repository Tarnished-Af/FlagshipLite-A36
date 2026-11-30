# Donor Firmware (`SM-S938B` `S938BXXUCDZIF`)

`FlagshipLite-A36` sources the 10 non-APK system files (`4` `system/lib64/*.so` libraries and `6` XML configuration files) directly from a Samsung Galaxy S25 Ultra donor firmware rather than a prebuilt archive.

## Donor Identity

| Field | Value |
| --- | --- |
| **Model** | `SM-S938B` (Samsung Galaxy S25 Ultra) |
| **Version String** | `S938BXXUCDZIF/S938BOXMCDZIF/S938BXXUCDZIF/S938BXXUCDZIF` |
| **Build Display ID** | `CP2A.260605.016.S938BXXUCDZIF` |
| **System Fingerprint** | `samsung/pa3qxxx/qssi_64:17/CP2A.260605.016/S938BXXUCDZIF:user/release-keys` |
| **Security Patch** | `2026-09-05` |

## Required Donor Files (10)

`build.sh --donor-dir <dir>` scans the directory recursively and matches all 10 files by exact byte size and SHA-256 (ignoring filenames and directory layout).

| Module Path | Type | Size (bytes) | SHA-256 | Notes |
| --- | --- | --- | --- | --- |
| `system/lib64/libC2paDps.camera.samsung.so` | `lib` | `10556560` | `25c8265fa1419ca446fdf52d114a430b870bdb38d8617b3a3215e66941a63d6e` | Byte-identical to manifest baseline |
| `system/lib64/libandroid_runtime.so` | `lib` | `3271472` | `94426b4178088372552ecbb35905bd4ebfe3ce726cbe751690b72c618e1c3125` | Byte-identical to manifest baseline |
| `system/lib64/libgui.so` | `lib` | `2135728` | `fdb8022f3534febf7347d326ad7f970ce0040e4ab5e01dd0738e90b8e2240383` | Byte-identical to manifest baseline |
| `system/lib64/libui.so` | `lib` | `444088` | `30fc07ae3cb609b17c011675b18c862b20eed3fd20be8a50e539cb5ecf509958` | Byte-identical to manifest baseline |
| `system/etc/permissions/privapp-permissions-com.samsung.android.aicore.xml` | `xml` | `508` | `2869c5b76787f90c5b3c12a6780912bc20b0541602694c8fd0fc8ae4c029a18b` | Byte-identical to manifest baseline |
| `system/etc/permissions/privapp-permissions-com.samsung.android.app.interpreter.xml` | `xml` | `622` | `d08fe8d6b9134c4c694c0205fc86cb1617aba12f11218d1cc415b537ffa2b742` | Whitespace-only difference vs `legacy_upstream_sha256` (`bc01bc76a2df06c52a584d294ceccaa543cfbc813c83da9cbcf6669716982ba6`) |
| `system/etc/permissions/privapp-permissions-com.samsung.android.hwresourceshare.xml` | `xml` | `2760` | `f533373ad897ba844be71273ea74cf1b826c6ccf0f446048498a8f3e609db6ab` | Byte-identical to manifest baseline |
| `system/etc/permissions/privapp-permissions-com.samsung.mediasearch.xml` | `xml` | `1616` | `0e1981b706b25cf5c20eda8b7691e08eeaefa47ae6103f529baea8ffd89212ef` | Whitespace-only difference vs `legacy_upstream_sha256` (`e931be185b56e83224e8b0bbb99686e61ed0b40ddcc88d8d657ef60784b14325`) |
| `system/etc/permissions/signature-permissions-com.samsung.android.app.interpreter.xml` | `xml` | `870` | `32ef516780a5d071f14c299dc3972964a12cb57491182499b49824bb5e21ed7f` | Whitespace-only difference vs `legacy_upstream_sha256` (`08c562c51e173fa9f82457ed81cff029e75687f6775cadcb71b597f7614754e6`) |
| `system/etc/sysconfig/preinstalled-packages-com.samsung.android.hwresourceshare.xml` | `xml` | `436` | `11cff3228125df48fa4f8f5d99e0f8175899400404261da7cd301bdc97bff6cf` | Whitespace-only difference vs `legacy_upstream_sha256` (`d63c5947894d5ece0f3998f34958c3cc52128d0c529a7bc290f02fd9245b137f`) |

## Donor Comparison: S25 Ultra vs S25 vs S26 Ultra

Only the **Galaxy S25 Ultra (`SM-S938B`, `S938BXXUCDZIF`)** matches all 4 required native libraries byte-for-byte. The other models below do not match all required hashes and are **not recommended**:

| Device / Model | Build | `libC2paDps.camera.samsung.so` | `libui.so` | `libgui.so` | `libandroid_runtime.so` | Recommendation |
| --- | --- | --- | --- | --- | --- | --- |
| **Galaxy S25 Ultra (`SM-S938B`)** | `S938BXXUCDZIF` (`2026-09-05`) | Identical (`10556560` B) | Identical (`444088` B) | Identical (`2135728` B, `3074` symbols) | Identical (`3271472` B, `2271` symbols) | **Supported donor** |
| **Galaxy S25 (`SM-S931B`)** | `S931BXXUCDZIF` (`2026-09-05`) | Identical | Identical | Identical | Differs: `3271584` B vs `3271472` B (same `2271` symbols) | Do not use |
| **Galaxy S26 Ultra (`SM-S948B`)** | `S948BXXS4BZIG` (`2026-10-05`) | Identical | Identical | Differs: `2135792` B vs `2135728` B (`3077` vs `3074` symbols) | Differs: `3271752` B vs `3271472` B (`2271` symbols) | Do not use |

All three firmwares carry identical bytes for all 6 XML files.

**Swap tests:** On 2026-11-30, the Galaxy S25 (`SM-S931B`) `libandroid_runtime.so` and the Galaxy S26 Ultra (`SM-S948B`) `libgui.so` and `libandroid_runtime.so` were swapped into the module one at a time on-device; no visible difference was observed in blur, AOD, or the lock screen, and there were no new crashes. The Galaxy S25 Ultra (`SM-S938B`, `S938BXXUCDZIF`) files remain the pinned donor.

## XML Whitespace Differences

Two of the six donor XMLs (`privapp-permissions-com.samsung.android.aicore.xml` and `privapp-permissions-com.samsung.android.hwresourceshare.xml`) are byte-identical to the legacy copies. The other four `SM-S938B` XMLs (`privapp-permissions-com.samsung.android.app.interpreter.xml`, `privapp-permissions-com.samsung.mediasearch.xml`, `signature-permissions-com.samsung.android.app.interpreter.xml`, and `preinstalled-packages-com.samsung.android.hwresourceshare.xml`) differ from the old legacy copies only in spaces/tabs (whitespace-only formatting differences). Their prior SHA-256 digests are preserved in `legacy_upstream_sha256` inside [`manifest.json`](../manifest.json).

## Extracting the 10 files (Linux)

Used successfully on **`SM-S938B` (`S938BXXUCDZIF`)** to extract all 10 donor files from `system`.

**Packages & tools:** `sudo apt-get install -y unzip lz4 android-sdk-libsparse-utils file` (provides `unzip`, `lz4`, `simg2img`, `file`), plus `tar`, `mount`/`umount` and `samloader`.

`lpunpack` is not packaged by Ubuntu. The binary used successfully here is the prebuilt Linux x86-64 `lpunpack` from a third-party repository (its README states it was built from AOSP `android-15.0.0_r25`; it is not an official Google release):

```sh
git clone https://github.com/Rprop/aosp15_partition_tools.git
git -C aosp15_partition_tools checkout 5e92a5d504de33414318ced8bad5507440bb8c30   # 2025-01-28
sudo install -m 0755 aosp15_partition_tools/linux_glibc_x86_64/lpunpack /usr/local/bin/lpunpack
sha256sum /usr/local/bin/lpunpack
# 1ea4d7f9da8b9d87a25688639439f4ad6b7582d01e1dffe5617f2be70ceef41b
```

Any other build of AOSP `lpunpack` should work too; check that the unpacked `system` partition mounts and contains the expected `build.prop` and the 10 files (their sha256 values are the contract).

```sh
# 1. Download (from README) and verify zip + AP_*.tar.md5
samloader download -m SM-S938B -r INS -v "S938BXXUCDZIF/S938BOXMCDZIF/S938BXXUCDZIF/S938BXXUCDZIF" -d <dir> -j 8
unzip -t <dir>/<firmware>.zip
unzip -o -j <dir>/<firmware>.zip "AP_*.tar.md5" -d <work_dir>
samloader verify-md5 <work_dir>/AP_*.tar.md5

# 2. Extract super.img.lz4 -> decompress -> unsparse (if sparse) -> unpack logical partitions
tar -tf <work_dir>/AP_*.tar.md5            # check for super.img.lz4 (or super.img)
tar -xf <work_dir>/AP_*.tar.md5 -C <work_dir> super.img.lz4
lz4 -d <work_dir>/super.img.lz4 <work_dir>/super.img
file -b <work_dir>/super.img               # if "sparse", run simg2img:
simg2img <work_dir>/super.img <work_dir>/super_unsparsed.img && mv <work_dir>/super_unsparsed.img <work_dir>/super.img
mkdir -p <work_dir>/parts && lpunpack <work_dir>/super.img <work_dir>/parts

# 3. Loop-mount system image read-only (system.img or system_a.img)
mkdir -p <work_dir>/mnt/system
sudo mount -o ro,loop <work_dir>/parts/system.img <work_dir>/mnt/system
```

**Sudo & permissions:** Reading the mounted `system` image as an unprivileged user fails with `Permission denied` (`Errno 13` on `system/build.prop`). Copy the 4 `lib64/*.so` libraries (dereferencing symlinks inside the mount) and 6 `etc/{permissions,sysconfig}/*.xml` files from `<work_dir>/mnt/system/system/` (or `<work_dir>/mnt/system/`) to `<donor_dir>/` under `sudo`, then restore ownership and unmount:

```sh
sudo chown -R "$USER":"$USER" <donor_dir>
chmod -R u+rwX,go+rX <donor_dir>
sudo umount <work_dir>/mnt/system
```
