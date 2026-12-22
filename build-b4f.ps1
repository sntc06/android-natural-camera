# Requires PowerShell, curl, tar, JDK 21, Android SDK 37 and NDK r29.
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
$ndk = "$env:ANDROID_HOME/ndk/29.0.14206865/ndk-build.cmd"
if (!(Test-Path $ndk)) { throw "Install NDK 29.0.14206865 under ANDROID_HOME" }
$port = "$PSScriptRoot/build/port"
New-Item -Force -ItemType Directory $port | Out-Null
$rev = 'acb88f7b161ed6af8bdae05ebd6285026dc4d277'
$archive = "$port/libraw.zip"
if (!(Test-Path "$port/jni/src/libraw/libraw.h")) {
    curl.exe -fsSL --retry 3 "https://codeload.github.com/TSGames/Libraw-Android/zip/$rev" -o $archive
    if ($LASTEXITCODE -or (Get-FileHash $archive).Hash -ne 'A7AF5C1D89A3924B16823381275E28000F8AC288271BE4207ADD137C3A9A7163') {
        throw "LibRaw download or checksum failed"
    }
    tar.exe -xf $archive -C $port --strip-components 1 "Libraw-Android-$rev/jni"
    if ($LASTEXITCODE) { throw "Cannot extract LibRaw" }
}
$lut = "$port/acr.inc"
if (!(Test-Path $lut)) {
    $url = 'https://android.googlesource.com/platform/external/dng_sdk/+/refs/heads/main/source/dng_render.cpp?format=TEXT'
    $data = curl.exe -fsSL --retry 3 $url
    if ($LASTEXITCODE) { throw "Cannot retrieve AOSP tone curve" }
    $source = [Text.Encoding]::UTF8.GetString([Convert]::FromBase64String($data))
    $table = [regex]::Match($source,'(?s)kTable \[\] =(.+?)\};').Groups[1].Value
    $values = [regex]::Matches($table,'\d+\.\d+f')
    if ($values.Count -ne 1025) { throw "Unexpected ACR3 table" }
    [IO.File]::WriteAllText($lut,($values.Value -join ','),[Text.Encoding]::ASCII)
}
if ((Get-FileHash $lut).Hash -ne '74666ED534F080DDDECB7F2BCDCECDA98295733DED24D2F8623896740AE8B248') {
    throw "ACR3 checksum mismatch"
}
$native="$PSScriptRoot/app/src/b4f/native"
& $ndk "NDK_PROJECT_PATH=null" "APP_BUILD_SCRIPT=$native/Android.mk" "NDK_APPLICATION_MK=$native/Application.mk" "NDK_OUT=$PSScriptRoot/app/build/b4obj" "NDK_LIBS_OUT=$PSScriptRoot/app/src/b4f/jniLibs" -j8
if ($LASTEXITCODE) { exit $LASTEXITCODE }
& ./gradlew.bat :app:assembleB4f --console=plain
exit $LASTEXITCODE
