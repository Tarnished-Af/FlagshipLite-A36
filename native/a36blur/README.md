# a36blur

Live blur from our own code, with no Samsung files. **Experimental: not yet tested on a phone.**

On the A36, `libandroid_runtime.so` ships `nativeSetBlurRegionsEx`, `nativeSetBlurClamp`,
`nativeSetBackgroundBlurColorCurve` and `nativeSetMagnifierRegion` as empty functions. The call
that sends blur regions to the display system (`setBlurRegions` in `libgui.so`) is still there.

`a36blur.c` supplies `nativeSetBlurRegionsEx`. Android's zygote loads `libcompiler_rt.so` at
startup for old RenderScript code; our file takes that name, and its `JNI_OnLoad` registers the method.
The Java names and the struct layout come from inspecting A366EXXUCDZIF and S938BXXUCDZIF.

Left out: shaped (path) blur, blur clamp, layer colour curve and the magnifier.
The file also carries LLVM's open-source compiler-rt builtins (Apache-2.0 with LLVM exception), like
the original. Checked against the A366EXXUCDZIF files: only x87 helpers, `__enable_execute_stack`
and `__gcc_personality_v0` are left out, and none of the libraries that name the file import from it.

- `sh build.sh` builds the test module zip into `dist/`.
- `sh build.sh test` checks the Java side in a desktop JVM.

`../include/jni.h` is from AOSP (Apache-2.0).
