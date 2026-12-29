# 🪄 Conjurers 🪄

***Reality is perception. Perception is reality.***

Every Observer runs its own copy of the [**Relic**](./Relic/), the C++ engine that processes transitory objects and independently determines which changes to accept.

The **Observer** provides a window into the Relic. [**Mowsie**](../README.md) currently has two Observers: a [Kotlin app for Android](./ObserverAPK/) and a [C++ terminal for Linux](./ObserverC++/).

> **Build from source** **`⟶`**[**`Android`**](#android)`∙`[**`Linux`**](#linux)

---

## 🔮 Architecture 🔮

![The Relic: a faceted Prism inside the Shell, with the Oblivious Core at its center.](./Artifacts/Relic.jpg)

> *Alice sends Charlie 6 Sprinkles for a maple bar. What happens on Charlie’s device?*

- **[Shell](./Relic/Shell/)** receives the signed transfer, called a **Quark**, either directly or through a relay.
- **[Prism](./Relic/Shell/Prism/)** holds Charlie’s local view of **Bob’s Donuts**, the Field where Sprinkles are the currency.
- **[Core](./Relic/Core/)** checks the Quark against the Field’s rules and current state.
- **[Shell](./Relic/Shell/)** forwards the admissible Quark to Charlie’s Scribes.
- **[Scribes](./Relic/Shell/Refract/)** repeat the same process. Each projects the Quark to its local Origins etched into the Field’s Facet.

*Each Prism that finds the transfer admissible updates its [**Singularity**](./Relic/Core/Void/Singularity/).*

<details>
<summary>How does a payment differ from a private message?</summary>

A **Field** defines a currency. Its [**Singularity**](./Relic/Core/Void/Singularity/) records the current balances and the evidence behind them. Each Relic decides locally which changes to accept.

A **Worm** carries a private conversation. Its **Worm Head** holds a rolling window of encrypted messages. Sharing a public reference to the Worm does not grant access. Sending someone a **Scale** does.

</details>

<details>
<summary>Where do Scribes fit in?</summary>

A **Scribe** helps other devices find one another and relays messages and transfers. It cannot decide which transfers your Relic accepts.

Our test setup pairs a Pixel 3a XL with a Raspberry Pi in the hallway. The always-on Pi is a **Lantern**. Its Scribe is **MrScuttleButtons**.

</details>

---

## 🛠️ Build from source 🛠️

### Android

Follow the [ARM64 build instructions](./ObserverAPK/README.md#build-the-test-app) on a Linux x86-64 host. Run `./native-deps.sh` in `Development/ObserverAPK` before syncing the project in Android Studio.

> **Use a test identity.** The Android preview is test-signed and has no app password. Uninstalling it erases local data. Your twelve recovery words restore your identity, not your history.

### Linux

For a desktop or a 64-bit Raspberry Pi, install Git, a C++20 compiler, CMake 3.20 or newer, and the development files for OpenSSL 3 or newer and libsodium. GTK 4 is optional for the clipboard helper.

```sh
git clone https://github.com/ObliviousCompute/Mowsie.git
cd Mowsie/Development
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4
./Mowsie.sh
```

New profiles start with **MrScuttleButtons** as a Scribe from the [public Invoke](./Relic/Invoke). Select **Relic** and press **Enter** to watch traffic. Press **Esc** to return.

<details>
<summary>Linux packages and profiles</summary>

The native build, [AppImage](https://obliviouscompute.com/Artifacts/Mowsie/Mowsie.AppImage) and [Flatpak](./Mowsie.flatpak) each keep a separate profile. Both packages are for x86-64 and run in a terminal.

The AppImage requires glibc 2.38 or newer. It can extract itself if FUSE is unavailable.

The Flatpak uses GNOME Platform 50. Choose **Download raw file** on GitHub, then run these commands from the download folder with [Flatpak installed](https://flatpak.org/setup/):

```sh
flatpak install --user --bundle ./Mowsie.flatpak
flatpak run com.mowsie.Mowsie
```

</details>

---

## 🧭 Explore the source 🧭

| To work on | Start here |
| :--- | :--- |
| Android screens and gestures | [RelicPanel.kt](./ObserverAPK/app/src/main/java/com/mowsie/app/RelicPanel.kt) |
| Kotlin and C++ calls | [Relic.kt](./ObserverAPK/app/src/main/java/com/mowsie/app/Relic.kt) and [Phone.cpp](./ObserverAPK/app/src/main/cpp/Phone.cpp) |
| Terminal layout and navigation | [Prism](./ObserverC++/Prism/) and [Lens](./ObserverC++/Lens/) |
| Identity and saved profiles | [Inlay](./Relic/Inlay/) and [Invoke](./Relic/Inlay/Invoke/) |
| Receiving and forwarding packets | [Focus](./Relic/Shell/Focus/) and [Refract](./Relic/Shell/Refract/) |
| Field rules and transfers | [Horizon](./Relic/Core/Horizon/) and [Amber](./Relic/Core/Occlusions/Amber.cpp) |

<details>
<summary>Public Facets and private Scales</summary>

A **Facet** tells someone what to look for. Paste one into a Worm message or attach it to a Quark. The recipient can inspect it before choosing **Etch into Prism**.

| Public reference | What it identifies |
| :--- | :--- |
| `Mowsie:Name:Arc` | A Mowsie or Scribe |
| `Field:Name:Arc` | A Field |
| `Worm:Name:Arc` | A Worm, without access to its messages |

Use current builds on both devices and all relaying Scribes. Older Relics reject Quarks carrying a Worm Facet. On Android, sending a Quark or choosing a Scale recipient takes effect without a second confirmation. Local acceptance does not prove delivery.

</details>

---

Ω [**`Oblivious Compute`**](https://github.com/ObliviousCompute) Ω

---

[**`Apache 2.0`**](../LICENSE)`∙`[**`Notice`**](../NOTICE.md)
