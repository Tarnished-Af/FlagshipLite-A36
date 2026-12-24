# a36blur

Live blur from our own code, with no Samsung files. Confirmed drawing blur on `A366EXXUCDZIF` on 2026-12-24.

On the A36, `libandroid_runtime.so` ships `nativeSetBlurRegionsEx`, `nativeSetBlurClamp`,
`nativeSetBackgroundBlurColorCurve` and `nativeSetMagnifierRegion` as empty functions. The call
that sends blur regions to the display system (`setBlurRegions` in `libgui.so`) is still there.

`a36blur.c` supplies `nativeSetBlurRegionsEx`. Android's zygote loads `libcompiler_rt.so` at
startup for old RenderScript code; our file takes that name, and its `JNI_OnLoad` registers the method.
The Java names and the struct layout come from inspecting A366EXXUCDZIF and S938BXXUCDZIF.

The firmware only takes this path when `SEC_FLOATING_FEATURE_GRAPHICS_SUPPORT_3D_SURFACE_TRANSITION_FLAG`
is `TRUE`; otherwise the quick panel uses a captured still image (`SUPPORT_CAPTURED_BLUR`). The test
module adds the flag to FlagshipLite's `floating_feature.xml` (`flag.sh`) and takes it out when removed.

Left out: shaped (path) blur, which is skipped, blur clamp, layer colour curve and the magnifier.
The file also carries LLVM's open-source compiler-rt builtins (Apache-2.0 with LLVM exception), like
the original. Checked against the A366EXXUCDZIF files: only x87 helpers, `__enable_execute_stack`
and `__gcc_personality_v0` are left out, and none of the libraries that name the file import from it.

The same file also fixes Interpreter live audio, Call Screening and the C2PA library choice of Visual Cloud Core;
see [`docs/known-issues.md`](../../docs/known-issues.md), sections 1, 3 and 7.

- `sh build.sh` builds the test module zip into `dist/`; `PREBUILT=1` also updates `../prebuilt/`, which the main module packs (update `manifest.json` with its size and sha256).
- `sh build.sh test` checks the Java side in a desktop JVM.

`../include/jni.h` is from AOSP (Apache-2.0).
