# android-natural-camera

An independent Android camera experiment based on [LineageOS Aperture](https://github.com/LineageOS/android_packages_apps_Aperture/tree/lineage-24.0) (lineage-24.0). This repository contains **Version A**, the direct JPEG prototype. The launcher currently shows **Aperture JPEG**.

## How photos are captured

CameraX requests standard JPEG in fixed minimize-latency mode. The mode selector and swipe gestures switch between Photo and Video. Photo capture skips RAW development, Ultra HDR and vendor extensions. Autofocus, autoexposure and automatic white balance remain available.

To use zero-shutter lag (ZSL), enable ZSL in settings and turn flash off. ZSL is off by default. The app requests Camera2 `CONTROL_ENABLE_ZSL` if the camera exposes that key. This hint is disabled for flash and torch. Other cameras retain minimize-latency capture. The MinimalJPEG log reports requests and callback timing. Neither confirms that the device selected an earlier frame.

On each camera the app requests `OFF` for edge enhancement, noise reduction, lens shading correction, chromatic aberration correction, distortion correction and hot pixel correction when supported. Noise reduction falls back to `MINIMAL` if available. Unsupported controls use device defaults. The camera ISP can still process the image.

Photo output is fixed to standard JPEG. The settings screen omits RAW, Ultra HDR and manual processing overrides. Video uses the device defaults for those six processing controls.

## Build and test

Use JDK 21 and Android SDK Platform 37. Set ANDROID_HOME to the SDK directory. From the project root run the following on Linux or macOS.

    ./gradlew :app:assembleDebug
    adb install -r app/build/outputs/apk/debug/app-debug.apk

On Windows use `gradlew.bat :app:assembleDebug`. The debug application ID is `org.lineageos.aperture.minimaljpeg`. Updating an existing installation requires the same signing key.

To inspect the requested controls and shutter-to-save time, run the following while shooting.

    adb logcat -s MinimalJPEG:I

The log describes requested settings. Device behavior can vary. This is a development snapshot. The release build still inherits the upstream application ID and needs a distinct ID and branding before distribution.

## Origin and licensing

This source snapshot retains Aperture's interface and camera infrastructure. Changes include the fixed JPEG photo profile, capture timing, saved URI handling, and a separate debug package and launcher label. The experimental RAW-to-JPEG processor is excluded.

The project uses the [Apache License 2.0](LICENSE) with file-specific exceptions. See [LICENSES](LICENSES), SPDX headers and accompanying license files for third-party terms, including BSD-3-Clause and CC-PDDC. Upstream copyright notices remain in the source. This independent project is unaffiliated with LineageOS.
