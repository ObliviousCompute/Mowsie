# Kotlin Observer

[Conjurers](../README.md) · [Relic](../Relic/)

The Kotlin Observer runs the C++ Relic on ARM64 Android devices (Android 7.0 or newer).

> **Use a test identity.** This test build has no app password. Anyone with the unlocked phone can use the profile. Uninstalling erases local data. Your twelve Crumbs restore your identity, not your history or Worm access. Never use production Crumbs.

## Build the test app

On Linux x86-64, set `JAVA_HOME` to Android Studio’s bundled JBR and `ANDROID_HOME` to your Android SDK. Install SDK Platform 37.0, NDK 29.0.14206865, CMake 3.31.6, Bash, curl, Perl and Make.

From `Development/ObserverAPK`, run the native dependency script **before** syncing in Android Studio. It verifies and builds OpenSSL and libsodium for ARM64.

```sh
./native-deps.sh
./gradlew :app:assembleDebug
```

Both steps use `~/.cache/mowsie-android` by default. To isolate another checkout, set `MOWSIE_ANDROID_BUILD` to a separate absolute directory before running either step.

## Install and run

Connect an ARM64 test device with USB debugging enabled and authorize it. With Android SDK Platform-Tools on your path, run:

```sh
adb install -r "${MOWSIE_ANDROID_BUILD:-$HOME/.cache/mowsie-android}/app/outputs/apk/debug/app-debug.apk"
```

Open **Mowsie Relic** (`com.mowsie.app.relic`). Opening a Prism starts network activity. A local send does not confirm delivery.

For an optimized, test-signed APK, run `./gradlew :app:assemblePreview`. The output is `app/outputs/apk/preview/app-preview.apk` under the same build directory. In-place updates require a matching signer. Do not uninstall to bypass a signature mismatch.

---

🧭 [**`EXIT`**](../README.md)***...***

---

[**`Apache 2.0`**](../../LICENSE)`∙`[**`Notice`**](../../NOTICE.md)
