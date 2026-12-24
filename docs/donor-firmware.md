# Donor Firmware (`SM-S938B` `S938BXXUCDZIF`)

`FlagshipLite-A36` takes one library directly from a Samsung Galaxy S25 Ultra donor firmware rather than a prebuilt archive.

## Donor Identity

| Field | Value |
| --- | --- |
| **Model** | `SM-S938B` (Samsung Galaxy S25 Ultra) |
| **Version String** | `S938BXXUCDZIF/S938BOXMCDZIF/S938BXXUCDZIF/S938BXXUCDZIF` |
| **Build Display ID** | `CP2A.260605.016.S938BXXUCDZIF` |
| **System Fingerprint** | `samsung/pa3qxxx/qssi_64:17/CP2A.260605.016/S938BXXUCDZIF:user/release-keys` |
| **Security Patch** | `2026-09-05` |

## Required Donor File

`build.sh --donor-dir <dir>` scans the directory recursively and matches the file by exact byte size and SHA-256 (ignoring filenames and directory layout).

| Module Path | Type | Size (bytes) | SHA-256 | Notes |
| --- | --- | --- | --- | --- |
| `system/lib64/libC2paDps.camera.samsung.so` | `lib` | `10556560` | `25c8265fa1419ca446fdf52d114a430b870bdb38d8617b3a3215e66941a63d6e` | Byte-identical to manifest baseline |

## Donor Comparison: S25 Ultra vs S25 vs S26 Ultra

Only the **Galaxy S25 Ultra (`SM-S938B`, `S938BXXUCDZIF`)** matches all 4 required native libraries byte-for-byte. The other models below do not match all required hashes and are **not recommended**:

| Device / Model | Build | `libC2paDps.camera.samsung.so` | `libui.so` | `libgui.so` | `libandroid_runtime.so` | Recommendation |
| --- | --- | --- | --- | --- | --- | --- |
| **Galaxy S25 Ultra (`SM-S938B`)** | `S938BXXUCDZIF` (`2026-09-05`) | Identical (`10556560` B) | Identical (`444088` B) | Identical (`2135728` B, `3074` symbols) | Identical (`3271472` B, `2271` symbols) | **Supported donor** |
| **Galaxy S25 (`SM-S931B`)** | `S931BXXUCDZIF` (`2026-09-05`) | Identical | Identical | Identical | Differs: `3271584` B vs `3271472` B (same `2271` symbols) | Do not use |
| **Galaxy S26 Ultra (`SM-S948B`)** | `S948BXXS4BZIG` (`2026-10-05`) | Identical | Identical | Differs: `2135792` B vs `2135728` B (`3077` vs `3074` symbols) | Differs: `3271752` B vs `3271472` B (`2271` symbols) | Do not use |

The three blur libraries in this table are no longer used; live blur now runs on our own code (see [`native/a36blur`](../native/a36blur/README.md)).

**Swap tests:** On 2026-11-30, the Galaxy S25 (`SM-S931B`) `libandroid_runtime.so` and the Galaxy S26 Ultra (`SM-S948B`) `libgui.so` and `libandroid_runtime.so` were swapped into the module one at a time on-device; no visible difference was observed in blur, AOD, or the lock screen, and there were no new crashes. The Galaxy S25 Ultra (`SM-S938B`, `S938BXXUCDZIF`) files remain the pinned donor.

## Extracting the file (Linux)

Used successfully on **`SM-S938B` (`S938BXXUCDZIF`)** to extract the donor library from `system`.

**Packages & tools:** `sudo apt-get install -y unzip lz4 android-sdk-libsparse-utils file` (provides `unzip`, `lz4`, `simg2img`, `file`), plus `tar`, `mount`/`umount` and `samloader`.

`lpunpack` is not packaged by Ubuntu. The binary used successfully here is the prebuilt Linux x86-64 `lpunpack` from a third-party repository (its README states it was built from AOSP `android-15.0.0_r25`; it is not an official Google release):

```sh
git clone https://github.com/Rprop/aosp15_partition_tools.git
git -C aosp15_partition_tools checkout 5e92a5d504de33414318ced8bad5507440bb8c30   # 2025-01-28
sudo install -m 0755 aosp15_partition_tools/linux_glibc_x86_64/lpunpack /usr/local/bin/lpunpack
sha256sum /usr/local/bin/lpunpack
# 1ea4d7f9da8b9d87a25688639439f4ad6b7582d01e1dffe5617f2be70ceef41b
```

Any other build of AOSP `lpunpack` should work too; check that the unpacked `system` partition mounts and contains the expected `build.prop` and the file (its sha256 is the contract).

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

**Sudo & permissions:** Reading the mounted `system` image as an unprivileged user fails with `Permission denied` (`Errno 13` on `system/build.prop`). Copy the `lib64/*.so` library (dereferencing symlinks inside the mount) from `<work_dir>/mnt/system/system/` (or `<work_dir>/mnt/system/`) to `<donor_dir>/` under `sudo`, then restore ownership and unmount:

```sh
sudo chown -R "$USER":"$USER" <donor_dir>
chmod -R u+rwX,go+rX <donor_dir>
sudo umount <work_dir>/mnt/system
```
