# 🪄 Conjurers 🪄

[**Mowsie**](../README.md) · [**Linux Observer**](../Observer/) · [**Android Observer**](../APK-Observer/) · [**C++ Relic**](../Relic/)

Both apps use the same C++ Relic. Each device runs its own copy and decides locally which transfers to accept. The Linux Observer runs in a terminal. The Android Observer calls the Relic from Kotlin through JNI.

## Linux

You need Git, a C++20 compiler, CMake 3.20 or newer, and the development files for OpenSSL 3 and libsodium.

```sh
git clone https://github.com/ObliviousCompute/Mowsie.git
cd Mowsie
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4
./Mowsie.sh
```

On first launch, the public [Invoke](../Invoke) supplies **MrScuttleButtons** as a Scribe. Select **Relic** and press **Enter** to watch traffic. Press **Esc** to return.

## Android

Follow the [ARM64 build instructions](../APK-Observer/README.md#build-the-test-app) to prepare the native dependencies before opening Android Studio. The networked app is **Mowsie Relic** (`com.mowsie.app.relic`). The older simulation is a separate app.

Use a test identity. The preview uses a test signing key. Uninstalling erases local data. The twelve recovery words restore your identity, not your history.

## Inside Mowsie

| To work on | Start here |
| :--- | :--- |
| Terminal layout and navigation | [Prism](../Observer/Prism/) and [Lens](../Observer/Lens/) |
| Android screens and gestures | [RelicPanel.kt](../APK-Observer/app/src/main/java/com/mowsie/app/RelicPanel.kt) |
| Kotlin and C++ calls | [Relic.kt](../APK-Observer/app/src/main/java/com/mowsie/app/Relic.kt) and [Phone.cpp](../APK-Observer/app/src/main/cpp/Phone.cpp) |
| Scribe selection and projection | [Shell](../Relic/Shell/) |
| Field rules and Quarks | [Core](../Relic/Core/) and [Amber](../Relic/Core/Occlusions/Amber.cpp) |

### Share a Facet or send a Scale?

A **Facet** tells someone what to look for. A **Scale** lets them read a private Worm.

You can paste a public Facet into a Worm message or attach it to a Quark. The recipient can inspect the card before choosing **Etch into Prism**.

| Public reference | What it identifies |
| :--- | :--- |
| `Mowsie:Name:Arc` | A Mowsie or Scribe |
| `Field:Name:Arc` | A Field |
| `Worm:Name:Arc` | A Worm, without access to its messages |

Use current builds on both devices and all relaying Scribes. Older Relics reject Quarks carrying a Worm Facet. Sending a Quark or selecting a Scale recipient on Android takes effect without a second confirmation. Local acceptance does not prove delivery.

---

## $\Omega$ [Beyond](https://github.com/ObliviousCompute/ObliviousCompute) $\Omega$
