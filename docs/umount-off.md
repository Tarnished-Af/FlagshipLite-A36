# KernelSU Umount-OFF Package List

When KernelSU global **Umount modules** is enabled, OverlayFS module mounts are hidden from an app's mount namespace even though `system_server` registered the overlaid APK/libs, causing `Unable to open ... No such file or directory` and `ClassNotFoundException` crashes.

Keep global **Umount modules = ON** (so banking/integrity-sensitive apps stay isolated), and turn **Umount modules = OFF** in KernelSU Manager -> Superuser for these **8 packages** (verified in `module/customize.sh`):

The other way is to turn off **Umount modules by default** in KernelSU's settings, which covers all apps without their own profile. It is simpler, but then every app, including banking apps, can see the modules.

| Package | Role |
| --- | --- |
| `com.samsung.android.aicore` | Galaxy AI Core |
| `com.samsung.android.hwresourceshare` | Camera Share / HW Resource Share |
| `com.samsung.mediasearch` | Natural-Language / Semantic Media Search |
| `com.samsung.android.ssco` | Semantic Search Core |
| `com.samsung.android.app.interpreter` | Bixby Interpreter |
| `com.samsung.android.smartsuggestions` | Smart Suggestions (Now Brief) |
| `com.sec.android.mimage.photoretouching` | Photo Editor / Photo Assist |
| `com.samsung.android.visual.cloudcore` | Visual Cloud Core |
