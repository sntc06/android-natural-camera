# Aperture B4-F · DNG to JPEG with LibRaw

This branch builds the B4-F camera tested on Pixel 7 and Pixel 10 Pro. It starts from the original Aperture import on the Version A branch, before its later UI and ZSL changes. See [Pixel 測試紀錄](PIXEL-TESTS.md) for measurements and caveats.

On a supported RAW camera, normal photo mode captures a temporary DNG with CameraX. LibRaw unpacks the Bayer data and performs linear demosaicing. The native renderer reads the camera neutral and interpolates the supplied Forward Matrices, maps into linear ProPhoto RGB, applies an approximate exposure ramp and the ACR3 tone curve, then encodes sRGB. The app saves a quality 100 JPEG via MediaStore and removes the temporary DNG. No reference image, histogram brightening, added saturation, lens gain map, scene recognition or synthetic filter is used. The camera still controls exposure, focus and white balance.

## Build on Windows

Use a short checkout path, PowerShell 7, curl.exe, tar.exe, JDK 21, Android SDK 37 and NDK 29.0.14206865. Set ANDROID_HOME to the SDK directory. From the project root run

    ./build-b4f.ps1
    adb install -r app/build/outputs/apk/b4f/app-b4f.apk
    adb logcat -s B4F:I Unprocessed:I

Run the script before building in Android Studio and after native edits. Gradle alone does not compile the native library. The script verifies the LibRaw archive and curve checksums and generates the ARM64 library locally. The debug-signed package org.lineageos.aperture.b4f can coexist with Version A. The minimalJpeg and debug variants are the earlier JPEG and BitmapFactory experiments respectively. Do not use the release variant for distribution.

Start with the rear 1× camera at 4:3. Confirm that B4F logs matrix weights and a completed JPEG. Cameras without standalone RAW and single-capture intents use the ordinary JPEG path on the tested devices. A RAW file without a usable Forward Matrix cannot be developed by this prototype. Failure may only be visible in logcat. There is no automatic save of a failed RAW. Preview, zoom, mirroring and crop can differ from the final JPEG. The shutter waits for the previous save. Only orientation and optional location are explicitly transferred to JPEG EXIF.

## Sources

Based on [LineageOS Aperture](https://github.com/LineageOS/android_packages_apps_Aperture/tree/lineage-24.0). See [LICENSE](LICENSE), [LICENSES](LICENSES) and individual notices. This independent experiment is unaffiliated with LineageOS.

The script downloads the [Android port of LibRaw 0.22.3](https://github.com/TSGames/Libraw-Android/tree/acb88f7b161ed6af8bdae05ebd6285026dc4d277) with its JPEG dependency. Android.mk adapts the port's native source list. The ACR3 values come from [Adobe DNG SDK in AOSP](https://android.googlesource.com/platform/external/dng_sdk/+/refs/heads/main/source/dng_render.cpp). Those dependencies retain their respective upstream terms. The native binaries and generated table are excluded from Git.
