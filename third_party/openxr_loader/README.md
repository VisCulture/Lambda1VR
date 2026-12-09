# Khronos OpenXR loader (bundled binary)

Lambda1VR Teleport Comfort Version includes an unmodified copy of the Khronos OpenXR loader for Android, arm64-v8a, version 1.0.34. It is stored in two places:

- `Projects/AndroidPrebuilt/jni/libopenxr_loader.so` (linked at build time)
- `Projects/Android/libs/arm64-v8a/libopenxr_loader_meta.so` (copy for Meta headsets)

Source: Maven Central, `org.khronos.openxr:openxr_loader_for_android:1.0.34`
(`prefab/modules/openxr_loader/libs/android.arm64-v8a/libopenxr_loader.so`).
Upstream project: https://github.com/KhronosGroup/OpenXR-SDK (tag `release-1.0.34`).

SHA-256: `b5f805512706a3e01ae523d7216f676854d3f1e1a26ff55268fcb451e6ff0a80`

Copyright (c) The Khronos Group Inc. and contributors. Licensed under the
Apache License 2.0, see `LICENSE-Apache-2.0.txt`. The loader includes JsonCpp,
see `LICENSE-jsoncpp.txt` (public domain / MIT).
