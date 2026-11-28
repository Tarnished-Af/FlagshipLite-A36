# XML Generator (`build.sh`)

`build.sh` generates **4 XML configuration files** directly from the user-supplied, verified APKs instead of copying them from the upstream `v1.0.7` archive. No Samsung XML templates are stored in this repository; `build.sh` uses fixed AOSP XML formatting templates populated from `aapt2` (or `aapt`) inspection output.

## Generated Files (4)

1. `system/etc/default-permissions/default-permissions-com.samsung.mediasearch.xml`
   - **Generator:** `aapt2_dangerous_permissions`
   - **Source APK:** `com.samsung.mediasearch` (`MediaSearch.apk`)
   - **Method:**
     1. Confirm the APK's package name via `aapt2 dump badging`.
     2. Run `aapt2 dump permissions <apk>` and parse `uses-permission: name='...'` lines in manifest order.
     3. Filter against the standard AOSP `protectionLevel="dangerous"` runtime permission set (`AOSP_DANGEROUS_PERMISSIONS` inside `build.sh`).
     4. For `MediaSearch.apk` (`9.0.00.11`), this yields the 4 dangerous permissions:
        - `android.permission.READ_MEDIA_VISUAL_USER_SELECTED`
        - `android.permission.READ_MEDIA_IMAGES`
        - `android.permission.READ_MEDIA_VIDEO`
        - `android.permission.ACCESS_MEDIA_LOCATION`
     5. Emit `<exceptions><exception package="..."><permission name="..." fixed="false"/></exception></exceptions>` and validate XML well-formedness via Python's `xml.etree.ElementTree`.

   **Output format:**
   ```xml
   <?xml version='1.0' encoding='utf-8' standalone='yes' ?>
   <exceptions>

     <exception package="com.samsung.mediasearch">
       <permission name="android.permission.READ_MEDIA_VISUAL_USER_SELECTED" fixed="false"/>
       <permission name="android.permission.READ_MEDIA_IMAGES" fixed="false"/>
       <permission name="android.permission.READ_MEDIA_VIDEO" fixed="false"/>
       <permission name="android.permission.ACCESS_MEDIA_LOCATION" fixed="false"/>
     </exception>

   </exceptions>
   ```

2. `system/etc/sysconfig/preinstalled-packages-com.samsung.android.aicore.xml`
3. `system/etc/sysconfig/preinstalled-packages-com.samsung.android.app.interpreter.xml`
4. `system/etc/sysconfig/preinstalled-packages-com.samsung.mediasearch.xml`
   - **Generator:** `preinstalled_packages_template`
   - **Source APKs:** `com.samsung.android.aicore`, `com.samsung.android.app.interpreter`, `com.samsung.mediasearch`
   - **Method:** Read the verified package name from `aapt2 dump badging` and populate the standard AOSP `<install-in-user-type>` sysconfig template with `FULL` and `PROFILE` user types, validating XML well-formedness with `xml.etree.ElementTree`.

   **Output format:**
   ```xml
   <?xml version="1.0" encoding="utf-8"?>
   <config>
       <install-in-user-type package="<package>">
           <install-in user-type="FULL" />
           <install-in user-type="PROFILE" />
       </install-in-user-type>
   </config>
   ```

## Semantic vs Byte Equivalence
- Generated XMLs are compared **semantically** (parsed XML root tag, package attribute, and permission/user-type tag sets) rather than byte-for-byte against `upstream_sha256` (whitespace, XML declaration casing, and attribute quoting differ slightly across upstream XMLs while representing the identical permission and user-type sets).
- The 6 remaining XMLs (`privapp-permissions-*` x4, `signature-permissions-com.samsung.android.app.interpreter.xml`, `preinstalled-packages-com.samsung.android.hwresourceshare.xml`) include permissions or Doze/Data-Saver tags not derivable solely from `AndroidManifest.xml` via `aapt2`, so they remain in `manifest.json["upstream"]`.
