# Builds the Android test app (APK) for 64-bit ARM phones.
#   pwsh build-android.ps1
# The tools and how they were installed: ../Development Environment.md
$ErrorActionPreference = 'Stop'
$android = "$env:LOCALAPPDATA\Android"
$env:JAVA_HOME = "$android\jdk-17"
$env:ANDROID_HOME = "$android\Sdk"
$env:NDK_HOME = "$android\Sdk\ndk\29.0.14206865"
$env:PATH = "$env:USERPROFILE\.cargo\bin;$env:JAVA_HOME\bin;$env:PATH"
Push-Location "$PSScriptRoot\src-tauri"
try {
    cargo tauri android build --apk --target aarch64 --ci
    if ($LASTEXITCODE) { throw "The build failed ($LASTEXITCODE)" }
    $apk = Get-ChildItem gen\android\app\build\outputs\apk -Recurse -Filter *.apk | Sort-Object LastWriteTime | Select-Object -Last 1
    $out = "target\workboard-android.apk"
    Copy-Item $apk.FullName $out -Force
    & "$env:ANDROID_HOME\build-tools\36.0.0\apksigner.bat" verify --min-sdk-version 24 $out
    if ($LASTEXITCODE) { throw 'The APK is not signed correctly' }
    Get-Item $out | Select-Object FullName, Length
} finally { Pop-Location }
