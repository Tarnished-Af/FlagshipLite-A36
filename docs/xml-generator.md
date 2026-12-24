# XML Generator (`build.sh`)

`build.sh` generates **10 XML configuration files**: 4 from the user-supplied, verified APKs and 6 from lists in `manifest.json`. No Samsung XML templates are stored in this repository; `build.sh` uses fixed AOSP XML formatting templates populated from `aapt2` (or `aapt`) inspection output.

## Generated From APKs (4)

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

## Generated From Lists (6)

- **`permission_list`:** `privapp-permissions-*` for AI Core, Interpreter, Camera Share (`hwresourceshare`) and MediaSearch, and `signature-permissions-com.samsung.android.app.interpreter.xml`. The names are in `permissions` in `manifest.json`. Android refuses to start when a privileged app lacks an entry it needs, so never shorten these lists without a test.
- **`preinstalled_packages_template` with `allow`:** `preinstalled-packages-com.samsung.android.hwresourceshare.xml`, the template above plus three power and data exceptions.

Until 2.0.0-dev19 these came from the S25 Ultra firmware. The generated files were compared with those: same packages, same entries.

## Semantic vs Byte Equivalence
- Generated XMLs are compared **semantically** (parsed XML root tag, package attribute, and permission/user-type tag sets) rather than byte-for-byte against `upstream_sha256` (whitespace, XML declaration casing, and attribute quoting differ slightly across reference XMLs while representing the identical permission and user-type sets).
