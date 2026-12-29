# C++ Observer

[Conjurers](../README.md) · [Relic](../Relic/)

## Build and run on Linux

For a desktop or a 64-bit Raspberry Pi, install Git, a C++20 compiler, CMake 3.20 or newer, and the development files for OpenSSL 3 or newer and libsodium. GTK 4 is optional for the clipboard helper.

```sh
git clone https://github.com/ObliviousCompute/Mowsie.git
cd Mowsie/Development
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4
./Mowsie.sh
```

New profiles start with **MrScuttleButtons** as a Scribe from the [public Invoke](../Relic/Invoke). Select **Relic** and press **Enter** to watch traffic. Press **Esc** to return.

<details>
<summary>Linux packages and profiles</summary>

The native build, [AppImage](https://obliviouscompute.com/Artifacts/Mowsie/Mowsie.AppImage) and [Flatpak](../Mowsie.flatpak) each keep a separate profile. Both packages are for x86-64 and run in a terminal.

The AppImage requires glibc 2.38 or newer. It can extract itself if FUSE is unavailable.

The Flatpak uses GNOME Platform 50. Choose **Download raw file** on GitHub, then run these commands from the download folder with [Flatpak installed](https://flatpak.org/setup/):

```sh
flatpak install --user --bundle ./Mowsie.flatpak
flatpak run com.mowsie.Mowsie
```

</details>

---

[**`Apache 2.0`**](../../LICENSE)`∙`[**`Notice`**](../../NOTICE.md)
