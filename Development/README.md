# 🪄 Conjurers 🪄

[**Mowsie**](../README.md) is a working example of [**Oblivious Compute**](https://github.com/ObliviousCompute/ObliviousCompute). Each device runs its own copy of the C++ Relic and decides locally which transfers to accept.

[**ObserverAPK**](./ObserverAPK/)`∙`[**ObserverC++**](./ObserverC++/)`∙`[**Relic**](./Relic/)`∙`[**Artifacts**](../Artifacts/)

## 🍞 Toasters & Potatoes 🥔

A phone in your pocket and a potato in the hallway.

We build for older Android phones and modest Linux machines. Our test setup pairs a Pixel 3a XL with a Raspberry Pi in the hallway. The Pi is a **Lantern**. It runs a **Scribe** named **MrScuttleButtons** that helps messages travel between devices.

## Linux

Both x86-64 downloads run in a terminal. The [Flatpak](../Mowsie.flatpak), [AppImage](https://obliviouscompute.com/Artifacts/Mowsie/Mowsie.AppImage) and native build each keep a separate profile.

- **AppImage** requires glibc 2.38 or newer. It can extract itself if FUSE is unavailable. GTK 4 is optional for clipboard support.
- **Flatpak** uses GNOME Platform 50. On GitHub, open the Flatpak link above and choose **Download raw file**. With [Flatpak installed](https://flatpak.org/setup/), run these commands from the download folder:

```sh
flatpak install --user --bundle ./Mowsie.flatpak
flatpak run com.mowsie.Mowsie
```

### Build from source

Use this route for other architectures, including a 64-bit Raspberry Pi. You need Git, a C++20 compiler, CMake 3.20 or newer, and development files for OpenSSL 3 or newer and libsodium. GTK 4 is optional for the desktop clipboard helper.

```sh
git clone https://github.com/ObliviousCompute/Mowsie.git
cd Mowsie/Development
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4
./Mowsie.sh
```

On first launch, the public [Invoke](./Relic/Invoke) supplies **MrScuttleButtons** as a Scribe. Select **Relic** and press **Enter** to watch traffic. Press **Esc** to return.

## Android

The [Android download](https://obliviouscompute.com/Artifacts/Mowsie/Mowsie.apk) is ARM64 test build 8. Follow the [build instructions](./ObserverAPK/README.md#build-the-test-app) to prepare the native dependencies before opening Android Studio. The networked app is **Mowsie Relic** (`com.mowsie.app.relic`). The older simulation is a separate app.

Use a test identity. The preview uses a test signing key. Uninstalling erases local data. The twelve recovery words restore your identity, not your history.

## Inside Mowsie

| To work on | Start here |
| :--- | :--- |
| Terminal layout and navigation | [Prism](./ObserverC++/Prism/) and [Lens](./ObserverC++/Lens/) |
| Android screens and gestures | [RelicPanel.kt](./ObserverAPK/app/src/main/java/com/mowsie/app/RelicPanel.kt) |
| Kotlin and C++ calls | [Relic.kt](./ObserverAPK/app/src/main/java/com/mowsie/app/Relic.kt) and [Phone.cpp](./ObserverAPK/app/src/main/cpp/Phone.cpp) |
| Scribe selection and projection | [Shell](./Relic/Shell/) |
| Field rules and Quarks | [Core](./Relic/Core/) and [Amber](./Relic/Core/Occlusions/Amber.cpp) |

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

Ω [**`Beyond`**](https://github.com/ObliviousCompute/ObliviousCompute) Ω

---

[**`Apache 2.0`**](../LICENSE)`∙`[**`Notice`**](../NOTICE.md)
